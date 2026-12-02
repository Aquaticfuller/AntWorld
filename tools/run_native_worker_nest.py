"""Reproduce paired native policy continuations from a naturally eclosed worker."""

import argparse
from contextlib import closing
from hashlib import file_digest, sha256
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter

from op0 import DAY
from op0.codec import CASTES, KINDS, STAGES, U32, checkpoint, decode_fact, require, world_id
from op0.live import ROOT, NativeCore, core_path
from tools.measure_first_meal import founding_command


MODEL = "blocked-departure-drink"
SUPPLIES = ("nearby", "absent")
SEEDS = (1, 2)
FOUNDING_LIMIT_MS = 90 * DAY
CONTINUATION_MS = 2 * DAY
SNAPSHOT_SLOT = "0" * 32


def digest(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def find_birth(core, frame, worker, queen):
    for cursor in range(0, frame["cursor"], 8192):
        length = min(8192, frame["cursor"] - cursor)
        page = core.call(f"MEAL_EVENTS {cursor} {length}")
        offset = 0
        while offset < len(page):
            size, = U32.unpack_from(page, offset)
            offset += U32.size
            require(0 < size <= len(page) - offset, "Invalid founding fact packet length")
            encoded = page[offset:offset + size]
            offset += size
            identity, fact = decode_fact(encoded)
            require(world_id(*identity) == frame["world"] and cursor < fact.id <= cursor + length,
                    "Founding fact came from a different world or query window")
            if fact.actor == worker and KINDS[fact.kind] == "AntBorn":
                require(fact.payload == queen and STAGES[fact.stage] == "Egg"
                        and fact.time == frame["ants"][worker]["born_ms"], "Focal worker birth does not match the founder")
                return fact.packet()
    raise ValueError("Focal worker has no committed AntBorn fact")


def prepare_cut(core, directory, seed, supply, receipt, *, command=None):
    if command is None:
        command = founding_command(seed, MODEL, supply)
    raw = core.call(command)
    initial = checkpoint(raw)
    require(initial["physics"] == 157 and initial["seed"] == seed and initial["time_ms"] == 0,
            "Expected the initial native Physics 157 world and the requested seed")
    require(len(initial["ants"]) == initial["living"] == 1, "Expected exactly one initial founder")
    queen, = initial["ants"]
    founder = initial["ants"][queen]
    require(CASTES[founder["caste"]] == "Queen" and STAGES[founder["stage"]] == "Adult",
            "Expected an adult queen at initialization")
    receipt.update(founding_command=command, world=initial["world"], physics=initial["physics"],
                   initial_frame_sha256=sha256(raw).hexdigest(), queen_id=str(queen))

    require(not core.call("FIND_MILESTONE worker"), "An adult worker already exists in the founding history")
    for _ in range(256):
        hit = core.call(f"ADVANCE_UNTIL {FOUNDING_LIMIT_MS} worker")
        raw = core.call("FRAME")
        frame = checkpoint(raw)
        if hit and hit != b"exhausted":
            break
        if hit == b"exhausted" or frame["time_ms"] >= FOUNDING_LIMIT_MS:
            receipt.update(status="NOT_ENROLLED", stopped_ms=frame["time_ms"],
                           reason="EXHAUSTED" if hit else "NO_ECLOSION_BY_DAY_90")
            return None
    else:
        receipt.update(status="NOT_ENROLLED", stopped_ms=frame["time_ms"], reason="SEARCH_BUDGET_REACHED")
        return None

    identity, eclosion = decode_fact(hit)
    worker = eclosion.actor
    ant = frame["ants"].get(worker)
    require(world_id(*identity) == frame["world"] == initial["world"]
            and KINDS[eclosion.kind] == "StageChanged" and STAGES[eclosion.stage] == "Adult"
            and ant and CASTES[ant["caste"]] == "Worker" and STAGES[ant["stage"]] == "Adult"
            and ant["born_ms"] < eclosion.time == frame["time_ms"] <= FOUNDING_LIMIT_MS
            and eclosion.id <= frame["cursor"], "Milestone did not expose a living, naturally eclosed worker")
    birth = find_birth(core, frame, worker, queen)
    core.call("CHECK_LEDGERS")
    core.call(f"SAVE_SNAPSHOT {SNAPSHOT_SLOT}")
    snapshot = directory / f"{SNAPSHOT_SLOT}.awstate"
    require(core.call(f"LOAD_SNAPSHOT {SNAPSHOT_SLOT} {frame['world']}") == raw,
            "Compact restore changed the native boundary frame")
    core.call("CHECK_LEDGERS")
    receipt.update(worker_id=str(worker), birth=birth, eclosion=eclosion.packet(), cut_cursor=frame["cursor"],
                   cut_time_ms=frame["time_ms"], cut_frame_sha256=sha256(raw).hexdigest(),
                   snapshot_bytes=snapshot.stat().st_size, snapshot_sha256=digest(snapshot))
    return snapshot


def run_case(core_path, worker_path, out, mode, seed, supply):
    receipt = dict(seed=seed, supply=supply)
    try:
        with TemporaryDirectory(prefix="native-worker-nest-", dir=out) as temporary:
            directory = Path(temporary)
            with closing(NativeCore(core_path, directory)) as core:
                snapshot = prepare_cut(core, directory, seed, supply, receipt)
            if snapshot is None:
                return receipt
            command = (str(worker_path), str(snapshot), receipt["world"], receipt["worker_id"],
                       str(CONTINUATION_MS), mode)
            start = perf_counter()
            try:
                process = subprocess.run(command, cwd=directory, capture_output=True, timeout=600)
            finally:
                receipt["runner_wall_s"] = round(perf_counter() - start, 6)
            receipt.update(worker_exit_code=process.returncode, worker_stdout_sha256=sha256(process.stdout).hexdigest())
            require(digest(snapshot) == receipt["snapshot_sha256"], "The native worker runner modified its input snapshot")
            if process.stderr:
                receipt["worker_stderr"] = process.stderr.decode("utf-8", errors="replace")
            if process.returncode != 0 and not process.stdout.strip():
                receipt["status"] = "RUNNER_FAILED"
                return receipt
            result = json.loads(process.stdout)
            require(isinstance(result, dict) and result.get("contract") == 2 and result.get("world") == receipt["world"]
                    and str(result.get("worker")) == receipt["worker_id"]
                    and result.get("start_fact") == receipt["cut_cursor"]
                    and result.get("start_ms") == receipt["cut_time_ms"]
                    and result.get("end_ms") == receipt["cut_time_ms"] + CONTINUATION_MS,
                    "The native worker result did not match the enrolled world, actor and time interval")
            receipt.update(status="COMPLETED" if process.returncode == 0 else "RUNNER_FAILED", result=result)
            if supply == "absent" and any(result[arm]["world_food_collection_delivery_facts"] != 0
                                         for arm in ("native", "echo", "one_alternate")):
                receipt.update(status="NEGATIVE_CONTROL_FAILED", reason="Unexpected external food transaction")
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        receipt.update(status="ERROR", error=str(error))
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    name = "antworld_native_worker.exe" if os.name == "nt" else "antworld_native_worker"
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path, help=f"Path to the {name} executable")
    parser.add_argument("--mode", choices=("qualify",), default="qualify", help="Native worker runner mode")
    parser.add_argument("--seed", type=int, choices=SEEDS, action="append", help="Repeat to select frozen seeds")
    parser.add_argument("--supply", choices=SUPPLIES, action="append", help="Repeat to select frozen supply conditions")
    parser.add_argument("--require-exercise", action="store_true",
                        help="Require an eligible request and changed native outcome in each selected case")
    args = parser.parse_args()
    core = args.core.resolve()
    worker = args.worker.resolve() if args.worker else core.with_name(name)
    for path in (core, worker):
        if not path.is_file():
            parser.error(f"Native executable not found: {path}")
    out = (ROOT / "out").resolve()
    require(out.is_relative_to(ROOT), "The run scratch directory must remain inside the workspace")
    out.mkdir(exist_ok=True)
    seeds = tuple(dict.fromkeys(args.seed or SEEDS))
    supplies = tuple(dict.fromkeys(args.supply or SUPPLIES))
    receipt = dict(schema="antworld.native-worker-nest.run.v1", mode=args.mode, model=MODEL,
                   live_core_sha256=digest(core), worker_runner_sha256=digest(worker),
                   founding_limit_ms=FOUNDING_LIMIT_MS, continuation_ms=CONTINUATION_MS)
    cases = [run_case(core, worker, out, args.mode, seed, supply) for supply in supplies for seed in seeds]
    if args.require_exercise:
        for case in cases:
            if case["status"] != "COMPLETED":
                continue
            result = case["result"]
            if not (result["interface_exercised"] and result["echo"]["invalid_rejection_atomic"]
                    and result["alternate_changed_state"]):
                case.update(status="INTERVENTION_NOT_EXERCISED", reason="No state-changing alternate at the selected boundary")
    receipt["cases"] = cases
    print(json.dumps(receipt, indent=2))
    return int(any(case["status"] != "COMPLETED" for case in cases))


if __name__ == "__main__":
    raise SystemExit(main())
