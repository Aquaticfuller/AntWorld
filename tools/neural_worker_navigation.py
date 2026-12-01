"""Train and audit the opt-in single-worker navigation assay."""

import argparse
import csv
import hashlib
import io
import json
import math
import platform
import random
import statistics
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
OLD = ROOT / "research" / "neural_worker" / "evidence"
EVIDENCE = OLD.parent / "navigation" / "evidence"
ARMS = ("rule", "mlp-1", "mlp-2", "mlp-3")
FAMILIES = ("fresh", "unmarked", "aligned", "conflict-unmarked", "conflict", "closure", "narrow")
REPLAYS = {"conflict-unmarked": 48, "conflict": 64, "closure": 80, "narrow": 96}
DIRECTIONS = ("north", "east", "south", "west")
STEPS = ((0, 1), (1, 0), (0, -1), (-1, 0))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")


def native(binary, *args):
    command = [str(binary), *map(str, args)]
    process = subprocess.run(command, capture_output=True, text=True, encoding="utf-8")
    require(process.returncode == 0, f"{args[0]} failed with exit {process.returncode}\n{process.stderr.strip()}")
    return process.stdout


def legacy_probabilities(model, features, mask):
    signature, inputs, hidden, intents, *numbers = model.read_text(encoding="ascii").split()
    require((signature, inputs, hidden, intents) == ("antworld-worker-pilot-mlp-v1", "26", "32", "8"), "Unexpected frozen model")
    values = list(map(float, numbers))
    require(len(values) == 26 * 32 + 32 + 32 * 9 + 9, "Incorrect v1 model dimensions")
    activation = [math.tanh(values[26 * 32 + h] + sum(x * values[i * 32 + h] for i, x in enumerate(features))) for h in range(32)]
    offset = 27 * 32
    scores = [(values[-9 + a] + sum(y * values[offset + h * 9 + a] for h, y in enumerate(activation))) / 0.8 for a in range(8)]
    top = max(score for i, score in enumerate(scores) if mask & (1 << i))
    weights = [math.exp(score - top) if mask & (1 << i) else 0 for i, score in enumerate(scores)]
    return [value / sum(weights) for value in weights]


def cell_on_trace(trace, point):
    return tuple(round((axis - origin) / trace["cell_m"]) for axis, origin in zip(point, trace["origin"]))


def orientation():
    path = OLD / "trace-blind-0-mlp-1.json"
    trace = read_json(path)
    departure = [i for i, d in enumerate(trace["decisions"]) if d["intent"] == "depart"][1]
    decision = trace["decisions"][departure + 1]
    frame = decision["input"]
    moves = [e for e in trace["events"] if e["kind"] == "moved" and e["t"] < decision["t"]]
    start, end = [cell_on_trace(trace, (e["x"], e["z"])) for e in moves[-2:]]
    actual = STEPS.index((end[0] - start[0], end[1] - start[1]))
    lanes = [frame[i:i + 5] for i in range(6, 26, 5)]
    require(trace["contract"] == 1 and trace["seed"] == 30000 and decision["t"] == 30840
            and frame[:4] == [0, 1, 0, 0] and all(lane[1] == 0 for lane in lanes)
            and end == tuple(trace["depot"]) and sum(lane[3] for lane in lanes) == 1,
            "Archived anchor no longer has the declared cues")
    remembered = next((actual + side) % 4 for side, lane in enumerate(lanes) if lane[3])
    model = OLD / "mlp-1.weights"
    outcomes = []
    for facing, name in enumerate(DIRECTIONS):
        relative = [(facing + side - actual) % 4 for side in range(4)]
        rotated = frame[:6] + [feature for slot in relative for feature in lanes[slot]]
        mask = decision["mask"] & 0b11000011
        for side, slot in enumerate(relative):
            if decision["mask"] & (1 << (2 + slot)):
                mask |= 1 << (2 + side)
        probabilities = legacy_probabilities(model, rotated, mask)
        require(mask & (1 << (2 + (remembered - facing) % 4)), "Remembered branch was not legal")
        outcomes.append({"facing": name, "rule_move": DIRECTIONS[remembered],
                         "mlp": {**{direction: probabilities[2 + (cardinal - facing) % 4]
                                    for cardinal, direction in enumerate(DIRECTIONS)}, "wait": probabilities[0]}})
    return {"seed": trace["seed"], "time_ms": decision["t"], "decision": decision["scheduled"],
            "actual_heading": DIRECTIONS[actual], "remembered_edge": DIRECTIONS[remembered],
            "actual_intent": decision["intent"], "outcomes": outcomes,
            "frozen_weights_sha256": digest(model), "frozen_trace_sha256": digest(path)}


def train(binary, target, compiler):
    require(not any(target.glob("mlp-*.weights")), "Choose a fresh directory to record a new training run")
    git = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()

    def fitted(index):
        model = target / f"mlp-{index}.weights"
        progress = target / f"train-{index}.csv"
        started = time.perf_counter()
        log = native(binary, "navigation-train", index, model)
        seconds = time.perf_counter() - started
        progress.write_text(log, encoding="ascii", newline="\n")
        rows = list(csv.DictReader(io.StringIO(log)))
        episodes = sum(int(row["episodes"]) for row in rows)
        require(len(rows) == 160 and episodes == 3840 and model.is_file(), "Incomplete native training run")
        return model.stem, {"weights_sha256": digest(model), "progress_sha256": digest(progress),
                            "updates": len(rows), "episodes": episodes,
                            "choices": sum(int(row["choices"]) for row in rows), "wall_seconds": round(seconds, 3)}

    with ThreadPoolExecutor(max_workers=3) as pool:
        models = dict(pool.map(fitted, range(1, 4)))
    write_json(target / "training.json", {"git": git, "binary_sha256": digest(binary),
                "compiler": compiler, "platform": platform.platform(), "models": models})


def read_results(path):
    with path.open(encoding="utf-8", newline="") as stream:
        return [{key: value if key in ("family", "arm", "terminal") else int(value) for key, value in row.items()}
                for row in csv.DictReader(stream)]


def first_path(row):
    return row["first_trip_moves"] / (2 * row["shortest_leg"])


def pair_key(row):
    return row["index"], row["seed"], row["shortest_leg"]


def paired_interval(differences):
    rng = random.Random(8323)
    count = len(differences)
    draws = sorted(statistics.mean(rng.choices(differences, k=count)) for _ in range(4000))
    return [draws[100], draws[3899]]


def summarize(rows):
    result = {}
    for family in FAMILIES:
        data = {arm: sorted([row for row in rows if row["family"] == family and row["arm"] == arm], key=lambda r: r["index"])
                for arm in ARMS}
        reference = data["rule"]
        require(len(reference) == 16 and len({r["seed"] for r in reference}) == 16, f"Missing cases for {family}")
        result[family] = {}
        for arm, trials in data.items():
            require(list(map(pair_key, trials)) == list(map(pair_key, reference)), f"Mismatched paired cases for {family} and {arm}")
            require(all(0 <= r["deliveries"] <= 3
                        and r["state_hash"] and r["trace_hash"] and r["shortest_leg"] > 0
                        and r["scored_carbs_ug"] + r["scored_water_ug"] == r["deliveries"] * 160
                        and (r["deliveries"] == 0 or first_path(r) >= 1) for r in trials), "Inconsistent paid trip records")
            first = [r for r in trials if r["deliveries"] > 0]
            shared = [(r, s) for r, s in zip(trials, reference) if r["deliveries"] and s["deliveries"]]
            times = [r["first_delivery_ms"] for r in first]
            group = {"first": len(first), "three": sum(r["deliveries"] == 3 for r in trials),
                     "median_first_ms": statistics.median(times) if times else None,
                     "first_on_memory": sum(r["first_on_memory"] == 1 for r in trials),
                     "first_on_return_edge": sum(r["first_on_return_edge"] == 1 for r in trials),
                     "selected_with_trail": sum(r["first_read_trail"] == 1 for r in trials),
                     "reversals": sum(r["reversals"] for r in trials), "moves": sum(r["moves"] for r in trials),
                     "probes": sum(r["probes"] for r in trials), "contacts": sum(r["contacts"] for r in trials),
                     "rejections": sum(r["rejections"] for r in trials), "closed_visits": sum(r["closed_visits"] for r in trials),
                     "terminal": {end: sum(r["terminal"] == end for r in trials) for end in sorted({r["terminal"] for r in trials})},
                     "shared_first": len(shared)}
            if arm != "rule":
                differences = [int(r["deliveries"] == 3) - int(s["deliveries"] == 3) for r, s in zip(trials, reference)]
                group["paired_three_difference"] = statistics.mean(differences)
                group["paired_three_interval_95"] = paired_interval(differences)
                group["median_ratio_shared"] = [statistics.median(first_path(side) for side in arm_cases)
                                                  for arm_cases in zip(*shared)] if shared else []
            result[family][arm] = group
    required = {"no_closed_traversals": all(not r["closed_visits"] for r in rows)}
    for family in ("closure", "narrow"):
        baseline, model = (result[family][arm] for arm in ARMS[:2])
        required[f"{family}_three"] = model["three"] >= baseline["three"]
        ratios = model["median_ratio_shared"]
        required[f"{family}_first_path"] = bool(ratios and ratios[0] <= ratios[1])
    required["unmarked_memory"] = result["unmarked"]["mlp-1"]["first_on_memory"] >= result["unmarked"]["rule"]["first_on_memory"]
    return {"conditions": result, "gates": required, "neural_recommendation": "GO" if all(required.values()) else "NO_GO"}


def verify_trace(view, row):
    events = view["events"]
    decisions = view["decisions"]
    require(view["contract"] == 2 and view["seed"] == row["seed"] and view["family"] == row["family"], "Replay identifies another case")
    require([e["id"] for e in events] == list(range(1, len(events) + 1)) and len(events) == row["events"]
            and all(a["t"] <= b["t"] for a, b in zip(events, events[1:])), "Replay facts were dropped or reordered")
    require(view["core_state_hash"] == str(row["state_hash"]) and view["core_trace_hash"] == str(row["trace_hash"]), "Replay digest differs from run")
    linked = {d["result"]: d for d in decisions if d["result"]}
    cell = tuple(view["depot"])
    blocked = {tuple(p) for p in view["blocked"]}
    gate = view["closed_passage"]
    held = None
    scored = [0, 0]
    remaining = [view["initial_carbs_ug"], view["initial_water_ug"]]
    count = 0
    for event in events:
        kind = event["kind"]
        recorded = (event["carbs_ug"], event["water_ug"])
        decision = linked.get(event["id"])
        if kind == "moved":
            target = cell_on_trace(view, (event["x"], event["z"]))
            require((target[0] - cell[0], target[1] - cell[1]) in STEPS and target not in blocked
                    and 0 <= target[0] < view["width"] and 0 <= target[1] < view["height"], "Replay moved outside legal terrain")
            require(decision is not None and event["t"] - decision["t"] >= (800 if held else 500) + decision["turn_ms"]
                    and decision["energy_paid_nj"] > 0, "Replay movement lacks paid time or work")
            cell = target
        if event["deposited_units"]:
            require(view["trails"] and kind == "moved" and held is not None, "Field deposition lacks loaded movement")
        if kind == "rested":
            require(decision and decision["intent"] == "wait" and event["t"] - decision["t"] == 180
                    and decision["energy_paid_nj"] >= 7200, "Replay probe lacks paid time or work")
        if kind == "collected":
            require(held is None and sum(recorded) > 0 and cell == tuple(view["source"]), "Collection lacks source contact")
            held = recorded
            remaining = [before - debit for before, debit in zip(remaining, recorded)]
            require(min(remaining) >= 0, "Original source balance was exceeded")
        if kind == "delivered":
            require(held == recorded and cell == tuple(view["depot"]), "Depot credit lacks matching cargo or contact")
            held = None
            if event["t"] > view["familiarization_end_ms"]:
                count += 1
                scored = [balance + credit for balance, credit in zip(scored, recorded)]
        if event["id"] == view["gate_delivery"]:
            require(kind == "delivered" and gate is not None and event["t"] == view["familiarization_end_ms"], "Gate closure lacks the first native credit")
            blocked.add(tuple(gate))
    require(count == row["deliveries"] and scored == [row["scored_carbs_ug"], row["scored_water_ug"]], "Replay and paired scores differ")


def policy_path(target, arm):
    return arm if arm == "rule" else target / f"{arm}.weights"


def portable_witness(view):
    """Ordered physical facts and policy choices, independent of the native state digest."""
    facts = [(f["id"], f["t"], f["native_kind"], f["actor"], f["scheduled"], f["resource"],
              f["carbs_ug"], f["water_ug"], f["outcome"], f["payload"],
              cell_on_trace(view, (f["x"], f["z"])), f["deposited_units"] > 0) for f in view["events"]]
    choices = [(d["t"], d["scheduled"], d["intent"], d["mask"], d["result"],
                d["energy_paid_nj"], d["heading"], d["turn_ms"], d["familiarizing"])
               for d in view["decisions"]]
    return view["trips"], view["terminal"], view["end_ms"], facts, choices


def collect(binary, target):
    require(not (target / "paired.csv").exists(), "Choose a fresh directory to record a new assessment")
    write_json(target / "orientation.json", orientation())
    with (target / "paired.csv").open("w", encoding="ascii", newline="") as stream:
        writer = None
        for arm in ARMS:
            output = native(binary, "navigation-eval", policy_path(target, arm))
            for row in csv.DictReader(io.StringIO(output)):
                row.pop("policy")
                row["arm"] = arm
                if writer is None:
                    writer = csv.DictWriter(stream, fieldnames=list(row), lineterminator="\n")
                    writer.writeheader()
                writer.writerow(row)
    for family, index in REPLAYS.items():
        for arm in ARMS[:2]:
            trace = native(binary, "navigation-trace", index, policy_path(target, arm))
            (target / f"trace-{family}-{arm}.json").write_text(trace, encoding="ascii", newline="\n")
    write_json(target / "analysis.json", summarize(read_results(target / "paired.csv")))
    artifacts = {file.name: digest(file) for file in sorted(target.iterdir()) if file.is_file()}
    write_json(target / "receipt.json", {"binary_sha256": digest(binary), "artifacts": artifacts})


def verify(target, binary):
    receipt = read_json(target / "receipt.json")
    exact = binary is not None and digest(binary) == receipt["binary_sha256"]
    for name, sha in receipt["artifacts"].items():
        require(digest(target / name) == sha, f"SHA-256 mismatch for {name}")
    for arm, metrics in read_json(target / "training.json")["models"].items():
        require(digest(target / f"{arm}.weights") == metrics["weights_sha256"], f"Weights for {arm} changed after training")
    old, rerun = read_json(target / "orientation.json"), orientation()
    require(old["frozen_trace_sha256"] == rerun["frozen_trace_sha256"], "Frozen direction anchor changed")
    for expected, observed in zip(old.pop("outcomes"), rerun.pop("outcomes"), strict=True):
        require(all(math.isclose(p, observed["mlp"][direction], abs_tol=1e-13, rel_tol=1e-10)
                    for direction, p in expected.pop("mlp").items()), "Frozen heading intervention differs")
        observed.pop("mlp")
        require(expected == observed, "World direction labeling differs")
    require(old == rerun, "Expected orientation metadata differs")
    rows = read_results(target / "paired.csv")
    require(len(rows) == len(FAMILIES) * len(ARMS) * 16, "Unexpected paired assessment length")
    analysis = summarize(rows)
    require(analysis == read_json(target / "analysis.json"), "Archived analysis differs from local recomputation")
    for family, index in REPLAYS.items():
        for arm in ARMS[:2]:
            path = target / f"trace-{family}-{arm}.json"
            trace = read_json(path)
            match = next(r for r in rows if r["index"] == index and r["arm"] == arm)
            verify_trace(trace, match)
            if binary:
                fresh = json.loads(native(binary, "navigation-trace", index, policy_path(target, arm)))
                matching = fresh == trace if exact else portable_witness(fresh) == portable_witness(trace)
                require(matching, f"Native replay differs for {family} and {arm}")
    return {"checked_runs": len(rows), "checked_replays": len(REPLAYS) * 2,
            "native_replays": "exact" if exact else "portable" if binary else "not_requested",
            "neural_recommendation": analysis["neural_recommendation"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("orientation", "train", "collect", "verify"))
    parser.add_argument("--evidence", type=Path, default=EVIDENCE)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--compiler", default="Unspecified")
    options = parser.parse_args()
    target = options.evidence.resolve()
    binary = options.binary.resolve(strict=True) if options.binary else None
    if options.mode == "orientation":
        print(json.dumps(orientation(), indent=2))
    elif options.mode == "verify":
        print(json.dumps(verify(target, binary)))
    else:
        if binary is None:
            parser.error("--binary is required to train or collect")
        target.mkdir(parents=True, exist_ok=True)
        if options.mode == "train":
            train(binary, target, options.compiler)
        else:
            collect(binary, target)


if __name__ == "__main__":
    main()
