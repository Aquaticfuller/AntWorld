"""Publish a small interactive replay from two executions of the same native cut."""

import argparse
from contextlib import closing
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from op0 import DAY
from op0.codec import checkpoint, require
from op0.live import ROOT, NativeCore
from tools.run_native_worker_nest import digest
from tools.run_native_worker_opportunities import RenewalCase, prepare_renewal_cut
from tools.run_native_worker_nursery import WickCase


CASES = {"east": (RenewalCase(1, "east", "barrier"), 0, 8),
         "north": (RenewalCase(2, "north", "open"), 13 * DAY, 96),
         "cycle": (WickCase(11, "east", "open", "nursery-wick"), 0, 144)}
VIEWER = ROOT / "research/neural_worker/native_nest/viewer"


def link_cycle(replay):
    proof = json.loads((VIEWER.parent / "renewal_nursery_east_11_onset.json").read_bytes())["cases"][0]
    result = proof["result"]
    require(proof["snapshot_sha256"] == replay["snapshot_sha256"]
            and all(replay[k] == result[k] for k in ("world", "worker", "begin_ms", "end_ms"))
            and all(arm[k] == result[name][k] for name, arm in replay["arms"].items() for k in ("state", "trace")),
            "Repeated care playback differs from the independently evaluated scenario")
    native = result["native"]
    first, second = native["recovery_examples"][:2]
    meal = next(row for row in native["brood_examples"] if first["reconciled_ms"] < row["time_ms"] < second["time_ms"])
    links = dict(firstRecovery=first["uptake"], feedAfterRecovery=meal["fact"], secondRecovery=second["uptake"])
    require(set(links.values()) <= {row["id"] for row in replay["arms"]["native"]["events"]},
            "Repeated care playback omits a measured cycle event")
    replay["cycle_facts"] = links


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, required=True)
    parser.add_argument("--worker", type=Path, required=True)
    parser.add_argument("--case", choices=CASES, required=True)
    parser.add_argument("--cut-folder", type=Path, help="Reuse a matching prepared snapshot and receipt under out/")
    args = parser.parse_args()
    scenario, warmup, hours = CASES[args.case]
    core, worker = args.core.resolve(strict=True), args.worker.resolve(strict=True)
    out = (ROOT / "out").resolve()
    require(out.is_relative_to(ROOT), "Visual scratch must be inside the repository")
    out.mkdir(exist_ok=True)
    with TemporaryDirectory(prefix="renewal-view-", dir=out) as folder_name:
        folder = Path(folder_name)
        if args.cut_folder is not None:
            prepared = args.cut_folder.resolve(strict=True)
            require(prepared.is_relative_to(out), "Prepared snapshot must lie under out/")
            receipt = json.loads((prepared / "receipt.json").read_bytes())
            cut = prepared / "00000000000000000000000000000000.awstate"
        else:
            receipt = {}
            with closing(NativeCore(core, folder)) as host:
                cut = prepare_renewal_cut(host, folder, scenario, receipt, warmup_ms=warmup)
        require(cut and receipt.get("founding_command") == scenario.command and receipt.get("warmup_ms") == warmup
                and digest(cut) == receipt["snapshot_sha256"], "Unable to identify the declared natural worker cut")
        state = checkpoint(cut.read_bytes())
        require(state["physics"] == 157 and state["world"] == receipt["world"] and state["seed"] == scenario.seed,
                "Expected the declared Physics 157 input")
        span = hours * (DAY // 24)
        process = subprocess.run([str(worker), str(cut), receipt["world"], receipt["worker_id"], str(span), "renewal-view"],
                                 cwd=folder, capture_output=True, timeout=600)
        require(process.returncode == 0, process.stderr.decode("utf-8", errors="replace")[-2048:])
        require(len(process.stdout) < 8 * 1024 * 1024, "Interactive recording exceeds its playback budget")
        replay = json.loads(process.stdout)
        require(replay["schema"] == "antworld.native-renewal.replay.v1" and replay["world"] == receipt["world"]
                and str(replay["worker"]) == receipt["worker_id"] and replay["begin_ms"] == receipt["cut_time_ms"]
                and replay["end_ms"] == replay["begin_ms"] + span and digest(cut) == receipt["snapshot_sha256"]
                and all(arm["ledgers_checked"] for arm in replay["arms"].values()), "Replay identity or budget differs")
        replay.update(physics=state["physics"], seed=scenario.seed, layout=scenario.layout, water_access=scenario.water,
                      snapshot_sha256=receipt["snapshot_sha256"], core_sha256=digest(core), worker_sha256=digest(worker))
        if args.case == "cycle":
            link_cycle(replay)
        recorded = (json.dumps(replay, ensure_ascii=True, separators=(",", ":"), allow_nan=False) + "\n").encode("ascii")
        target = VIEWER / f"{args.case}.json"
        target.write_bytes(recorded)
        print(f"{target.name} {len(recorded)} bytes SHA-256 {digest(target)}")


if __name__ == "__main__":
    main()
