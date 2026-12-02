"""Probe native overlap between a finite nursery wick and local larval care."""

import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import sys

from op0 import DAY
from op0.codec import require
from op0.live import ROOT, core_path
from tools.run_native_worker_nest import digest
from tools.run_native_worker_opportunities import RenewalCase
from tools.run_native_worker_renewal import run_case


WICKS = {
    "laying-wick": (0, (-0.001, -0.004, 0.0)),
    "nursery-wick": (1, (-0.005, -0.004, 0.0)),
    "eclosion-wick": (1024, (0.001, -0.004, -0.005)),
}


@dataclass(frozen=True)
class WickCase(RenewalCase):
    wick: str

    @property
    def command(self):
        layout = ("east", "north").index(self.layout)
        access = ("open", "barrier").index(self.water)
        placement, _ = WICKS[self.wick]
        identity = (1 << 45) + (1 << 16) + self.seed * 8 + layout * 4 + access * 2 + placement
        return f"NEW_NATIVE_RENEWAL {identity} {self.seed} {self.layout} {self.water} {self.wick}"


CASES = {
    "east-nursery": WickCase(3, "east", "open", "nursery-wick"),
    "north-nursery": WickCase(4, "north", "open", "nursery-wick"),
    "east-surface-barrier": WickCase(3, "east", "barrier", "nursery-wick"),
    "north-surface-barrier": WickCase(4, "north", "barrier", "nursery-wick"),
    "east-laying-control": WickCase(3, "east", "open", "laying-wick"),
    "north-laying-control": WickCase(4, "north", "open", "laying-wick"),
    # Screened at the first natural eclosion, before observing any response.
    "east-low-water": WickCase(11, "east", "open", "nursery-wick"),
    "north-low-water": WickCase(12, "north", "open", "nursery-wick"),
    "east-low-water-laying": WickCase(11, "east", "open", "laying-wick"),
    "north-low-water-laying": WickCase(12, "north", "open", "laying-wick"),
    "east-eclosion-wick": WickCase(11, "east", "open", "eclosion-wick"),
    "north-eclosion-wick": WickCase(12, "north", "open", "eclosion-wick"),
}

WINDOWS = {
    "early": (0, DAY * 2),
    "onset": (0, DAY * 6),
    "renewal": (DAY * 13, DAY * 4),
    "full": (0, DAY * 26),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--case", choices=CASES, action="append", required=True)
    parser.add_argument("--window", choices=WINDOWS, default="renewal")
    args = parser.parse_args()
    core = args.core.resolve(strict=True)
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
    scratch = (ROOT / "out").resolve()
    require(scratch.is_relative_to(ROOT), "Native nursery scratch must be inside the workspace")
    scratch.mkdir(exist_ok=True)
    warmup, span = WINDOWS[args.window]
    receipts = []
    for name in dict.fromkeys(args.case):
        scenario = CASES[name]
        receipt = run_case(name, scenario, span, core, worker, scratch, warmup)
        receipt["wick_fixture"] = dict(position_m=WICKS[scenario.wick][1],
                                       initial_water_ug=1_500_000, placement=scenario.wick)
        if receipt.get("barrier_no_debit") is False:
            receipt["status"] = "BARRIER_DEBIT"
        receipts.append(receipt)
        print(f"{name}: {receipt['status']}", file=sys.stderr, flush=True)
    print(json.dumps(dict(schema="antworld.native-worker-renewal.nursery.v1", evaluation="DEVELOPMENT_NURSERY",
                          window=args.window, core_sha256=digest(core), worker_sha256=digest(worker), cases=receipts), indent=2))
    return int(any(receipt["status"] != "COMPLETED" for receipt in receipts))


if __name__ == "__main__":
    raise SystemExit(main())
