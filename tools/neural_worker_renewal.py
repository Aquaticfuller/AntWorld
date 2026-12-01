"""Run and verify the paired worker hydration and return-to-care assay."""

import argparse
import csv
import json
import platform
import subprocess
import time
from pathlib import Path

from .neural_worker_navigation import ROOT, digest, require, write_json


DEFAULT = ROOT / "research" / "neural_worker" / "renewal" / "evidence"
ROUNDS = 6000
EPISODES_PER_ROUND = 32
FITS = ("old", "new")


def git_value(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def train(binary, target, reward, compiler):
    folder = target / reward
    folder.mkdir(parents=True)
    checkpoints = folder / "checkpoints"
    log = folder / "training.csv"
    code = git_value("rev-parse", "HEAD")
    started = time.perf_counter()
    with log.open("wb") as stream:
        subprocess.run([str(binary), "renewal-train", str(checkpoints), reward, str(ROUNDS)],
                       stdout=stream, check=True, cwd=ROOT)
    elapsed = time.perf_counter() - started
    with log.open(encoding="ascii", newline="") as stream:
        rows = list(csv.DictReader(stream))
    require([int(row["update"]) for row in rows] == list(range(1, ROUNDS+1)), "Incomplete training log")
    require(all(int(row["episodes"]) == EPISODES_PER_ROUND for row in rows), "Incomplete training batch")
    record = {"reward": reward, "code": code, "binary_sha256": digest(binary), "compiler": compiler,
              "platform": platform.platform(), "log_sha256": digest(log), "rounds": ROUNDS,
              "episodes": ROUNDS*EPISODES_PER_ROUND, "decisions": sum(int(row["decisions"]) for row in rows),
              "seed": 614297, "rule_guidance": False, "wall_seconds": round(elapsed, 3),
              "checkpoints": {str(at): digest(checkpoints / f"{at}.weights") for at in range(0, ROUNDS+1, 500)}}
    write_json(folder / "training.json", record)
    print(json.dumps(record), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("train",))
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--target", type=Path, required=True)
    parser.add_argument("--reward", choices=FITS, required=True)
    parser.add_argument("--compiler", default="recorded local compiler")
    args = parser.parse_args()
    train(args.binary.resolve(), args.target.resolve(), args.reward, args.compiler)


if __name__ == "__main__":
    main()
