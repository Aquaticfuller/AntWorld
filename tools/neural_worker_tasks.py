"""Freeze, assess and independently verify the local worker task choice pilot."""

import argparse
import csv
import io
import json
import platform
import random
import statistics
import subprocess
import time
from pathlib import Path

from .neural_worker_navigation import ROOT, digest, native, read_json, require, write_json


DEFAULT = ROOT / "research" / "neural_worker" / "tasks" / "evidence"
ARMS = ("rule", "rnn", "reset")
CONDITIONS = ("mixed", "water-closed", "brood-absent", "hydrated")
SEEDS = range(63000, 63024)
WITNESSES = tuple((condition, 63000) for condition in CONDITIONS)
TASKS = ("rest", "explore", "seek-water", "seek-food", "ingest", "offer-queen", "feed-brood", "offer-peer")
THRESHOLDS = {"water_absorbed_ug": 25, "carbs_ingested_ug": 30, "queen_carbs_ug": 18, "brood_protein_ug": 12}


def train(binary, target, compiler, assisted):
    target.mkdir(parents=True, exist_ok=True)
    weights = target / "model.weights"
    require(not weights.exists(), "Choose a fresh model output directory")
    started = time.perf_counter()
    training_log = native(binary, "train", weights, *(["assisted"] if assisted else []))
    duration = time.perf_counter() - started
    log = target / "training.csv"
    log.write_text(training_log, encoding="ascii", newline="\n")
    rows = list(csv.DictReader(io.StringIO(training_log)))
    updates = 440 if assisted else 120
    episodes = updates*24
    require(len(rows) == updates and sum(int(r["scenes"]) for r in rows) == episodes, "Training log is incomplete")
    git = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    record = {"code": git, "platform": platform.platform(), "compiler": compiler, "binary_sha256": digest(binary),
              "weights_sha256": digest(weights), "log_sha256": digest(log), "updates": updates, "episodes": episodes,
              "training_mode": "assisted" if assisted else "cold",
              "choices": sum(int(r["decisions"]) for r in rows), "wall_seconds": round(duration, 3)}
    write_json(target / "training.json", record)
    print(json.dumps(record))


def arguments(target, arm):
    return [arm] if arm == "rule" else [arm, target / "model.weights"]


def by_case(path):
    rows = {}
    with path.open(encoding="ascii", newline="") as stream:
        for raw in csv.DictReader(stream):
            row = {k: v if k in ("condition", "arm") else int(v) for k, v in raw.items()}
            key = row["condition"], row["seed"], row["arm"]
            require(key not in rows, "Duplicate blind trial")
            require(row["state_hash"] and row["trace_hash"] and 0 < row["end_ms"] <= 24000
                    and 0 < row["decisions"] <= 96, "Trial lacks a valid cutoff or native identity")
            require(row["water_collected_ug"] >= row["water_ingested_ug"] >= row["water_absorbed_ug"],
                    "Water entered without payment")
            expected = int(row["survived"] and all(row[k] >= value for k, value in THRESHOLDS.items()))
            require(row["joint"] == expected and row["survived"] == (not row["death"] and row["end_ms"] == 24000),
                    "Recorded decision differs from frozen success criteria")
            require(row["death_ms"] == (row["end_ms"] if row["death"] else -1), "Death clock differs from cutoff")
            rows[key] = row
    expected = {(condition, seed, arm) for condition in CONDITIONS for seed in SEEDS for arm in ARMS}
    require(set(rows) == expected, "Blind trial coverage differs from the frozen split")
    return rows


def paired_difference(values):
    rng = random.Random(63002)
    bootstrap = sorted(statistics.mean(rng.choices(values, k=len(values))) for _ in range(4000))
    return {"difference": statistics.mean(values), "bootstrap_95": [bootstrap[100], bootstrap[3899]]}


def analyze(rows):
    controls = {"water_seal": all(not r["water_collected_ug"] and not r["water_absorbed_ug"] for r in rows.values()
                                 if r["condition"] == "water-closed"),
                "absent_brood": all(not r["brood_protein_ug"] for r in rows.values() if r["condition"] == "brood-absent")}
    outcomes = {}
    for condition in CONDITIONS:
        outcomes[condition] = {}
        for arm in ARMS:
            block = [rows[condition, seed, arm] for seed in SEEDS]
            first = [r["first_water_ms"] for r in block if r["first_water_ms"] >= 0]
            outcomes[condition][arm] = {
                "cases": len(block), "joint": sum(r["joint"] for r in block),
                "survived": sum(r["survived"] for r in block),
                "goals": {key: sum(r[key] >= value for r in block) for key, value in THRESHOLDS.items()},
                "peer_received": sum(r["peer_carbs_ug"] > 0 for r in block),
                "water_before_social": sum(r["water_before_social"] for r in block),
                "first_water_median_ms": statistics.median(first) if first else None,
                "first_water_n": len(first), "rest_interrupts": sum(r["rest_interrupts"] for r in block),
                "rejections": sum(r["rejections"] for r in block),
                "dehydration_deaths": sum(r["death"] == 2 for r in block),
                "energy_deaths": sum(r["death"] == 1 for r in block),
            }
    primary = outcomes["mixed"]
    gates = {"joint_matches_rule": primary["rnn"]["joint"] >= primary["rule"]["joint"],
             "survival_matches_rule": primary["rnn"]["survived"] >= primary["rule"]["survived"],
             "goals_match_rule": all(primary["rnn"]["goals"][g] >= primary["rule"]["goals"][g] for g in THRESHOLDS),
             "thirst_context": primary["rnn"]["water_before_social"] > outcomes["hydrated"]["rnn"]["water_before_social"],
             **controls}
    pairs = {f"rnn_vs_{arm}": paired_difference([rows["mixed", seed, "rnn"]["joint"] - rows["mixed", seed, arm]["joint"]
                                                for seed in SEEDS]) for arm in ("rule", "reset")}
    return {"conditions": outcomes, "gates": gates, "mixed_paired_joint": pairs,
            "recommendation": "GO_FOR_LARGER_TASK_ASSAY" if all(gates.values()) else "NO_GO"}


def verify_witness(view, paired, contract="local-worker-task-v1"):
    require(view["contract"] == contract and all(view[k] == paired[k] for k in ("condition", "seed", "arm")),
            "Wrong witness identity")
    events = view["events"]
    require([e["id"] for e in events] == list(range(1, len(events)+1)) and
            all(a["time_ms"] <= b["time_ms"] for a, b in zip(events, events[1:])), "Native facts not ordered")
    roles = {a["role"]: a for a in view["ants"]}
    actor = roles["worker"]["id"]
    exits = {tuple(c) for c in view["walls"]}
    point = tuple(roles["worker"]["cell"])
    cargo = [0, 0, 0, 0]
    scores = dict.fromkeys(("water_collected_ug", "water_ingested_ug", "water_absorbed_ug", "carbs_ingested_ug",
                           "queen_carbs_ug", "brood_protein_ug", "peer_carbs_ug"), 0)
    first_water = first_social = death_at = -1
    for event in (event for event in events if event["actor"] == actor):
        ingredients = event["mass_ug"]
        xz = tuple(round(axis/view["cell_m"]) for axis in event["position"])
        kind = event["kind"]
        if kind == "moved":
            require(xz not in exits and sum(abs(x-y) for x, y in zip(point, xz)) == 1, "Illegal movement witness")
            point = xz
        elif kind == "collected":
            cargo = [a+b for a, b in zip(cargo, ingredients)]
            scores["water_collected_ug"] += ingredients[2]
        elif kind == "ingested":
            cargo = [a-b for a, b in zip(cargo, ingredients)]
            require(min(cargo) >= 0, "Ingestion exceeded paid pickup")
            scores["water_ingested_ug"] += ingredients[2]
            scores["carbs_ingested_ug"] += ingredients[0]
            if ingredients[2] and first_water < 0:
                first_water = event["time_ms"]
        elif kind == "physiology":
            scores["water_absorbed_ug"] += ingredients[2]
        elif kind == "transferred":
            peer = next((p for p in roles.values() if p["id"] == event["recipient"]), None)
            relation = {"queen": ("queen_carbs_ug", 0), "larva": ("brood_protein_ug", 1), "nestmate": ("peer_carbs_ug", 0)}
            require(peer and peer["role"] in relation and sum(abs(a-b) for a, b in zip(peer["cell"], point)) <= 1
                    and sum(ingredients) > 0, "Transfer lacks a real recipient or contact")
            key, component = relation[peer["role"]]
            scores[key] += ingredients[component]
            if first_social < 0:
                first_social = event["time_ms"]
        elif kind == "died":
            death_at = event["time_ms"]
    scores.update(first_water_ms=first_water, first_social_ms=first_social, death_ms=death_at)
    require(all(value == paired[key] == view["score"][key] for key, value in scores.items()), "Fact tallies differ")
    for key in ("state_hash", "trace_hash", "survived", "joint", "end_ms", "death"):
        require(int(view["score"][key]) == paired[key], f"Witness {key} differs")
    require(len(view["steps"]) == paired["decisions"], "Missing task decisions")
    for step in view["steps"]:
        require(step["legal"] & (1 << TASKS.index(step["task"])), "A masked task was chosen")
        require(step["at_ms"] < step["end_ms"], "A decision took no time")
        if step["fact"]:
            event = events[step["fact"]-1]
            require(event["time_ms"] == step["end_ms"], "Action result linked to the wrong time")
            if step["feedback"] == "stimulus":
                require(step["task"] == "rest" and event["kind"] in ("physiology", "died", "native"), "Invalid stimulus")


def freeze_valid(target):
    record = read_json(target / "training.json")
    require(digest(target / "model.weights") == record["weights_sha256"], "Trained weight identity differs")
    require(digest(target / "training.csv") == record["log_sha256"], "Training log identity differs")
    return record


def trace_path(target, condition, arm):
    return target / f"trace-{condition}-{arm}.json"


def collect(binary, target):
    record = freeze_valid(target)
    require(digest(binary) == record["binary_sha256"], "Use the exact frozen training executable")
    table = target / "paired.csv"
    require(not table.exists(), "Preserve the existing blind results and use a fresh directory")
    runs = [list(csv.DictReader(io.StringIO(native(binary, "eval", "blind", *arguments(target, arm))))) for arm in ARMS]
    with table.open("w", encoding="ascii", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(runs[0][0]), lineterminator="\n")
        writer.writeheader()
        for rows in runs:
            writer.writerows(rows)
    cases = by_case(table)
    for condition, seed in WITNESSES:
        for arm in ARMS[:2]:
            raw = native(binary, "trace", condition, seed, *arguments(target, arm))
            verify_witness(json.loads(raw), cases[condition, seed, arm])
            trace_path(target, condition, arm).write_text(raw, encoding="ascii", newline="\n")
    result = analyze(cases)
    write_json(target / "analysis.json", result)
    files = {path.name: digest(path) for path in sorted(target.iterdir()) if path.is_file()}
    write_json(target / "receipt.json", {"artifacts": files, "binary_sha256": digest(binary)})
    print(result["recommendation"])


def verify(binary, target):
    freeze_valid(target)
    receipt = read_json(target / "receipt.json")
    for filename, sha in receipt["artifacts"].items():
        require(digest(target / filename) == sha, f"SHA-256 mismatch for {filename}")
    rows = by_case(target / "paired.csv")
    result = analyze(rows)
    require(result == read_json(target / "analysis.json"), "Blind analysis differs from its inputs")
    if binary:
        native(binary, "gate", target / "model.weights")
    for condition, seed in WITNESSES:
        for arm in ARMS[:2]:
            view = read_json(trace_path(target, condition, arm))
            verify_witness(view, rows[condition, seed, arm])
            if binary and digest(binary) == receipt["binary_sha256"]:
                require(view == json.loads(native(binary, "trace", condition, seed, *arguments(target, arm))), "Native replay differs")
    print(json.dumps({"valid_rows": len(rows), "witnesses": len(WITNESSES)*2, "recommended": result["recommendation"]}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("train", "collect", "verify"))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--evidence", type=Path, default=DEFAULT)
    parser.add_argument("--compiler", default="Not recorded")
    parser.add_argument("--assisted", action="store_true")
    options = parser.parse_args()
    target = options.evidence.resolve()
    binary = options.binary.resolve(strict=True) if options.binary else None
    if options.command != "verify" and not binary:
        parser.error("--binary is required for training or collection")
    if options.command == "train":
        train(binary, target, options.compiler, options.assisted)
    elif options.command == "collect":
        collect(binary, target)
    else:
        verify(binary, target)


if __name__ == "__main__":
    main()
