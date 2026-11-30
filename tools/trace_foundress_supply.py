"""Audit committed collection, return, transfer and uptake in compact supply replays."""

import argparse
from collections import Counter
from contextlib import closing
from hashlib import sha256
import json
from pathlib import Path
from time import monotonic

from op0 import DAY
from op0.codec import (ACTS, DEATHS, FACT, FORAGING_MODES, FORAGING_REASONS, KINDS, OBS,
                       OUTCOMES, PHASES, PROGRAMS, U32, checkpoint, require)
from op0.live import NativeCore, ROOT, core_path, save_details
from tools.measure_first_meal import founding_command
from tools.verify_supply_continuity import MODELS


HOUR = DAY // 24
MEALS = {"NutritionTransferred", "FoundressNestMeal", "FoundressWaterIngested"}


class Window:
    def __init__(self):
        self.counts = Counter()
        self.carbs = Counter()
        self.water = Counter()
        self.examples = {}

    def record(self, key, stamp, carbs, water):
        self.counts[key] += 1
        if carbs:
            self.carbs[key] += carbs
        if water:
            self.water[key] += water
        row = self.examples.setdefault(key, [stamp, stamp])
        row[1] = stamp

    def result(self):
        return dict(counts=self.counts, carbs_ug=self.carbs, water_ug=self.water, first_last=self.examples)


def relevant(row, data, offset, current_side, surface_y, queen):
    _, _, _, _, _, _, _, target, _, kind, actor, _, resource, _, y, _, carbs, _, water, _, stage, outcome, mode, reason, _, _ = row
    label = KINDS[kind]
    if label == "Moved" and actor != queen and stage == 3:
        above = y >= surface_y
        previous = current_side.get(actor, False)
        current_side[actor] = above
        if above != previous:
            return f"{'exit' if above else 'return'}/{actor}"
        return f"move/{actor}/{'surface' if above else 'chamber'}"
    if label == "BehaviorChanged" and stage == 3:
        return f"program/{actor}/{PROGRAMS[target]}"
    if label == "ForagingDecision":
        return f"forage/{actor}/{FORAGING_MODES[mode]}/{FORAGING_REASONS[reason]}"
    if label in ("FoodCollected", "CargoIngested", "FoodDelivered", "ResourceReleased"):
        return f"{label}/{actor}/{resource}"
    if label == "ActionRejected" and stage == 3:
        return f"rejected/{actor}/{OUTCOMES[outcome]}"
    if label == "NutritionTransferred":
        return f"oral/{actor}/{target}"
    if label in ("FoundressNestMeal", "FoundressWaterIngested", "WorkerWaterIngested", "NestIngested"):
        return f"{label}/{actor}/{resource}"
    if (carbs or water) and (label == "FoundingBoundaryUptake" or
                             (label == "PhysiologyUpdated" and target == 1 << 16)):
        return f"uptake/{actor}"
    if label == "ForagingStarted":
        return f"start/{actor}"
    if label == "AntDied":
        return f"death/{actor}/{DEATHS[target]}"
    if label == "BiologicalObservation" and stage == 3:
        phase, act, partner, *_ = OBS.unpack_from(data, offset + FACT.size)
        if act in (19, 20, 21, 22) and phase in (3, 4):
            return f"approach/{actor}/{partner}/{ACTS[act]}/{PHASES[phase]}/{OUTCOMES[outcome]}"
    return None


def observation(frame):
    ants = {i: {k: a[k] for k in ("position_m", "energy_nj", "crop_ug", "hydration_ug", "carried_ug", "program")}
            for i, a in frame["ants"].items() if a["stage"] == 3}
    routes = {i: {k: r[k] for k in ("enabled", "mode", "trip_moves", "collections", "last_source", "path")}
              for i, r in frame["forager_routes"].items() if i in ants}
    return dict(ants=ants, routes=routes, stock_ug={i: row["stock_ug"] for i, row in frame["sources"].items()},
                nest_stock_ug=frame["stored"])


def audit(core, seed, model, stop, folder, save_days, snapshot, step_hours):
    source_hash = None
    if snapshot:
        original = snapshot.read_bytes()
        source_hash = sha256(original).hexdigest()
        world = save_details(snapshot)["world_id"]
        source = folder / ("a" * 32 + ".awstate")
        source.write_bytes(original)
        command = f"LOAD_SNAPSHOT {'a' * 32} {world}"
    else:
        command = founding_command(seed, MODELS[model], "nearby")
    start = core.call(command)
    frame = checkpoint(start, forager_routes=True)
    if snapshot:
        source.unlink()
    require((frame["physics"], frame["seed"]) == (model, seed) and frame["time_ms"] < stop,
            "Audit input does not match its declared model, seed or interval")
    queen, = (i for i, ant in frame["ants"].items() if ant["caste"] == 1)
    surface_y = frame["surface"]["origin_m"][1]
    side = {i: a["position_m"][1] >= surface_y for i, a in frame["ants"].items()}
    end_window = Window()
    overall = Window()
    between = Window()
    candles, meals = [], []
    largest_gap = None
    death = None
    cursor = frame["cursor"]
    cuts = set(range(frame["time_ms"] + step_hours * HOUR, stop, step_hours * HOUR))
    if not snapshot:
        cuts.update(range(46 * DAY, min(stop, 51 * DAY), HOUR))
    requested = {day * DAY for day in save_days} | {stop - 5 * DAY}
    targets = sorted(t for t in cuts | requested | {stop - 1, stop} if frame["time_ms"] < t <= stop)
    clock = monotonic()
    for target in targets:
        raw = core.call(f"ADVANCE {target}")
        tip = checkpoint(raw, forager_routes=True)
        digest = sha256()
        day = Window()
        while cursor < tip["cursor"]:
            data = memoryview(core.call(f"FACTS_AFTER {cursor} {min(512,tip['cursor']-cursor)}"))
            require(data, "Missing canonical facts during supply audit")
            offset = 0
            while offset < len(data):
                length, = U32.unpack_from(data, offset)
                offset += U32.size
                row = FACT.unpack_from(data, offset)
                require(row[0] == cursor + 1, "Supply audit cursor is discontinuous")
                cursor = row[0]
                digest.update(data[offset:offset+8])
                digest.update(data[offset+24:offset+length])  # WorldId namespaces differ by treatment.
                event, at, target_id, kind, actor, carbs, water = (row[i] for i in (0,3,7,9,10,16,18))
                label = KINDS[kind]
                sample = [event, at, actor, target_id, carbs, water]
                queen_receipt = label in MEALS and (target_id == queen if label == "NutritionTransferred" else actor == queen)
                if queen_receipt and carbs:
                    if meals:
                        gap = at - meals[-1][1]
                        if largest_gap is None or gap > largest_gap["milliseconds"]:
                            largest_gap = dict(milliseconds=gap, start=meals[-1], end=sample, **between.result())
                    between = Window()
                    meals.append(sample)
                key = relevant(row, data, offset, side, surface_y, queen)
                if key:
                    overall.record(key, sample, carbs, water)
                    day.record(key, sample, carbs, water)
                    if meals and not (queen_receipt and carbs):
                        between.record(key, sample, carbs, water)
                    if at > stop - 5*DAY:
                        end_window.record(key, sample, carbs, water)
                if label == "AntDied" and actor == queen:
                    death = [event, at, DEATHS[target_id]]
                offset += length
            require(offset == len(data), "Incomplete canonical fact page")
        require(core.call("CHECK_LEDGERS") == b"", "Supply audit failed native conservation")
        candles.append(dict(time_ms=target, cursor=cursor, digest=digest.hexdigest(),
                            state_sha256=sha256(raw).hexdigest(), **observation(tip),
                            counts=day.counts, carbs_ug=day.carbs, water_ug=day.water))
        if target in requested:
            slot = f"{target:032x}"
            core.call(f"SAVE_SNAPSHOT {slot}")
            path = folder / (slot + ".awstate")
            print(json.dumps(dict(cut_ms=target, day=target/DAY, slot=slot,
                                  sha256=sha256(path.read_bytes()).hexdigest(), world=frame["world"])), flush=True)
        if target % (5*DAY) == 0 or target==stop:
            print(json.dumps(dict(model=model, day=target/DAY, cursor=cursor,
                                  queen_alive=tip["ants"][queen]["stage"]!=4,
                                  seconds=round(monotonic()-clock, 2))), flush=True)
        core.call("COMPACT_HISTORY")
    return dict(command=command, world=frame["world"], model=model, seed=seed, stop_ms=stop,
                start_ms=frame["time_ms"], source_sha256=source_hash,
                initial_sha256=sha256(start).hexdigest(), meals=meals, largest_gap=largest_gap,
                last_five_days={**end_window.result(), "coverage_start_ms": max(frame["time_ms"], stop - 5*DAY)},
                total=overall.result(), death=death, cuts=candles)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--seed", type=int, default=2)
    parser.add_argument("--model", type=int, choices=MODELS, required=True)
    parser.add_argument("--stop-ms", type=int, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--save-day", type=int, action="append", default=[])
    parser.add_argument("--snapshot", type=Path, help="Audit a verified compact cut using the same model.")
    parser.add_argument("--step-hours", type=int, default=24)
    args = parser.parse_args()
    folder = args.out.resolve()
    require((ROOT / "out").resolve() in folder.parents, "Keep audit receipts under the local out directory")
    require(args.step_hours > 0 and all(0 < day*DAY <= args.stop_ms for day in args.save_day), "Invalid replay cut")
    folder.mkdir(parents=True, exist_ok=False)
    binary = args.core.resolve()
    with closing(NativeCore(binary, folder)) as core:
        report = audit(core, args.seed, args.model, args.stop_ms, folder, args.save_day, args.snapshot, args.step_hours)
    report["core_sha256"] = sha256(binary.read_bytes()).hexdigest()
    (folder / "audit.json").write_text(json.dumps(report, separators=(",", ":")) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
