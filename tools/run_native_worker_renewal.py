"""Run paired repeated hydration and larval provisioning in native founding worlds."""

import argparse
from contextlib import closing
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter

from op0 import DAY
from op0.codec import require
from op0.live import ROOT, NativeCore, core_path
from tools.run_native_worker_coupled import prepare_archive, recorded_balance
from tools.run_native_worker_nest import digest
from tools.run_native_worker_opportunities import RenewalCase, prepare_renewal_cut


PANEL = {
    "east-open": (RenewalCase(1, "east", "open"), 26 * DAY),
    "north-open": (RenewalCase(2, "north", "open"), 26 * DAY),
    "east-barrier": (RenewalCase(1, "east", "barrier"), 26 * DAY),
    "north-barrier": (RenewalCase(2, "north", "barrier"), 26 * DAY),
    "archived-wick": (None, 3 * DAY // 24),
}
FOCUSED = {
    "north-open-focus": (RenewalCase(2, "north", "open"), 4 * DAY, 13 * DAY),
    "north-barrier-focus": (RenewalCase(2, "north", "barrier"), 4 * DAY, 13 * DAY),
    "east-open-late": (RenewalCase(1, "east", "open"), 14 * DAY, 26 * DAY),
}
TRIAL_LIMIT_S = 600


def verified_progress(data, receipt):
    best = None
    for line in (data or b"").splitlines():
        if not line.startswith(b'{"contract":"native-worker-renewal-progress-v1"'):
            continue
        try:
            row = json.loads(line)
        except (UnicodeDecodeError, ValueError):
            continue
        begin = receipt["cut_time_ms"]
        end = begin + receipt["horizon_ms"]
        if (row.get("world") == receipt["world"] and str(row.get("worker")) == receipt["worker_id"]
                and row.get("begin_ms") == begin and row.get("end_ms") == end
                and type(row.get("reached_ms")) is int and begin < row["reached_ms"] <= end
                and row.get("echo_exact") is True and row.get("ledgers_checked") is True
                and (best is None or row["reached_ms"] >= best["reached_ms"])):
            best = row
    return best


def run_case(name, scenario, span, core_binary, worker_binary, scratch, warmup=0, *, relay=False, switching=False):
    began = perf_counter()
    deadline = began + TRIAL_LIMIT_S
    receipt = dict(case=name, horizon_ms=span, wall_limit_s=TRIAL_LIMIT_S)
    try:
        with TemporaryDirectory(prefix="renewal-panel-", dir=scratch) as temporary:
            folder = Path(temporary)
            with closing(NativeCore(core_binary, folder)) as core:
                cut = (prepare_renewal_cut(core, folder, scenario, receipt, warmup_ms=warmup, deadline=deadline) if scenario
                       else prepare_archive(core, folder, receipt))
                if cut is None:
                    return receipt
                receipt["initial_worker_balance"] = recorded_balance(core, receipt["worker_id"])
            mode = "renewal-switch" if switching else "renewal-relay" if relay else "renewal"
            command = [str(worker_binary), str(cut), receipt["world"], receipt["worker_id"], str(span), mode]
            if relay or switching:
                command.append(str(folder))
            start = perf_counter()
            if start >= deadline:
                receipt.update(status="BUDGET_CENSORED", reason="PREPARATION_LIMIT")
                return receipt
            try:
                process = subprocess.run(command, cwd=folder, capture_output=True, timeout=deadline - start)
            finally:
                receipt["wall_s"] = round(perf_counter() - start, 5)
            require(digest(cut) == receipt["snapshot_sha256"], "Renewal changed its input snapshot")
            receipt.update(exit_code=process.returncode, stdout_sha256=sha256(process.stdout).hexdigest())
            if process.returncode:
                receipt.update(status="RUNNER_FAILED", detail=process.stderr.decode("utf-8", errors="replace")[:2048])
                return receipt
            result = json.loads(process.stdout)
            require(result["contract"] == "native-worker-renewal-v1" and result["echo_exact"] is True
                    and result["ledgers_checked"] is True and result["world"] == receipt["world"]
                    and str(result["worker"]) == receipt["worker_id"]
                    and result["begin_ms"] == receipt["cut_time_ms"] and result["end_ms"] == result["begin_ms"] + span,
                    "Invalid paired and authority receipt")
            receipt.update(status="COMPLETED", result=result)
            if relay or switching:
                for rewind in result["relay_rewinds"]:
                    name = f"{rewind['paired']['scheduled']}.awstate"
                    require(rewind["cut_file"] == name, "rewind leaf does not match its actual request")
                    rewind["cut_sha256"] = digest(folder / name)
            if scenario and scenario.water == "barrier":
                source = receipt["surface_water_id"]
                debit = {arm: result[arm]["world_water_debits_ug"].get(source, 0) for arm in ("native", "rule")}
                receipt["barrier_source_debits_ug"] = debit
                receipt["barrier_no_debit"] = all(not value for value in debit.values())
    except subprocess.TimeoutExpired as error:
        receipt.update(status="BUDGET_CENSORED", reason="PAIRED_REPLAY_LIMIT",
                       detail="Paired replay exceeded its wall-clock limit before the verified endpoint")
        progress = verified_progress(error.stderr, receipt)
        if progress is not None:
            receipt["verified_prefix"] = progress
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        receipt.update(status="ERROR", detail=str(error))
    finally:
        receipt["total_wall_s"] = round(perf_counter() - began, 5)
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--worker", type=Path)
    parser.add_argument("--case", choices=(*PANEL, *FOCUSED), action="append")
    parser.add_argument("--discovery-hours", type=int, choices=range(1, 97), metavar="1..96")
    parser.add_argument("--require-controls", action="store_true", help="Require the paid-brood and independent-wick smoke controls")
    args = parser.parse_args()
    core_binary = args.core.resolve()
    worker_binary = (args.worker or core_binary.with_name("antworld_native_worker" + core_binary.suffix)).resolve()
    for binary in (core_binary, worker_binary):
        if not binary.is_file():
            parser.error(f"Native executable not found: {binary}")
    scratch = (ROOT / "out").resolve()
    require(scratch.is_relative_to(ROOT), "Native experiment scratch directory must lie within the repository")
    scratch.mkdir(exist_ok=True)
    cases = []
    selected = dict.fromkeys(args.case or PANEL)
    if args.discovery_hours is not None:
        evaluation = "DEVELOPMENT_DISCOVERY"
    elif any(name in FOCUSED for name in selected):
        evaluation = "DEVELOPMENT_FOCUSED"
    else:
        evaluation = "DEVELOPMENT_PANEL"
    for name in selected:
        scenario, span, warmup = FOCUSED[name] if name in FOCUSED else (*PANEL[name], 0)
        if args.discovery_hours is not None:
            span = args.discovery_hours * (DAY // 24)
        case = run_case(name, scenario, span, core_binary, worker_binary, scratch, warmup)
        if args.require_controls and case["status"] == "COMPLETED":
            control = case["result"]["native"]
            if name == "east-barrier" and (not case.get("barrier_no_debit") or not control["paid_brood"]):
                case["status"] = "BROOD_CONTROL_NOT_EXERCISED"
            elif name == "archived-wick" and (not control["direct_draws"] or control["wick_draws_in_own_need"]):
                case["status"] = "SOCIAL_WICK_CONTROL_NOT_EXERCISED"
        cases.append(case)
        print(f"{name}: {case['status']}", file=sys.stderr, flush=True)
    print(json.dumps(dict(schema="antworld.native-worker-renewal.panel.v1", evaluation=evaluation,
                          core_sha256=digest(core_binary), worker_sha256=digest(worker_binary), cases=cases), indent=2))
    return int(any(case["status"] != "COMPLETED" for case in cases))


if __name__ == "__main__":
    raise SystemExit(main())
