"""Recompute the switching admission and verify the released native replays."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from op0.codec import require
from op0.live import ROOT
from tools.run_native_worker_nest import digest
from tools.run_native_worker_relay import ARMS, observed_pair, rewind_arms
from tools.run_native_worker_switching import CASES, EVIDENCE, SCHEMA, dual_endpoint_case, endpoint_clips, exemplar, verify_panel
from tools.verify_native_worker_relay import check_view, read_pack


def verify_excerpts(panel, receipts, viewer):
    path = receipts / "excerpts.json"
    case = dual_endpoint_case(panel)
    if case is None:
        require(not path.exists(), "An excerpt claims two endpoints in an unobserved trajectory")
        return
    note = json.loads(path.read_bytes())
    require(note["schema"] == SCHEMA and note["case"] == case["case"] and note["eclosion_sha256"] == case["snapshot_sha256"],
            "The two excerpts lack a common native origin")
    for (name, request, anchors), clip in zip(endpoint_clips(case), note["clips"], strict=True):
        path = viewer / f"switch-{name}.json.gz"
        view = read_pack(path)
        check_view(view)
        require(clip["name"] == name and clip["scheduled"] == request["scheduled"] and clip["anchor_events"] == list(anchors) and
                clip["replay_sha256"] == digest(path) and clip["cut_sha256"] == view["snapshot_sha256"] and
                view["world"] == case["world"] and str(view["worker"]) == case["worker_id"] and
                view["eclosion_ms"] == case["cut_time_ms"], "An excerpt changed identity or the saved request")
        lane = view["arms"]["native"]
        events = {event["id"]: event for event in lane["events"] if event["actor"] == view["worker"]}
        require(lane["decisions"][0]["provision_review"] == request and
                {number: events.get(number, {}).get("kind") for number in anchors} == anchors,
                "An excerpt changed the recorded actor or outcome")
        native = case["result"]["native"]
        if name == "early":
            for meal in native["brood_examples"]:
                if view["begin_ms"] < meal["time_ms"] <= view["end_ms"]:
                    fact = events[meal["fact"]]
                    require(fact["time_ms"] == meal["time_ms"] and fact["related"] == meal["recipient"] and
                            fact["mass_ug"][:3] == [meal[k] for k in ("carbs_ug", "protein_ug", "water_ug")],
                            "An excerpt changed a measured larval meal")
        else:
            recovery = next(w for w in native["recovery_examples"] if w["intake"] in anchors)
            intake = events[recovery["intake"]]
            require(intake["time_ms"] == recovery["time_ms"] and intake["resource"] == recovery["source"] and
                    intake["mass_ug"][2] == recovery["dose_ug"] and
                    events[recovery["uptake"]]["mass_ug"][2] == recovery["absorption_ug"], "The displayed water ledger differs")


def verify(core=None, worker=None):
    receipts = EVIDENCE / "nutrition_switch"
    viewer = EVIDENCE / "viewer"
    record = json.loads((receipts / "development.json").read_bytes())
    cycle = verify_panel(record)
    require(cycle == json.loads((viewer / "cycle-review.json").read_bytes()), "Published cycle context differs from the panel")
    verify_excerpts(record, receipts, viewer)
    selected = exemplar(record["cases"])
    path = viewer / "switch-pair.json.gz"
    if selected is None:
        require(not path.exists(), "A showcase was released without an eligible contrast")
    else:
        case, rewind = selected
        row = rewind["paired"]
        replay = read_pack(path)
        check_view(replay)
        require(json.loads((receipts / "showcase.json").read_bytes()) == dict(
            schema=SCHEMA, case=case["case"], category=rewind["category"], cut_sha256=rewind["cut_sha256"],
            paired_scheduled=row["scheduled"], replay_sha256=digest(path)), "Published pair is not the selected contrast")
        require(replay["world"] == case["world"] and replay["snapshot_sha256"] == rewind["cut_sha256"] and
                replay["paired_decision"] == row["scheduled"] and replay["end_ms"] == row["end_ms"], "Paired cut or deadline changed")
        review = next((item for item in case["result"]["provision_audit"]["native"]["requests"]
                       if item["scheduled"] == row["scheduled"]), None)
        for slot, (lane, intent) in zip(ARMS, rewind_arms(rewind), strict=True):
            arm = replay["arms"][slot]
            request = arm["decisions"][0]
            require(arm["forced_exact"] and arm["first_intent"] == request["selected"] == intent and
                    request["scheduled"] == row["scheduled"] and request["time_ms"] == row["time_ms"] and
                    request["legal"] == row["legal"] and all(arm[key] == row[lane][key] for key in ("state", "trace")),
                    "Visible behavior differs from its committed branch")
            context = {**review, "selected": intent} if review else None
            require(request.get("provision_review") == context, "The pair has an unsupported review overlay")
            payments = sum(1 for event in arm["events"] if event["actor"] == replay["worker"] and
                           event["kind"] == "BroodFed" and (sum(event["mass_ug"][:2]) or event.get("lipid_ug")))
            require(payments == row[lane]["paid_brood"], "Visible larval payments differ from the native scoreboard")
        if core:
            scratch = ROOT / "out"
            scratch.mkdir(exist_ok=True)
            with TemporaryDirectory(prefix="switch-view-smoke-", dir=scratch) as directory:
                fresh = observed_pair(core, worker, Path(directory), CASES[case["case"]][0], case, rewind)
            for arm in ARMS:
                public = replay["arms"][arm]
                require(all(fresh["arms"][arm][key] == public[key] for key in ("state", "trace", "events", "motions")),
                        "Fresh pair does not replay the released facts and motion")
            print("Fresh common cut and both recorded motor paths reproduced")
    print(f"Nutrition switching verified: {record['gate']['status']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path)
    parser.add_argument("--worker", type=Path)
    args = parser.parse_args()
    core = args.core.resolve(strict=True) if args.core else None
    worker = (args.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True) if core else None
    verify(core, worker)


if __name__ == "__main__":
    main()
