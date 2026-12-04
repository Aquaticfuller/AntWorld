"""Measure and replay native decisions across hydration and brood care."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import closing
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from op0 import DAY
from op0.codec import checkpoint, require
from op0.live import ROOT, NativeCore, core_path
from tools.run_native_worker_nest import digest
from tools.run_native_worker_nursery import WickCase
from tools.run_native_worker_opportunities import prepare_renewal_cut
from tools.run_native_worker_relay import (
    ARMS, EVIDENCE, development_gate, observed_pair, owned_outcome, pack, rewind_arms, write,
)
from tools.run_native_worker_renewal import run_case
from tools.run_native_worker_steering import run
from tools.train_native_worker_renewal import integrity, joint_rewind


PROTOCOL = EVIDENCE / "NUTRITION_SWITCH_PROTOCOL.md"
REFERENCE = EVIDENCE / "nutrition_relay/development.json"
SOCIAL = EVIDENCE / "renewal_final_social.json"
CYCLE_VIEW = EVIDENCE / "viewer/cycle.json"
SCHEMA = "antworld.native-worker-nutrition-switch.v1"
KNOWN = "known-cycle-11"
CASES = {
    **{f"open-{seed}": (WickCase(seed, "east" if seed % 2 else "north", "open",
                                "nursery-wick" if seed % 4 in (1, 2) else "eclosion-wick"), 10 * DAY)
       for seed in range(21001, 21009)},
    "barrier-21001": (WickCase(21001, "east", "barrier", "nursery-wick"), 2 * DAY),
    "barrier-21004": (WickCase(21004, "north", "barrier", "eclosion-wick"), 2 * DAY),
    KNOWN: (WickCase(11, "east", "open", "nursery-wick"), 6 * DAY),
}
CLASSES = ("joint", "drink", "brood", "drink-after-brood", "brood-after-recovery")


def validate_case(case):
    scenario, span = CASES[case["case"]]
    require(case["horizon_ms"] == span and case["wall_limit_s"] == 600, "Unregistered cutoff")
    if case["status"] != "COMPLETED":
        return
    require(integrity(case, span) and case["seed"] == scenario.seed and case["layout"] == scenario.layout and
            case["water"] == scenario.water, "Completed cohort case differs from the registration")
    result = case["result"]
    counts = result["relay_opportunities"]
    require(tuple(counts) == CLASSES, "Incomplete opportunity census")
    cuts = result["relay_rewinds"]
    require(len({row["paired"]["scheduled"] for row in cuts}) == len(cuts), "One request was counted twice")
    for kind in CLASSES:
        require(sum(row["category"] == kind for row in cuts) == min(2, counts[kind]), "A registered branch is missing")
    for cut in cuts:
        row = cut["paired"]
        require(len(cut["cut_sha256"]) == 64 and row["legal"].bit_count() > 1 and row["end_ms"] > row["time_ms"] and
                row["end_ms"] <= min(result["end_ms"], row["time_ms"] + 3600000) and
                all(row["legal"] & (1 << intent) for _, intent in rewind_arms(cut)), "Invalid paired intervention")
    for arm in ARMS:
        audit = result["provision_audit"][arm]
        samples = audit["requests"]
        require(len(samples) == sum(min(32, n) for n in audit["request_counts"]), "Native audit omitted its retained requests")
        require([row["time_ms"] for row in samples] == sorted(row["time_ms"] for row in samples), "Requests changed order")
        for row in samples:
            require(row["legal"] & (1 << row["native"]) and row["legal"] & (1 << row["selected"]) and
                    not (row["contact_ready"] & ~row["legal"]) and row["blocked"] < 32 and
                    result["begin_ms"] <= row["time_ms"] <= result["end_ms"], "Policy context differs from its actual request")
            if row["brood_examined"]:
                require(not row["blocked"] and row["visible_unlocked_brood"] >= row["payable_brood"] >= row["reachable_brood"],
                        "Brood observations disagree with the native gate")
            else:
                require("payable_brood" not in row, "Unexamined brood reported as observed")


def verify_known(case):
    validate_case(case)
    require(case["status"] == "COMPLETED", "Known cycle did not complete")
    old = next(row for row in json.loads(REFERENCE.read_bytes())["cases"] if row["case"] == KNOWN)
    require(old["snapshot_sha256"] == case["snapshot_sha256"] and case["world"] == old["world"] and
            all(old["result"][arm] == case["result"][arm] for arm in ARMS), "Provision audit changed the known native outcomes")
    cycle = json.loads(CYCLE_VIEW.read_bytes())
    require(cycle["world"] == case["world"] and int(case["worker_id"]) == cycle["worker"] and
            all(all(cycle["arms"][arm][key] == case["result"][arm][key] for key in ("state", "trace"))
                for arm in ARMS), "The cycle overlay is detached from its authoritative recording")
    return dict(schema=SCHEMA, cycle_sha256=digest(CYCLE_VIEW), world=case["world"],
                begin_ms=cycle["begin_ms"], end_ms=cycle["end_ms"], audit=case["result"]["provision_audit"])


def verify_panel(record):
    require(record["schema"] == SCHEMA and record["protocol_sha256"] == digest(PROTOCOL) and
            record["social_control_sha256"] == digest(SOCIAL) and
            record["social_control"] == json.loads(SOCIAL.read_bytes())["cases"][0] and
            [case["case"] for case in record["cases"]] == list(CASES), "Panel identity or registered roster differs")
    for case in record["cases"]:
        validate_case(case)
    require(record["gate"] == development_gate(record, CASES, ordered=True), "Published admission gate changed")
    return verify_known(record["cases"][-1])


def panel(core, worker, scratch, output):
    cases = {}
    order = (KNOWN, *(name for name in CASES if name != KNOWN))
    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs = {pool.submit(run_case, name, *CASES[name], core, worker, scratch, switching=True): name
                for name in order}
        for job in as_completed(jobs):
            name = jobs[job]
            case = job.result()
            validate_case(case)
            cases[name] = case
            if name == KNOWN and case["status"] == "COMPLETED":
                write(output / "cycle_review.json", verify_known(case))
            r = case.get("result", {}).get("native", {})
            print(f"{name}: {case['status']}, native recoveries {r.get('recoveries', '-')}, larval payments {r.get('paid_brood', '-')}",
                  flush=True)
    record = dict(schema=SCHEMA, protocol_sha256=digest(PROTOCOL), core_sha256=digest(core), worker_sha256=digest(worker),
                  social_control_sha256=digest(SOCIAL), social_control=json.loads(SOCIAL.read_bytes())["cases"][0],
                  cases=[cases[name] for name in CASES])
    record["gate"] = development_gate(record, CASES, ordered=True)
    write(output / "development.json", record)
    verify_panel(record)
    print(json.dumps(record["gate"]["checks"]), flush=True)


def exemplar(cases):
    options = []
    for case in cases:
        if case["status"] != "COMPLETED" or case["water"] != "open":
            continue
        for rewind in case["result"]["relay_rewinds"]:
            row = rewind["paired"]
            (a, action_a), (b, action_b) = rewind_arms(rewind)
            if row[a]["trace"] == row[b]["trace"]:
                continue
            category = rewind["category"]
            if category == "joint" and joint_rewind({"joint_rewind": row}):
                rank = 0
            elif (category.startswith("brood") and 4 in (action_a, action_b) and
                  row[a]["paid_brood"] != row[b]["paid_brood"]):
                rank = 1 if category == "brood-after-recovery" else 2
            elif (category.startswith("drink") and
                  any(owned_outcome(rewind, arm, action) for arm, action in ((a, action_a), (b, action_b))) and
                  [(w["time_ms"], w["source"], w["dose_ug"]) for w in row[a]["recovery_examples"]] !=
                  [(w["time_ms"], w["source"], w["dose_ug"]) for w in row[b]["recovery_examples"]]):
                rank = 1 if category == "drink-after-brood" else 2
            else:
                continue
            key = (rank, not case["case"].startswith("open-"), case["seed"], row["time_ms"])
            options.append((key, case, rewind))
    return min(options, key=lambda item: item[0])[1:] if options else None


def publish_pair(core, worker, scratch, output, source):
    record = json.loads(source.read_bytes())
    verify_panel(record)
    selected = exemplar(record["cases"])
    if selected is None:
        print("No paid outcome contrast in the registered panel", flush=True)
        return
    case, rewind = selected
    scenario, _ = CASES[case["case"]]
    replay = observed_pair(core, worker, scratch, scenario, case, rewind)
    replay["switch_category"] = rewind["category"]
    request = next((row for row in case["result"]["provision_audit"]["native"]["requests"]
                    if row["scheduled"] == replay["paired_decision"]), None)
    if request:
        for arm in replay["arms"].values():
            arm["decisions"][0]["provision_review"] = {**request, "selected": arm["first_intent"]}
    path = output / "switch-pair.json.gz"
    pack(path, replay)
    write(output / "showcase.json", dict(schema=SCHEMA, case=case["case"], category=rewind["category"],
                                          cut_sha256=replay["snapshot_sha256"], paired_scheduled=replay["paired_decision"],
                                          replay_sha256=digest(path)))
    print(f"Published {case['case']} {rewind['category']} at request {replay['paired_decision']}", flush=True)


def dual_endpoint_case(record):
    return next((case for case in record["cases"] if case["case"].startswith("open-") and case["status"] == "COMPLETED" and
                 len(endpoint_clips(case)) == 2), None)


def endpoint_clips(case):
    native = case["result"]["native"]
    requests = case["result"]["provision_audit"]["native"]["requests"]
    clips = []
    for name, intent, facts in (("early", 4, native["brood_examples"]),
                                ("late", 5, [w for w in native["recovery_examples"] if w["wick"]])):
        for fact in facts:
            start = fact.get("reconciled_ms", fact["time_ms"]) - DAY // 12
            request = next((req for req in reversed(requests) if req["selected"] == intent and
                            start <= req["time_ms"] <= fact["time_ms"]), None)
            if request:
                anchors = ({fact["fact"]: "BroodFed"} if name == "early" else
                           {fact["intake"]: "WorkerWaterIngested", fact["uptake"]: "WaterAbsorbed"})
                clips.append((name, request, anchors))
                break
    return clips


def publish_excerpts(core, worker, scratch, output, source):
    record = json.loads(source.read_bytes())
    verify_panel(record)
    case = dual_endpoint_case(record)
    if case is None:
        print("No fresh Native trajectory has both bounded transaction excerpts", flush=True)
        return
    rebuilt = {}
    with closing(NativeCore(core, scratch)) as host:
        initial = prepare_renewal_cut(host, scratch, CASES[case["case"]][0], rebuilt)
    require(initial and rebuilt["snapshot_sha256"] == case["snapshot_sha256"], "Excerpt changed the eclosion cut")
    clips = []
    for name, request, anchors in endpoint_clips(case):
        cut = scratch / f"{name}.awstate"
        run(worker, initial, case["world"], case["worker_id"], request["time_ms"]-case["cut_time_ms"],
            "renewal-cut-at", request["scheduled"], cut, timeout=600)
        start = checkpoint(cut.read_bytes())["time_ms"]
        end = min(case["result"]["end_ms"], request["time_ms"] + DAY // 12)
        replay = json.loads(run(worker, cut, case["world"], case["worker_id"], end-start, "renewal-relay-view"))
        lane = replay["arms"]["native"]
        first = lane["decisions"][0]
        require(first["scheduled"] == request["scheduled"] and first["time_ms"] == request["time_ms"] and
                first["legal"] == request["legal"] and first["selected"] == request["selected"] and
                lane["ledgers_checked"] and not lane["omitted_events"], "Excerpt differs from the actual decision")
        require({event["id"]: event["kind"] for event in lane["events"] if event["id"] in anchors and
                 event["actor"] == replay["worker"]} == anchors, "Excerpt lost the registered transaction")
        first["provision_review"] = request
        replay.update(seed=case["seed"], layout=case["layout"], snapshot_sha256=digest(cut), switch_category="observed-excerpt",
                      eclosion_ms=case["cut_time_ms"], relay_case=case["case"])
        path = output / f"switch-{name}.json.gz"
        pack(path, replay)
        clips.append(dict(name=name, cut_sha256=replay["snapshot_sha256"], replay_sha256=digest(path),
                          scheduled=request["scheduled"], anchor_events=list(anchors)))
        print(f"Published {case['case']} excerpt {name} at request {request['scheduled']}", flush=True)
    write(output / "excerpts.json", dict(schema=SCHEMA, case=case["case"], eclosion_sha256=case["snapshot_sha256"], clips=clips))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("panel", "pair", "excerpts"))
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--development", type=Path)
    args = parser.parse_args()
    require(args.phase == "panel" or args.development, "A recording needs the registered development receipt")
    core = args.core.resolve(strict=True)
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
    scratch = (ROOT / "out").resolve()
    output = args.output.resolve()
    require(output != scratch and output.is_relative_to(scratch), "Generated outputs must be under out/")
    scratch.mkdir(exist_ok=True)
    output.mkdir(exist_ok=False)
    with TemporaryDirectory(dir=scratch, prefix="native-switch-") as tmp:
        if args.phase == "panel":
            panel(core, worker, Path(tmp), output)
        elif args.phase == "pair":
            publish_pair(core, worker, Path(tmp), output, args.development.resolve(strict=True))
        else:
            publish_excerpts(core, worker, Path(tmp), output, args.development.resolve(strict=True))


if __name__ == "__main__":
    main()
