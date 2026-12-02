"""Check the native short-step evidence against its independent weight and event receipts."""

import argparse
import gzip
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from op0.codec import require
from op0.live import ROOT
from tools.run_native_worker_nest import digest
from tools.run_native_worker_steering import enroll, perform
from tools.run_native_shared_steering import (
    ARMS, BLIND, CONDITIONS, PHASE, SCHEMA, TRAIN, check_shared_row, decision, exposure, metrics, read_weights,
    same_first, training_digest,
)


EVIDENCE = ROOT / "research/neural_worker/native_nest"
MODELS = EVIDENCE / "steering_evidence/shared"
REPLAY = EVIDENCE / "viewer/steering-shared.json.gz"


def verify_diagnosis(replay):
    probe = json.loads((MODELS / "diagnosis.json").read_text(encoding="utf-8"))
    require(probe["phase"] == "POST_ASSESSMENT_FIRST_EDGE_PROBES"
            and probe["replay_sha256"] == digest(REPLAY), "diagnostic rewind used a different panel")
    pairs = {(pair["seed"], pair["condition"]): pair for pair in replay["pairs"]}
    for trial in probe["trials"]:
        pair = pairs[trial["seed"], trial["condition"]]
        first = {arm: row["reviews"][0] for arm, row in pair["arms"].items()}
        require(first == trial["first_reviews"] and exposure(pair["arms"]["native"], trial["condition"]) == trial["exposure"],
                "diagnostic selection history differs from the blind witness")
        require([branch["direction"] for branch in trial["branches"]] ==
                [i for i in range(4) if first["native"]["legal"] & (1 << i)], "missing legal first-edge probe")
        for branch in trial["branches"]:
            events = branch["transactions"]
            ids = [fact["id"] for fact in events]
            require(ids == sorted(set(ids)), "diagnostic transaction identity is duplicated or out of order")
            for kind, key in (("FoodCollected", "collected_ug"), ("FoodDelivered", "delivered_ug"), ("CargoIngested", "ingested_ug")):
                require(sum(sum(fact["mass_ug"]) for fact in events if fact["kind"] == kind) == branch["metrics"][key],
                        "diagnostic mass differs from raw transactions")


def verify():
    training = json.loads((MODELS / "training.json").read_text(encoding="utf-8"))
    summary = json.loads((MODELS / "assessment.json").read_text(encoding="utf-8"))
    with gzip.open(REPLAY, "rt", encoding="utf-8") as stream:
        replay = json.load(stream)
    require(summary["training_sha256"] == training_digest(MODELS / "training.json")
            and summary["replay_sha256"] == digest(REPLAY), "training or replay evidence identity differs")
    require(replay["schema"] == SCHEMA and replay["physics"] == 157 and replay["shared"]
            and training["phase"] == summary["phase"] == PHASE, "invalid shared study identity")
    for record, manifest in ((training, TRAIN), (summary, BLIND)):
        require([(item["seed"], item["layout"]) for item in record["enrollment"]] == list(manifest),
                "the frozen independent world roster changed")
    require([(item["seed"], item["condition"]) for item in summary["trials"]] ==
            [(seed, condition) for seed, _ in BLIND for condition in CONDITIONS], "an assigned trial was omitted")
    models = {}
    for name in ("initial", "midpoint", "final"):
        path = MODELS / f"{name}.weights"
        require(summary["weight_sha256"][name] == training["checkpoints"][name]["sha256"] == digest(path),
                "model freeze differs from the published bytes")
        models[name] = read_weights(path)
    receipts = {(case["seed"], case["condition"]): case for case in summary["trials"] if case["status"] == "COMPLETED"}
    for pair in replay["pairs"]:
        if pair["status"] != "COMPLETED":
            continue
        case = receipts.pop((pair["seed"], pair["condition"]))
        require(set(pair["arms"]) == set(ARMS), "missing paired arm")
        native = pair["arms"]["native"]
        require(native["echo_exact"] and (native["invalid_atomic"] or not native["reviews"]), "unverified native arm")
        group = exposure(native, pair["condition"])
        require(group == case["exposure"], "local exposure differs from raw first review")
        for arm, row in pair["arms"].items():
            check_shared_row(row, models.get({"initial": "initial", "mlp": "final"}.get(arm)))
            same_first(native, row)
            require(arm == "native" or row["restore_exact"], "missing compact continuation proof")
            require(metrics(row, group) == case["arms"][arm], "recomputed endpoint differs from the paired receipt")
    require(not receipts, "a complete trial has no replay")
    require(decision(summary["enrollment"], summary["trials"]) == summary["gate"], "gate differs from the recomputed trial outcomes")
    verify_diagnosis(replay)
    print(f"Shared steering evidence independently checked: {summary['gate']['decision']}")


def smoke(core, worker):
    scratch = ROOT / "out"
    scratch.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=scratch, prefix="shared-steering-smoke-") as directory:
        _, cuts = enroll(((69, "east"),), Path(directory), core, worker)
        require(69 in cuts, "representative two-source witness did not enroll")
        path = MODELS / "final.weights"
        weights = read_weights(path)
        for condition in ("paired-cue", "competition", "paired-steady"):
            native = perform(worker, cuts[69], condition, "native")
            also = perform(worker, cuts[69], condition, "shared-mlp", path)
            check_shared_row(native)
            check_shared_row(also, weights)
            same_first(native, also)
            require(native["echo_exact"] and native["invalid_atomic"] and also["restore_exact"],
                    "fresh replay differs across an authority or restore boundary")
            require(exposure(native, condition) == {"paired-cue": "left", "competition": "competition",
                                                      "paired-steady": "steady"}[condition],
                    "fresh witness did not present the specified local cues")
    print("Fresh Physics 157 witness verified for three exposure conditions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path)
    parser.add_argument("--worker", type=Path)
    args = parser.parse_args()
    verify()
    if args.core:
        core = args.core.resolve()
        worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve()
        smoke(core, worker)


if __name__ == "__main__":
    main()
