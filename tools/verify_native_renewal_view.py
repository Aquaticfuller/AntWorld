"""Verify bounded native renewal captures and optionally reconcile assay receipts."""

import argparse
import json
from math import isfinite
from pathlib import Path
import re
from uuid import UUID


ROOT = Path(__file__).resolve().parents[1]
STUDY = ROOT / "research/neural_worker/native_nest"
ROLES = ("native", "rule")
SCHEMA = "antworld.native-renewal.replay.v1"
PROOF_SCHEMAS = {"antworld.native-worker-renewal.panel.v1", "antworld.native-worker-renewal.nursery.v1"}
MAX_FILE_BYTES = 48 * 1024 * 1024
MAX_EXACT_INT = (1 << 53) - 1  # JavaScript integer precision.
EVENTS = {
    "WorkerWaterIngested", "CargoIngested", "FoodCollected", "FoodDelivered", "WaterAbsorbed",
    "BroodFed", "NutritionTransferred", "AntDied", "ActionRejected",
}


def require(condition, problem):
    if not condition:
        raise ValueError(problem)


def unique_keys(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate JSON key {key!r}")
        result[key] = value
    return result


def invalid_constant(value):
    raise ValueError(f"Nonfinite JSON constant {value}")


def read(path):
    require(path.is_file(), f"Expected a file: {path}")
    with path.open("rb") as source:
        data = source.read(MAX_FILE_BYTES + 1)
    require(len(data) <= MAX_FILE_BYTES, f"Capture exceeds the verifier input budget: {path}")
    result = json.loads(data.decode("utf-8-sig"), object_pairs_hook=unique_keys, parse_constant=invalid_constant)
    require(isinstance(result, dict), f"Expected a JSON object: {path}")
    return result


def integer(value, field, minimum=0):
    require(type(value) is int and minimum <= value <= MAX_EXACT_INT, f"Invalid {field}")
    return value


def finite(value):
    return type(value) in (float, int) and -1_000_000 <= value <= 1_000_000 and isfinite(value)


def vector(value, field):
    require(isinstance(value, list) and len(value) == 3 and all(map(finite, value)), f"Invalid {field}")


def mass(value):
    require(isinstance(value, list) and len(value) == 4, "Invalid mass vector")
    return sum(integer(v, "mass component") for v in value)


def digest(value, size=64):
    require(isinstance(value, str) and re.fullmatch(f"[0-9a-f]{{{size}}}", value), "Invalid digest")


def unique_id(record, seen):
    identity = integer(record["id"], "entity ID", 1)
    require(identity not in seen, f"Duplicate entity ID {identity}")
    seen.add(identity)
    return identity


def records(value, field):
    require(isinstance(value, list) and all(isinstance(item, dict) for item in value), f"Invalid {field} records")
    return value


def frames(arm, worker, begin, end, step):
    values = records(arm["frames"], "frame")
    require(len(values) == 1 + (end - begin + step - 1) // step, "Incomplete frame coverage")
    for i, frame in enumerate(values):
        require(integer(frame["time_ms"], "frame clock") == min(begin + i * step, end), "Unexpected frame clock")
        seen, focal = set(), None
        for ant in records(frame["ants"], "ant"):
            identity = unique_id(ant, seen)
            vector(ant["position_m"], "ant position")
            require(ant["stage"] in ("Egg", "Larva", "Pupa", "Adult", "Dead") and
                    ant["caste"] in ("Worker", "Queen", "Male"), "Invalid ant stage or caste")
            if "forward" in ant:
                vector(ant["forward"], "ant forward direction")
            if "crop_ug" in ant:
                mass(ant["crop_ug"])
                integer(ant["body_energy_nj"], "ant body energy")
                integer(ant["hydration_ug"], "ant hydration")
            if identity == worker:
                focal = ant
        require(focal and focal["caste"] == "Worker" and
                focal["hydration_ug"] == integer(frame["worker_water_ug"], "worker hydration") and
                focal["crop_ug"][2] == integer(frame["worker_crop_water_ug"], "worker crop water"),
                "Worker frame balance or identity differs")


def validate_arm(arm, role, worker, begin, end, step):
    require(arm["label"] == role.capitalize() and arm["ledgers_checked"] is True, "Invalid arm identity or ledger")
    digest(arm["state"], 16)
    digest(arm["trace"], 16)
    frames(arm, worker, begin, end, step)
    previous_time, previous_id = begin, 0
    events = {}
    for event in records(arm["events"], "event"):
        event_id = integer(event["id"], "event ID", 1)
        event_time = integer(event["time_ms"], "event clock")
        actor = integer(event["actor"], "event actor", 1)
        related = integer(event["related"], "related entity")
        require(previous_time <= event_time <= end and previous_id < event_id, "Events are out of order")
        require(event["kind"] in EVENTS and worker in (actor, related), "Unrelated or unknown event")
        for key in ("source", "resource"):
            integer(event[key], key)
        vector(event["position_m"], "event position")
        require(integer(event["dose_ug"], "event dose") == mass(event["mass_ug"]), "Event dose differs from components")
        if event["kind"] == "AntDied":
            integer(event["death_cause"], "death cause")
        events[event_id] = event
        previous_time, previous_id = event_time, event_id
    previous_end, previous_id = begin, 0
    clocks = [(fact, event["time_ms"]) for fact, event in events.items()]
    for motion in records(arm["motions"], "motion"):
        first = integer(motion["start_ms"], "motion start")
        last = integer(motion["end_ms"], "motion end")
        fact = integer(motion["fact_id"], "motion fact ID", 1)
        require(previous_end <= first <= last <= end and previous_id < fact and fact not in events and
                integer(motion["actor"], "motion actor", 1) == worker, "Invalid or overlapping worker motion")
        vector(motion["from_m"], "motion start position")
        vector(motion["to_m"], "motion end position")
        require(first != last or motion["from_m"] == motion["to_m"], "Endpoint-only motion must have one position")
        previous_end, previous_id = last, fact
        clocks.append((fact, last))
    clocks.sort()
    require(all(p[1] <= q[1] for p, q in zip(clocks, clocks[1:])), "Event and motion clocks disagree")
    integer(arm["omitted_events"], "omitted event count")
    integer(arm["omitted_motions"], "omitted motion count")
    return events


def verify_view(view):
    require(view["schema"] == SCHEMA and integer(view["physics"], "physics version") == 157, "Unknown capture schema")
    require(isinstance(view["world"], str) and str(UUID(view["world"])) == view["world"], "Invalid world identity")
    worker = integer(view["worker"], "focal worker", 1)
    begin = integer(view["begin_ms"], "begin clock")
    end = integer(view["end_ms"], "end clock", begin + 1)
    step = integer(view["frame_interval_ms"], "frame interval", 1)
    integer(view["seed"], "scenario seed", 1)
    require(view["layout"] in ("east", "north") and view["water_access"] in ("open", "barrier"), "Unknown scenario")
    for key in ("snapshot_sha256", "core_sha256", "worker_sha256"):
        digest(view[key])
    geometry = view["geometry"]
    require(finite(geometry["quantum_m"]) and geometry["quantum_m"] > 0 and finite(geometry["slice_y_m"]), "Invalid geometry")
    for box in records(geometry["voids"], "geometry box"):
        vector(box["min_m"], "geometry minimum")
        vector(box["max_m"], "geometry maximum")
        require(all(a < b for a, b in zip(box["min_m"], box["max_m"])), "Empty geometry box")
    seen = set()
    for resource in records(view["resources"], "resource"):
        unique_id(resource, seen)
        require(resource["kind"] in ("wick", "water", "food"), "Unknown resource kind")
        vector(resource["position_m"], "resource position")
        integer(resource["initial_water_ug"], "resource water")
    require(isinstance(view["arms"], dict) and set(view["arms"]) == set(ROLES), "Expected Native and Rule arms")
    facts = {role: validate_arm(view["arms"][role], role, worker, begin, end, step) for role in ROLES}
    if "cycle_facts" in view:
        sequence = ("firstRecovery", "feedAfterRecovery", "secondRecovery")
        links = view["cycle_facts"]
        require(isinstance(links, dict) and set(links) == set(sequence), "Invalid cycle navigation")
        events = [facts["native"][integer(links[key], "cycle fact", 1)] for key in sequence]
        require([event["kind"] for event in events] == ["WaterAbsorbed", "BroodFed", "WaterAbsorbed"]
                and all(event["actor"] == worker for event in events)
                and events[0]["time_ms"] < events[1]["time_ms"] < events[2]["time_ms"], "Invalid cycle fact order")
    return facts


def matching_case(view, proof):
    require(proof["schema"] in PROOF_SCHEMAS, "Unknown assay proof schema")
    matches = []
    for case in records(proof["cases"], "assay case"):
        result = case.get("result", {})
        require(isinstance(result, dict), "Invalid assay result")
        if (case.get("status") == "COMPLETED" and result.get("contract") == "native-worker-renewal-v1" and
            all(result.get(key) == view[key] for key in ("world", "worker", "begin_ms", "end_ms"))):
            require(result["echo_exact"] is True and result["ledgers_checked"] is True and
                    case["snapshot_sha256"] == view["snapshot_sha256"], "Assay authority or input snapshot differs")
            matches.append(result)
    require(len(matches) <= 1, "Assay proof has duplicate cases for this capture")
    return matches[0] if matches else None


def hash_matches(view, proof_arm, role):
    return all(proof_arm[key] == view["arms"][role][key] for key in ("state", "trace"))


def verify_proof(view, events, result, role):
    arm = result[role]
    require(hash_matches(view, arm, role), f"{role} assay state or trace differs")
    shown = events[role]
    def witness(value):
        fact = integer(value, "witness fact", 1)
        require(fact in shown, f"{role} witness {fact} is outside the visible evidence")
        return shown[fact]

    for brood in records(arm["brood_examples"], "proof brood"):
        event = witness(brood["fact"])
        require(event["kind"] == "BroodFed" and event["actor"] == view["worker"] and
                event["related"] == brood["recipient"] and event["source"] == brood["scheduled"] and
                event["time_ms"] == brood["time_ms"] and event["mass_ug"][:3] ==
                [brood["carbs_ug"], brood["protein_ug"], brood["water_ug"]], f"{role} brood witness differs")
    for recovery in records(arm["recovery_examples"], "proof recovery"):
        intake = witness(recovery["intake"])
        uptake = witness(recovery["uptake"])
        require(intake["kind"] == ("WorkerWaterIngested" if recovery["wick"] else "CargoIngested") and
                intake["actor"] == uptake["actor"] == view["worker"] and uptake["kind"] == "WaterAbsorbed" and
                intake["source"] == recovery["scheduled"] and intake["resource"] == recovery["source"] and
                intake["time_ms"] == recovery["time_ms"] <= uptake["time_ms"] <= recovery["reconciled_ms"] and
                intake["mass_ug"][2] == recovery["dose_ug"] and uptake["mass_ug"][2] == recovery["absorption_ug"],
                f"{role} recovery witness differs")
    return len(arm["brood_examples"]) + len(arm["recovery_examples"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("views", nargs="*", type=Path, help="Capture JSON files (default: all bundled cases)")
    parser.add_argument("--proof", action="append", type=Path, default=[], help="Require a matching assay result for each proof")
    args = parser.parse_args()
    paths = args.views or [STUDY / "viewer" / f"{name}.json" for name in ("east", "north", "cycle")]
    try:
        explicit = [(path, read(path)) for path in args.proof]
        historical = read(STUDY / "renewal_final_north.json")
        used = set()
        for path in paths:
            view = read(path)
            events = verify_view(view)
            print(f"{path.name}: {view['world']} worker {view['worker']}, " +
                  ", ".join(f"{role} {len(events[role])} visible events" for role in ROLES))
            for proof_path, proof in explicit:
                if (result := matching_case(view, proof)) is not None:
                    counts = {role: verify_proof(view, events, result, role) for role in ROLES}
                    used.add(proof_path)
                    print(f"  {proof_path.name}: both state/trace pairs and displayed witnesses match {counts}")
            if (result := matching_case(view, historical)) is not None:
                if hash_matches(view, result["native"], "native"):
                    count = verify_proof(view, events, result, "native")
                    print(f"  Historical north Native state/trace and {count} displayed witnesses match")
                else:
                    print("  Historical north Native state/trace differs; historical witness comparison skipped")
        require(used == set(args.proof), "An explicit assay proof had no matching completed capture")
    except (OSError, ValueError, TypeError, KeyError, OverflowError, RecursionError) as error:
        parser.exit(1, f"Verification failed: {error}\n")


if __name__ == "__main__":
    main()
