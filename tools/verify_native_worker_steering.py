"""Recompute the archived native steering metrics and pair integrity."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from op0.codec import require
from tools.run_native_worker_nest import digest
from tools.run_native_worker_steering import check_row, enroll, metrics, perform


REPOSITORY = Path(__file__).resolve().parents[1]
ROOT = REPOSITORY / "research/neural_worker/native_nest"


def verify(name, receipt, replay, models):
    summary = json.loads(receipt.read_text(encoding="utf-8"))
    data = json.loads(replay.read_text(encoding="utf-8"))
    require(data["schema"] == "antworld.native-steering.replay.v1" and data["physics"] == 157,
            "unexpected steering trace schema")
    registered = {item["seed"] for item in summary["enrollment"]}
    require(len(registered) == 4 and len(summary["enrollment"]) == 4, "lost registered case")
    scored = {(row["seed"], row["condition"]): row for row in summary["pairs"] if row["status"] == "COMPLETED"}
    require(len(scored) == len(data["pairs"]), "replay differs from complete case count")
    require(all(digest(models / f"{stage}.weights") == identity for stage, identity in summary["weight_sha256"].items()),
            "weight identity differs")
    successes = {}
    for pair in data["pairs"]:
        baseline = pair["arms"]["native"]
        receipt = scored.pop((pair["seed"], pair["condition"]))
        require(pair["seed"] in registered and baseline["echo_exact"], "world admission or passive echo missing")
        for arm, row in pair["arms"].items():
            check_row(row)
            require(all(row[key] == baseline[key] for key in (
                "world", "worker", "begin_ms", "cue_ms", "cue_m", "shared_leg_action", "shared_leg_end_ms", "initial_sources"
            )), "arm diverges before the released cue")
            require((row["invalid_atomic"] or not row["reviews"]) if arm == "native" else row["restore_exact"],
                    "missing rollback or compact recovery proof")
            computed = metrics(row)
            require(computed == receipt["arms"][arm], "raw event or review result differs from assessment")
            if pair["condition"] == "sham" and row["reviews"]:
                require(not row["reviews"][0]["cue_seen"], "distant stimulus was sampled prematurely")
            if pair["condition"] == "cue":
                successes[arm] = successes.get(arm, 0) + computed["completed_cue"]
    require(not scored, "scored pairs have no raw witness")
    print(f"{name}, {len(registered)} registered worlds: {successes}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, help="Exercise a fresh native cut with this live executable")
    parser.add_argument("--worker", type=Path, help="Override the compiled worker runner for the live check")
    args = parser.parse_args()
    evidence = ROOT / "steering_evidence"
    for name, receipt, replay, weights in (
        ("First trial", evidence / "assessment.json", "steering-first.json", evidence),
        ("Paired credit", evidence / "ranked/assessment.json", "steering-ranked.json", evidence / "ranked"),
        ("Reflection", evidence / "mirror/assessment.json", "steering.json", evidence / "ranked"),
    ):
        verify(name, receipt, ROOT / "viewer" / replay, weights)
    if args.core:
        core = args.core.resolve()
        worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve()
        scratch = REPOSITORY / "out"
        scratch.mkdir(exist_ok=True)
        with TemporaryDirectory(prefix="native-steering-smoke-", dir=scratch) as directory:
            _, cuts = enroll(((32, "north"),), Path(directory), core, worker)
            require(32 in cuts, "known live steering witness did not enroll")
            for condition in ("cue", "sham"):
                rows = [
                    perform(worker, cuts[32], condition, "native"),
                    perform(worker, cuts[32], condition, "cue-rule"),
                    perform(worker, cuts[32], condition, "cue-mlp", evidence / "ranked/final.weights"),
                ]
                for row in rows:
                    check_row(row)
                    require(row["reviews"] and row["reviews"][0]["cue_seen"] == (condition == "cue"),
                            "wrong first local exposure on the fresh native cut")
                require(rows[0]["echo_exact"] and rows[0]["invalid_atomic"]
                        and all(row["restore_exact"] for row in rows[1:]), "fresh native steering integrity failed")
        print("Fresh native steering witness passed both placements")


if __name__ == "__main__":
    main()
