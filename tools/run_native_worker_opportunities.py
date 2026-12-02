"""Discover natural worker hydration and brood opportunities in an intact native nest."""

import argparse
from collections import Counter
from contextlib import closing
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from time import perf_counter

from op0 import DAY
from op0.codec import KINDS, STAGES, U32, checkpoint, decode_fact, require, world_id
from op0.live import ROOT, NativeCore, core_path
from tools.run_native_worker_coupled import recorded_balance
from tools.run_native_worker_nest import SNAPSHOT_SLOT, digest, prepare_cut


@dataclass(frozen=True)
class RenewalCase:
    seed: int
    layout: str
    water: str

    @property
    def command(self):
        family = ("east", "north").index(self.layout)
        access = ("open", "barrier").index(self.water)
        identity = (1 << 45) + self.seed * 4 + family * 2 + access
        return f"NEW_NATIVE_RENEWAL {identity} {self.seed} {self.layout} {self.water}"


def prepare_renewal_cut(core, directory, case, receipt, *, warmup_ms=0, deadline=None):
    """Prepare a compact naturally eclosed-worker cut, optionally later on the same trajectory."""
    require(0 <= warmup_ms <= 60 * DAY, "Invalid post-eclosion warmup")
    receipt.update(seed=case.seed, layout=case.layout, water=case.water, warmup_ms=warmup_ms)
    snapshot = prepare_cut(core, directory, case.seed, None, receipt, command=case.command)
    if snapshot is None:
        return None
    frame = checkpoint(core.call("FRAME"))
    resources = frame["sources"]
    for role, stock in (("food", (24_000, 6_000, 48, 0)), ("surface_water", (0, 0, 125, 0))):
        placed = [source for source in resources.values() if tuple(source["initial_ug"]) == stock]
        require(len(placed) == 1, "Unexpected finite resource recipe at eclosion")
        receipt[f"{role}_id"] = placed[0]["id"]
        receipt[f"{role}_position_m"] = placed[0]["position_m"]
        receipt[f"{role}_initial_ug"] = stock
    receipt.update(eclosion_cut_ms=receipt["cut_time_ms"], eclosion_snapshot_sha256=receipt["snapshot_sha256"])
    if warmup_ms:
        target = frame["time_ms"] + warmup_ms
        while frame["time_ms"] < target:
            if deadline is not None and perf_counter() >= deadline:
                receipt.update(status="BUDGET_CENSORED", reason="WARMUP_LIMIT", stopped_ms=frame["time_ms"],
                               stopped_cursor=frame["cursor"])
                return None
            stamp = min(target, frame["time_ms"] + DAY // 4)
            frame = checkpoint(core.call(f"ADVANCE {stamp}"))
            ant = frame["ants"][int(receipt["worker_id"])]
            if STAGES[ant["stage"]] != "Adult":
                receipt.update(status="WORKER_DIED_BEFORE_CUT", stopped_ms=frame["time_ms"])
                return None
            core.call("COMPACT_HISTORY")
        core.call("CHECK_LEDGERS")
        raw = core.call("FRAME")
        frame = checkpoint(raw)
        snapshot.unlink()
        core.call(f"SAVE_SNAPSHOT {SNAPSHOT_SLOT}")
        require(core.call(f"LOAD_SNAPSHOT {SNAPSHOT_SLOT} {frame['world']}") == raw,
                "Warmup continuation differs after restoration")
        receipt.update(cut_time_ms=frame["time_ms"], cut_cursor=frame["cursor"], cut_frame_sha256=sha256(raw).hexdigest(),
                       snapshot_sha256=digest(snapshot), snapshot_bytes=snapshot.stat().st_size)
    return snapshot


def renewal_events(core, world, start, end):
    while start < end:
        length = min(end - start, 8192)
        data = core.call(f"RENEWAL_EVENTS {start} {length}")
        offset = 0
        previous = start
        while offset < len(data):
            size = U32.unpack_from(data, offset)[0]
            offset += U32.size
            require(0 < size <= len(data) - offset, "Invalid renewal evidence packet length")
            identity, fact = decode_fact(data[offset:offset + size])
            require(world_id(*identity) == world and previous < fact.id <= start + length,
                    "Renewal fact is not part of the requested native slice")
            previous = fact.id
            yield fact
            offset += size
        start += length


def discover(core, directory, case, days):
    interval = DAY // 4
    receipt = dict(assessment="DEVELOPMENT_DISCOVERY", observation_days=days, sample_interval_ms=interval,
                   observer="native-renewal-stage-linked-v1")
    snapshot = prepare_renewal_cut(core, directory, case, receipt)
    if snapshot is None:
        return receipt
    threshold = int(core.call("HABITAT_PARAMETERS").split()[-1])
    subject = int(receipt["worker_id"])
    water_id = int(receipt["surface_water_id"])
    frame = checkpoint(core.call("FRAME"))
    start = frame["time_ms"]
    target = start + days * DAY
    stage = {identity: STAGES[ant["stage"]] for identity, ant in frame["ants"].items()}
    counts, mass = Counter(), Counter()
    witnesses, water_offsets, brood_offsets = {}, [], []
    cuts = []
    lowest_hold = None
    while frame["time_ms"] < target:
        cursor = frame["cursor"]
        stamp = min(target, frame["time_ms"] + interval)
        frame = checkpoint(core.call(f"ADVANCE {stamp}"))
        for fact in renewal_events(core, frame["world"], cursor, frame["cursor"]):
            kind = KINDS[fact.kind]
            if kind in ("AntBorn", "StageChanged", "AntDied"):
                stage[fact.actor] = STAGES[fact.stage]
            if kind in ("FoodCollected", "WorkerWaterIngested") and fact.resource == water_id:
                counts["surface_water_debits"] += 1
                mass["surface_water_debits"] += fact.mass[2]
            if fact.actor != subject:
                continue
            if kind in ("WorkerWaterIngested", "CargoIngested", "NestIngested", "FoundingBoundaryUptake",
                        "PhysiologyUpdated", "NutritionTransferred", "FoundingRation", "AntDied"):
                counts[kind] += 1
                mass[kind] += fact.mass[2]
                if kind not in witnesses:
                    witnesses[kind] = fact.packet()
                if kind == "WorkerWaterIngested" and len(water_offsets) < 10:
                    water_offsets.append(fact.time - start)
                if (kind in ("FoundingRation", "NutritionTransferred") and stage.get(fact.related) == "Larva"
                        and (fact.mass[0] or fact.mass[1] or (kind == "FoundingRation" and fact.aux))):
                    counts["paid_larval_provisions"] += 1
                    if len(brood_offsets) < 10:
                        brood_offsets.append(fact.time - start)
                    if "paid_larval_provision" not in witnesses:
                        witnesses["paid_larval_provision"] = fact.packet()
        worker = frame["ants"][subject]
        balance = recorded_balance(core, subject)
        held = balance["body_water_ug"] + balance["crop_ug"][2]
        lowest_hold = held if lowest_hold is None else min(lowest_hold, held)
        larvae = [str(identity) for identity, ant in frame["ants"].items() if STAGES[ant["stage"]] == "Larva"]
        if held < threshold or stamp >= target or (stamp - start) % DAY == 0:
            cuts.append(dict(offset_ms=stamp-start, held_water_ug=held, own_thirst=held < threshold,
                             worker_stage=STAGES[worker["stage"]], worker_position_m=worker["position_m"], larvae=larvae,
                             worker_balance=balance))
        if STAGES[worker["stage"]] != "Adult":
            receipt["worker_survival"] = "DIED"
            break
        core.call("COMPACT_HISTORY")
    core.call("CHECK_LEDGERS")
    barrier_violation = case.water == "barrier" and counts["surface_water_debits"] > 0
    receipt.setdefault("worker_survival", "ALIVE_AT_LIMIT")
    receipt.update(status="BARRIER_DEBIT" if barrier_violation else "COMPLETED", reached_ms=frame["time_ms"], own_thirst_threshold_ug=threshold,
                   minimum_sampled_held_water_ug=lowest_hold, counts=dict(counts), water_mass_ug=dict(mass),
                   first_witnesses=witnesses, wick_offsets_ms=water_offsets, brood_ration_offsets_ms=brood_offsets, cuts=cuts)
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--seed", type=int, choices=range(1, 65), default=1)
    parser.add_argument("--layout", choices=("east", "north"), default="east")
    parser.add_argument("--water", choices=("open", "barrier"), default="open")
    parser.add_argument("--days", type=int, choices=range(1, 33), default=24)
    args = parser.parse_args()
    scratch = (ROOT / "out").resolve()
    require(scratch.is_relative_to(ROOT), "Native renewal scratch must be inside the workspace")
    scratch.mkdir(exist_ok=True)
    binary = args.core.resolve(strict=True)
    with TemporaryDirectory(prefix="native-renewal-discovery-", dir=scratch) as tmp:
        directory = Path(tmp)
        with closing(NativeCore(binary, directory)) as core:
            receipt = discover(core, directory, RenewalCase(args.seed, args.layout, args.water), args.days)
    receipt["core_sha256"] = digest(binary)
    print(json.dumps(receipt, indent=2))
    return int(receipt["status"] != "COMPLETED")


if __name__ == "__main__":
    raise SystemExit(main())
