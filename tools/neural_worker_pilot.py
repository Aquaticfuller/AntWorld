"""Collect and independently verify the frozen NWP-0–2 engineering evidence."""

import argparse
from collections import Counter
from contextlib import closing
import csv
import gzip
import hashlib
import io
import json
from pathlib import Path
import random
from statistics import mean, median
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_EVIDENCE = ROOT / "research/neural_worker/evidence"
ACTIONS = ("wait", "depart", "forward", "right", "back", "left", "collect", "deliver")
ARMS = ("rule", "random", "mlp-1", "mlp-2", "mlp-3")
ABLATIONS = ("no-memory", "no-food-cue")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def csv_rows(contents):
    return list(csv.DictReader(io.StringIO(contents)))


def invoke(binary, *arguments):
    return subprocess.check_output([str(binary.resolve()), *map(str, arguments)], text=True, encoding="utf-8")


def write_json(path, data):
    path.write_text(json.dumps(data, sort_keys=True, indent=2) + "\n", encoding="utf-8", newline="\n")


def cases(evidence):
    rows = csv_rows((evidence.parent / "cases.csv").read_text(encoding="utf-8"))
    return {(row["split"], row["index"]): row for row in rows}


def load_freeze(evidence):
    record = json.loads((evidence / "weights.json").read_text(encoding="utf-8"))
    require(digest(evidence.parent / "cases.csv") == record["manifest_sha256"], "manifest differs from weight freeze")
    for arm in ARMS[2:]:
        require(digest(evidence / f"{arm}.weights") == record["models"][arm], f"weight freeze mismatch for {arm}")
        initialization = record["training"][arm]
        progress = evidence / f"train-{initialization['initialization']}.csv"
        require(digest(progress) == initialization["progress_sha256"], f"training receipt differs for {arm}")
        steps = csv_rows(progress.read_text(encoding="utf-8"))
        require([int(row["update"]) for row in steps] == list(range(1, 161))
                and sum(int(row["episodes"]) for row in steps) == initialization["episodes"] == 3840
                and sum(int(row["choices"]) for row in steps) == initialization["choices"],
                f"incomplete training budget for {arm}")
    return record


def collect(binary, evidence):
    receipt = load_freeze(evidence)
    require(digest(binary) == receipt["binary_sha256"], "assessment executable differs from the training executable")
    require(csv_rows(invoke(binary, "manifest")) == list(cases(evidence).values()), "fixture manifest differs")
    rows = []
    timings = {}

    def evaluate(split, arm, ablation):
        policy = evidence / f"{arm}.weights" if arm.startswith("mlp-") else arm
        start = perf_counter()
        rows.extend(dict(row, arm=arm, ablation=ablation)
                    for row in csv_rows(invoke(binary, "eval", split, policy, ablation)))
        timings[f"{split} {arm} {ablation}"] = round(perf_counter() - start, 6)

    for split in ("development", "blind", "control"):
        for arm in ARMS:
            evaluate(split, arm, "full")
    for ablation in ABLATIONS:
        for arm in ("rule", "mlp-1"):
            evaluate("blind", arm, ablation)

    with (evidence / "evaluation.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)

    traces = [("gate", 0, "rule"), ("blind", 0, "rule"), ("blind", 0, "mlp-1"), ("control", 0, "mlp-1")]
    successful = [int(row["index"]) for row in rows if row["split"] == "blind" and row["arm"] == "mlp-1"
                  and row["ablation"] == "full" and row["deliveries"] == "3"]
    if successful and min(successful):
        traces.append(("blind", min(successful), "mlp-1"))
    for split, index, arm in traces:
        policy = evidence / f"{arm}.weights" if arm.startswith("mlp-") else arm
        contents = invoke(binary, "trace", split, index, policy)
        (evidence / f"trace-{split}-{index}-{arm}.json").write_text(contents, encoding="utf-8", newline="\n")
    write_json(evidence / "assessment-process.json", {"invoked_wall_s": timings, "binary_sha256": digest(binary)})


def validate_rows(evidence, manifest):
    data = {}
    rows = csv_rows((evidence / "evaluation.csv").read_text(encoding="utf-8"))
    numeric = ("world_seed", "oracle_trips", "choices", "moves", "collections", "rejections", "deliveries",
               "first_ms", "second_ms", "third_ms", "end_ms", "stored_carbs_ug", "stored_water_ug",
               "energy_paid_nj", "stock_exhausted", "death_cause", "events", "state_hash", "trace_hash")
    for source in rows:
        row = {key: int(value) if key in numeric else value for key, value in source.items()}
        case = manifest[row["split"], row["index"]]
        identity = (row["split"], row["index"], row["arm"], row["ablation"])
        require(identity not in data, f"duplicate episode {identity}")
        require((row["world_seed"], row["family"], row["oracle_trips"]) ==
                (int(case["world_seed"]), case["family"], int(case["trip_bound"])), "assessment identity differs")
        times = [row[name] for name in ("first_ms", "second_ms", "third_ms") if row[name] >= 0]
        require(len(times) == row["deliveries"] and times == sorted(set(times)) and
                all(0 < time <= row["end_ms"] <= 120000 for time in times), "delivery timing inconsistency")
        require(row["deliveries"] <= min(3, row["oracle_trips"]) and
                row["deliveries"] <= row["collections"] <= row["deliveries"] + 1 and
                row["moves"] >= 2 * row["deliveries"] and 0 <= row["choices"] <= 160 and
                0 <= row["energy_paid_nj"] <= int(case["energy_nj"]), "episode limits exceeded")
        mass = 0
        for component in ("carbs_ug", "water_ug"):
            stored = row[f"stored_{component}"]
            require(0 <= stored <= int(case[component]), "depot exceeds source budget")
            mass += stored
        require((mass > 0) == bool(times) and mass <= 160 * row["deliveries"], "unpaid depot credit")
        data[identity] = row

    expected = set()
    for split, index in manifest:
        if split in ("development", "blind", "control"):
            expected.update((split, index, arm, "full") for arm in ARMS)
        if split == "blind":
            expected.update((split, index, arm, ablation) for arm in ("rule", "mlp-1") for ablation in ABLATIONS)
    require(set(data) == expected, "paired matrix has absent or unexpected trials")
    return data


def verify_trace(path, case, paired=None):
    view = json.loads(path.read_text(encoding="utf-8"))
    require(view["contract"] == 1 and (view["seed"], view["family"]) == (int(case["world_seed"]), case["family"]),
            f"trace input mismatch in {path.name}")
    expected_blocked = [list(map(int, cell.split(":"))) for cell in case["blocked_cells"].split("|") if cell]
    require(view["blocked"] == expected_blocked and
            view["depot"] == [int(case["depot_x"]), int(case["depot_z"])] and
            view["source"] == [int(case["source_x"]), int(case["source_z"])] and
            view["initial_carbs_ug"] == int(case["carbs_ug"]) and
            view["initial_water_ug"] == int(case["water_ug"]), "trace layout or initial material differs")
    events = view["events"]
    require([e["id"] for e in events] == list(range(1, len(events) + 1)) and
            [e["t"] for e in events] == sorted(e["t"] for e in events), "native event IDs or timestamps differ")
    decisions = {d["result"]: d for d in view["decisions"] if d["result"]}
    for d in view["decisions"]:
        require(len(d["input"]) == 26 and all(0 <= x <= 1 for x in d["input"]) and
                d["mask"] & (1 << ACTIONS.index(d["intent"])), "record contains invalid policy input or intent")
        require(not d["result"] or events[d["result"]-1]["t"] >= d["t"], "action result predates its intent")
    worker = next(e["actor"] for e in events if e["native_kind"] == 2)
    cell = view["depot"]
    trips = []
    current = None
    taken = [0, 0]
    stored = [0, 0]
    for e in events:
        if e["actor"] != worker:
            continue
        if e["kind"] == "behavior-changed" and e["payload"] == 3:
            require(current is None and cell == view["depot"] and decisions[e["id"]]["intent"] == "depart" and
                    decisions[e["id"]]["scheduled"] == e["scheduled"], "attempt lacked a native departure")
            current = {"departure": e["scheduled"], "launch": e["id"], "outbound_moves": 0, "loaded_moves": 0}
        if e["kind"] == "moved":
            target = [round((e[axis] - view["origin"][i]) / view["cell_m"]) for i, axis in enumerate(("x", "z"))]
            require(current and sum(abs(a-b) for a, b in zip(cell, target)) == 1 and target not in view["blocked"] and
                    0 <= target[0] < view["width"] and 0 <= target[1] < view["height"], "illegal displacement in trace")
            cut = decisions[e["id"]]
            loaded = "collect" in current
            require(cut["intent"] in ACTIONS[2:6] and cut["energy_paid_nj"] > 0 and e["t"] - cut["t"] >= (800 if loaded else 500),
                    "actual movement lacks legal intent, duration or energy payment")
            current["loaded_moves" if loaded else "outbound_moves"] += 1
            cell = target
        if e["kind"] == "collected":
            require(current and "collect" not in current and current["outbound_moves"] and cell == view["source"] and
                    decisions[e["id"]]["intent"] == "collect", "positive source debit lacks outward trip")
            cargo = [e["carbs_ug"], e["water_ug"]]
            require(0 < sum(cargo) <= 160 and e["resource"], "missing positive dose")
            taken = [a + b for a, b in zip(taken, cargo)]
            current |= {"collect": e["id"], "source": e["resource"], "mass_ug": sum(cargo)}
        if e["kind"] == "delivered":
            require(current and "collect" in current and current["loaded_moves"] and cell == view["depot"] and
                    decisions[e["id"]]["intent"] == "deliver" and [e["carbs_ug"], e["water_ug"]] == cargo,
                    "depot credit lacks matching native cargo")
            stored = [a + b for a, b in zip(stored, cargo)]
            trips.append(dict(current, deliver=e["id"]))
            current = None
    require(all(k <= limit for k, limit in zip(taken, [view["initial_carbs_ug"], view["initial_water_ug"]])),
            "actual source debit exceeds initial mass")
    require(trips == view["trips"], "trip witness does not recompute from native facts")
    if paired:
        require(len(trips) == paired["deliveries"] and stored == [paired["stored_carbs_ug"], paired["stored_water_ug"]] and
                [events[t["deliver"] - 1]["t"] for t in trips] ==
                [paired[key] for key in ("first_ms", "second_ms", "third_ms") if paired[key] >= 0] and
                view["core_trace_hash"] == str(paired["trace_hash"]) and view["core_state_hash"] == str(paired["state_hash"]),
                "trace and paired result differ")
    return len(trips)


def arm_summary(rows):
    trips = Counter(row["deliveries"] for row in rows)
    first_times = [r["first_ms"] for r in rows if r["first_ms"] >= 0]
    intervals = [r[b] - r[a] for r in rows for a, b in (("first_ms", "second_ms"), ("second_ms", "third_ms")) if r[b] >= 0]
    return {"n": len(rows), "completion_counts_0_to_3": [trips[n] for n in range(4)],
            "first": len(first_times) / len(rows), "three": trips[3] / len(rows),
            "three_given_first": trips[3] / len(first_times) if first_times else None,
            "median_first_ms": median(first_times) if first_times else None,
            "median_repeat_interval_ms": median(intervals) if intervals else None,
            "stored_mean_ug": mean(r["stored_carbs_ug"] + r["stored_water_ug"] for r in rows),
            "median_paid_energy_nj": median(r["energy_paid_nj"] for r in rows),
            "median_moves": median(r["moves"] for r in rows),
            "rejects": sum(r["rejections"] for r in rows),
            "terminals": dict(Counter(r["terminal"] for r in rows))}


def paired_effect(mlp, baseline):
    labeled = {}
    for left, right in zip(mlp, baseline, strict=True):
        require(left["index"] == right["index"] and left["world_seed"] == right["world_seed"], "not a matched pair")
        first = int(left["deliveries"] >= 1) - int(right["deliveries"] >= 1)
        three = int(left["deliveries"] == 3) - int(right["deliveries"] == 3)
        speed = (right["first_ms"]-left["first_ms"])/right["first_ms"] if min(left["first_ms"], right["first_ms"]) > 0 else None
        labeled.setdefault(left["family"], []).append((first, three, speed))

    def estimate(sample):
        speed = [pair[2] for pair in sample if pair[2] is not None]
        return mean(pair[0] for pair in sample), mean(pair[1] for pair in sample), median(speed) if speed else None

    groups = list(labeled.values())
    all_pairs = [pair for group in groups for pair in group]
    observed = estimate(all_pairs)
    rng = random.Random(516157)
    values = [[], [], []]
    for _ in range(20000):
        bootstrap = estimate([rng.choice(group) for group in groups for _ in group])
        for items, value in zip(values, bootstrap):
            if value is not None:
                items.append(value)
    metrics = {}
    for name, value, items in zip(("first", "three", "shared_success_relative_speed"), observed, values):
        items.sort()
        metrics[name] = {"estimate": value,
                         "ci95": [items[int(.025*len(items))], items[int(.975*len(items))-1]] if len(items) >= 100 else None,
                         "valid_resamples": len(items)}
    metrics["shared_success_n"] = sum(pair[2] is not None for pair in all_pairs)
    return metrics


def assess(evidence, binary=None):
    load_freeze(evidence)
    manifest = cases(evidence)
    data = validate_rows(evidence, manifest)
    report = {"complete_evaluation_rows": len(data), "arms": {}, "paired": {}, "trace_trips": {}}

    def select(split, arm, ablation="full", family=None):
        return sorted((r for r in data.values() if r["split"] == split and r["arm"] == arm and r["ablation"] == ablation
                       and (family is None or r["family"] == family)), key=lambda r: int(r["index"]))

    traces = sorted(evidence.glob("trace-*.json"))
    trace_names = {"trace-gate-0-rule.json", "trace-blind-0-rule.json", "trace-blind-0-mlp-1.json", "trace-control-0-mlp-1.json"}
    successes = [int(row["index"]) for row in select("blind", "mlp-1") if row["deliveries"] == 3]
    if successes and min(successes):
        trace_names.add(f"trace-blind-{min(successes)}-mlp-1.json")
    require({path.name for path in traces} == trace_names, "traces differ from frozen replay selection")
    for path in traces:
        split, index, arm = path.stem.removeprefix("trace-").split("-", maxsplit=2)
        report["trace_trips"][path.name] = verify_trace(path, manifest[split, index], data.get((split, index, arm, "full")))
        if binary:
            policy = (evidence / f"{arm}.weights") if arm.startswith("mlp-") else arm
            fresh = json.loads(invoke(binary, "trace", split, index, policy))
            archived = json.loads(path.read_text(encoding="utf-8"))
            # Compare engineering outcomes and ordered canonical timings across toolchains.
            signature = lambda v: [(e["id"], e["kind"], e["t"], e["carbs_ug"], e["water_ug"]) for e in v["events"]]
            require(fresh["trips"] == archived["trips"] and signature(fresh) == signature(archived),
                    f"native replay differs for {path.name}")
    require(report["trace_trips"].get("trace-gate-0-rule.json") == 3, "missing the three-trip native witness")
    require(report["trace_trips"].get("trace-control-0-mlp-1.json") == 0, "missing the blocked native witness")

    for split in ("development", "blind", "control"):
        report["arms"][split] = {arm: arm_summary(select(split, arm)) for arm in ARMS}
    families = ("staggered", "islands")
    report["arms"]["blind_families"] = {family: {arm: arm_summary(select("blind", arm, family=family))
                                                  for arm in ARMS} for family in families}
    for arm in ARMS[2:]:
        report["paired"][arm] = {"overall": paired_effect(select("blind", arm), select("blind", "rule"))}
        for family in families:
            report["paired"][arm][family] = paired_effect(select("blind", arm, family=family), select("blind", "rule", family=family))
    report["ablations"] = {a: {arm: arm_summary(select("blind", arm, a)) for arm in ("rule", "mlp-1")} for a in ABLATIONS}
    report["controls"] = {
        arm: {family: arm_summary(select("control", arm, family=family)) for family in ("blocked", "depleted", "short", "energy")}
        for arm in ARMS
    }
    primary = report["arms"]["blind"]["mlp-1"]
    comparisons = [report["paired"][arm]["overall"] for arm in ARMS[2:]]
    three = comparisons[0]["three"]
    speed = comparisons[0]["shared_success_relative_speed"]
    negative_pass = all(
        row["deliveries"] <= (2 if row["family"] == "short" else 0)
        for row in data.values() if row["split"] == "control"
    )
    three_pass = three["estimate"] >= .1 and three["ci95"][0] > 0
    speed_pass = speed["estimate"] is not None and speed["estimate"] >= .1 and speed["ci95"] and speed["ci95"][0] > 0
    rates_noninferior = min(comparisons[0]["first"]["ci95"][0], three["ci95"][0]) > -.05
    reversal = lambda metric: all(c[metric]["estimate"] is None or c[metric]["estimate"] < 0 for c in comparisons[1:])
    improvement = bool((three_pass and not reversal("three")) or
                       (speed_pass and rates_noninferior and not reversal("shared_success_relative_speed")))
    ready = primary["first"] >= .7 and primary["three"] >= .5 and negative_pass and improvement
    report["gate"] = {"nwp_0": "PASS", "first_rate_pass": primary["first"] >= .7, "three_rate_pass": primary["three"] >= .5,
                      "controls_pass": negative_pass, "paired_improvement_pass": improvement, "decision": "GO" if ready else "NO-GO"}
    return report


def legacy(baseline, candidate):
    from op0.codec import checkpoint
    from op0.live import NativeCore
    from tools.verify_supply_continuity import fork_cut, history_digest, verify_continuation

    case = ROOT / "research/single_nest/evidence/SEED2_BLOCKED_DEPARTURE_DRINK_CUT.awstate.gz"
    payload = gzip.decompress(case.read_bytes())
    raw_sha = hashlib.sha256(payload).hexdigest()
    require(raw_sha == "1dcdb9aa772473057fdcb410b0e911009623ac428d4a1fa45d6d09f4062e1ed2", "legacy fixture changed")
    initial = checkpoint(payload)
    staging = ROOT / "out/neural-worker-pilot"
    staging.mkdir(parents=True, exist_ok=True)
    results = []
    for binary in (baseline, candidate):
        variants = {}
        for physics in (156, 157):
            with TemporaryDirectory(prefix=f"physics{physics}-", dir=staging) as temp:
                folder = Path(temp)
                start_slot, save_slot = "1" * 32, "2" * 32
                cut = folder / f"{start_slot}.awstate"
                with closing(NativeCore(binary.resolve(), folder)) as core:
                    cut.write_bytes(fork_cut(core, folder, payload, physics, reference=156))
                    before = checkpoint(core.call(f"LOAD_SNAPSHOT {start_slot} {initial['world']}"))
                    require(before["physics"] == physics, "fixture restored under the wrong legacy physics")
                    end = before["time_ms"] + 3 * 3600000
                    frame = core.call(f"ADVANCE {end}")
                    after = checkpoint(frame)
                    core.call("CHECK_LEDGERS")
                    canonical = history_digest(core, before["cursor"], after["cursor"])
                    core.call(f"SAVE_SNAPSHOT {save_slot}")
                    verify_continuation(core, start_slot, initial["world"], end - 5400000, end, frame, after["cursor"])
                    variants[str(physics)] = {
                        "physics": after["physics"], "schema": after["schema"], "start_ms": before["time_ms"],
                        "end_ms": after["time_ms"], "new_facts": after["cursor"] - before["cursor"],
                        "input_cut_sha256": digest(cut), "fact_sha256": canonical,
                        "frame_sha256": hashlib.sha256(frame).hexdigest(), "resume_sha256": digest(folder / f"{save_slot}.awstate"),
                    }
        results.append(variants)
    require(results[0] == results[1], f"legacy runs are not byte equivalent: {results}")
    return {"input_sha256": raw_sha, "original_binary_sha256": digest(baseline), "pilot_build_binary_sha256": digest(candidate),
            "identical": results[0]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("collect", "verify", "legacy"))
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--evidence", type=Path, default=DEFAULT_EVIDENCE)
    parser.add_argument("--report", type=Path)
    options = parser.parse_args()
    if options.mode in ("collect", "legacy") and not options.binary:
        parser.error("--binary is required for collect and legacy")
    if options.mode == "legacy":
        if not options.baseline:
            parser.error("--baseline is required for legacy comparison")
        result = legacy(options.baseline, options.binary)
    else:
        if options.mode == "collect":
            collect(options.binary, options.evidence)
        result = assess(options.evidence, options.binary if options.mode == "verify" else None)
        if options.mode == "verify":
            archived = json.loads((options.evidence / "analysis.json").read_text(encoding="utf-8"))
            require(archived == result, "published summary differs from recomputed raw evidence")
    if options.report:
        write_json(options.report, result)
    print(json.dumps(result.get("gate", result), sort_keys=True))


if __name__ == "__main__":
    main()
