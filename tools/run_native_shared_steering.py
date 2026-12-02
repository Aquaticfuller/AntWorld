"""Train and independently assess the Physics 157 shared short-step scorer."""

import argparse
import gzip
from hashlib import sha256
import json
from math import dist, exp, log1p, sqrt
from pathlib import Path
from random import Random
import subprocess
import sys
from tempfile import TemporaryDirectory

from op0.codec import require
from op0.live import ROOT, core_path
from tools.run_native_worker_nest import digest
from tools.run_native_worker_steering import check_row, enroll, perform, write_json


CONDITIONS = ("paired-cue", "paired-mirror", "competition", "paired-steady")
ARMS = ("native", "rule", "initial", "mlp")
TRAIN = tuple((seed, "east" if seed % 2 else "north") for seed in range(51, 59))
BLIND = tuple((seed, "east" if seed % 2 else "north") for seed in range(61, 77))
WEIGHT_SEED = 157061
UPDATES = 256
WIDTH, HIDDEN = 6, 8
INPUT_SCALE, WEIGHT_SCALE = 1024, 4096
HEADER = "antworld-native-shared-steering-weights-v1"
PHASE = "NATIVE_SHARED_STEERING_V1"
SCHEMA = "antworld.native-steering.replay.v1"
PAIR_FIELDS = ("world", "worker", "begin_ms", "end_ms", "start_m", "nest_m", "initial_sources",
               "shared_leg_action", "shared_leg_end_ms", "introduced_sources", "dissipated_nj_begin")
REVIEW_FIELDS = ("time_ms", "source", "heading", "position_m", "legal", "original", "edge_inputs", "sensed", "food")
ERRORS = (OSError, ValueError, subprocess.SubprocessError)


def same_first(a, b):
    require(all(a[key] == b[key] for key in PAIR_FIELDS), "physical prefix or release differed in a paired rollout")
    require(bool(a["reviews"]) == bool(b["reviews"]), "paired first review presence differed")
    if a["reviews"]:
        require(all(a["reviews"][0][key] == b["reviews"][0][key] for key in REVIEW_FIELDS),
                "first local review changed before the paired controller response")


def read_weights(path):
    head, *values = path.read_text(encoding="ascii").split()
    weights = tuple(map(int, values))
    require(head == HEADER and len(weights) == HIDDEN * (WIDTH + 2) and all(abs(w) <= 32768 for w in weights),
            "unexpected shared model format")
    return weights


def training_digest(path):
    return sha256(path.read_text(encoding="utf-8").encode("utf-8")).hexdigest()


def scores(review, weights):
    output = []
    for i, features in enumerate(review["edge_inputs"]):
        if not review["legal"] & (1 << i):
            output.append(None)
            continue
        numerator = 0
        for unit in range(HIDDEN):
            base = (WIDTH + 1) * unit
            activation = weights[base + WIDTH] * INPUT_SCALE + sum(weights[base + j] * x for j, x in enumerate(features))
            numerator += max(activation, 0) * weights[HIDDEN * (WIDTH + 1) + unit]
        output.append(numerator / (INPUT_SCALE * WEIGHT_SCALE ** 2))
    return output


def check_shared_row(row, weights=None):
    check_row(row)
    sources = row["introduced_sources"]
    facts = {fact["id"]: fact for fact in row["events"]}
    require(len(sources) == 2 and sources[0]["id"] == row["cue_id"] and sources[0]["id"] != sources[1]["id"]
            and sources[0]["position_m"] != sources[1]["position_m"], "unmatched or overlapping introduced sources")
    for source in sources:
        fact = facts[source["event"]]
        require(fact["kind"] == "FoodPlaced" and fact["resource"] == source["id"] and
                fact["time_ms"] == source["time_ms"] == row["cue_ms"] and fact["position_m"] == source["position_m"] and
                fact["mass_ug"] == source["mass_ug"] == [600, 300, 12, 0], "release receipt disagrees with raw facts")
    require(row["dissipated_nj_end"] >= row["dissipated_nj_begin"], "negative worker dissipation")
    known = {item["id"] for item in sources + row["initial_sources"]}
    for review in row["reviews"]:
        require(0 < review["legal"] <= 15 and review["legal"] & (1 << review["original"]), "native choice was illegal")
        require(all(resource in known and direction in range(-1, 4) for resource, direction in review["sensed"]),
                "perception cites an unknown resource or bearing")
        require(len(review["edge_inputs"]) == len(review["scores"]) == 4 and all(
            len(edge) == WIDTH and all(0 <= value <= INPUT_SCALE for value in edge)
            for edge in review["edge_inputs"]), "invalid shared input or score fields")
        mode = review["controller"]
        active = mode in ("shared", "tie", "rule")
        require(all((value is not None) == bool(active and review["legal"] & (1 << i))
                    for i, value in enumerate(review["scores"])), "score mask disagrees with controller admission")
        if mode in ("shared", "tie"):
            require(weights is not None and scores(review, weights) == review["scores"],
                    "recorded scores differ from independent integer inference")
        if active:
            maximum = max(value for value in review["scores"] if value is not None)
            best = [i for i, value in enumerate(review["scores"]) if value == maximum]
            choice = review["original"] if mode == "tie" else best[0]
            require(review["selected"] == choice and (mode != "tie" or len(best) > 1)
                    and (mode != "shared" or len(best) == 1), "reported action differs from admitted score or tie")
        elif mode != "probe":
            require(review["selected"] == review["original"], "an inactive policy changed the native choice")
        if mode == "no-food":
            require(not any(review["food"]), "food gate suppressed a sensed legal cue")


def first_event(row, kind, after, window, resources=None):
    return next((fact for fact in row["events"] if fact["kind"] == kind and
                 0 < fact["time_ms"] - after <= window and sum(fact["mass_ug"]) > 0 and
                 (resources is None or fact["resource"] in resources)), None)


def branch_return(row, condition):
    time = row["reviews"][0]["time_ms"]
    sources = [source["id"] for source in row["introduced_sources"]]
    goal = sources if condition == "competition" else sources[:1]
    pickup = first_event(row, "FoodCollected", time, 45000)
    local = first_event(row, "FoodCollected", time, 45000, goal)
    depot = first_event(row, "FoodDelivered", time, 120000)
    value = float(local is not None)
    for receipt, limit in ((pickup, 45000), (depot, 120000)):
        if receipt:
            value += 1 + .4 * (1 - (receipt["time_ms"] - time) / limit)
    return dict(return_value=value, pickup=pickup, introduced_pickup=local, depot=depot)


class Trainer:
    """Optimize a scalar scorer on paired native action outcomes."""

    def __init__(self):
        rng = Random(WEIGHT_SEED)
        self.weights = []
        for _ in range(HIDDEN):
            self.weights.extend(rng.uniform(-.65, .65) for _ in range(WIDTH))
            self.weights.append(rng.uniform(-.04, .12))
        self.weights.extend(rng.uniform(-.5, .5) for _ in range(HIDDEN))
        self.momentum = [0.0] * len(self.weights)
        self.variance = self.momentum.copy()

    def predict(self, features):
        values = [item / INPUT_SCALE for item in features] + [1.0]
        offset = (WIDTH + 1) * HIDDEN
        gradient = [0.0] * len(self.weights)
        score = 0.0
        for unit in range(HIDDEN):
            base = unit * (WIDTH + 1)
            activation = sum(self.weights[base + j] * item for j, item in enumerate(values))
            if activation > 0:
                output = self.weights[offset + unit]
                score += activation * output
                gradient[offset + unit] = activation
                for j, item in enumerate(values):
                    gradient[base + j] = output * item
        return score, gradient

    def batch(self, comparisons, step=None):
        total = sum(item[2] for item in comparisons)
        gradient = [0.0] * len(self.weights)
        objective = 0.0
        for win, loss, weight in comparisons:
            high, d_high = self.predict(win)
            low, d_low = self.predict(loss)
            gap = max(-100, min(100, high - low))
            objective += weight * log1p(exp(-gap))
            if step is not None:
                factor = -weight / (1 + exp(gap))
                for j, (dh, dl) in enumerate(zip(d_high, d_low, strict=True)):
                    gradient[j] += factor * (dh - dl)
        if step is not None:
            for j, weight in enumerate(self.weights):
                derivative = gradient[j] / total + .0002 * weight
                self.momentum[j] = .9 * self.momentum[j] + .1 * derivative
                self.variance[j] = .999 * self.variance[j] + .001 * derivative ** 2
                change = .012 * (self.momentum[j] / (1 - .9 ** step)) / (sqrt(self.variance[j] / (1 - .999 ** step)) + 1e-8)
                self.weights[j] = max(-8, min(8, weight - change))
        return objective / total

    def freeze(self, path, comparisons):
        integers = [round(value * WEIGHT_SCALE) for value in self.weights]
        path.write_bytes((HEADER + "\n" + " ".join(map(str, integers)) + "\n").encode("ascii"))
        return {"sha256": digest(path), "loss": self.batch(comparisons)}


def train(core, worker, folder, output):
    enrollment, cuts = enroll(TRAIN, folder, core, worker)
    trials, comparisons = [], []
    for seed, _ in TRAIN:
        for condition in CONDITIONS[:3]:
            trial = dict(seed=seed, condition=condition, status="NOT_ENROLLED", branches=[])
            trials.append(trial)
            if seed not in cuts:
                continue
            try:
                reference = perform(worker, cuts[seed], condition, "native", horizon=125000)
                check_shared_row(reference)
                first = reference["reviews"][0] if reference["reviews"] else None
                if not first or not any(first["food"]) or first["legal"].bit_count() < 2:
                    trial.update(status="NO_LOCAL_TRADEOFF")
                    continue
                trial.update(review=first, introduced_sources=reference["introduced_sources"])
                for direction in range(4):
                    if not first["legal"] & (1 << direction):
                        continue
                    row = perform(worker, cuts[seed], condition, "probe", sample_seed=direction, horizon=125000)
                    check_shared_row(row)
                    same_first(reference, row)
                    chosen = row["reviews"][0]
                    require(chosen["selected"] == direction, "the probe did not apply the nominated direction")
                    trial["branches"].append(dict(direction=direction, action=chosen["action"], moved=chosen["move_fact"],
                                                  state=row["state"], trace=row["trace"], **branch_return(row, condition)))
                for win in trial["branches"]:
                    for loss in trial["branches"]:
                        difference = win["return_value"] - loss["return_value"]
                        if difference > 1e-9:
                            comparisons.append((first["edge_inputs"][win["direction"]],
                                                first["edge_inputs"][loss["direction"]], difference))
                trial.update(status="COMPLETED")
            except ERRORS as error:
                trial.update(status="ERROR", detail=str(error))
    result = dict(phase=PHASE, enrollment=enrollment, trials=trials, comparisons=len(comparisons),
                  model_seed=WEIGHT_SEED, core_sha256=digest(core), worker_sha256=digest(worker), checkpoints={})
    require(comparisons, "no native paired action returns for training")
    trainer = Trainer()
    checkpoints = {0: "initial", UPDATES // 2: "midpoint", UPDATES: "final"}
    for step in range(UPDATES + 1):
        if step:
            trainer.batch(comparisons, step)
        if step in checkpoints:
            name = checkpoints[step]
            result["checkpoints"][name] = dict(update=step, **trainer.freeze(output / f"{name}.weights", comparisons))
    write_json(output / "training.json", result, pretty=True)
    print(f"{len(comparisons)} weighted comparisons; loss {result['checkpoints']['initial']['loss']:.4f} to "
          f"{result['checkpoints']['final']['loss']:.4f}")


def exposure(row, condition):
    if not row["reviews"]:
        return "NO_REVIEW"
    first = row["reviews"][0]
    cues = dict(first["sensed"])
    bearings = [cues.get(item["id"]) for item in row["introduced_sources"]]
    if condition == "paired-steady":
        return "steady" if all(item is None for item in bearings) else "UNEXPECTED_STOCK_EXPOSURE"
    if condition == "competition":
        return "competition" if set(bearings) == {1, 3} else "NO_OPPOSITE_BEARINGS"
    return {1: "right", 3: "left"}.get(bearings[0], "NO_LATERAL_BEARING")


def metrics(row, group):
    collected = [fact for fact in row["events"] if fact["kind"] == "FoodCollected" and sum(fact["mass_ug"])]
    delivered = [fact for fact in row["events"] if fact["kind"] == "FoodDelivered" and sum(fact["mass_ug"])]
    credits = [fact for fact in row["events"] if fact["kind"] == "CargoIngested" and sum(fact["mass_ug"])]
    moves = [fact for fact in row["events"] if fact["kind"] == "Moved"]
    first = row["reviews"][0] if row["reviews"] else None
    offered = row["introduced_sources"] if group == "competition" else row["introduced_sources"][:1]
    sources = {item["id"] for item in offered}
    eligible = group in ("left", "right", "steady", "competition")
    target_pickup, decision_latency = None, None
    toward = False
    if first:
        toward = first["move_committed"] and any(
            resource in sources and first["selected"] == bearing for resource, bearing in first["sensed"])
        target_pickup = first_event(row, "FoodCollected", first["time_ms"], 45000, sources)
        if first["move_committed"]:
            decision_latency = next(fact["time_ms"] for fact in moves if fact["id"] == first["move_fact"]) - first["time_ms"]
    if group == "steady":
        success = bool(collected and delivered)
    else:
        success = eligible and toward and target_pickup is not None and (
            group != "competition" or any(fact["time_ms"] > target_pickup["time_ms"] for fact in delivered))
    return dict(success=bool(success), toward=bool(toward), decision_latency_ms=decision_latency,
                pickup_ms=collected[0]["time_ms"] - row["cue_ms"] if collected else None,
                local_pickup_ms=target_pickup["time_ms"] - row["cue_ms"] if target_pickup else None,
                depot_ms=delivered[0]["time_ms"] - row["cue_ms"] if delivered else None,
                moves=len(moves), reversals=sum(a["from_m"] == b["position_m"] and a["position_m"] == b["from_m"]
                                               for a, b in zip(moves, moves[1:])),
                distance_mm=round(1000 * sum(dist(fact["from_m"], fact["position_m"]) for fact in moves), 8),
                travel_ms=sum(fact["time_ms"] - fact["start_ms"] for fact in moves if "start_ms" in fact),
                dissipated_nj=row["dissipated_nj_end"] - row["dissipated_nj_begin"],
                collected_ug=row["collected_ug"], introduced_ug=sum(sum(fact["mass_ug"]) for fact in collected
                    if fact["resource"] in {item["id"] for item in row["introduced_sources"]}),
                ingested_ug=sum(sum(fact["mass_ug"]) for fact in credits), delivered_ug=row["delivered_ug"],
                alive=row["alive"], rejections=sum(fact["kind"] == "ActionRejected" for fact in row["events"]),
                state=row["state"], trace=row["trace"])


def wilson(success, count):
    rate, z = success / count, 1.959963985
    denominator = 1 + z * z / count
    centre = rate + z * z / (2 * count)
    error = z * sqrt(rate * (1 - rate) / count + z * z / (4 * count ** 2))
    return [round((centre - error) / denominator, 4), round((centre + error) / denominator, 4)]


def decision(enrollment, trials):
    admitted = {layout: sum(item["layout"] == layout and item["status"] == "ENROLLED" for item in enrollment)
                for layout in ("east", "north")}
    gate = sum(admitted.values()) >= 12 and min(admitted.values()) >= 5
    complete = all(item["status"] == "COMPLETED" or item["status"] == "NOT_ENROLLED" for item in trials)
    results = {}
    for group, minimum in (("left", 10), ("right", 10), ("competition", 12), ("steady", 12)):
        eligible = [item for item in trials if item["status"] == "COMPLETED" and item["exposure"] == group]
        count = len(eligible)
        done = {arm: sum(item["arms"][arm]["success"] for item in eligible) for arm in ARMS}
        wins = sum(item["arms"]["mlp"]["success"] and not item["arms"]["rule"]["success"] for item in eligible)
        losses = sum(item["arms"]["rule"]["success"] and not item["arms"]["mlp"]["success"] for item in eligible)
        passed = count >= minimum and done["mlp"] * 10 >= count * 9 and done["mlp"] >= done["rule"] - 1
        independent = len({item["seed"] for item in eligible})
        results[group] = dict(eligible=count, independent_worlds=independent, passed=passed, successes=done, wins=wins,
                              losses=losses, mlp_wilson95=wilson(done["mlp"], count) if independent == count and count else None)
        gate = gate and passed
    return dict(enrolled=admitted, fully_checked=complete, groups=results, decision="GO" if gate and complete else "NO_GO")


def assess(core, worker, folder, output, frozen):
    training_path = frozen / "training.json"
    training = json.loads(training_path.read_text(encoding="utf-8"))
    require(training["phase"] == PHASE and training["comparisons"] > 0 and
            training["checkpoints"]["final"]["update"] == UPDATES, "invalid training receipt")
    models = {}
    for name, item in training["checkpoints"].items():
        path = frozen / f"{name}.weights"
        require(digest(path) == item["sha256"], "frozen weights changed")
        models[name] = read_weights(path)
    enrollment, cuts = enroll(BLIND, folder, core, worker)
    trials, pairs = [], []
    for seed, layout in BLIND:
        for condition in CONDITIONS:
            receipt = dict(seed=seed, layout=layout, condition=condition, status="NOT_ENROLLED", arms={})
            trials.append(receipt)
            if seed not in cuts:
                continue
            rows = {}
            try:
                for arm in ARMS:
                    stage = {"initial": "initial", "mlp": "final"}.get(arm)
                    mode = "shared-mlp" if stage else "cue-rule" if arm == "rule" else "native"
                    row = perform(worker, cuts[seed], condition, mode, frozen / f"{stage}.weights" if stage else None)
                    check_shared_row(row, models.get(stage))
                    rows[arm] = row
                    if arm == "native":
                        require(row["echo_exact"] and (row["invalid_atomic"] or not row["reviews"]),
                                "passive echo or rejected direction was not atomic")
                        receipt["exposure"] = exposure(row, condition)
                    else:
                        same_first(rows["native"], row)
                        require(row["restore_exact"], "segmented compact restore changed a controlled trajectory")
                    receipt["arms"][arm] = metrics(row, receipt["exposure"])
                receipt.update(status="COMPLETED")
            except ERRORS as error:
                receipt.update(status="ERROR", detail=str(error))
            if rows:
                pairs.append(dict(seed=seed, layout=layout, condition=condition, status=receipt["status"], arms=rows))
        print(f"paired seed {seed}: " + ", ".join(f"{item['condition']} {item['status']}" for item in trials[-4:]),
              file=sys.stderr, flush=True)
    verdict = decision(enrollment, trials)
    result = dict(phase=PHASE, enrollment=enrollment, trials=trials, gate=verdict, training_sha256=training_digest(training_path),
                  weight_sha256={name: item["sha256"] for name, item in training["checkpoints"].items()},
                  core_sha256=digest(core), worker_sha256=digest(worker))
    replay = dict(schema=SCHEMA, physics=157, shared=True, pairs=pairs)
    with (output / "steering-shared.json.gz").open("wb") as raw:
        with gzip.GzipFile(fileobj=raw, mode="wb", filename="", mtime=0) as packed:
            packed.write(json.dumps(replay, separators=(",", ":")).encode("utf-8"))
    result["replay_sha256"] = digest(output / "steering-shared.json.gz")
    write_json(output / "assessment.json", result, pretty=True)
    print(json.dumps(verdict, indent=2))


def diagnose(core, worker, folder, output, panel):
    """Probe each first legal edge after the frozen assessment, without refitting."""
    summary_path = panel / "assessment.json"
    summary = json.loads(summary_path.read_text(encoding="utf-8"))
    replay_path = panel / "steering-shared.json.gz"
    require(summary["replay_sha256"] == digest(replay_path), "diagnosis requires the original blind replay")
    with gzip.open(replay_path, "rt", encoding="utf-8") as stream:
        data = json.load(stream)
    competition = [item for item in summary["trials"] if item.get("exposure") == "competition" and item["status"] == "COMPLETED"]
    control = next(item for item in competition if item["arms"]["native"]["success"])
    cases = [control] + [item for item in competition if not any(item["arms"][arm]["success"] for arm in ("native", "rule", "mlp"))]
    cases.extend(item for item in summary["trials"] if item.get("exposure") in ("left", "right")
                 and item["status"] == "COMPLETED" and item["arms"]["rule"]["success"] and not item["arms"]["mlp"]["success"])
    pairs = {(item["seed"], item["condition"]): item for item in data["pairs"]}
    registered = sorted({(item["seed"], item["layout"]) for item in cases})
    enrollment, cuts = enroll(registered, folder, core, worker)
    old_cuts = {item["seed"]: item for item in summary["enrollment"]}
    for item in enrollment:
        require(item["steering_sha256"] == old_cuts[item["seed"]]["steering_sha256"], "repeat cut differs from the blind cut")
    trials = []
    for item in cases:
        seed, condition = item["seed"], item["condition"]
        pair = pairs[seed, condition]
        native = pair["arms"]["native"]
        trial = dict(seed=seed, condition=condition, exposure=item["exposure"], branches=[],
                     first_reviews={arm: row["reviews"][0] for arm, row in pair["arms"].items()})
        for step in range(4):
            if not native["reviews"][0]["legal"] & (1 << step):
                continue
            row = perform(worker, cuts[seed], condition, "probe", sample_seed=step)
            check_shared_row(row)
            same_first(native, row)
            require(row["reviews"][0]["selected"] == step, "diagnostic action did not execute from the matched review")
            trial["branches"].append(dict(direction=step, action=row["reviews"][0]["action"], move=row["reviews"][0]["move_fact"],
                                          metrics=metrics(row, item["exposure"]), transactions=[fact for fact in row["events"]
                                              if fact["kind"] in ("FoodCollected", "CargoIngested", "FoodDelivered")]))
        trials.append(trial)
    write_json(output / "diagnosis.json", dict(phase="POST_ASSESSMENT_FIRST_EDGE_PROBES", replay_sha256=digest(replay_path),
               core_sha256=digest(core), worker_sha256=digest(worker), trials=trials), pretty=True)
    print(f"Completed {sum(len(item['branches']) for item in trials)} first-edge diagnostic branches across {len(trials)} paired cuts")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("train", "assess", "diagnose"))
    parser.add_argument("--core", default=core_path(), type=Path)
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--weights", type=Path)
    parser.add_argument("--panel", type=Path, help="Completed blind panel directory for a diagnostic rewind")
    args = parser.parse_args()
    core = args.core.resolve()
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve()
    output = args.output.resolve()
    require(args.phase != "assess" or args.weights, "assessment requires the frozen training directory")
    require(args.phase != "diagnose" or args.panel, "diagnosis requires the completed blind panel")
    output.mkdir(parents=True, exist_ok=False)
    scratch = ROOT / "out"
    scratch.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=scratch, prefix="native-shared-steering-") as temporary:
        if args.phase == "train":
            train(core, worker, Path(temporary), output)
        elif args.phase == "assess":
            assess(core, worker, Path(temporary), output, args.weights.resolve())
        else:
            diagnose(core, worker, Path(temporary), output, args.panel.resolve())


if __name__ == "__main__":
    main()
