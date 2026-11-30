"""Measure actual nutrient flows and founding survival without a full archive."""

import argparse
from collections import Counter
from contextlib import closing
from hashlib import sha256
import json
from pathlib import Path
from struct import Struct
from tempfile import TemporaryDirectory
from threading import Event, Timer
from time import monotonic

from op0 import DAY
from op0.codec import CASTES, DEATHS, KINDS, STAGES, U32, Reader, checkpoint, checkpoint_header, decode_fact, require
from op0.live import NativeCore, ROOT, core_path, save_details
from tools.measure_first_meal import founding_command
from tools.verify_supply_continuity import MODELS, fork_cut, history_digest
from tools.verify_sustained_contact import fnv64


def suppress_cue_response(raw):
    """Set the response probability to zero in a scratch fixture only."""
    frame = checkpoint(raw)
    require(106 <= frame["physics"] <= 122 and frame["flags"]["recruitment"],
            "Cue ablation needs a modern recruitment fixture")
    profile = Struct("<8d4B2d4Q2I")
    fields = list(profile.unpack_from(raw, frame["fact_end"]))
    require(fields[-2] == frame["flags"]["cue_response_ppm"] and fields[-2] > 0,
            "Unexpected recruitment probability field")
    fields[-2] = 0
    output = bytearray(raw)
    profile.pack_into(output, frame["fact_end"], *fields)
    output[-8:] = fnv64(output[:-8])
    require(checkpoint(output)["flags"]["cue_response_ppm"] == 0, "Cue ablation did not change the declared field")
    return output


def meal_events(core, cursor, end):
    for start in range(cursor, end, 8192):
        size = min(end - start, 8192)
        data = core.call(f"MEAL_EVENTS {start} {size} include-water")
        offset = 0
        previous = start
        while offset < len(data):
            length = U32.unpack_from(data, offset)[0]
            offset += U32.size
            _, event = decode_fact(data[offset:offset + length])
            require(previous < event.id <= start + size, "Meal projection did not preserve canonical order")
            yield event
            previous = event.id
            offset += length
        require(offset == len(data), "Invalid meal projection length")


def note_receipt(flow, nutrient, time, dose):
    if not dose:
        return
    interval = flow.setdefault(nutrient, dict(first_ms=time, last_ms=time, longest_gap_ms=0, ug=0, meals=0))
    interval["longest_gap_ms"] = max(interval["longest_gap_ms"], time - interval["last_ms"])
    interval["last_ms"] = time
    interval["ug"] += dose
    interval["meals"] += 1


def measure(core, initial, stop, budget, *, step_hours=24, report_cuts=True):
    frame = checkpoint(initial)
    cursor = frame["cursor"]
    queens = {ident for ident, ant in frame["ants"].items() if CASTES[ant["caste"]] == "Queen"}
    require(len(queens) == 1, "Expected one foundress")
    queen, = queens
    counts = Counter()
    pickup = {}
    recruit = {}
    recruited_deliveries = []
    deaths = {}
    stamps = {}
    totals = {}
    queen_receipts = {}
    last_oral = None
    clock = monotonic()
    result = dict(physics=frame["physics"], seed=frame["seed"], start_ms=frame["time_ms"], initial_sha256=sha256(initial).hexdigest())
    stops = set(range(frame["time_ms"] + step_hours * 3_600_000, stop, step_hours * 3_600_000)) | {stop}
    checkpoints = {day * DAY for day in (45, 56, 57, 60, 64, 73, 90, 120, 150, 180, 270, 365, 548, 730)} | {stop}
    expired = Event()

    def stop_core():
        expired.set()
        core.process.kill()

    try:
        for target in sorted(stops | {t for t in checkpoints if frame["time_ms"] < t <= stop}):
            remaining = budget - (monotonic() - clock)
            if remaining <= 0:
                expired.set()
                break
            timer = Timer(remaining, stop_core)
            timer.start()
            try:
                raw = core.call(f"ADVANCE {target}")
            finally:
                timer.cancel()
                timer.join()
            if expired.is_set():
                break
            tip = checkpoint(raw)
            for event in meal_events(core, cursor, tip["cursor"]):
                kind = KINDS[event.kind]
                actor, at = event.actor, event.time
                stamp = [event.id, at, actor]
                if kind == "AntBorn":
                    counts["birthed"] += 1
                elif kind == "StageChanged":
                    stage = STAGES[event.stage]
                    if stage == "Adult":
                        counts["eclosed"] += 1
                        if at > 365 * DAY:
                            counts["eclosed_year_two"] += 1
                    elif stage in ("Larva", "Pupa"):
                        counts[stage] += 1
                elif kind == "AntDied":
                    deaths[str(actor)] = [*stamp, DEATHS[event.payload]]
                elif kind in ("SoilExcavated", "SoilDropped", "ForagingStarted"):
                    counts[kind] += 1
                    stamps.setdefault(kind, stamp)
                elif kind == "FoodCollected":
                    pickup[actor] = [event.resource, event.id]
                    counts[f"collection/{event.resource}"] += 1
                    stamps.setdefault(f"collection/{event.resource}", [*stamp, event.mass])
                    if actor in recruit:
                        if "pickup" in recruit[actor]:
                            del recruit[actor]
                        else:
                            recruit[actor]["pickup"] = [*stamp, event.resource, event.mass]
                elif kind in ("CargoIngested", "FoodDelivered") and actor in pickup:
                    source, event_id = pickup[actor]
                    counts[f"{kind}/{source}"] += 1
                    dose = totals.setdefault(f"{kind}/{source}", [0, 0, 0, 0])
                    for i, value in enumerate(event.mass):
                        dose[i] += value
                    stamps.setdefault(f"{kind}/{source}", [*stamp, event_id, event.mass])
                    trip = recruit.get(actor)
                    if trip and trip.get("pickup", [None])[0] == event_id:
                        trip.setdefault(kind, [*stamp, source, event.mass])
                        if kind == "FoodDelivered":
                            if len(recruited_deliveries) < 16:
                                recruited_deliveries.append(trip)
                            del recruit[actor]
                elif kind == "RecruitmentCue":
                    counts["cues"] += 1
                    stamps.setdefault("cue", [*stamp, event.payload])
                elif kind == "RecruitmentObserved":
                    counts["cue_responses"] += 1
                elif kind == "RecruitmentActivated":
                    counts["recruited"] += 1
                    recruit[actor] = {"activation": [*stamp, event.payload, event.aux]}
                    stamps.setdefault("recruitment", [*stamp, event.payload, event.aux])
                elif kind == "NutritionTransferred":
                    if event.payload == queen:
                        counts["queen_oral_carbs_ug"] += event.mass[0]
                        counts["queen_oral_water_ug"] += event.mass[2]
                        note_receipt(queen_receipts, "carbs", at, event.mass[0])
                        note_receipt(queen_receipts, "water", at, event.mass[2])
                        if event.mass[0]:
                            last_oral = at
                        if at > 365 * DAY:
                            counts["queen_oral_carbs_year_two_ug"] += event.mass[0]
                        stamps.setdefault("queen_oral", [*stamp, event.mass])
                elif kind in ("FoundressNestMeal", "FoundressWaterIngested"):
                    counts["queen_direct_carbs_ug"] += event.mass[0]
                    counts["queen_direct_water_ug"] += event.mass[2]
                    note_receipt(queen_receipts, "carbs", at, event.mass[0])
                    note_receipt(queen_receipts, "water", at, event.mass[2])
                elif kind == "PhysiologyUpdated" and event.payload == 1 << 16:
                    counts["discharged_water_ug"] += event.aux
                    if actor == queen:
                        counts["queen_absorbed_carbs_ug"] += event.mass[0]
                        counts["queen_retained_water_ug"] += event.mass[2] - event.aux
            cursor = tip["cursor"]
            require(core.call("CHECK_LEDGERS") == b"", "Unbalanced native ledgers")
            core.call("COMPACT_HISTORY")
            frame = tip
            result.update(day=frame["time_ms"] / DAY, facts=cursor,
                          adults=sum(ant["stage"] == 3 and i != queen for i, ant in frame["ants"].items()),
                          queen_alive=frame["ants"][queen]["stage"] != 4,
                          counts=dict(counts), final_sha256=sha256(raw).hexdigest())
            stamps["last_census"] = {
                "queen": {k: frame["ants"][queen][k] for k in ("energy_nj", "hydration_ug", "crop_ug", "position_m")},
                "nest_stock_ug": frame["stored"],
                "source_stock_ug": {i: source["stock_ug"] for i, source in frame["sources"].items()},
            }
            if report_cuts and target in checkpoints:
                print(json.dumps({**result, "seconds": round(monotonic() - clock, 1)}), flush=True)
        result["status"] = "wall_budget" if expired.is_set() else "complete"
    except (ValueError, BrokenPipeError) as error:
        if not expired.is_set():
            raise
        result.update(status="wall_budget", interruption=str(error))
    result.update(deaths=deaths, first=stamps, actual_loads_ug=totals, recruited_deliveries=recruited_deliveries,
                  queen_receipts=queen_receipts, queen_death=deaths.get(str(queen)),
                  eclosions_observed_in_year_two=counts["eclosed_year_two"] if frame["time_ms"] > 365 * DAY else None,
                  last_queen_oral_carbs_ms=last_oral)
    return result


def merge_receipts(history, segment):
    for key, row in segment.items():
        previous = history.get(key)
        if previous is None:
            history[key] = row
            continue
        previous["longest_gap_ms"] = max(previous["longest_gap_ms"], row["longest_gap_ms"],
                                          row["first_ms"] - previous["last_ms"])
        previous["last_ms"] = row["last_ms"]
        previous["ug"] += row["ug"]
        previous["meals"] += row["meals"]


def verify_resume_core(folder, progress, binary, previous):
    """Compare an hour of real continuation before swapping equivalent builds."""
    slot = progress["slot"]
    require(slot in ("a" * 32, "b" * 32), "Invalid saved continuation slot")
    require(sha256(previous.read_bytes()).hexdigest() == progress["config"]["core_sha256"],
            "Previous executable differs from the one recorded in the receipt")
    path = folder / (slot + ".awstate")
    require(sha256(path.read_bytes()).hexdigest() == progress["snapshot_sha256"], "Compact save hash changed")
    ends = []
    for executable in (previous, binary):
        with closing(NativeCore(executable, folder)) as core:
            start = core.call(f"LOAD_SNAPSHOT {slot} {progress['world']}")
            require(sha256(start).hexdigest() == progress["resume_frame_sha256"], "Different initial continuation")
            final = core.call(f"ADVANCE {progress['end_ms'] + 3_600_000}")
            a, b = checkpoint(start)["cursor"], checkpoint(final)["cursor"]
            require(core.call("CHECK_LEDGERS") == b"", "Unbalanced verification continuation")
            ends.append((sha256(final).hexdigest(), history_digest(core, a, b), b - a))
    require(ends[0] == ends[1], "Executable swap changed the frame or committed facts")
    return dict(start_ms=progress["end_ms"], frame_sha256=ends[0][0], facts_sha256=ends[0][1], facts=ends[0][2],
                previous_core_sha256=progress["config"]["core_sha256"], core_sha256=sha256(binary.read_bytes()).hexdigest())


def fork_refill_continuation(source, folder, binary, config):
    """Create a distinct experiment at an observed cut with the refill policy enabled."""
    source = source.resolve()
    require((ROOT / "out").resolve() in source.parents and source != folder,
            "Use a separate source case under out for the treatment fork")
    original_receipt = (source / "receipt.json").read_bytes()
    progress = json.loads(original_receipt)
    require(config["model"] == 110 and progress["config"]["model"] == 109 and
            {**progress["config"], "model": config["model"], "core_sha256": config["core_sha256"]} == config,
            "Refill treatment needs a matching Physics 109 continuation")
    require("model_fork" not in progress and progress["slot"] in ("a" * 32, "b" * 32),
            "Invalid source continuation")
    original = (source / (progress["slot"] + ".awstate")).read_bytes()
    require(sha256(original).hexdigest() == progress["snapshot_sha256"], "Source fork cut hash changed")
    with TemporaryDirectory(dir=folder, prefix="verify-fork-") as temporary:
        scratch = Path(temporary)
        slot = "a" * 32
        candidate = scratch / (slot + ".awstate")
        with closing(NativeCore(binary, scratch)) as core:
            candidate.write_bytes(original)
            control = core.call(f"LOAD_SNAPSHOT {slot} {progress['world']}")
            require(sha256(control).hexdigest() == progress["resume_frame_sha256"], "Source fork frame changed")
            candidate.write_bytes(fork_cut(core, scratch, original, 110, reference=109))
            raw = core.call(f"LOAD_SNAPSHOT {slot} {progress['world']}")
            frame = checkpoint(raw)
            require((frame["physics"], frame["time_ms"], frame["cursor"]) ==
                    (110, progress["end_ms"], progress["facts"]) and core.call("CHECK_LEDGERS") == b"",
                    "Treatment fork failed to restore the original cut and ledgers")
        progress["model_fork"] = dict(at_ms=progress["end_ms"], source_model=109,
                                      source_receipt_sha256=sha256(original_receipt).hexdigest(),
                                      source_snapshot_sha256=progress["snapshot_sha256"],
                                      source_frame_sha256=progress["resume_frame_sha256"])
        progress.update(config=config, slot=slot, snapshot_sha256=sha256(candidate.read_bytes()).hexdigest(),
                        snapshot_bytes=candidate.stat().st_size, resume_frame_sha256=sha256(raw).hexdigest())
        staged = scratch / "receipt.json"
        staged.write_text(json.dumps(progress, sort_keys=True) + "\n", encoding="utf-8")
        destination = folder / candidate.name
        candidate.replace(destination)
        try:
            staged.replace(folder / "receipt.json")
        except OSError:
            destination.unlink()
            raise
    print(json.dumps({"seed": config["seed"], "model_fork": progress["model_fork"]}), flush=True)
    return progress


def start_matched_segments(source, folder, binary, config, stop):
    """Resume a real observed cut and count only the events after it."""
    original = source.read_bytes()
    details = save_details(source)
    reference = checkpoint_header(Reader(original))[4][1]
    slot = "a" * 32
    with TemporaryDirectory(dir=folder, prefix="verify-cut-") as temporary:
        scratch = Path(temporary)
        candidate = scratch / (slot + ".awstate")
        with closing(NativeCore(binary, scratch)) as core:
            candidate.write_bytes(fork_cut(core, scratch, original, config["model"], reference=reference))
            raw = core.call(f"LOAD_SNAPSHOT {slot} {details['world_id']}")
            frame = checkpoint(raw)
            require((frame["physics"], frame["seed"]) == (config["model"], config["seed"]) and
                    frame["time_ms"] < stop and core.call("CHECK_LEDGERS") == b"",
                    "Matched cut does not verify the declared seed, model and interval")
        progress = dict(
            config=config, start_ms=frame["time_ms"], end_ms=frame["time_ms"], slot=slot,
            world=details["world_id"], facts=frame["cursor"], totals={}, queen_receipts={}, boundaries=[],
            initial_sha256=sha256(raw).hexdigest(), resume_frame_sha256=sha256(raw).hexdigest(),
            snapshot_sha256=sha256(candidate.read_bytes()).hexdigest(), snapshot_bytes=candidate.stat().st_size,
            model_fork=dict(at_ms=frame["time_ms"], source_model=reference,
                            source_snapshot_sha256=sha256(original).hexdigest()),
        )
        staged = scratch / "receipt.json"
        staged.write_text(json.dumps(progress, sort_keys=True) + "\n", encoding="utf-8")
        destination = folder / candidate.name
        candidate.replace(destination)
        try:
            staged.replace(folder / "receipt.json")
        except OSError:
            destination.unlink()
            raise
    print(json.dumps({"seed": config["seed"], "model_fork": progress["model_fork"]}), flush=True)
    return progress


def measure_segments(args):
    """Publish one compact continuation per case with an atomic matching receipt."""
    folder = args.resume_dir.resolve()
    output = (ROOT / "out").resolve()
    require(output in folder.parents, "Use a separate case directory under out for a segmented run")
    folder.mkdir(parents=True, exist_ok=True)
    binary = args.core.resolve()
    config = dict(model=args.model, seed=args.seed, supply=args.supply, step_hours=args.step_hours,
                  core_sha256=sha256(binary.read_bytes()).hexdigest())
    receipt = folder / "receipt.json"
    slots = tuple(c * 32 for c in "ab")
    stop = int(args.days * DAY)
    require(receipt.exists() or not any(folder.iterdir()), "Select an empty case directory for a new run")
    if receipt.exists():
        progress = json.loads(receipt.read_text(encoding="utf-8"))
        require(not args.fork_from and not args.matched_cut, "Omit the source cut when resuming an existing run")
    elif args.fork_from:
        progress = fork_refill_continuation(args.fork_from, folder, binary, config)
    elif args.matched_cut:
        progress = start_matched_segments(args.matched_cut, folder, binary, config, stop)
    else:
        progress = dict(config=config, end_ms=0, totals={}, queen_receipts={}, boundaries=[])
    segment_ms = round(args.segment_days * DAY)
    require(segment_ms > 0, "A segment must cover at least one simulated millisecond")
    require(progress["end_ms"] <= stop, "Requested end predates the saved segment")
    if progress["config"] != config:
        require(args.previous_core and progress.get("slot") and
                {**progress["config"], "core_sha256": config["core_sha256"]} == config,
                "The continuation belongs to another executable or configuration")
        proof = verify_resume_core(folder, progress, binary, args.previous_core.resolve())
        progress.setdefault("core_transitions", []).append(proof)
        progress["config"] = config
        print(json.dumps({"seed": args.seed, "core_transition": proof}), flush=True)
    while progress["end_ms"] < stop:
        start_ms = progress["end_ms"]
        milestones = (90, 150, 180, 365, 548, 730)
        target = min(stop, start_ms + segment_ms,
                     *(day * DAY for day in milestones if day * DAY > start_ms))
        started = monotonic()
        with closing(NativeCore(binary, folder)) as core:
            if progress.get("slot"):
                slot = progress["slot"]
                require(slot in slots, "Invalid continuation slot")
                path = folder / (slot + ".awstate")
                require(sha256(path.read_bytes()).hexdigest() == progress["snapshot_sha256"], "Compact save hash changed")
                initial = core.call(f"LOAD_SNAPSHOT {slot} {progress['world']}")
                require(checkpoint(initial)["time_ms"] == start_ms and
                        sha256(initial).hexdigest() == progress["resume_frame_sha256"], "Restored cut differs from its receipt")
            else:
                initial = core.call(founding_command(args.seed, MODELS[args.model], args.supply))
                frame = checkpoint(initial)
                require((frame["time_ms"], frame["seed"], frame["physics"]) == (0, args.seed, args.model),
                        "Unexpected initial fixture")
                progress.update(world=frame["world"], initial_sha256=sha256(initial).hexdigest())
            result = measure(core, initial, target, args.seconds, step_hours=args.step_hours, report_cuts=False)
            if result["status"] != "complete":
                print(json.dumps(dict(seed=args.seed, segment_status=result["status"], retained_day=start_ms / DAY,
                                      latest_in_memory_day=result.get("day"))), flush=True)
                return False
            previous_slot = progress.get("slot")
            slot = slots[int(previous_slot == slots[0])]
            path = folder / (slot + ".awstate")
            path.unlink(missing_ok=True)  # An uncommitted alternate slot from an interrupted save.
            expected = core.call("FRAME")
            core.call(f"SAVE_SNAPSHOT {slot}")
            resume = core.call(f"LOAD_SNAPSHOT {slot} {progress['world']}")
            require(resume == expected and checkpoint(resume)["time_ms"] == target and
                    core.call("CHECK_LEDGERS") == b"", "Compact continuation failed validation")
            if args.retain_death_cut and result["queen_death"] and not progress.get("queen_death") and previous_slot:
                # Keep the single validated input to the fatal segment. The
                # regular alternating slots continue to hold only the live tip.
                predecessor = (folder / (previous_slot + ".awstate")).read_bytes()
                digest = sha256(predecessor).hexdigest()
                require(digest == progress["snapshot_sha256"], "Pre-death save hash changed")
                replay = folder / "before-queen-death.awstate"
                replay.write_bytes(predecessor)
                progress["death_replay"] = dict(path=replay.name, time_ms=start_ms, sha256=digest)
            total = Counter(progress["totals"])
            total.update(result["counts"])
            merge_receipts(progress["queen_receipts"], result["queen_receipts"])
            progress.update(end_ms=target, slot=slot, snapshot_sha256=sha256(path.read_bytes()).hexdigest(),
                            snapshot_bytes=path.stat().st_size, resume_frame_sha256=sha256(resume).hexdigest(),
                            queen_alive=result["queen_alive"], adults=result["adults"], facts=result["facts"],
                            census=result["first"]["last_census"], totals=dict(total),
                            eclosed_in_year_two=total["eclosed_year_two"] if target > 365 * DAY else None,
                            wall_seconds=round(progress.get("wall_seconds", 0) + monotonic() - started, 3))
            if result["queen_death"]:
                progress["queen_death"] = result["queen_death"]
            if target in {day * DAY for day in milestones} or target == stop:
                rows = progress["boundaries"]
                rows.append({key: progress[key] for key in ("end_ms", "queen_alive", "adults", "facts", "eclosed_in_year_two",
                                                            "resume_frame_sha256", "totals")})
            staged = receipt.with_suffix(".new")
            staged.write_text(json.dumps(progress, sort_keys=True) + "\n", encoding="utf-8")
            staged.replace(receipt)
            if previous_slot:
                (folder / (previous_slot + ".awstate")).unlink()
            print(json.dumps(dict(seed=args.seed, saved_day=target / DAY, queen_alive=progress["queen_alive"],
                                  adults=progress["adults"], eclosed=total["eclosed"],
                                  year_two=progress["eclosed_in_year_two"], snapshot_bytes=progress["snapshot_bytes"],
                                  wall_seconds=progress["wall_seconds"])), flush=True)
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=core_path())
    parser.add_argument("--model", type=int, choices=MODELS, required=True)
    parser.add_argument("--seed", type=int, default=2)
    parser.add_argument("--supply", choices=("nearby", "absent"), default="nearby")
    parser.add_argument("--days", type=float, default=730)
    parser.add_argument("--step-hours", type=int, default=24)
    parser.add_argument("--seconds", type=int, default=900)
    parser.add_argument("--matched-cut", type=Path)
    parser.add_argument("--cue-disabled", action="store_true")
    parser.add_argument("--resume-dir", type=Path, help="Save and resume a case under out/.")
    parser.add_argument("--retain-death-cut", action="store_true",
                        help="Keep one verified segment input before a queen death for targeted replay.")
    parser.add_argument("--fork-from", type=Path, help="Start a Physics 110 experiment at a verified Physics 109 cut.")
    parser.add_argument("--previous-core", type=Path, help="Verify an equivalent executable against this recorded build.")
    parser.add_argument("--segment-days", type=float, default=10,
                        help="Commit interval in simulated days, including fractions for dense windows.")
    args = parser.parse_args()
    if min(args.days, args.seconds, args.step_hours, args.segment_days) <= 0:
        parser.error("duration, wall budget and step size must be positive")
    if args.cue_disabled and not args.matched_cut:
        parser.error("--cue-disabled needs a matched scratch cut")
    if args.previous_core and not args.resume_dir:
        parser.error("--previous-core needs a segmented continuation")
    if args.retain_death_cut and not args.resume_dir:
        parser.error("--retain-death-cut needs a segmented continuation")
    if args.fork_from and not args.resume_dir:
        parser.error("--fork-from needs a separate segmented destination")
    if args.resume_dir:
        if args.cue_disabled or (args.fork_from and args.matched_cut):
            parser.error("Segmented runs accept at most one source cut and keep its cues enabled")
        return 0 if measure_segments(args) else 2
    output = ROOT / "out"
    output.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=output, prefix="supply-cycle-") as scratch, closing(NativeCore(args.core.resolve(), scratch)) as core:
        if args.matched_cut:
            supplied = save_details(args.matched_cut)
            folder = Path(scratch)
            slot = "a" * 32
            pre = args.matched_cut.read_bytes()
            reference = checkpoint_header(Reader(pre))[4][1]
            cut = fork_cut(core, folder, pre, args.model, reference=reference)
            (folder / (slot + ".awstate")).write_bytes(suppress_cue_response(cut) if args.cue_disabled else cut)
            initial = core.call(f"LOAD_SNAPSHOT {slot} {supplied['world_id']}")
        else:
            initial = core.call(founding_command(args.seed, MODELS[args.model], args.supply))
        require(checkpoint(initial)["time_ms"] < args.days * DAY, "Stop must follow the initial cut")
        result = measure(core, initial, int(args.days * DAY), args.seconds, step_hours=args.step_hours)
        print(json.dumps({**result, "supply": args.supply, "planned_day": args.days, "wall_budget_s": args.seconds,
                          "cue_disabled": args.cue_disabled}, sort_keys=True), flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
