"""Run and verify the paired worker hydration and return-to-care assay."""

import argparse
import csv
import io
import json
import math
import platform
import shutil
import subprocess
import time
from pathlib import Path

from .neural_worker_navigation import ROOT, digest, native, read_json, require, write_json
from .neural_worker_tasks import TASKS, THRESHOLDS, paired_difference, verify_witness


DEFAULT = ROOT / "research" / "neural_worker" / "renewal" / "evidence"
ROUNDS = {"standard": 6000, "varied": 8000, "search": 6000}
EPISODES_PER_ROUND = 32
FITS = ("old", "new")
ARMS = ("rule", *FITS)
CONDITIONS = ("mixed", "water-closed", "brood-absent", "hydrated")
SPLITS = {"development": range(65000, 65064), "blind": range(66000, 66128)}
HORIZON = 56000
STAGES = ("initial", "middle", "final")
RENEWAL_TIMES = ("first_recovery_ms", "renewed_demand_ms", "offer_ms", "seek_ms", "pickup_ms",
                 "renewed_ingestion_ms", "recovery_ms", "probe_ms")


def seeds_for(split, suite):
    seeds = SPLITS[split]
    return range(seeds.start+2000, seeds.stop+2000) if suite == "search" else seeds


def git_value(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def train(binary, target, reward, compiler, suite):
    rounds = ROUNDS[suite]
    folder = target / reward
    folder.mkdir(parents=True)
    checkpoints = folder / "checkpoints"
    log = folder / "training.csv"
    code = git_value("rev-parse", "HEAD")
    started = time.perf_counter()
    with log.open("wb") as stream:
        command = [str(binary), "renewal-train", str(checkpoints), reward, str(rounds)]
        if suite != "standard":
            command.append(suite)
        subprocess.run(command, stdout=stream, check=True, cwd=ROOT)
    elapsed = time.perf_counter() - started
    with log.open(encoding="ascii", newline="") as stream:
        rows = list(csv.DictReader(stream))
    require([int(row["update"]) for row in rows] == list(range(1, rounds+1)), "Incomplete training log")
    require(all(int(row["episodes"]) == EPISODES_PER_ROUND for row in rows), "Incomplete training batch")
    record = {"reward": reward, "code": code, "binary_sha256": digest(binary), "compiler": compiler,
              "platform": platform.platform(), "log_sha256": digest(log), "rounds": rounds, "suite": suite,
              "episodes": rounds*EPISODES_PER_ROUND, "decisions": sum(int(row["decisions"]) for row in rows),
              "seed": 614297, "rule_guidance": False, "wall_seconds": round(elapsed, 3),
              "checkpoints": {str(at): digest(checkpoints / f"{at}.weights") for at in range(0, rounds+1, 500)}}
    write_json(folder / "training.json", record)
    print(json.dumps(record), flush=True)


def training_record(target, arm):
    folder = target / arm
    record = read_json(folder / "training.json")
    rounds = ROUNDS[record.get("suite", "standard")]
    require(record["reward"] == arm and record["rounds"] == rounds and not record["rule_guidance"] and
            record["episodes"] == rounds*EPISODES_PER_ROUND, "Training budget or arm differs")
    require(digest(folder / "training.csv") == record["log_sha256"], "Training log hash differs")
    require(set(map(int, record["checkpoints"])) == set(range(0, rounds+1, 500)), "Checkpoints missing")
    for update, sha in record["checkpoints"].items():
        require(digest(folder / "checkpoints" / f"{update}.weights") == sha, "Checkpoint hash differs")
    return record


def native_arm(arm, model, inference):
    return ["rule"] if arm == "rule" else ["sampled" if inference == "sampled" else "rnn", model]


def parse_rows(table):
    return [{k: v if k in ("condition", "arm", "probe_task", "route", "motor") else int(v) for k, v in row.items()}
            for row in csv.DictReader(io.StringIO(table))]


def evaluate(binary, split, arm, model=None, route="available", inference="greedy", suite="standard", legacy_motor=False):
    command = "renewal-probe" if route == "withheld" else "renewal-eval"
    if suite == "search":
        command = "search-renewal-old-motor" if legacy_motor else f"search-{command}"
    rows = parse_rows(native(binary, command, split, *native_arm(arm, model, inference)))
    for row in rows:
        row.update(arm=arm, route=route)
    return rows


def write_rows(path, rows):
    with path.open("w", encoding="ascii", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def layout(seed):
    return (seed//8) & 1


def ranking(entries, arm, update):
    block = [r for r in entries if r["arm"] == arm and int(r["update"]) == update and r["condition"] == "mixed"]
    require(len(block) == 2, "Missing development layouts")
    passes = [int(r["complete"]) for r in block]
    return min(passes), sum(passes), sum(int(r["survived"]) for r in block), -update


def checkpoints_from(entries, rounds):
    result = {}
    for arm in FITS:
        final = max(range(3000, rounds+1, 500), key=lambda at: ranking(entries, arm, at))
        result[arm] = dict(initial=0, middle=(final//1000)*500, final=final)
    return result


def measure_checkpoints(binary, training, inference, rounds, suite):
    entries = []
    identities = {(condition, seed) for condition in CONDITIONS for seed in seeds_for("development", suite)}
    for arm in ARMS:
        snapshots = list(range(0, rounds+1, 500)) if arm in FITS else [-1]
        for update in snapshots:
            model = training / arm / "checkpoints" / f"{update}.weights"
            rows = evaluate(binary, "development", arm, model, inference=inference, suite=suite)
            require(len(rows) == len(identities) and {(r["condition"], r["seed"]) for r in rows} == identities,
                    "Development seed coverage differs")
            for condition in CONDITIONS:
                for shape in range(2):
                    block = [r for r in rows if r["condition"] == condition and layout(r["seed"]) == shape]
                    require(len(block) == 32, "Development coverage differs")
                    entries.append({"arm": arm, "update": update, "condition": condition, "layout": shape,
                                    "cases": len(block), "complete": sum(r["full_chain"] for r in block),
                                    "recovered_twice": sum(r["recovery_ms"] >= 0 for r in block),
                                    "continued_feeding": sum(r["post_queen_carbs_ug"] >= 12 and
                                                             r["post_brood_protein_ug"] >= 8 for r in block),
                                    "survived": sum(r["survived"] for r in block)})
    return entries, checkpoints_from(entries, rounds)


def develop(binary, training, target):
    require(not target.exists(), "Choose a fresh evidence directory")
    records = {arm: training_record(training, arm) for arm in FITS}
    binary_hash = digest(binary)
    suite = records["new"].get("suite", "standard")
    require({record["binary_sha256"] for record in records.values()} == {binary_hash} and
            len({(record["rounds"], record.get("suite", "standard")) for record in records.values()}) == 1 and
            len({record["code"] for record in records.values()}) == 1 and
            records["old"]["checkpoints"]["0"] == records["new"]["checkpoints"]["0"], "Unpaired fit identity")
    entries, selected = measure_checkpoints(binary, training, "greedy", records["old"]["rounds"], suite)
    target.mkdir(parents=True)
    for arm in FITS:
        shutil.copytree(training / arm, target / arm)
    write_rows(target / "development.csv", entries)
    write_json(target / "freeze.json", {"source": records["old"]["code"], "binary_sha256": binary_hash, "suite": suite,
              "selected_updates": selected, "development_sha256": digest(target / "development.csv"),
              "selected_sha256": {arm: {phase: records[arm]["checkpoints"][str(update)] for phase, update in checkpoints.items()}
                                  for arm, checkpoints in selected.items()}})
    print(json.dumps(selected))


def validate_freeze(target):
    freeze = read_json(target / "freeze.json")
    require(freeze["development_sha256"] == digest(target / "development.csv"), "Development rows differ")
    records = {}
    for arm in FITS:
        record = training_record(target, arm)
        records[arm] = record
        require(record["binary_sha256"] == freeze["binary_sha256"] and record["code"] == freeze["source"], "Fit source differs")
        for phase in STAGES:
            update = freeze["selected_updates"][arm][phase]
            require(record["checkpoints"][str(update)] == freeze["selected_sha256"][arm][phase], "Selected weight identity differs")
    suite = records["new"].get("suite", "standard")
    require(records["new"]["rounds"] == records["old"]["rounds"] and suite == records["old"].get("suite", "standard") and
            suite == freeze.get("suite", suite) and
            records["new"]["checkpoints"]["0"] == records["old"]["checkpoints"]["0"], "Unpaired training identity")
    with (target / "development.csv").open(encoding="ascii", newline="") as stream:
        require(checkpoints_from(list(csv.DictReader(stream)), records["new"]["rounds"]) == freeze["selected_updates"],
                "Greedy checkpoint selection does not follow the predeclared ranking")
    return dict(freeze, suite=suite)


def develop_sampled(binary, target):
    frozen = validate_freeze(target)
    assess_path = target / "assessment.json"
    require(not assess_path.exists() and not (target / "paired.csv").exists(), "Assessment already frozen or opened")
    entries, selected = measure_checkpoints(binary, target, "sampled", training_record(target, "new")["rounds"], frozen["suite"])
    with (target / "development.csv").open(encoding="ascii", newline="") as stream:
        greedy = list(csv.DictReader(stream))
    greedy_count = ranking(greedy, "new", frozen["selected_updates"]["new"]["final"])[0]
    sampled_count = ranking(entries, "new", selected["new"]["final"])[0]
    inference = "sampled" if sampled_count > greedy_count else "greedy"
    chosen = selected if inference == "sampled" else frozen["selected_updates"]
    development = target / "development-sampled.csv"
    write_rows(development, entries)
    assessment = {"inference": inference, "code": git_value("rev-parse", "HEAD"), "binary_sha256": digest(binary), "suite": frozen["suite"],
                  "training_freeze_sha256": digest(target / "freeze.json"), "sampled_development_sha256": digest(development),
                  "worst_layout_greedy": greedy_count, "worst_layout_sampled": sampled_count, "selected_updates": chosen,
                  "selected_sha256": {arm: {phase: digest(target / arm / "checkpoints" / f"{update}.weights")
                                            for phase, update in marks.items()} for arm, marks in chosen.items()}}
    write_json(assess_path, assessment)
    print(json.dumps(assessment))


def assessment_freeze(target):
    frozen = validate_freeze(target)
    path = target / "assessment.json"
    if not path.exists():
        return dict(frozen, inference="greedy")
    record = read_json(path)
    require(digest(target / "freeze.json") == record["training_freeze_sha256"] and
            digest(target / "development-sampled.csv") == record["sampled_development_sha256"], "Assessment freeze changed")
    with (target / "development-sampled.csv").open(encoding="ascii", newline="") as stream:
        entries = list(csv.DictReader(stream))
    sampled = checkpoints_from(entries, training_record(target, "new")["rounds"])
    worst_sampled = ranking(entries, "new", sampled["new"]["final"])[0]
    with (target / "development.csv").open(encoding="ascii", newline="") as stream:
        worst_greedy = ranking(list(csv.DictReader(stream)), "new", frozen["selected_updates"]["new"]["final"])[0]
    expected = "sampled" if worst_sampled > worst_greedy else "greedy"
    choices = sampled if expected == "sampled" else frozen["selected_updates"]
    require((record["inference"], record["worst_layout_greedy"], record["worst_layout_sampled"], record["selected_updates"]) ==
            (expected, worst_greedy, worst_sampled, choices), "Assessment does not follow the development decision")
    for arm in FITS:
        for phase in STAGES:
            require(digest(weights(target, record, arm, phase)) == record["selected_sha256"][arm][phase], "Assessment weights changed")
    require(record.get("suite", frozen["suite"]) == frozen["suite"], "Assessment suite changed")
    return dict(record, suite=frozen["suite"])


def weights(target, freeze, arm, phase):
    if arm == "rule":
        return None
    return target / arm / "checkpoints" / f"{freeze['selected_updates'][arm][phase]}.weights"


def validate_outcome(row):
    require(0 < row["end_ms"] <= HORIZON and 0 < row["decisions"] <= 256 and row["state_hash"] and row["trace_hash"],
            "Trial lacks a valid cutoff or native identity")
    require(row["survived"] == (not row["death"] and row["end_ms"] == HORIZON) and
            row["death_ms"] == (row["end_ms"] if row["death"] else -1), "Cutoff differs from native outcome")
    require(row["water_collected_ug"] >= row["water_ingested_ug"] >= row["water_absorbed_ug"], "Unpaid water entered the worker")
    require(row["joint"] == (row["survived"] and all(row[key] >= threshold for key, threshold in THRESHOLDS.items())),
            "Original material target differs")
    sequence = [row[field] for field in ("first_recovery_ms", "renewed_demand_ms", "pickup_ms", "renewed_ingestion_ms", "recovery_ms")]
    require(all((later == -1 or 0 < earlier < later <= row["end_ms"]) for earlier, later in zip(sequence, sequence[1:])),
            "Repeat recovery lacks a separate, ordered water cycle")
    if row["recovery_ms"] >= 0:
        require(row["water_pickups"] >= 2 and row["renewed_absorbed_ug"] >= 20+row["residual_water_ug"], "Renewed dose lacks new water")
    expected = row["joint"] and row["recovery_ms"] >= 0 and row["post_queen_carbs_ug"] >= 12 and row["post_brood_protein_ug"] >= 8
    require(row["full_chain"] == expected, "Recorded full chain differs from frozen endpoint")
    require(row["residual_water_ug"] <= 8 and row["remembered_choices"] <= row["water_choices"], "Invalid renewal telemetry")


def keyed(rows, suite):
    result = {}
    for row in rows:
        validate_outcome(row)
        key = (row["condition"], row["seed"], row["arm"], row["route"])
        require(key not in result, "Duplicate trial")
        result[key] = row
    seeds = seeds_for("blind", suite)
    expected = {(cond, seed, arm, "available") for cond in CONDITIONS for seed in seeds for arm in ARMS}
    expected.update(("mixed", seed, arm, "withheld") for seed in seeds for arm in ARMS)
    require(set(result) == expected, "Incomplete held-out coverage")
    return result


def binomial(successes, count):
    p, z = successes/count, 1.959963984540054
    denominator = 1+z*z/count
    center = (p+z*z/(2*count))/denominator
    half_width = z*math.sqrt((p*(1-p)+z*z/(4*count))/count)/denominator
    return {"successes": successes, "cases": count, "rate": p,
            "wilson_95": [max(0.0, center-half_width), min(1.0, center+half_width)]}


def count_outcomes(rows):
    return {"full_chain": binomial(sum(r["full_chain"] for r in rows), len(rows)),
            "first_recovery": sum(r["first_recovery_ms"] >= 0 for r in rows),
            "renewed_demand": sum(r["renewed_demand_ms"] >= 0 for r in rows),
            "second_pickup": sum(r["pickup_ms"] >= 0 for r in rows),
            "second_recovery": sum(r["recovery_ms"] >= 0 for r in rows),
            "post_recovery_queen": sum(r["post_queen_carbs_ug"] >= 12 for r in rows),
            "post_recovery_brood": sum(r["post_brood_protein_ug"] >= 8 for r in rows),
            "survived": sum(r["survived"] for r in rows),
            "alive_without_demand": sum(r["survived"] and r["renewed_demand_ms"] < 0 for r in rows),
            "energy_deaths": sum(r["death"] == 1 for r in rows),
            "dehydration_deaths": sum(r["death"] == 2 for r in rows),
            "decision_cutoffs": sum(not r["survived"] and not r["death"] for r in rows)}


def analyze(rows, suite):
    seeds = seeds_for("blind", suite)
    groups = {cond: {arm: count_outcomes([rows[cond, seed, arm, "available"] for seed in seeds]) for arm in ARMS}
              for cond in CONDITIONS}
    mixed = {arm: [rows["mixed", seed, arm, "available"] for seed in seeds] for arm in ARMS}
    layouts = {arm: [count_outcomes([r for r in mixed[arm] if layout(r["seed"]) == shape])["full_chain"] for shape in range(2)]
               for arm in ARMS}
    probes = {}
    for arm in ARMS:
        available = []
        withheld = []
        for open_row in mixed[arm]:
            hidden = rows["mixed", open_row["seed"], arm, "withheld"]
            require(open_row["probe_ms"] == hidden["probe_ms"] and open_row["probe_hash"] == hidden["probe_hash"],
                    "Paired route intervention changed the common prefix")
            if open_row["probe_ms"] < 0:
                require(open_row == dict(hidden, route="available"), "Untriggered intervention changed the trajectory")
                continue
            require(open_row["probe_hash"] and hidden["remembered_choices"] <= open_row["remembered_choices"] and
                    hidden["probe_task"] != "seek-water", "Withheld probe leaked the remembered route")
            available.append(open_row)
            withheld.append(hidden)
        probes[arm] = {"eligible": len(available), "unprobed": len(seeds)-len(available),
                       "selected_water_at_probe": sum(r["probe_task"] == "seek-water" for r in available),
                       "water_offered_but_never_selected": sum(r["offer_ms"] >= 0 and r["seek_ms"] < 0 for r in mixed[arm]),
                       "selected_but_no_pickup": sum(r["seek_ms"] >= 0 and r["pickup_ms"] < 0 for r in mixed[arm]),
                       "available_pickup": sum(r["pickup_ms"] >= 0 for r in available),
                       "withheld_pickup": sum(r["pickup_ms"] >= 0 for r in withheld),
                       "available_recovery": sum(r["recovery_ms"] >= 0 for r in available),
                       "withheld_recovery": sum(r["recovery_ms"] >= 0 for r in withheld),
                       "available_full_chain": sum(r["full_chain"] for r in available),
                       "withheld_full_chain": sum(r["full_chain"] for r in withheld)}
    paired = {arm: paired_difference([new["full_chain"]-prior["full_chain"] for new, prior in zip(mixed["new"], mixed[arm])])
              for arm in ("old", "rule")}
    gate = {"mixed_at_least_90_percent": groups["mixed"]["new"]["full_chain"]["rate"] >= .90,
            "each_layout_at_least_90_percent": all(s["rate"] >= .90 for s in layouts["new"]),
            "sealed_water": all(not r["water_pickups"] and not r["water_absorbed_ug"] for r in rows.values()
                                if r["condition"] == "water-closed"),
            "absent_brood": all(not r["brood_protein_ug"] for r in rows.values() if r["condition"] == "brood-absent")}
    return {"conditions": groups, "mixed_layouts": layouts, "choice_and_route": probes, "paired_new_minus": paired,
            "gate": gate, "verdict": "GO_FOR_LONGER_SINGLE_WORKER_ASSAY" if all(gate.values()) else "NO_GO"}


def native_trace(binary, target, frozen, spec):
    verb = "renewal-trace-withheld" if spec["route"] == "withheld" else "renewal-trace"
    if frozen["suite"] == "search":
        verb = f"search-{verb}"
    model = weights(target, frozen, spec["arm"], spec["stage"])
    return native(binary, verb, spec["condition"], spec["seed"], *native_arm(spec["arm"], model, frozen["inference"]))


def check_trace(trace, row, spec, suite):
    base = row if row is not None else dict(trace["score"], condition=trace["condition"], seed=trace["seed"],
                                             decisions=len(trace["steps"]), state_hash=int(trace["score"]["state_hash"]),
                                             trace_hash=int(trace["score"]["trace_hash"]))
    require((trace["seed"], trace["condition"], trace["route"]) == (spec["seed"], spec["condition"], spec["route"]) and
            trace["horizon_ms"] == HORIZON and (trace.get("explore_motor") == "interior") == (suite == "search"),
            "Trace condition differs")
    verify_witness(trace, dict(base, arm=spec["native_arm"]), "local-worker-hydration-v1")
    stored = trace["renewal"]
    tally = dict.fromkeys(stored, 0)
    tally.update(dict.fromkeys(RENEWAL_TIMES, -1), probe_task="none", probe_hash=stored["probe_hash"])
    participants = {ant["role"]: ant["id"] for ant in trace["ants"]}
    absorbed = social = 0
    traversed = set()
    focal = [e for e in trace["events"] if e["actor"] == participants["worker"] and e["time_ms"] > 0]
    offset = 0
    for step in trace["steps"]:
        start, end = step["at_ms"], step["end_ms"]
        x = step["input"]
        require(len(x) == 49 and all(math.isfinite(value) for value in x), "Unexpected observation layout")
        reserve = round(x[1]*120)
        residual = round(x[6]*170)+round(x[9]*80)
        cue = step["water_cue"]
        offers_water = bool(step["legal"] & (1 << TASKS.index("seek-water")))
        if cue in ("remembered", "withheld"):
            require(tally["water_pickups"] > 0 and (offers_water == (cue == "remembered")), "Memory offers an unlawful step")
        if (tally["renewed_demand_ms"] < 0 and 0 <= tally["first_recovery_ms"] < start and social and
                not x[19] and residual <= 8 and reserve+residual <= 80):
            tally.update(renewed_demand_ms=start, residual_water_ug=residual)
        if (tally["probe_ms"] < 0 and cue in ("remembered", "withheld") and tally["renewed_demand_ms"] >= 0 and
                tally["pickup_ms"] < 0 and reserve+residual <= 80):
            tally.update(probe_ms=start, probe_task=step["task"])
        if tally["renewed_demand_ms"] >= 0 and tally["recovery_ms"] < 0:
            if offers_water and tally["offer_ms"] < 0:
                tally["offer_ms"] = start
            if step["task"] == "seek-water":
                if tally["seek_ms"] < 0:
                    tally["seek_ms"] = start
                tally["water_choices"] += 1
                tally["remembered_choices"] += cue == "remembered"
        if step["before"] != step["after"]:
            edge = frozenset((tuple(step["before"]), tuple(step["after"])))
            if step["task"] == "seek-water" and cue == "remembered":
                require(edge in traversed, "The remembered move used an untraversed edge")
            traversed.add(edge)
        died = False
        while offset < len(focal) and focal[offset]["time_ms"] <= end:
            fact = focal[offset]
            offset += 1
            require(fact["time_ms"] > start, "Native event lies outside its replay interval")
            kind = fact["kind"]
            carbs, protein, water, _ = fact["mass_ug"]
            if kind == "collected" and water:
                tally["water_pickups"] += 1
                if tally["renewed_demand_ms"] >= 0 and tally["pickup_ms"] < 0:
                    tally["pickup_ms"] = fact["time_ms"]
            elif kind == "ingested" and water and tally["pickup_ms"] >= 0 and tally["renewed_ingestion_ms"] < 0:
                tally["renewed_ingestion_ms"] = fact["time_ms"]
            elif kind == "physiology":
                absorbed += water
                tally["carbs_absorbed_ug"] += carbs
                if tally["renewed_ingestion_ms"] >= 0 and tally["recovery_ms"] < 0:
                    tally["renewed_absorbed_ug"] += water
            elif kind == "transferred":
                social += 1
                if tally["recovery_ms"] >= 0 and fact["recipient"] == participants["queen"]:
                    tally["post_queen_carbs_ug"] += carbs
                if tally["recovery_ms"] >= 0 and fact["recipient"] == participants.get("larva"):
                    tally["post_brood_protein_ug"] += protein
            elif kind == "died":
                died = True
        if step["hydration_ug"] >= 72 and not died:
            if tally["first_recovery_ms"] < 0 and absorbed >= 25:
                tally["first_recovery_ms"] = end
            if tally["recovery_ms"] < 0 and tally["renewed_absorbed_ug"] >= 20+tally["residual_water_ug"]:
                tally["recovery_ms"] = end
    require(offset == len(focal), "Replay omitted native facts")
    tally["full_chain"] = bool(trace["score"]["joint"] and tally["recovery_ms"] >= 0 and
                              tally["post_queen_carbs_ug"] >= 12 and tally["post_brood_protein_ug"] >= 8)
    require(tally == stored, "Renewal and continued feeding do not follow from witness facts and state cuts")
    if row is not None:
        tally["probe_hash"] = int(tally["probe_hash"])
        require(all(value == row[key] for key, value in tally.items()), "Witness disagrees with the paired trial")


def replay_index(rows, inference, suite):
    seeds = seeds_for("blind", suite)
    seed = seeds.start
    specs = {}

    def witness(arm, stage="final", route="available", scenario="mixed", selected=seed):
        key = f"{scenario}-{selected}-{arm}-{stage}-{route}"
        method = native_arm(arm, None, inference)[0]
        specs[key] = {"arm": arm, "stage": stage, "route": route, "condition": scenario, "seed": selected, "native_arm": method}
        return key

    panels = {"learning": {"label": "New reward · training checkpoints", "panels": [witness("new", stage) for stage in STAGES]},
              "old-learning": {"label": "Old reward · training checkpoints", "panels": [witness("old", stage) for stage in STAGES]},
              "comparison": {"label": "Blind comparison · final weights and Rule", "panels": [witness(arm) for arm in ARMS]},
              "blocked": {"label": "Negative control · sealed water", "panels": [witness(arm, scenario="water-closed")
                                                                                for arm in ("rule", "new")]}}
    eligible = [s for s in seeds if rows["mixed", s, "new", "available"]["probe_ms"] >= 0]
    if eligible:
        panels["route"] = {"label": "Same prefix · remembered route available or withheld",
                           "panels": [witness("new", route=mode, selected=eligible[0]) for mode in ("available", "withheld")]}
    failures = [s for s in seeds if not rows["mixed", s, "new", "available"]["full_chain"]]
    if failures:
        panels["failure"] = {"label": "New reward · first mixed failure",
                             "panels": [witness(arm, selected=failures[0]) for arm in ("rule", "new")]}
    return {"scenes": panels, "witnesses": specs}


def collect(binary, target):
    frozen = assessment_freeze(target)
    require(digest(binary) == frozen["binary_sha256"], "Use the frozen assessment executable")
    table = target / "paired.csv"
    require(not table.exists(), "Keep the original blind table")
    raw = []
    for arm in ARMS:
        model = weights(target, frozen, arm, "final")
        for route in ("available", "withheld"):
            raw.extend(evaluate(binary, "blind", arm, model, route, frozen["inference"], frozen["suite"]))
    write_rows(table, raw)
    rows = keyed(raw, frozen["suite"])
    result = analyze(rows, frozen["suite"])
    index = replay_index(rows, frozen["inference"], frozen["suite"])
    for key, spec in index["witnesses"].items():
        text = native_trace(binary, target, frozen, spec)
        row = rows[spec["condition"], spec["seed"], spec["arm"], spec["route"]] if spec["stage"] == "final" else None
        check_trace(json.loads(text), row, spec, frozen["suite"])
        (target / f"{key}.json").write_text(text, encoding="ascii", newline="\n")
    write_json(target / "analysis.json", result)
    write_json(target / "replays.json", index)
    files = {path.relative_to(target).as_posix(): digest(path) for path in sorted(target.rglob("*")) if path.is_file()}
    write_json(target / "receipt.json", {"artifacts": files, "binary_sha256": digest(binary)})
    print(json.dumps({"trials": len(rows), "witnesses": len(index["witnesses"]), "verdict": result["verdict"]}))


def verify(binary, target):
    frozen = assessment_freeze(target)
    receipt = read_json(target / "receipt.json")
    for path, sha in receipt["artifacts"].items():
        require(digest(target / path) == sha, f"Artifact changed at {path}")
    if (target / "motor-check.json").exists():
        motor_rows = target / "motor-paired.csv"
        ablation = read_json(target / "motor-check.json")
        require(digest(motor_rows) == ablation["rows_sha256"] and
                summarize_motors(parse_rows(motor_rows.read_text(encoding="ascii"))) == ablation["mixed"],
                "Paired motor results differ from source rows")
    rows = keyed(parse_rows((target / "paired.csv").read_text(encoding="ascii")), frozen["suite"])
    result = analyze(rows, frozen["suite"])
    index = replay_index(rows, frozen["inference"], frozen["suite"])
    require(result == read_json(target / "analysis.json") and index == read_json(target / "replays.json"), "Analysis or replay set differs")
    exact_binary = binary is not None and digest(binary) == receipt["binary_sha256"]
    if binary:
        native(binary, "renewal-gate")
    views = {}
    for key, spec in index["witnesses"].items():
        trace = read_json(target / f"{key}.json")
        row = rows[spec["condition"], spec["seed"], spec["arm"], spec["route"]] if spec["stage"] == "final" else None
        check_trace(trace, row, spec, frozen["suite"])
        if exact_binary:
            require(trace == json.loads(native_trace(binary, target, frozen, spec)), "Witness differs from the frozen executable")
        views[key] = trace
    if route := index["scenes"].get("route"):
        control, hidden = [views[key] for key in route["panels"]]
        cut = control["renewal"]["probe_ms"]
        require(cut == hidden["renewal"]["probe_ms"] and all(
            [item for item in control[key] if item[clock] <= cut] == [item for item in hidden[key] if item[clock] <= cut]
            for key, clock in (("events", "time_ms"), ("steps", "end_ms"))), "Recorded pre-intervention traces differ")
    print(json.dumps({"paired_trials": len(rows), "verified_witnesses": len(views), "native_replays": exact_binary,
                      "verdict": result["verdict"]}))


def summarize_motors(pairs):
    motors = ("original", "interior")
    identities = {(condition, seed, arm, motor) for condition in CONDITIONS for seed in seeds_for("development", "search")
                  for arm in ARMS for motor in motors}
    require(len(pairs) == len(identities) and {(r["condition"], r["seed"], r["arm"], r["motor"]) for r in pairs} == identities,
            "Motor ablation is unpaired")
    for row in pairs:
        validate_outcome(row)
    return {arm: {motor: count_outcomes([r for r in pairs if r["condition"] == "mixed" and r["arm"] == arm and r["motor"] == motor])
                  for motor in motors} for arm in ARMS}


def motor_check(binary, target, original):
    frozen = assessment_freeze(original)
    require(frozen["suite"] == "varied" and not target.exists(), "Use the previous blind freeze and a new motor-check output")
    pairs = []
    for arm in ARMS:
        model = weights(original, frozen, arm, "final")
        for motor in ("original", "interior"):
            rows = evaluate(binary, "development", arm, model, inference=frozen["inference"], suite="search",
                            legacy_motor=(motor == "original"))
            pairs.extend(dict(row, motor=motor) for row in rows)
    counts = summarize_motors(pairs)
    target.mkdir(parents=True)
    write_rows(target / "motor-paired.csv", pairs)
    write_json(target / "motor-check.json", {"source_assessment_sha256": digest(original / "assessment.json"),
               "binary_sha256": digest(binary), "rows_sha256": digest(target / "motor-paired.csv"), "mixed": counts})
    print(json.dumps({arm: {motor: result["full_chain"]["successes"] for motor, result in group.items()}
                      for arm, group in counts.items()}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("train", "develop", "sample-checks", "collect", "verify", "motor-check"))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--target", type=Path, default=DEFAULT)
    parser.add_argument("--training", type=Path)
    parser.add_argument("--reward", choices=FITS)
    parser.add_argument("--suite", choices=tuple(ROUNDS), default="standard")
    parser.add_argument("--compiler", default="recorded local compiler")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True) if args.binary else None
    target = args.target.resolve()
    if args.command != "verify" and not binary:
        parser.error("--binary is required for this command")
    if args.command == "train":
        if not args.reward or target == DEFAULT:
            parser.error("--reward and an explicit scratch --target are required for training")
        train(binary, target, args.reward, args.compiler, args.suite)
    elif args.command == "develop":
        if not args.training:
            parser.error("--training is required to freeze development checkpoints")
        develop(binary, args.training.resolve(strict=True), target)
    elif args.command == "sample-checks":
        develop_sampled(binary, target)
    elif args.command == "collect":
        collect(binary, target)
    elif args.command == "motor-check":
        motor_check(binary, target, DEFAULT.parent / "varied")
    else:
        verify(binary, target)


if __name__ == "__main__":
    main()
