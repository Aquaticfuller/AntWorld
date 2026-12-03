"""Trace the native crop follow-up and test new one-worker nutrition decisions."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import gzip
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from op0 import DAY
from op0.codec import checkpoint, require
from op0.live import ROOT, core_path
from tools.run_native_shared_steering import check_shared_row
from tools.run_native_worker_nest import digest
from tools.run_native_worker_nursery import WickCase
from tools.run_native_worker_renewal import run_case
from tools.run_native_worker_steering import enroll, run
from tools.train_native_worker_renewal import integrity, joint_rewind, linked_decisions


EVIDENCE = ROOT / "research/neural_worker/native_nest"
STEERING = EVIDENCE / "viewer/steering-shared.json.gz"
ORIGINAL = EVIDENCE / "steering_evidence/shared/assessment.json"
PROTOCOL = EVIDENCE / "NUTRITION_RELAY_PROTOCOL.md"
SCHEMA = "antworld.native-worker-nutrition-relay.v1"
TRACE_SEEDS = ((63, "east"), (69, "east"))
CASES = {
    **{f"open-{seed}": (WickCase(seed, "east" if seed % 2 else "north", "open", "nursery-wick"), 6 * DAY)
       for seed in range(81, 89)},
    "barrier-81": (WickCase(81, "east", "barrier", "nursery-wick"), 2 * DAY),
    "barrier-82": (WickCase(82, "north", "barrier", "nursery-wick"), 2 * DAY),
    "known-cycle-11": (WickCase(11, "east", "open", "nursery-wick"), 6 * DAY),
}
ARMS = ("native", "rule")
NUTRITION = ("FoodCollected", "FoodDelivered", "WorkerWaterIngested", "CargoIngested",
             "NutritionTransferred", "BroodFed", "WaterAbsorbed", "AntDied")


def write(path, data, *, pretty=True):
    encoded = json.dumps(data, indent=2 if pretty else None, separators=None if pretty else (",", ":"), allow_nan=False)
    path.write_bytes((encoded + "\n").encode("utf-8"))


def deposited(arm):
    return {kind: sum(fact["dose_ug"] for fact in arm["events"] if fact["kind"] == kind) for kind in NUTRITION}


def trace(core, worker, scratch, output):
    old = json.loads(ORIGINAL.read_bytes())
    require(old["replay_sha256"] == digest(STEERING), "existing steering identity differs")
    with gzip.open(STEERING, "rt", encoding="utf-8") as source:
        recorded = json.load(source)
    enrollment, cuts = enroll(TRACE_SEEDS, scratch, core, worker)
    source_receipts = {item["seed"]: item for item in old["enrollment"]}
    rows = []
    for item in enrollment:
        seed = item["seed"]
        cut, world, worker_id = cuts[seed]
        require(item["steering_sha256"] == source_receipts[seed]["steering_sha256"], "recreated steering cut differs")
        released = cut.with_name("released.awstate")
        native = json.loads(run(worker, cut, world, worker_id, 480_000, "steering-release", released))
        expected = next(pair["arms"]["native"] for pair in recorded["pairs"]
                        if pair["seed"] == seed and pair["condition"] == "competition")
        check_shared_row(native)
        require(expected == native, "crop trace does not begin from the archived Native outcome")
        body = checkpoint(released.read_bytes())
        require(body["physics"] == 157 and body["time_ms"] == native["cue_ms"] and body["world"] == world,
                "placement cut has a different time or identity")
        prefix = json.loads(run(worker, released, world, worker_id, 480_000, "renewal-view"))
        require(all(prefix["arms"]["native"][key] == native[key] for key in ("state", "trace")),
                "nutrition observer altered the original 480-second native continuation")
        replay = json.loads(run(worker, released, world, worker_id, DAY, "renewal-view"))
        require(replay["world"] == world and replay["begin_ms"] == native["cue_ms"] and
                replay["end_ms"] == native["cue_ms"] + DAY and
                all(arm["ledgers_checked"] and not arm["omitted_events"] for arm in replay["arms"].values()),
                "nutrient replay was incomplete")
        replay.update(seed=seed, layout=item["layout"], snapshot_sha256=digest(released))
        file = output / f"relay-{seed}.json"
        write(file, replay, pretty=False)
        rows.append(dict(seed=seed, world=world, worker=worker_id, steering_sha256=item["steering_sha256"],
                         released_sha256=replay["snapshot_sha256"], reference_view_sha256=digest(STEERING),
                         prefix_native={key: native[key] for key in ("collected_ug", "delivered_ug", "state", "trace")},
                         replay_sha256=digest(file), arms={name: deposited(arm) for name, arm in replay["arms"].items()}))
        print(f"seed {seed}: {rows[-1]['arms']}", flush=True)
    write(output / "crop_followup.json", dict(schema=SCHEMA, enrollment=enrollment, cases=rows,
                                               core_sha256=digest(core), worker_sha256=digest(worker)))


def development_gate(panel):
    cases = {row["case"]: row for row in panel["cases"]}
    evidence = {}
    qualified = set()
    choices = set()
    complete = 0
    for name, (scenario, span) in CASES.items():
        if scenario.water != "open" or name.startswith("known"):
            continue
        case = cases[name]
        if not integrity(case, span):
            evidence[name] = dict(qualified=False, status=case["status"])
            continue
        result = case["result"]
        joint = {item["paired"]["scheduled"] for item in result["relay_rewinds"] if item["category"] == "joint" and
                 joint_rewind({"joint_rewind": item["paired"]}) is not None}
        links = {}
        for arm in ARMS:
            value = result[arm]
            # The ordered recovery and brood are required on an observed path, in addition
            # to the proof of a policy-influenceable decision on that path or a joint cut.
            if value["recoveries"] and value["qualifying_brood"] and value["paid_brood"]:
                links[arm] = linked_decisions(value) | joint
            else:
                links[arm] = set()
        best = max(links.values(), key=lambda entries: (len(entries), sorted(entries)))
        admitted = bool(best)
        if admitted:
            qualified.add((scenario.seed, case["world"]))
            choices.update((case["world"], item) for item in best)
            complete += any(result[arm]["complete"] and links[arm] for arm in ARMS)
        evidence[name] = dict(qualified=admitted, linked={arm: sorted(keys) for arm, keys in links.items()},
                              selected_wakes=sorted(best), joint=sorted(joint))
    clean_barriers = all(integrity(cases[name], 2 * DAY) and cases[name].get("barrier_no_debit") is True
                         for name in ("barrier-81", "barrier-82"))
    # The archival control comes from its sealed native audit, with input identity taken from that receipt.
    social = panel["social_control"]
    clean_social = (integrity(social, DAY // 8) and all(
        social["result"][arm]["direct_draws"] and not social["result"][arm]["wick_draws_in_own_need"] and
        not social["result"][arm]["recoveries"] for arm in ARMS))
    known = cases["known-cycle-11"]
    known_cycle = bool(integrity(known, 6 * DAY) and known["result"]["native"]["complete"])
    checks = dict(roster=tuple(cases) == tuple(CASES), qualified_worlds=len(qualified), qualifying_complete_cycles=complete,
                  distinct_owned_choices=len(choices), clean_barriers=clean_barriers, clean_social=clean_social,
                  reproduced_positive_control=known_cycle)
    go = (checks["roster"] and len(qualified) >= 2 and complete >= 1 and len(choices) >= 4 and
          clean_barriers and clean_social and known_cycle)
    return dict(status="TRAINING_ADMITTED" if go else "TRAINING_NO_GO", checks=checks, evidence=evidence)


def panel(core, worker, scratch, output):
    cases = {}
    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs = {pool.submit(run_case, name, case, span, core, worker, scratch, relay=True): name
                for name, (case, span) in CASES.items()}
        for job in as_completed(jobs):
            name = jobs[job]
            data = job.result()
            cases[name] = data
            line = data["status"]
            if data["status"] == "COMPLETED":
                counts = data["result"]["relay_opportunities"]
                line += " " + json.dumps(counts)
            print(f"{name}: {line}", file=sys.stderr, flush=True)
    social_path = EVIDENCE / "renewal_final_social.json"
    social = json.loads(social_path.read_bytes())["cases"][0]
    record = dict(schema=SCHEMA, protocol_sha256=digest(PROTOCOL), core_sha256=digest(core), worker_sha256=digest(worker),
                  social_control_sha256=digest(social_path), social_control=social, cases=[cases[name] for name in CASES])
    record["gate"] = development_gate(record)
    write(output / "development.json", record)
    print(json.dumps(record["gate"], indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("trace", "panel"))
    parser.add_argument("--core", default=core_path(), type=Path)
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    core = args.core.resolve(strict=True)
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
    out = (ROOT / "out").resolve(strict=True)
    output = args.output.resolve()
    require(output.is_relative_to(out), "Relay intermediates must be written under out/")
    output.mkdir(exist_ok=False)
    with TemporaryDirectory(dir=out, prefix=f"native-relay-{args.phase}-") as folder:
        operation = trace if args.phase == "trace" else panel
        operation(core, worker, Path(folder), output)


if __name__ == "__main__":
    main()
