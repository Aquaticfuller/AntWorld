"""Run the frozen native steering development and separate held-out assessment."""

import argparse
from contextlib import closing
from hashlib import sha256
import json
from math import dist
from pathlib import Path
from statistics import mean
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter

from op0.codec import require
from op0.live import NativeCore, ROOT, core_path
from tools.run_native_worker_nest import digest, prepare_cut


TRAIN = ((1, "east"), (2, "north"), (3, "north"), (11, "east"))
BLIND = ((21, "east"), (22, "north"), (23, "east"), (24, "north"))
RANKED_BLIND = ((31, "east"), (32, "north"), (33, "east"), (34, "north"))
MIRRORED_BLIND = ((41, "east"), (42, "north"), (43, "east"), (44, "north"))
ARMS = ("native", "rule", "initial", "mlp")
CONDITIONS = ("cue", "sham")
HORIZON = 480_000
UPDATES = 24
WEIGHT_SEED = 157021
MAX_BATCH = 2048
MODEL_HEADER = b"antworld-native-steering-weights-v1\n"
LOCAL_DEADLINE_MS = 45_000
RANK_UPDATES = 256


def run(exe, *args, data=None, timeout=180):
    result = subprocess.run([exe, *map(str, args)], input=data, capture_output=True, timeout=timeout)
    if result.returncode:
        raise ValueError(result.stderr.decode(errors="replace").strip() or f"failed native exit {result.returncode}")
    return result.stdout.replace(b"\r\n", b"\n")


def enroll(cases, folder, core_exe, worker_exe):
    receipts, cuts = [], {}
    for seed, layout in cases:
        directory = folder / str(seed)
        directory.mkdir()
        initial = {"seed": seed, "layout": layout}
        receipts.append(initial)
        command = f"NEW_NATIVE_STEERING {2**46 + seed * 2 + (layout == 'north')} {seed} {layout} open nursery-wick"
        try:
            with closing(NativeCore(core_exe, directory)) as core:
                cut = prepare_cut(core, directory, seed, None, initial, command=command)
            if cut is None:
                continue
            planned = directory / "steering.awstate"
            initial.update(json.loads(run(worker_exe, cut, initial["world"], initial["worker_id"], 28_800_000, "steering-plan", planned)))
            if initial["status"] == "ENROLLED":
                initial.update(steering_sha256=digest(planned), steering_bytes=planned.stat().st_size)
                cuts[seed] = (planned, initial["world"], initial["worker_id"])
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            initial.update(status="ERROR", detail=str(error))
        print(f"founding seed {seed}, {layout}: {initial['status']}", file=sys.stderr, flush=True)
    return receipts, cuts


def perform(exe, cut, condition, arm, weights=None, sample_seed=0, horizon=HORIZON):
    args = [*cut, horizon, "steering", condition, arm]
    if weights is not None:
        args.extend((weights, sample_seed))
    elif arm == "probe":
        args.append(sample_seed)
    return json.loads(run(exe, *args))


def reward_to_go(row, time):
    actual = [fact for fact in row["events"] if sum(fact["mass_ug"]) > 0]
    first_collection = next((fact["time_ms"] for fact in actual if fact["kind"] == "FoodCollected"), None)
    first_delivery = next((fact["time_ms"] for fact in actual if fact["kind"] == "FoodDelivered"), None)
    pending_ms = max(0, (first_collection or row["end_ms"]) - time)
    return (int(first_collection is not None and first_collection >= time)
            + int(first_delivery is not None and first_delivery >= time) - min(.48, pending_ms / 1_000_000))


def cue_response(row):
    review = next((value for value in row["reviews"] if value["cue_seen"] and value["cue_direction"] >= 0), None)
    if review is None:
        return None
    result = review["move_committed"] and review["selected"] == review["cue_direction"]
    return {"review_ms": review["time_ms"], "decision_source": review["source"], "toward": result,
            "move_fact": review["move_fact"], "mask": review["legal"], "selected": review["selected"],
            "cue_direction": review["cue_direction"]}


def metrics(row):
    response = cue_response(row)
    return {**{key: row[key] for key in ("collected_ug", "new_source_ug", "delivered_ug", "alive",
                                         "first_collection_ms", "state", "trace")},
            "response": response, "completed_cue": bool(response and response["toward"] and row["new_source_ug"] > 0),
            "first_offered_cue_seen": row["reviews"][0]["cue_seen"] if row["reviews"] else None,
            "reviews": len(row["reviews"]), "backward_steps": sum(item["selected"] == 2 for item in row["reviews"]),
            "rejections": sum(fact["kind"] == "ActionRejected" for fact in row["events"])}


def check_row(row):
    events = {fact["id"]: fact for fact in row["events"]}
    require(list(events) == sorted(events) and len(events) == len(row["events"]), "replay lost event order or identity")
    placed = events[row["cue_fact"]]
    require(placed["kind"] == "FoodPlaced" and placed["time_ms"] == row["cue_ms"]
            and placed["resource"] == row["cue_id"] and placed["mass_ug"] == [600, 300, 12, 0], "missing cue transaction")
    leg = next(fact for fact in row["events"] if fact["source"] == row["shared_leg_action"])
    require(leg["kind"] == "Moved" and leg["start_ms"] == row["begin_ms"] < row["cue_ms"] < leg["time_ms"]
            == row["shared_leg_end_ms"], "cue or shared leg clock is invalid")
    require(not row["reviews"] or leg["time_ms"] < row["reviews"][0]["time_ms"], "review predated shared leg completion")
    for review in row["reviews"]:
        require(review["legal"] & (1 << review["selected"]), "policy chose outside its mask")
        if review["move_committed"]:
            move = events[review["move_fact"]]
            require(move["kind"] == "Moved" and move["source"] == review["action"] and move["time_ms"] > review["time_ms"]
                    and move["from_m"] == review["position_m"] and 0 < dist(move["from_m"], move["position_m"]) <= .015,
                    "policy response is missing its bounded committed movement")
            before, after = move["from_m"], move["position_m"]
            dx, dz = after[0] - before[0], after[2] - before[2]
            absolute = (1 if dx > 0 else 3) if abs(dx) > abs(dz) else (0 if dz > 0 else 2)
            require(absolute == (review["heading"] + review["selected"]) % 4, "recorded move differs from selected edge")
    for fact_kind, column in (("FoodCollected", "collected_ug"), ("FoodDelivered", "delivered_ug")):
        require(sum(sum(fact["mass_ug"]) for fact in events.values() if fact["kind"] == fact_kind) == row[column],
                f"raw mass disagrees with {column}")
    require(sum(sum(fact["mass_ug"]) for fact in events.values()
                if fact["kind"] == "FoodCollected" and fact["resource"] == row["cue_id"]) == row["new_source_ug"],
            "raw debit disagrees with introduced source mass")
    require(row["ledgers_checked"], "world ledgers did not pass")


def write_json(path, data, *, pretty=False):
    path.write_text(json.dumps(data, indent=2 if pretty else None, separators=None if pretty else (",", ":")) + "\n",
                    encoding="utf-8")


def fit(exe, core, folder, output):
    enrollment, cuts = enroll(TRAIN, folder, core, exe)
    require(cuts, "no training case enrolled")
    weights_path = folder / "working.weights"
    weights = run(exe, "steering-policy-init", WEIGHT_SEED)
    require(weights.startswith(MODEL_HEADER), "steering initializer returned another model")
    (output / "initial.weights").write_bytes(weights)
    progress = []
    for update in range(1, UPDATES + 1):
        examples = []
        episode_receipts = []
        weights_path.write_bytes(weights)
        for seed, cut in cuts.items():
            for number, condition in enumerate(CONDITIONS):
                sample_seed = WEIGHT_SEED + update * 1000 + seed * 2 + number
                row = perform(exe, cut, condition, "sample", weights_path, sample_seed)
                check_row(row)
                episode_receipts.append(dict(seed=seed, condition=condition, sample_seed=sample_seed, **metrics(row)))
                rows = [(condition, decision, reward_to_go(row, decision["time_ms"]))
                        for decision in row["reviews"] if decision["legal"].bit_count() > 1]
                examples.append(rows)
        interleaved = [case[index] for index in range(max(map(len, examples))) for case in examples if index < len(case)][:MAX_BATCH]
        require(interleaved, "training produced no meaningful decisions")
        baselines = {condition: mean(value for lane, _, value in interleaved if lane == condition)
                     for condition in set(entry[0] for entry in interleaved)}
        rows = [f"{decision['legal']} {decision['selected']} {score-baselines[condition]:.17g} "
                + " ".join(map(str, decision["features"])) for condition, decision, score in interleaved]
        weights = run(exe, "steering-policy-update", weights_path, data=(str(len(rows)) + "\n" + "\n".join(rows) + "\n").encode())
        progress.append(dict(update=update, episodes=episode_receipts, experiences=len(rows),
                             weight_sha256=sha256(weights).hexdigest()))
        if update == UPDATES // 2:
            (output / "midpoint.weights").write_bytes(weights)
        print(f"training {update}/{UPDATES}: {len(rows)} decisions, {sum(row['completed_cue'] for row in episode_receipts)} cue chains",
              file=sys.stderr, flush=True)
    (output / "final.weights").write_bytes(weights)
    write_json(output / "training.json", dict(phase="DEVELOPMENT", enrollment=enrollment, updates=progress,
               model_seed=WEIGHT_SEED, core_sha256=digest(core), worker_sha256=digest(exe)), pretty=True)


def rank(exe, core, folder, output):
    enrollment, cuts = enroll(TRAIN, folder, core, exe)
    receipts, experiences = [], []
    for seed, cut in cuts.items():
        for condition in ("cue", "mirror"):
            trial = dict(seed=seed, condition=condition, outcomes=[])
            receipts.append(trial)
            try:
                native = perform(exe, cut, condition, "native", horizon=LOCAL_DEADLINE_MS + 5000)
            except ValueError as error:
                trial.update(status="UNAVAILABLE", detail=str(error))
                continue
            check_row(native)
            first = native["reviews"][0] if native["reviews"] else None
            if not first or not any(first["food"]) or first["legal"].bit_count() < 2:
                trial.update(status="NO_LOCAL_TRADEOFF")
                continue
            trial.update(status="COMPLETED", review_ms=first["time_ms"], source=first["source"], legal=first["legal"],
                         cue_m=native["cue_m"], cue_fact=native["cue_fact"])
            group = []
            for direction in range(4):
                if not first["legal"] & (1 << direction):
                    continue
                branch = perform(exe, cut, condition, "probe", sample_seed=direction, horizon=LOCAL_DEADLINE_MS + 5000)
                check_row(branch)
                review = branch["reviews"][0]
                require(all(first[field] == review[field] for field in ("source", "time_ms", "legal", "food"))
                        and review["selected"] == direction, "ranked steps did not branch from one local decision")
                paid = next((fact for fact in branch["events"] if fact["kind"] == "FoodCollected" and
                             0 < fact["time_ms"] - review["time_ms"] <= LOCAL_DEADLINE_MS and sum(fact["mass_ug"]) > 0), None)
                score = 1 + (LOCAL_DEADLINE_MS - (paid["time_ms"] - review["time_ms"])) / 5000 if paid else 0
                group.append((review, score))
                trial["outcomes"].append(dict(direction=direction, move_fact=review["move_fact"],
                    outcome=paid, score=score, state=branch["state"], trace=branch["trace"]))
            baseline = mean(score for _, score in group)
            experiences.extend(f"{step['legal']} {step['selected']} {16*(score-baseline):.17g} "
                               + " ".join(map(str, step["features"])) for step, score in group)
    require(experiences, "no paired steering decisions eligible for ranking")
    data = (str(len(experiences)) + "\n" + "\n".join(experiences) + "\n").encode()
    initial = run(exe, "steering-policy-init", WEIGHT_SEED)
    (output / "initial.weights").write_bytes(initial)
    updates, incoming = [], output / "initial.weights"
    for checkpoint, stamp in (("midpoint", RANK_UPDATES // 2), ("final", RANK_UPDATES)):
        fitted = run(exe, "steering-policy-update", incoming, RANK_UPDATES // 2, data=data)
        incoming = output / f"{checkpoint}.weights"
        incoming.write_bytes(fitted)
        updates.append(dict(update=stamp, experiences=len(experiences), weight_sha256=sha256(fitted).hexdigest()))
    write_json(output / "training.json", dict(phase="PAIRED_LOCAL_ACTION_RANKING", enrollment=enrollment,
               trials=receipts, updates=updates, model_seed=WEIGHT_SEED, core_sha256=digest(core), worker_sha256=digest(exe)),
               pretty=True)


def assess(exe, core, folder, weights, output, *, ranked=False, mirrored=False):
    check = {name: digest(weights / f"{name}.weights") for name in ("initial", "midpoint", "final")}
    frozen = json.loads((weights / "training.json").read_text(encoding="utf-8"))
    midpoint = next(update for update in frozen["updates"] if update["update"] == (RANK_UPDATES if ranked else UPDATES) // 2)
    require(check["final"] == frozen["updates"][-1]["weight_sha256"]
            and check["midpoint"] == midpoint["weight_sha256"]
            and check["initial"] == sha256(run(exe, "steering-policy-init", WEIGHT_SEED)).hexdigest(), "unverified model freeze")
    panel = MIRRORED_BLIND if mirrored else RANKED_BLIND if ranked else BLIND
    enrollment, cuts = enroll(panel, folder, core, exe)
    pairs, summary = [], []
    for seed, cut in cuts.items():
        for condition in CONDITIONS:
            report = dict(seed=seed, layout=dict(panel)[seed], condition=condition, arms={})
            rows = {}
            try:
                for arm in (*ARMS, "unmirrored") if mirrored else ARMS:
                    stage = {"initial": "initial", "mlp": "final", "unmirrored": "final"}.get(arm)
                    mode = "mlp" if stage else arm
                    if ranked and mode != "native":
                        mode = "cue-" + mode
                    if mirrored and arm in ("mlp", "initial"):
                        mode = "reflect-mlp"
                    row = perform(exe, cut, condition, mode, weights / f"{stage}.weights" if stage else None)
                    check_row(row)
                    require(row["echo_exact"] and (row["invalid_atomic"] or not row["reviews"]) if arm == "native"
                            else row["restore_exact"], "authority equivalence failed")
                    if rows:
                        reference = rows["native"]
                        require(all(row[k] == reference[k] for k in ("world", "worker", "begin_ms", "cue_ms", "cue_m",
                                    "shared_leg_action", "shared_leg_end_ms", "initial_sources")), "pair changed the common prefix")
                    if condition == "sham" and row["reviews"]:
                        require(not row["reviews"][0]["cue_seen"], "distant cue entered the first review")
                    rows[arm] = row
                    report["arms"][arm] = metrics(row)
                pairs.append(dict(seed=seed, layout=dict(panel)[seed], condition=condition, arms=rows))
                report["status"] = "COMPLETED"
            except (OSError, ValueError, subprocess.SubprocessError) as error:
                report.update(status="ERROR", detail=str(error))
            summary.append(report)
            paid = {arm: item["new_source_ug"] for arm, item in report["arms"].items()}
            print(f"holdout {seed} {condition}: {report['status']} cue debits {paid}", file=sys.stderr, flush=True)
    write_json(output / "assessment.json", dict(phase="HELD_OUT", mirrored=mirrored, enrollment=enrollment, pairs=summary, weight_sha256=check,
               worker_sha256=digest(exe), core_sha256=digest(core)), pretty=True)
    write_json(output / "steering.json", dict(schema="antworld.native-steering.replay.v1", physics=157, ranked=ranked, mirrored=mirrored,
               enrolled=[{"seed": item["seed"], "layout": item["layout"], "status": item["status"]} for item in enrollment], pairs=pairs))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("fit", "assess", "rank", "rank-assess", "mirror-assess"))
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--weights", type=Path)
    args = parser.parse_args()
    core = args.core.resolve()
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    began = perf_counter()
    with TemporaryDirectory(prefix="native-steering-", dir=ROOT / "out") as temporary:
        folder = Path(temporary)
        if args.phase == "fit":
            fit(worker, core, folder, output)
        elif args.phase == "rank":
            rank(worker, core, folder, output)
        elif args.weights:
            assess(worker, core, folder, args.weights.resolve(), output,
                   ranked=args.phase in ("rank-assess", "mirror-assess"), mirrored=args.phase == "mirror-assess")
        else:
            parser.error("assessment requires the frozen weights directory")
    print(f"{args.phase} completed in {perf_counter() - began:.2f} seconds", file=sys.stderr)


if __name__ == "__main__":
    main()
