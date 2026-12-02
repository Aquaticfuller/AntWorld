"""Replay the frozen Physics 157 hydration and provisioning development panel."""

import argparse
from contextlib import closing
import gzip
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter

from op0.codec import CASTES, STAGES, checkpoint, require
from op0.live import ROOT, NativeCore, core_path
from tools.run_native_worker_nest import SNAPSHOT_SLOT, digest, prepare_cut
from tools.verify_supply_continuity import fork_cut


HOUR_MS = 3_600_000
FRESH_CASES = {
    "nearby-1": (1, "nearby", 96),
    "nearby-2": (2, "nearby", 96),
    "absent-1": (1, "absent", 48),
    "absent-2": (2, "absent", 48),
}
ARCHIVED_CASE = "wick-225"
ARCHIVE = ROOT / "research/single_nest/evidence/SEED2_BLOCKED_DEPARTURE_DRINK_CUT.awstate.gz"
ARCHIVE_SHA256 = "1dcdb9aa772473057fdcb410b0e911009623ac428d4a1fa45d6d09f4062e1ed2"
ARCHIVE_WORLD = "00000000-0000-028d-0000-023b0000264a"
ARCHIVE_FOCAL = 20
ARM_NAMES = ("native", "echo", "rule")
CAPACITY_CASE = "nearby-2"
CAPACITY_CUT_MS = 4_013_855_698


def prepare_archive(core, folder, case):
    original = gzip.decompress(ARCHIVE.read_bytes())
    require(sha256(original).hexdigest() == ARCHIVE_SHA256, "Historical microscopy fixture digest changed")
    archived = checkpoint(original)
    require(archived["physics"] == 156 and archived["world"] == ARCHIVE_WORLD
            and archived["seed"] == 2 and archived["time_ms"] == 225 * 24 * HOUR_MS,
            "Historical microscopy fixture identity changed")
    snapshot = folder / f"{SNAPSHOT_SLOT}.awstate"
    snapshot.write_bytes(fork_cut(core, folder, original, 157, reference=156))
    raw = core.call(f"LOAD_SNAPSHOT {SNAPSHOT_SLOT} {ARCHIVE_WORLD}")
    frame = checkpoint(raw)
    worker = frame["ants"][ARCHIVE_FOCAL]
    require(frame["physics"] == 157 and (frame["cursor"], frame["time_ms"]) ==
            (archived["cursor"], archived["time_ms"]) and CASTES[worker["caste"]] == "Worker"
            and STAGES[worker["stage"]] == "Adult" and worker["mother"] == "2",
            "Migrated fixture did not retain the historical focal adult and cut")
    core.call("CHECK_LEDGERS")
    case.update(ancestry="historical_migrated_development", archive_sha256=ARCHIVE_SHA256,
                source_physics=156, physics=157, seed=2, world=ARCHIVE_WORLD, worker_id=str(ARCHIVE_FOCAL),
                queen_id="2", wick_id="3", cut_time_ms=frame["time_ms"], cut_cursor=frame["cursor"],
                cut_frame_sha256=sha256(raw).hexdigest(), snapshot_bytes=snapshot.stat().st_size,
                snapshot_sha256=digest(snapshot))
    return snapshot


def recorded_balance(core, ant_id):
    fields = core.call(f"FOUNDING_BALANCE {ant_id}").split()
    require(len(fields) == 9, "Missing native founding balance for enrolled adult")
    time, energy, water, lipid, protein, *crop = map(int, fields)
    return dict(time_ms=time, body_energy_nj=energy, body_water_ug=water,
                lipid_ug=lipid, mobile_protein_ug=protein, crop_ug=crop)


def run_case(core_binary, worker_binary, scratch, name, discovery_hours, *, capacity=False):
    case = dict(case=name, assessment="DISCOVERY" if discovery_hours is not None else "FROZEN_DEVELOPMENT")
    is_archive = name == ARCHIVED_CASE
    if is_archive:
        default_hours = 3
    else:
        seed, supply, default_hours = FRESH_CASES[name]
        case.update(ancestry="fresh_natural_eclosion", seed=seed, supply=supply)
    hours = discovery_hours if discovery_hours is not None else default_hours
    mode = "capacity" if capacity else "coupled"
    if capacity:
        hours = 1
    case["horizon_ms"] = hours * HOUR_MS
    if capacity:
        case["capacity_intervention_ms"] = CAPACITY_CUT_MS
    try:
        with TemporaryDirectory(prefix="native-worker-coupled-", dir=scratch) as temporary:
            folder = Path(temporary)
            with closing(NativeCore(core_binary, folder)) as core:
                snapshot = (prepare_archive(core, folder, case) if is_archive
                            else prepare_cut(core, folder, seed, supply, case))
                if snapshot is None:
                    return case
                case["initial_balances"] = {role: recorded_balance(core, case[key])
                                            for role, key in (("worker", "worker_id"), ("foundress", "queen_id"))}
            target = CAPACITY_CUT_MS if capacity else case["horizon_ms"]
            command = (str(worker_binary), str(snapshot), case["world"], case["worker_id"], str(target), mode)
            start = perf_counter()
            try:
                process = subprocess.run(command, cwd=folder, capture_output=True, timeout=600)
            finally:
                case["runner_wall_s"] = round(perf_counter() - start, 6)
            case.update(worker_exit_code=process.returncode, worker_stdout_sha256=sha256(process.stdout).hexdigest())
            require(digest(snapshot) == case["snapshot_sha256"], "Native worker runner modified its compact input")
            if process.stderr:
                case["worker_stderr"] = process.stderr.decode("utf-8", errors="replace")
            if process.returncode != 0:
                case.update(status="RUNNER_FAILED", partial_stdout=process.stdout.decode("utf-8", errors="replace")[:8192])
                return case
            result = json.loads(process.stdout)
            require(isinstance(result, dict) and result.get("world") == case["world"]
                    and str(result.get("worker")) == case["worker_id"] and result.get("ledgers_checked") is True,
                    "Native runner omitted the enrolled identity or ledger verification")
            if capacity:
                require(result.get("contract") == "capacity-guard-v1" and result.get("start_ms") == CAPACITY_CUT_MS
                        and result.get("end_ms") == CAPACITY_CUT_MS + HOUR_MS
                        and all(isinstance(result.get(arm), dict) for arm in ("native", "guarded"))
                        and all(isinstance(result.get(flag), bool)
                                for flag in ("returned_with_fewer_rejections", "resumed_provision")),
                        "Capacity replay omitted an arm or the fixed intervention interval")
            else:
                require(result.get("contract") == 3 and result.get("start_fact") == case["cut_cursor"]
                        and result.get("start_ms") == case["cut_time_ms"]
                        and result.get("end_ms") == case["cut_time_ms"] + case["horizon_ms"]
                        and all(isinstance(result.get(arm), dict) for arm in ARM_NAMES) and result.get("echo_exact") is True,
                        "Coupled outcome omitted an arm, lacked exact echo, or used a different interval")
            case.update(status="COMPLETED", result=result)
            if not is_archive and supply == "absent":
                field = "world_food_collection_delivery_facts"
                totals = [result[arm].get(field) for arm in ARM_NAMES]
                if any(n is None for n in totals):
                    case["external_supply_control"] = "NOT_MEASURED"
                elif any(n != 0 for n in totals):
                    case.update(status="NEGATIVE_CONTROL_FAILED", external_supply_control="FAIL")
                else:
                    case["external_supply_control"] = "PASS"
    except subprocess.TimeoutExpired as error:
        case.update(status="TIME_LIMIT", diagnostic=str(error))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        case.update(status="ERROR", diagnostic=str(error))
    return case


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    cases = (*FRESH_CASES, ARCHIVED_CASE)
    name = "antworld_native_worker.exe" if os.name == "nt" else "antworld_native_worker"
    parser.add_argument("--core", type=Path, default=core_path(), help="Path to the native live Core executable")
    parser.add_argument("--worker", type=Path, help=f"Path to the {name} executable")
    parser.add_argument("--case", choices=cases, action="append", help="Repeat to select frozen cases")
    parser.add_argument("--discovery-hours", type=int, choices=range(1, 97), metavar="1..96",
                        help="Replace the frozen horizon for a discovery run explicitly labeled in the receipt")
    parser.add_argument("--require-microscopy", action="store_true",
                        help="Require a native surface-liquid chain and a state-changing paired rewind in each selected case")
    parser.add_argument("--capacity", action="store_true", help="Replay the fixed nearby-2 full-crop intervention for one hour")
    parser.add_argument("--require-capacity", action="store_true", help="Require the frozen capacity and return-progress criteria")
    options = parser.parse_args()
    if options.require_capacity and not options.capacity:
        parser.error("--require-capacity requires --capacity")
    if options.capacity and (options.case or options.discovery_hours is not None or options.require_microscopy):
        parser.error("--capacity has a fixed case and interval and cannot be combined with the panel selection options")
    core_binary = options.core.resolve()
    worker_binary = options.worker.resolve() if options.worker else core_binary.with_name(name)
    for binary in (core_binary, worker_binary):
        if not binary.is_file():
            parser.error(f"Native executable not found: {binary}")
    scratch = (ROOT / "out").resolve()
    require(scratch.is_relative_to(ROOT), "The coupled scratch directory must remain inside the workspace")
    scratch.mkdir(exist_ok=True)
    selected = (CAPACITY_CASE,) if options.capacity else dict.fromkeys(options.case or cases)
    receipt = dict(schema="antworld.native-worker-coupled.run.v1", live_core_sha256=digest(core_binary),
                   worker_runner_sha256=digest(worker_binary), mode="capacity" if options.capacity else "coupled", cases=[])
    for name in selected:
        case = run_case(core_binary, worker_binary, scratch, name, options.discovery_hours, capacity=options.capacity)
        if options.require_microscopy and case["status"] == "COMPLETED":
            result = case["result"]
            branch = result.get("paired_rewind")
            if not (result["native"]["cycles_by_water_path"][1] and branch and branch.get("state_changed") is True):
                case["status"] = "MICROSCOPY_NOT_EXERCISED"
        if options.require_capacity and case["status"] == "COMPLETED":
            result = case["result"]
            guarded = result["guarded"]
            path = guarded["path"]
            if not (result["returned_with_fewer_rejections"] and guarded["rejections"][10] == 0
                    and path["nest_entries"] > 0 and path["surface_entries"] <= 2):
                case["status"] = "CAPACITY_RETURN_CRITERIA_FAILED"
        receipt["cases"].append(case)
    print(json.dumps(receipt, indent=2))
    return int(any(case["status"] != "COMPLETED" for case in receipt["cases"]))


if __name__ == "__main__":
    raise SystemExit(main())
