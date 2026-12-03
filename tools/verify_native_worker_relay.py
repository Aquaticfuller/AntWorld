"""Check nutrition relay receipts and a bounded live replay on the native engine."""

import argparse
import gzip
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from op0.codec import require
from op0.live import ROOT
from tools.run_native_shared_steering import check_shared_row
from tools.run_native_worker_nest import digest
from tools.run_native_worker_relay import (
    ARMS, CASES, EVIDENCE, ORIGINAL, PROTOCOL, SCHEMA, STEERING, TRACE_SEEDS,
    choose_brood_showcase, choose_showcase, development_gate, focal_flows, rewind_arms,
)
from tools.run_native_worker_steering import enroll, run


RECEIPTS = EVIDENCE / "nutrition_relay"
VIEWER = EVIDENCE / "viewer"


def read_pack(path):
    with gzip.open(path, "rt", encoding="utf-8") as stream:
        return json.load(stream)


def check_view(replay):
    require(replay["schema"] == "antworld.native-renewal.replay.v1" and replay["relay"] and replay["physics"] == 157,
            "relay view must identify the native Physics 157 schema")
    require(set(replay["arms"]) == set(ARMS), "relay view has the wrong paired arms")
    require(replay["arms"]["native"]["frames"][0] == replay["arms"]["rule"]["frames"][0], "view changed the common cut")
    for arm in replay["arms"].values():
        require(arm["ledgers_checked"] and not arm["omitted_events"] and
                arm["frames"][0]["time_ms"] == replay["begin_ms"] and arm["frames"][-1]["time_ms"] == replay["end_ms"],
                "relay view has missing material observations or mismatched bounds")
        for row in arm["decisions"]:
            require(row["legal"] & (1 << row["selected"]) and row["contact_ready"] & ~row["legal"] == 0 and
                    replay["begin_ms"] <= row["sample_ms"] <= row["time_ms"] <= replay["end_ms"],
                    "choice admission or observed clock differs")


def verify():
    panel = json.loads((RECEIPTS / "development.json").read_bytes())
    social_path = EVIDENCE / "renewal_final_social.json"
    require(panel["schema"] == SCHEMA and panel["protocol_sha256"] == digest(PROTOCOL) and
            panel["social_control_sha256"] == digest(social_path) and
            panel["social_control"] == json.loads(social_path.read_bytes())["cases"][0], "frozen source evidence changed")
    require([row["case"] for row in panel["cases"]] == list(CASES), "registered run missing from the panel")
    for case in panel["cases"]:
        scenario, window = CASES[case["case"]]
        require(case["seed"] == scenario.seed and case["layout"] == scenario.layout and
                case["water"] == scenario.water and case["horizon_ms"] == window,
                "registered seed, family or window changed")
        if case["status"] != "COMPLETED":
            continue
        result = case["result"]
        captured = result["relay_rewinds"]
        scheduled = {item["paired"]["scheduled"] for item in captured}
        require(len(scheduled) == len(captured) and all(len(row["cut_sha256"]) == 64 for row in captured),
                "rewind cases share a decision or lack cut identities")
        for name, total in result["relay_opportunities"].items():
            require(sum(row["category"] == name for row in captured) == min(2, total), "rewind category was sampled selectively")
        for item in captured:
            row = item["paired"]
            require(row["time_ms"] < row["end_ms"] <= row["time_ms"]+3600000 and
                    all(row["legal"] & (1 << intent) for _, intent in rewind_arms(item)),
                    "rewind used an inadmissible choice or time")
    require(development_gate(panel) == panel["gate"], "published gate differs from the raw choices")

    original = json.loads(ORIGINAL.read_bytes())
    require(digest(STEERING) == original["replay_sha256"], "original shared steering evidence changed")
    followup = json.loads((RECEIPTS / "crop_followup.json").read_bytes())
    require(followup["schema"] == SCHEMA and [row["seed"] for row in followup["cases"]] == [seed for seed, _ in TRACE_SEEDS],
            "original crop-return contrast is incomplete")
    for case in followup["cases"]:
        seed = case["seed"]
        path = VIEWER / f"relay-{seed}.json.gz"
        replay = read_pack(path)
        check_view(replay)
        old = next(row["arms"]["native"] for row in original["trials"]
                   if row["seed"] == seed and row["condition"] == "competition")
        require(digest(path) == case["replay_sha256"] and case["reference_view_sha256"] == digest(STEERING)
                and replay["snapshot_sha256"] == case["released_sha256"] and replay["world"] == case["world"]
                and all(case["prefix_native"][key] == old[key] for key in case["prefix_native"]), "crop follow-up does not match the original prefix")
        require({arm: focal_flows(row, replay["worker"]) for arm, row in replay["arms"].items()} == case["arms"],
                "visible lifecycle or payments differ from the audited trace")

    for theme, receipt, select in (("choice", "showcase.json", choose_showcase),
                                   ("brood", "brood_showcase.json", choose_brood_showcase)):
        publication = json.loads((RECEIPTS / receipt).read_bytes())
        path = VIEWER / f"relay-{theme}.json.gz"
        replay = read_pack(path)
        check_view(replay)
        case, rewind = select(panel["cases"])
        row = rewind["paired"]
        require(publication["schema"] == SCHEMA and publication["case"] == case["case"] and replay["world"] == case["world"]
                and publication["cut_sha256"] == rewind["cut_sha256"] == replay["snapshot_sha256"]
                and publication["paired_scheduled"] == replay["paired_decision"] == row["scheduled"]
                and publication["replay_sha256"] == digest(path), "showcase detached from the registered paired trial")
        for arm, (label, action) in zip(ARMS, rewind_arms(rewind), strict=True):
            data = replay["arms"][arm]
            choice = data["decisions"][0]
            require(data["forced_exact"] and choice["selected"] == data["first_intent"] == action and
                    choice["scheduled"] == row["scheduled"] and choice["legal"] == row["legal"] and
                    all(data[key] == row[label][key] for key in ("state", "trace")),
                    "a displayed first choice differs from the causal receipt")
    print(f"Nutrition relay evidence and exact branch checked: {panel['gate']['status']}")


def smoke(core, worker):
    scratch = ROOT / "out"
    scratch.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=scratch, prefix="relay-evidence-smoke-") as temporary:
        directory = Path(temporary)
        _, cuts = enroll(((63, "east"),), directory, core, worker)
        require(63 in cuts, "known crop-only native smoke case did not enroll")
        cut, world, worker_id = cuts[63]
        released = directory / "released.awstate"
        result = json.loads(run(worker, cut, world, worker_id, 480000, "steering-release", released))
        check_shared_row(result)
        replay = json.loads(run(worker, released, world, worker_id, 480000, "renewal-relay-view"))
        check_view(replay)
        native = replay["arms"]["native"]
        require(all(result[key] == native[key] for key in ("state", "trace")) and
                focal_flows(native, replay["worker"])["totals_ug"]["CargoIngested"] > 0,
                "live relay changed the archived motor or escaped the crop-sampling path")
    print("Fresh paired relay view verified from the actual release")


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
