"""Rebuild the registered thirsty decisions and compare local search with Native."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import json
from math import dist
from pathlib import Path
import subprocess
from time import perf_counter

from op0.codec import checkpoint, require
from op0.live import NativeCore, ROOT, core_path
from tools.run_native_worker_nest import digest
from tools.run_native_worker_opportunities import prepare_renewal_cut
from tools.run_native_worker_relay import pack, write
from tools.run_native_worker_steering import run
from tools.run_native_worker_switching import CASES, EVIDENCE
from tools.verify_native_worker_relay import check_view, read_pack


STUDY = {
    "nursery-onset": ("known-cycle-11", 45560, 14),
    "eclosion-onset": ("open-21007", 113487, 6),
    "eclosion-contact": ("open-21007", 119887, 1),
}
REFERENCE = EVIDENCE / "nutrition_switch/development.json"
PROTOCOL = EVIDENCE / "LOCAL_WATER_SEARCH_PROTOCOL.md"
DIRECTION_PROTOCOL = EVIDENCE / "LOCAL_WATER_PROBE_DIRECTION_PROTOCOL.md"
WORK = ROOT / "out/native-worker-water-search"
RECEIPTS = EVIDENCE / "local_water_search"
VIEWER = EVIDENCE / "viewer"


def read(path):
    return json.loads(path.read_bytes())


def rebuild(core, worker, folder, reference):
    """Rebuild each eclosion once and retain only compact study cuts."""
    original = reference["case"]
    path = folder / original
    path.mkdir()
    born = {}
    with closing(NativeCore(core, path)) as host:
        initial = prepare_renewal_cut(host, path, CASES[original][0], born)
    require(initial and born["snapshot_sha256"] == reference["snapshot_sha256"] and
            born["world"] == reference["world"] and born["worker_id"] == reference["worker_id"],
            "The registered eclosion snapshot did not reproduce")
    rows = reference["result"]["provision_audit"]["native"]["requests"]
    for name, (case, source, hours) in STUDY.items():
        if case != original:
            continue
        prior = next(row for row in rows if row["scheduled"] == source)
        cut = folder / f"{name}.awstate"
        run(worker, initial, born["world"], born["worker_id"], prior["time_ms"] - born["cut_time_ms"],
            "renewal-cut-at", source, cut, timeout=600)
        stamp = checkpoint(cut.read_bytes())["time_ms"]
        require(stamp <= prior["time_ms"] and initial.stat().st_size + cut.stat().st_size < 8 * 1024 * 1024,
                "Cut is outside the compact preparation budget")
        write(folder / f"{name}.json", dict(
            case=name, seed=born["seed"], world=born["world"], worker=born["worker_id"],
            founding_command=born["founding_command"], eclosion=born["eclosion"], birth=born["birth"],
            eclosion_cut_sha256=born["snapshot_sha256"], cut_sha256=digest(cut),
            cut_ms=stamp, cut_bytes=cut.stat().st_size, span_ms=prior["time_ms"] - stamp + hours * 3600000,
            registered=prior))
        print(f"{name}: prepared saved request {source}", flush=True)
    initial.unlink()


def prepare(core, worker, folder):
    folder.mkdir(parents=True)
    refs = {case["case"]: case for case in read(REFERENCE)["cases"]}
    with ThreadPoolExecutor(max_workers=2) as pool:
        tasks = [pool.submit(rebuild, core, worker, folder, refs[name])
                 for name in dict.fromkeys(registration[0] for registration in STUDY.values())]
        for task in tasks:
            task.result()


def inspect_cut(worker, folder, name):
    case = read(folder / f"{name}.json")
    cut = folder / f"{name}.awstate"
    expected = case["registered"]
    require(digest(cut) == case["cut_sha256"], "Rebuilt cut changed")
    replay = json.loads(run(worker, cut, case["world"], case["worker"], expected["time_ms"] - case["cut_ms"] + 1,
                            "renewal-relay-view"))
    observed = replay["arms"]["native"]["decisions"][0]
    require(all(observed[key] == expected[key] for key in ("scheduled", "time_ms", "legal", "native", "selected")),
            "Observed request differs from the historical run")
    case["observed"] = observed
    case["worker_position_m"] = next(a["position_m"] for a in replay["arms"]["native"]["frames"][0]["ants"]
                                     if a["id"] == int(case["worker"]))
    case["water_sources"] = [r for r in replay["resources"] if r["kind"] in ("wick", "water")]
    return case


def audit(core, worker, folder):
    cases = [inspect_cut(worker, folder, name) for name in STUDY]
    for case in cases:
        print(f"{case['case']}: {case['observed']}", flush=True)
    write(folder / "audit.json", dict(protocol_sha256=digest(PROTOCOL), reference_sha256=digest(REFERENCE),
                                     core_sha256=digest(core), worker_sha256=digest(worker), cases=cases))


def capture_case(core, worker, folder, name, directional):
    receipt = read(folder / f"{name}.json")
    cut = folder / f"{name}.awstate"
    args = (cut, receipt["world"], receipt["worker"])
    require(digest(cut) == receipt["cut_sha256"], "The study snapshot has changed")
    started = perf_counter()
    result = dict(case=name, cut_sha256=receipt["cut_sha256"], wall_limit_s=600, launch_times_s={},
                  core_sha256=digest(core), worker_sha256=digest(worker))
    options = ("directional",) if directional else ()

    def launch(command, span):
        start = perf_counter()
        try:
            return json.loads(run(worker, *args, span, command, *options, timeout=600))
        finally:
            result["launch_times_s"][command] = round(perf_counter() - start, 3)

    try:
        replay = launch("water-search-view", receipt["span_ms"])
        check_view(replay)
        echo = launch("water-search-echo-view", receipt["span_ms"])
        check_view(echo)
        exact = ("state", "trace", "frames", "motions", "events", "water_ledger")
        require(all(replay["arms"]["native"][key] == echo["arms"]["native"][key] == echo["arms"]["rule"][key]
                    for key in exact), "Changing the menu alone changed committed behavior")
        first = replay["arms"]["rule"]["decisions"][0]
        if first["selected"] == 7:
            restore = launch("water-search-restore-check", first["time_ms"] - receipt["cut_ms"] + 30000)
            require(restore["request"] == first["scheduled"] and restore["resume_exact"] and restore["rejected_blind_drink"],
                    "Search restoration did not verify the actual first decision")
            result["restore"] = restore
        require(digest(cut) == receipt["cut_sha256"], "The experiment altered its input snapshot")
        replay.update(seed=receipt["seed"], layout="east", water_access="open", snapshot_sha256=receipt["cut_sha256"],
                      eclosion_ms=receipt["eclosion"]["time_ms"],
                      core_sha256=result["core_sha256"], worker_sha256=result["worker_sha256"])
        path = folder / replay_name(name, directional)
        pack(path, replay)
        result.update(status="COMPLETED", echo_exact=True, replay_sha256=digest(path), replay_bytes=path.stat().st_size,
                      echo=[echo["arms"][role]["state"] for role in ("native", "rule")])
    except subprocess.TimeoutExpired as error:
        result.update(status="BUDGET_CENSORED", reason=str(error))
    except (ValueError, KeyError, IndexError) as error:
        result.update(status="CHECK_FAILED", reason=str(error))
    result["wall_s"] = round(perf_counter() - started, 3)
    write(folder / result_name(name, directional), result)
    print(f"{name}: {result['status']} in {result['wall_s']} s", flush=True)
    return result


def replay_name(name, directional):
    return f"water-{'directional-' if directional else ''}{name}.json.gz"


def result_name(name, directional):
    return f"result-{'directional-' if directional else ''}{name}.json"


def capture(core, worker, folder, directional):
    with ThreadPoolExecutor(max_workers=2) as pool:
        tasks = [pool.submit(capture_case, core, worker, folder, name, directional) for name in STUDY]
        result = [task.result() for task in tasks]
    require(all(case["status"] == "COMPLETED" for case in result), "The registered study contains incomplete comparisons")


def measure_arm(view, arm):
    """Recompute movement, resource and time endpoints from canonical observations."""
    focal = view["worker"]
    decisions = arm["decisions"]
    reviews = {event["source"]: event for event in arm["events"]
               if event["kind"] == "AutonomyReviewed" and event["actor"] == focal}
    require(decisions and all(decisions[0]["time_ms"] <= e["time_ms"] <= view["end_ms"] for e in reviews.values()) and
            not any(arm[key] for key in ("omitted_events", "omitted_motions", "omitted_decisions", "omitted_care")) and
            all(reviews[d["scheduled"]]["time_ms"] == d["time_ms"] for d in decisions),
            "The arm omitted observations or diverged from the committed decision clock")
    sources = {source["id"]: source for source in view["resources"]}
    for row in arm["water_ledger"]:
        require(row["remaining_ug"] + row["debited_ug"] == sources[row["id"]]["remaining_water_ug"],
                "A source's remaining water differs from committed debits")
    facts = [e for e in arm["events"] if e["actor"] == focal]
    require(all(e["dose_ug"] == sum(e["mass_ug"]) for e in facts), "The committed dose differs from its components")
    selections = [event for event in facts if event["kind"] == "CareObservation" and event["phase"] == 1]
    probes = []
    for row in (decision for decision in decisions if decision["selected"] == 7):
        require(row["review_deficit_ug"] > 0 and not row["review_blocked"] and not row["legal"] & 32,
                "Search displaced a payable drink or bypassed a held review")
        selected = next((event for event in selections if event["source"] == row["scheduled"] and event["act"] == 19), None)
        require(selected and selected["time_ms"] == row["time_ms"], "Search response did not schedule a local move")
        terminal = next((event for event in facts if event["kind"] == "CareObservation" and
                         event["bout"] == selected["bout"] and event["phase"] in (3, 4)), None)
        require(terminal, "Local action had no terminal observation in the study window")
        moved = next((m for m in arm["motions"] if m["source"] == terminal["source"]), None)
        require(bool(moved) == (terminal["phase"] == 3) and (not moved or
                (moved["to_m"] == selected["destination_m"] and moved["end_ms"] == terminal["time_ms"] and
                 0 < dist(moved["from_m"], moved["to_m"]) <= .0021)), "A search moved without a matching completed bout")
        reassessed = next((fact for fact in reviews.values() if fact["time_ms"] > terminal["time_ms"]), None)
        require(reassessed, "The action had no later committed re-observation")
        probes.append(dict(decision=row["scheduled"], selected_fact=selected["id"], terminal_fact=terminal["id"],
                           motion_fact=moved["fact_id"] if moved else None, end_ms=terminal["time_ms"],
                           from_m=moved["from_m"] if moved else None, to_m=moved["to_m"] if moved else None,
                           reassessment_fact=reassessed["id"], reassessment_ms=reassessed["time_ms"]))
    require(len(probes) == arm["search_responses"] <= 8, "The search exceeded its bounded allowance")
    drinks = [event for event in facts if event["kind"] == "WorkerWaterIngested" and event["own_deficit_ug"] > 0]
    meals = [event for event in facts if event["kind"] == "BroodFed" and
             event["related_stage"] == "Larva" and (sum(event["mass_ug"][:2]) or event.get("lipid_ug"))]
    own = []
    for drink in drinks:
        uptake = next((event for event in facts if event["id"] > drink["id"] and event["kind"] in
                       ("WaterAbsorbed", "WorkerWaterIngested", "CargoIngested", "NutritionTransferred", "AntDied")
                       and event["mass_ug"][2]), None)
        if not uptake or uptake["kind"] != "WaterAbsorbed" or drink["prepayment_crop_water_ug"] or uptake["mass_ug"][2] != drink["mass_ug"][2]:
            continue
        settled = next((frame for frame in arm["frames"] if frame["time_ms"] >= uptake["time_ms"]), None)
        if not settled or settled["worker_water_ug"] <= drink["prepayment_body_water_ug"]:
            continue
        own.append(dict(debit=drink["id"], source=drink["resource"], intake_ms=drink["time_ms"], dose_ug=drink["mass_ug"][2],
                        uptake=uptake["id"], uptake_ms=uptake["time_ms"], body_before_ug=drink["prepayment_body_water_ug"],
                        settled_ms=settled["time_ms"], settled_water_ug=settled["worker_water_ug"]))
    measurements = ("worker_energy_spent_nj", "worker_water_lost_ug")
    return dict(state=arm["state"], trace=arm["trace"], rejected_blind_drink=bool(arm["rejected_blind_drink"]),
                search=probes, unique_search_destinations=len({tuple(p["to_m"]) for p in probes if p["to_m"]}),
                movements=len(arm["motions"]), own_intakes=len(drinks), settled_water=own,
                larval_payments=[dict(fact=e["id"], time_ms=e["time_ms"], to=e["related"], mass_ug=e["mass_ug"]) for e in meals],
                death=[e["id"] for e in facts if e["kind"] == "AntDied"],
                **{key: arm["frames"][-1][key] - arm["frames"][0][key] for key in measurements})


def checked_measures(case, capture, path):
    replay = read_pack(path)
    check_view(replay)
    require(capture["status"] == "COMPLETED" and capture["echo_exact"] and
            digest(path) == capture["replay_sha256"] and path.stat().st_size == capture["replay_bytes"] and
            replay["snapshot_sha256"] == case["cut_sha256"] == capture["cut_sha256"] and
            replay["world"] == case["world"] and replay["worker"] == int(case["worker"]) and
            replay["begin_ms"] == case["cut_ms"] and replay["end_ms"] == case["cut_ms"] + case["span_ms"],
            "The replay differs from its registered study window")
    for arm in replay["arms"].values():
        require(arm["decisions"][0]["scheduled"] == case["registered"]["scheduled"] and
                arm["decisions"][0]["time_ms"] == case["registered"]["time_ms"], "Wrong saved decision for the arm")
    require(capture["echo"] == [replay["arms"]["native"]["state"]] * 2, "Echo changed the original state")
    measures = {role: measure_arm(replay, arm) for role, arm in replay["arms"].items()}
    require(measures["native"]["rejected_blind_drink"] == measures["rule"]["rejected_blind_drink"],
            "The policy changed blind Drink eligibility")
    if case["case"] == "eclosion-contact":
        require(measures["native"] == measures["rule"] and measures["rule"]["settled_water"],
                "The control no longer executes the same payable wick approach")
    return measures


def analysis(folder, directional):
    audit = read(folder / "audit.json")
    require(audit["protocol_sha256"] == digest(PROTOCOL) and audit["reference_sha256"] == digest(REFERENCE),
            "The saved audit describes a different protocol or reference")
    records = []
    for case in audit["cases"]:
        name = case["case"]
        run_result = read(folder / result_name(name, directional))
        row = dict(input=case, capture=run_result)
        if run_result["status"] == "COMPLETED":
            row["arms"] = checked_measures(case, run_result, folder / replay_name(name, directional))
        records.append(row)
    record = dict(schema="antworld.native-worker-local-water-search.v1", protocol_sha256=digest(PROTOCOL),
                  cases=records, training_scope="DEVELOPMENT_REPLAYS_ONLY", training_gate="TRAINING_NO_GO")
    if directional:
        record.update(direction_protocol_sha256=digest(DIRECTION_PROTOCOL), scout_receipt_sha256=digest(RECEIPTS / "scout.json"))
    return record


def verify():
    scout = read(RECEIPTS / "scout.json")
    for directional, file_name in ((False, "scout.json"), (True, "directional.json")):
        record = read(RECEIPTS / file_name)
        require(record["protocol_sha256"] == digest(PROTOCOL) and record["training_gate"] == "TRAINING_NO_GO" and
                [row["input"]["case"] for row in record["cases"]] == list(STUDY), "The registered roster or gate changed")
        if directional:
            require(record["direction_protocol_sha256"] == digest(DIRECTION_PROTOCOL) and
                    record["scout_receipt_sha256"] == digest(RECEIPTS / "scout.json"), "The follow-up lost its original comparison")
        for row, original in zip(record["cases"], scout["cases"], strict=True):
            case = row["input"]
            require(case == original["input"] and row["arms"]["native"] == original["arms"]["native"],
                    "The follow-up changed the saved input or ordinary Native outcome")
            require(row["arms"] == checked_measures(case, row["capture"], VIEWER / replay_name(case["case"], directional)),
                    "The replay no longer reproduces the published endpoints")
    print("Water search receipts, movements, debits, recovery and frozen comparisons verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("prepare", "audit", "capture", "analyze", "verify"))
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--directional", action="store_true")
    args = parser.parse_args()
    if args.operation == "verify":
        verify()
        return
    if args.operation == "analyze":
        write(WORK / ("directional.json" if args.directional else "study.json"), analysis(WORK, args.directional))
        return
    core = args.core.resolve(strict=True)
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
    if args.operation == "prepare":
        prepare(core, worker, WORK)
    elif args.operation == "audit":
        audit(core, worker, WORK)
    else:
        capture(core, worker, WORK, args.directional)


if __name__ == "__main__":
    main()
