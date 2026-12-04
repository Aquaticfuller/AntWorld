"""Trace the native crop follow-up and test new one-worker nutrition decisions."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import closing
import gzip
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from op0 import DAY
from op0.codec import checkpoint, require
from op0.live import ROOT, NativeCore, core_path
from tools.run_native_shared_steering import check_shared_row
from tools.run_native_worker_nest import digest
from tools.run_native_worker_nursery import WickCase
from tools.run_native_worker_opportunities import prepare_renewal_cut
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
             "NutritionTransferred", "BroodFed", "WaterAbsorbed")


def write(path, data, *, pretty=True):
    encoded = json.dumps(data, indent=2 if pretty else None, separators=None if pretty else (",", ":"), allow_nan=False)
    path.write_bytes((encoded + "\n").encode("utf-8"))


def pack(path, replay):
    with path.open("wb") as stream:
        with gzip.GzipFile(fileobj=stream, mode="wb", mtime=0, filename="") as zipped:
            zipped.write(json.dumps(replay, separators=(",", ":"), allow_nan=False).encode("utf-8"))


def focal_frame(frame, worker):
    return next(ant for ant in frame["ants"] if ant["id"] == worker)


def focal_flows(arm, worker):
    events = arm["events"]
    require([fact["id"] for fact in events] == sorted({fact["id"] for fact in events}), "replay fact cursor is duplicated or reordered")
    sent = [fact for fact in events if fact["actor"] == worker]
    totals = {kind: sum(fact["dose_ug"] for fact in sent if fact["kind"] == kind) for kind in NUTRITION}
    totals["WaterAbsorbed"] = sum(fact["mass_ug"][2] for fact in sent if fact["kind"] == "WaterAbsorbed")
    first = focal_frame(arm["frames"][0], worker)
    last = focal_frame(arm["frames"][-1], worker)
    cargo_balance = [
        first["carried_ug"][i] + sum(fact["mass_ug"][i] * (1 if fact["kind"] == "FoodCollected" else -1)
                                    for fact in sent if fact["kind"] in ("FoodCollected", "CargoIngested", "FoodDelivered"))
        for i in range(4)
    ]
    # Death can release held material into other pools. The Core ledger covers that broader balance.
    survived = last["stage"] == "Adult"
    require(not survived or cargo_balance == last["carried_ug"], "exported cargo entries do not reconcile")
    stage = {ant["id"]: ant["stage"] for ant in arm["frames"][0]["ants"]}
    peak = sum(value == "Larva" for value in stage.values())
    for fact in events:
        if fact["kind"] in ("AntBorn", "StageChanged", "AntDied"):
            stage[fact["actor"]] = "Dead" if fact["kind"] == "AntDied" else fact["stage"]
            peak = max(peak, sum(value == "Larva" for value in stage.values()))
    caste = {ant["id"]: ant["caste"] for frame in arm["frames"] for ant in frame["ants"]}
    gifts = [fact for fact in sent if fact["kind"] == "NutritionTransferred" and fact["dose_ug"]]
    queen = [fact for fact in gifts if caste.get(fact["related"]) == "Queen"]
    larvae = [fact for fact in sent if fact["kind"] == "BroodFed" and (fact["dose_ug"] or fact.get("lipid_ug", 0))]
    return dict(totals_ug=totals, peak_live_larvae=peak, queen_gift_ug=sum(fact["dose_ug"] for fact in queen),
                adult_worker_gift_ug=sum(fact["dose_ug"] for fact in gifts if caste.get(fact["related"]) == "Worker"),
                first_queen_gift=queen[0] if queen else None, first_larval_payment=larvae[0] if larvae else None,
                fed_larvae=sorted({fact["related"] for fact in larvae}), survived=survived,
                first_collection=next((fact for fact in sent if fact["kind"] == "FoodCollected"), None),
                decisions=len(arm["decisions"]), omitted_care=arm["omitted_care"],
                omitted_decisions=arm["omitted_decisions"], omitted_motions=arm["omitted_motions"])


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
        replay = json.loads(run(worker, released, world, worker_id, DAY, "renewal-relay-view"))
        require(replay["world"] == world and replay["begin_ms"] == native["cue_ms"] and
                replay["end_ms"] == native["cue_ms"] + DAY and
                all(arm["ledgers_checked"] and not arm["omitted_events"] for arm in replay["arms"].values()),
                "nutrient replay was incomplete")
        flows = {name: focal_flows(arm, replay["worker"]) for name, arm in replay["arms"].items()}
        replay.update(seed=seed, layout=item["layout"], snapshot_sha256=digest(released),
                      peak_live_larvae={arm: flow["peak_live_larvae"] for arm, flow in flows.items()})
        file = output / f"relay-{seed}.json.gz"
        pack(file, replay)
        rows.append(dict(seed=seed, world=world, worker=worker_id, steering_sha256=item["steering_sha256"],
                         released_sha256=replay["snapshot_sha256"], reference_view_sha256=digest(STEERING),
                         prefix_native={key: native[key] for key in ("collected_ug", "delivered_ug", "state", "trace")},
                         replay_sha256=digest(file), arms=flows))
        print(f"seed {seed}: {[(arm, row['peak_live_larvae'], row['queen_gift_ug'], row['totals_ug']['BroodFed']) for arm, row in flows.items()]}", flush=True)
    write(output / "crop_followup.json", dict(schema=SCHEMA, enrollment=enrollment, cases=rows,
                                               core_sha256=digest(core), worker_sha256=digest(worker)))


def development_gate(panel, roster=CASES, *, ordered=False):
    cases = {row["case"]: row for row in panel["cases"]}
    evidence = {}
    qualified = set()
    choices = set()
    complete = 0
    for name, (scenario, span) in roster.items():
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
        if ordered:
            for item in result["relay_rewinds"]:
                if item["category"] != "joint":
                    pair = item["paired"]
                    if all(pair["native"][key] == pair["alternate"][key] for key in ("state", "trace")):
                        links["native"].discard(pair["scheduled"])
        best = max(links.values(), key=lambda entries: (len(entries), sorted(entries)))
        admitted = bool(best)
        if admitted:
            qualified.add((scenario.seed, case["world"]))
            choices.update((case["world"], item) for item in best)
            complete += any(result[arm]["complete"] and links[arm] and
                            (not ordered or result[arm]["brood_between_recoveries"]) for arm in ARMS)
        evidence[name] = dict(qualified=admitted, linked={arm: sorted(keys) for arm, keys in links.items()},
                              selected_wakes=sorted(best), joint=sorted(joint))
    clean_barriers = all(integrity(cases[name], span) and cases[name].get("barrier_no_debit") is True
                         for name, (scenario, span) in roster.items() if scenario.water == "barrier")
    # The archival control comes from its sealed native audit, with input identity taken from that receipt.
    social = panel["social_control"]
    clean_social = (integrity(social, DAY // 8) and all(
        social["result"][arm]["direct_draws"] and not social["result"][arm]["wick_draws_in_own_need"] and
        not social["result"][arm]["recoveries"] for arm in ARMS))
    known = cases["known-cycle-11"]
    known_cycle = bool(integrity(known, 6 * DAY) and known["result"]["native"]["complete"])
    checks = dict(roster=tuple(cases) == tuple(roster), qualified_worlds=len(qualified), qualifying_complete_cycles=complete,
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


def rewind_arms(rewind):
    row = rewind["paired"]
    if rewind["category"] == "joint":
        return (("first", row["first_intent"]), ("second", row["second_intent"]))
    return (("native", row["native_intent"]), ("alternate", row["alternate_intent"]))


def owned_outcome(rewind, arm, action):
    row = rewind["paired"]
    selected = row[arm]
    witnesses = selected["recovery_examples"] if action == 5 else selected["brood_examples"] if action == 4 else []
    return [witness for witness in witnesses if (witness.get("choice_scheduled") or witness["scheduled"]) == row["scheduled"]]


def choose_showcase(cases):
    options = []
    for case in cases:
        if case["status"] != "COMPLETED":
            continue
        for rewind in case["result"]["relay_rewinds"]:
            arms = rewind_arms(rewind)
            proof = [owned_outcome(rewind, arm, action) for arm, action in arms]
            branch_states = {rewind["paired"][arm]["state"] for arm, _ in arms}
            distinct = len(branch_states) > 1
            water_gain = max((row["body_after_ug"] - row["body_before_ug"]
                              for (_, action), receipts in zip(arms, proof, strict=True) if action == 5
                              for row in receipts), default=0)
            # An observed outcome on an equivalent branch only demonstrates an alias in
            # execution. For the water display prefer a visibly different paid response.
            rank = 0 if rewind["category"] == "joint" and all(proof) and distinct else 1 if water_gain and distinct else 2
            # Prefer the fresh panel over the repeated positive control within the same outcome class.
            key = (rank, not case["case"].startswith("open-"), -water_gain, case["seed"], rewind["paired"]["time_ms"])
            options.append((key, case, rewind))
    require(options, "the observation panel presented no legal rewind")
    _, case, rewind = min(options, key=lambda item: item[0])
    return case, rewind


def choose_brood_showcase(cases):
    options = []
    for case in cases:
        if case["status"] != "COMPLETED" or not case["case"].startswith("open-"):
            continue
        for rewind in case["result"]["relay_rewinds"]:
            if rewind["category"] != "brood":
                continue
            pair = rewind_arms(rewind)
            counts = {intent: rewind["paired"][arm]["paid_brood"] for arm, intent in pair}
            if counts.get(4, 0) > 0 and all(not value for intent, value in counts.items() if intent != 4):
                options.append((case["seed"], rewind["paired"]["time_ms"], case, rewind))
    require(options, "the panel presented no positive against zero brood-payment comparison")
    _, _, case, rewind = min(options, key=lambda item: item[:2])
    return case, rewind


def observed_pair(core, worker, scratch, scenario, case, rewind):
    rebuilt = {}
    with closing(NativeCore(core, scratch)) as host:
        initial = prepare_renewal_cut(host, scratch, scenario, rebuilt)
    require(initial and rebuilt["snapshot_sha256"] == case["snapshot_sha256"], "showcase eclosion cut differs")
    row = rewind["paired"]
    cut = scratch / "decision.awstate"
    horizon = max(1, row["time_ms"] - rebuilt["cut_time_ms"])
    run(worker, initial, case["world"], case["worker_id"], horizon, "renewal-cut-at", row["scheduled"], cut)
    require(digest(cut) == rewind["cut_sha256"], "showcase branched from a different request")
    begin = checkpoint(cut.read_bytes())["time_ms"]
    ordered = rewind_arms(rewind)
    replay = json.loads(run(worker, cut, case["world"], case["worker_id"], row["end_ms"] - begin,
                            "renewal-choice-view", row["scheduled"], *(intent for _, intent in ordered)))
    for label, (name, intent) in zip(ARMS, ordered, strict=True):
        arm = replay["arms"][label]
        first = arm["decisions"][0]
        require(arm["forced_exact"] and arm["first_intent"] == first["selected"] == intent and
                first["scheduled"] == row["scheduled"] and first["time_ms"] == row["time_ms"] and first["legal"] == row["legal"] and
                all(arm[key] == row[name][key] for key in ("state", "trace")), "showcase differs from its scored branch")
        require(arm["ledgers_checked"] and not arm["omitted_events"], "showcase has incomplete authoritative payments")
    replay.update(seed=case["seed"], layout=case["layout"], snapshot_sha256=digest(cut), relay_case=case["case"])
    return replay


def branch(core, worker, scratch, output, panel_path, theme):
    panel = json.loads(panel_path.read_bytes())
    require(panel["schema"] == SCHEMA and panel["gate"] == development_gate(panel), "panel does not match the declared gate")
    select = choose_brood_showcase if theme == "brood" else choose_showcase
    case, rewind = select(panel["cases"])
    scenario, _ = CASES[case["case"]]
    replay = observed_pair(core, worker, scratch, scenario, case, rewind)
    path = output / f"relay-{theme}.json.gz"
    pack(path, replay)
    receipt = "brood_showcase.json" if theme == "brood" else "showcase.json"
    write(output / receipt, dict(schema=SCHEMA, case=case["case"], cut_sha256=replay["snapshot_sha256"],
                                          paired_scheduled=replay["paired_decision"], replay_sha256=digest(path),
                                          publication="Selected for explanation from the full registered panel"))
    print(f"showcase {case['case']} wake {replay['paired_decision']} with intents {[action for _, action in rewind_arms(rewind)]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("trace", "panel", "branch"))
    parser.add_argument("--core", default=core_path(), type=Path)
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--development", type=Path, help="Development receipt for the paired branch recording")
    parser.add_argument("--show", choices=("choice", "brood"), default="choice", help="Paired recording to export")
    args = parser.parse_args()
    core = args.core.resolve(strict=True)
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
    require(args.phase != "branch" or args.development, "branch recording requires a full development receipt")
    out = (ROOT / "out").resolve(strict=True)
    output = args.output.resolve()
    require(output.is_relative_to(out), "Relay intermediates must be written under out/")
    output.mkdir(exist_ok=False)
    with TemporaryDirectory(dir=out, prefix=f"native-relay-{args.phase}-") as folder:
        if args.phase == "branch":
            branch(core, worker, Path(folder), output, args.development.resolve(strict=True), args.show)
        elif args.phase == "trace":
            trace(core, worker, Path(folder), output)
        else:
            panel(core, worker, Path(folder), output)


if __name__ == "__main__":
    main()
