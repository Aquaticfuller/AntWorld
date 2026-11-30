"""Verify the live clock, native continuation and local save controls."""

from contextlib import closing
from gzip import decompress
from hashlib import sha256
from http.client import HTTPConnection
import json
from math import dist
import os
from pathlib import Path
import sqlite3
from tempfile import TemporaryDirectory
from threading import Thread
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from op0 import DAY
from op0.archive import prefixed, sqlite_inputs
from op0.codec import CASTES, FORAGING_REASONS, KINDS, OUTCOMES, STAGES, checkpoint, decode_fact
from op0.index import Catalog
from op0.live import ROOT, LiveSession, NativeCore, core_path, founding_balance, live_bodies, read_live_events
from op0.query import HOUR, ReadAPI
from op0.server import bind
from tools.compare_m0_worker_rhythm import facts


BINARY = Path(os.environ.get("M0_LIVE_CORE", core_path())).resolve()
WITNESS = ROOT / "experiments/m0/portable-demo/borisovka-shaft-1-slots.zip"
MINUTE = HOUR // 60


@unittest.skipUnless(BINARY.is_file(), "Build antworld_m0_live or set M0_LIVE_CORE")
class LiveTests(unittest.TestCase):
    def setUp(self):
        root = Path(os.environ.get("M0_LIVE_TEST_ROOT", "out")).resolve()
        root.mkdir(parents=True, exist_ok=True)
        self.folder = Path(self.enterContext(TemporaryDirectory(dir=root, prefix="m0-live-test-")))
        self.now = 1_000_000_000
        self.live = self.enterContext(LiveSession(BINARY, self.folder / "saves", clock=lambda: self.now))

    def advance(self, delta_ms):
        with self.live.lock:
            self.now += delta_ms * 1_000_000
            self.live.advance()
            return self.live.status()

    def test_new_colony_matches_reviewed_day_90_checkpoint(self):
        with ZipFile(WITNESS) as witness, closing(NativeCore(BINARY, self.folder)) as core:
            core.call("NEW 270001 1")
            self.assertEqual(sha256(core.call(f"ADVANCE {90 * DAY}")).digest(),
                             sha256(witness.read("final.frame")).digest())
        self.assertEqual(list(self.folder.iterdir()), [])

    def test_rate_limited_uptake_is_funded_and_restores(self):
        core = self.live.core()
        if not core.rate_limited_uptake:
            self.skipTest("Build the rate-limited uptake Core")
        self.live.write("single-nest", {"model": "rate-limited-uptake", "seed": 2, "supply": "nearby"})
        self.live.write("clock", {"running": False})
        self.assertEqual((self.live.frame["physics"], self.live.frame["schema"]), (104, 97))
        raw = core.call(f"ADVANCE {24 * DAY}")
        self.live.publish(raw)
        fed_at = {}
        delays = []
        for event in facts(core, self.live.frame["cursor"]):
            if KINDS[event.kind] == "FoundingRation" and event.mass[2]:
                fed_at[event.payload] = event.time
            if event.packet().get("elapsed_uptake") and event.mass[2] and event.actor in fed_at:
                delays.append(event.time - fed_at[event.actor])
        self.assertTrue(any(0 < delay < 6 * HOUR for delay in delays))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        for mode in ("archive", "snapshot"):
            self.live.save("Young brood", False, mode)
        stop = 25 * DAY
        final = core.call(f"ADVANCE {stop}")
        cursor = self.live.frame["cursor"]
        suffix = core.call(f"FACTS_AFTER {cursor}")
        for mode in ("archive", "snapshot"):
            self.live.load("Young brood", mode)
            self.assertEqual(core.call("FRAME"), raw)
            core.call(f"ADVANCE {stop - HOUR}")
            self.assertEqual(core.call(f"ADVANCE {stop}"), final)
            self.assertEqual(core.call(f"FACTS_AFTER {cursor}"), suffix)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_reachable_refill_archives_idle_care_search(self):
        core = self.live.core()
        if not core.reachable_refill:
            self.skipTest("Build the reachable refill Core")
        self.live.write("single-nest", {"model": "reachable-refill", "seed": 2, "supply": "nearby"})
        self.live.write("clock", {"running": False})
        raw = core.call(f"ADVANCE {46 * DAY}")
        self.live.publish(raw)
        self.assertEqual((self.live.frame["physics"], self.live.frame["schema"]), (105, 98))
        care_wakes = set()
        for event in facts(core, self.live.frame["cursor"]):
            if KINDS[event.kind] == "CareTick" and event.payload == 19:
                care_wakes.add(event.source)
            if KINDS[event.kind] == "BehaviorChanged" and event.payload == 1 and event.source in care_wakes:
                break
        else:
            self.fail("The case did not capture a return to Rest during a care review")

        self.live.save("Care search", False, "archive")
        cursor = self.live.frame["cursor"]
        stop = 46 * DAY + MINUTE
        future = core.call(f"ADVANCE {stop}")
        suffix = core.call(f"FACTS_AFTER {cursor}")
        self.live.load("Care search", "archive")
        self.assertEqual(core.call("FRAME"), raw)
        self.assertEqual(core.call(f"ADVANCE {stop}"), future)
        self.assertEqual(core.call(f"FACTS_AFTER {cursor}"), suffix)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_loaded_worker_finds_foundress_mouth_and_restores(self):
        from tools.measure_first_meal import founding_command
        from tools.verify_supply_continuity import fork_cut

        core = self.live.core()
        if not core.foraging_flank:
            self.skipTest("Build the local feeding approach Core")
        initial = checkpoint(core.call(founding_command(2, "foraging-access", "nearby")))
        start, stop = 3_935_519_999, 3_942_000_000
        core.call(f"ADVANCE {start}")
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        core.call(f"SAVE_SNAPSHOT {slot}")
        original = saved.read_bytes()
        cursor = checkpoint(core.call("FRAME"))["cursor"]

        def meals(core, end):
            return [event for event in facts(core, end["cursor"], cursor)
                    if KINDS[event.kind] == "NutritionTransferred" and event.payload == 2 and event.mass[0]]

        self.assertEqual(meals(core, checkpoint(core.call(f"ADVANCE {stop}"))), [])
        saved.write_bytes(fork_cut(core, folder, original, 108, reference=107))
        baseline = core.call(f"LOAD_SNAPSHOT {slot} {initial['world']}")
        self.assertEqual((checkpoint(baseline)["physics"], checkpoint(baseline)["schema"]), (108, 101))
        advanced = core.call(f"ADVANCE {stop}")
        self.assertTrue(any(event.actor == 9 for event in meals(core, checkpoint(advanced))))
        suffix = core.call(f"FACTS_AFTER {cursor}")
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        self.assertEqual(core.call(f"LOAD_SNAPSHOT {slot} {initial['world']}"), baseline)
        core.call(f"ADVANCE {start + 600_000}")
        self.assertEqual(core.call(f"ADVANCE {stop}"), advanced)
        self.assertEqual(core.call(f"FACTS_AFTER {cursor}"), suffix)

    def test_loaded_worker_descends_from_ceiling_and_feeds_after_restart(self):
        from tools.measure_first_meal import founding_command
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.chamber_floor_return:
            self.skipTest("Build the chamber floor return Core")
        initial = checkpoint(core.call(founding_command(2, "foraging-flank", "nearby")))
        self.assertTrue(self.live.status()["chamber_floor_return_available"])
        for day in range(1, 47):
            frame = checkpoint(core.call(f"ADVANCE {day * DAY}"))
            core.call("COMPACT_HISTORY")
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        core.call(f"SAVE_SNAPSHOT {slot}")
        original = saved.read_bytes()
        cursor = frame["cursor"]
        worker, queen = 9, 2
        self.assertEqual(frame["ants"][worker]["crop_ug"][0], 396)
        start = 46 * DAY
        stop = start + 12 * HOUR

        def history(end):
            events = list(facts(core, checkpoint(end)["cursor"], cursor))
            moves = [e for e in events if e.actor == worker and KINDS[e.kind] == "Moved"]
            meals = [e for e in events if KINDS[e.kind] == "NutritionTransferred"
                     and e.payload == queen and e.mass[0]]
            return moves, meals

        self.assertEqual(history(core.call(f"ADVANCE {stop}")), ([], []))
        saved.write_bytes(fork_cut(core, folder, original, 109, reference=108))
        restored = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {initial['world']}"))
        self.assertEqual((restored["physics"], restored["schema"]), (109, 102))
        for field in ("ants", "sources", "geometry", "stored", "introduced"):
            self.assertEqual(frame[field], restored[field])
        final = core.call(f"ADVANCE {stop}")
        moves, meals = history(final)
        meal = next(e for e in meals if e.actor == worker)
        before_meal = [e for e in moves if e.time < meal.time]
        self.assertTrue(before_meal)
        self.assertAlmostEqual(min(e.position[1] for e in before_meal), frame["ants"][queen]["position_m"][1])
        self.assertEqual(meal.mass[0], 100)
        previous = frame["ants"][worker]["position_m"]
        for move in before_meal:
            height_change = abs(previous[1] - move.position[1])
            if height_change > .00001:
                self.assertLessEqual(height_change, .000250001)
                self.assertGreater(move.packet()["motion"]["duration_ms"], 0)
            previous = move.position
        verify_continuation(core, slot, initial["world"], before_meal[3].time + 1, stop, final,
                            checkpoint(final)["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_refill_stimulus_does_not_reopen_empty_depot_trip(self):
        from tools.measure_first_meal import founding_command
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.refill_handoff:
            self.skipTest("Build the refill handoff Core")
        initial = checkpoint(core.call(founding_command(1, "chamber-floor-return", "nearby")))
        self.assertTrue(self.live.status()["refill_handoff_available"])
        for day in range(1, 51):
            core.call(f"ADVANCE {day * DAY}")
            core.call("COMPACT_HISTORY")

        start, stop = 4_363_668_634, 4_363_669_800
        frame = checkpoint(core.call(f"ADVANCE {start}"))
        cursor = frame["cursor"]
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        path = folder / (slot + ".awstate")
        core.call(f"SAVE_SNAPSHOT {slot}")
        original = path.read_bytes()

        def worker_moves(end):
            return [event for event in facts(core, checkpoint(end)["cursor"], cursor)
                    if event.actor == 9 and KINDS[event.kind] == "Moved"]

        control = worker_moves(core.call(f"ADVANCE {stop}"))
        self.assertGreaterEqual(len(control), 20)
        self.assertEqual(len({event.position for event in control}), 2)
        self.assertTrue(all(a.position == b.position for a, b in zip(control, control[2:])))

        path.write_bytes(fork_cut(core, folder, original, 110, reference=109))
        cut = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {initial['world']}"))
        self.assertEqual((cut["physics"], cut["schema"]), (110, 103))
        for field in ("ants", "sources", "geometry", "stored", "introduced"):
            self.assertEqual(frame[field], cut[field])
        final = core.call(f"ADVANCE {stop}")
        self.assertEqual(worker_moves(final), [])
        verify_continuation(core, slot, initial["world"], start + 50, stop, final,
                            checkpoint(final)["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_surface_traffic_unblocks_paid_return(self):
        from tools.measure_first_meal import founding_command
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.surface_traffic:
            self.skipTest("Build the surface traffic Core")
        initial = checkpoint(core.call(founding_command(2, "chamber-floor-return", "nearby")))
        self.assertTrue(self.live.status()["surface_traffic_available"])
        for day in range(1, 50):
            control = checkpoint(core.call(f"ADVANCE {day * DAY}"), forager_routes=True)
            core.call("COMPACT_HISTORY")
        start, stop = 49 * DAY, 49 * DAY + 3 * HOUR
        world, cursor = initial["world"], control["cursor"]
        self.assertEqual([control["ants"][actor]["crop_ug"][0] for actor in (8, 9, 10)], [249, 828, 765])
        self.assertTrue(control["forager_routes"][9]["current_trip_liquid"])
        self.assertEqual(control["forager_routes"][9]["path"][-2], control["forager_routes"][10]["path"][-1])
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        core.call(f"SAVE_SNAPSHOT {slot}")
        original = saved.read_bytes()
        rejected = checkpoint(core.call(f"ADVANCE {stop}"))
        for actor in (8, 9, 10):
            self.assertEqual(rejected["ants"][actor]["position_m"], control["ants"][actor]["position_m"])
        self.assertFalse(any(KINDS[event.kind] == "NutritionTransferred" and event.payload == 2 and event.mass[0]
                             for event in facts(core, rejected["cursor"], cursor)))

        saved.write_bytes(fork_cut(core, folder, original, 111, reference=109))
        matched = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((matched["physics"], matched["schema"]), (111, 104))
        for field in ("ants", "sources", "geometry", "introduced", "stored"):
            self.assertEqual(control[field], matched[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        meal = next(event for event in events if KINDS[event.kind] == "NutritionTransferred" and
                    event.actor == 9 and event.payload == 2 and event.mass[0])
        crossing = next(event for event in events if event.actor == 9 and KINDS[event.kind] == "Moved" and
                        event.position[1] < frame["surface"]["origin_m"][1])
        self.assertLess(crossing.time, meal.time)
        self.assertGreater(meal.mass[0], 0)
        self.assertTrue(any(event.actor == 2 and event.time > meal.time and event.mass[0] and
                            KINDS[event.kind] in ("PhysiologyUpdated", "FoundingBoundaryUptake") for event in events))
        self.assertEqual(frame["introduced"], rejected["introduced"])
        verify_continuation(core, slot, world, start + HOUR, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_checked_refill_departure_breaks_wall_floor_cycle(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wall_refill:
            self.skipTest("Build the wall refill departure Core")
        self.live.write("single-nest", {"model": "wall-refill-departure", "seed": 2,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual(self.live.frame["physics"], 114)
        fixture = ROOT / "research/single_nest/evidence/SEED2_REFILL_WALL_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "ee93892e04c91ff0fca1ba280ba909271dddf27bb413e298a2fd7503f149e8d2")
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        saved.write_bytes(original)
        world = "00000000-0000-028d-0000-01930000264a"
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        start, cursor = control["time_ms"], control["cursor"]
        end = checkpoint(core.call(f"ADVANCE {start + 67_200}"))
        control_moves = [event.position for event in facts(core, end["cursor"], cursor)
                         if event.actor == 10 and KINDS[event.kind] == "Moved"]
        self.assertGreater(control_moves.count((-.0005, -.004, .0025)), 3)

        saved.write_bytes(fork_cut(core, folder, original, 114, reference=113))
        candidate = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((candidate["physics"], candidate["schema"]), (114, 107))
        for field in ("ants", "sources", "geometry", "introduced", "stored"):
            self.assertEqual(candidate[field], control[field])
        stop = start + 132_000
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        first_turn = next(e for e in events if e.actor == 10 and KINDS[e.kind] == "FoodCollected")
        self.assertGreater(first_turn.mass[2], 0)
        self.assertTrue(any(e.actor == 10 and e.time < first_turn.time and KINDS[e.kind] == "Moved" and
                            e.position[1] >= frame["surface"]["origin_m"][1] for e in events))
        self.assertEqual(frame["introduced"], control["introduced"])
        verify_continuation(core, slot, world, start + 66_000, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_queen_uses_payable_wick_during_a_blocked_return(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wick_intake:
            self.skipTest("Build the wick intake priority Core")
        self.live.write("single-nest", {"model": "wick-intake-priority", "seed": 2,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual(self.live.frame["physics"], 115)
        fixture = ROOT / "research/single_nest/evidence/SEED2_WICK_PRIORITY_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "9c3cb0228a7da8630bf246d6c1ffca594af62b2443d2a1cc3b63631588ff8f89")
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        world = "00000000-0000-028d-0000-01970000264a"
        saved.write_bytes(original)
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        start, cursor = control["time_ms"], control["cursor"]
        stop = start + 6 * HOUR
        end = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(end["ants"][2]["position_m"], control["ants"][2]["position_m"])
        self.assertEqual(end["ants"][2]["hydration_ug"], 55)

        saved.write_bytes(fork_cut(core, folder, original, 115, reference=113))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((selected["physics"], selected["schema"]), (115, 108))
        for field in ("ants", "sources", "geometry", "introduced", "stored"):
            self.assertEqual(selected[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        doses = [e for e in events if e.actor == 2 and KINDS[e.kind] == "FoundressWaterIngested"]
        self.assertEqual([e.mass[2] for e in doses], [25, 25, 25])
        self.assertTrue(any(e.actor == 2 and e.time < doses[0].time and KINDS[e.kind] == "Moved" for e in events))
        wick_debits = sum(e.mass[2] for e in events if e.resource == 3 and
                          KINDS[e.kind] in ("FoundressWaterIngested", "WorkerWaterIngested"))
        self.assertEqual(frame["sources"][3]["stock_ug"][2], control["sources"][3]["stock_ug"][2] - wick_debits)
        self.assertEqual(frame["ants"][2]["hydration_ug"], 130)
        self.assertEqual(frame["introduced"], end["introduced"])
        verify_continuation(core, slot, world, start + HOUR, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_returning_crop_carrier_can_handoff_from_a_legal_chamber_floor_berth(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.floor_berth:
            self.skipTest("Build the chamber floor delivery Core")
        self.live.write("single-nest", {"model": "floor-berth-delivery", "seed": 2,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual(self.live.frame["physics"], 116)
        fixture = ROOT / "research/single_nest/evidence/SEED2_FLOOR_BERTH_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "40affb5406687b81eeb9b93e322b260444c2b7a18d235817299c665e0e4e2997")
        slot = "a" * 32
        folder = Path(self.live.workdir.name)
        saved = folder / (slot + ".awstate")
        world = "00000000-0000-028d-0000-01970000264a"
        saved.write_bytes(original)
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"), forager_routes=True)
        start, cursor = control["time_ms"], control["cursor"]
        self.assertTrue(control["forager_routes"][8]["current_trip_liquid"])
        self.assertEqual(control["ants"][8]["crop_ug"][0], 797)
        stop = start + 3 * HOUR
        rejected = checkpoint(core.call(f"ADVANCE {stop}"), forager_routes=True)
        self.assertTrue(rejected["forager_routes"][8]["enabled"])
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2
                             for e in facts(core, rejected["cursor"], cursor)))

        saved.write_bytes(fork_cut(core, folder, original, 116, reference=115))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        for field in ("ants", "sources", "geometry", "introduced", "stored"):
            self.assertEqual(selected[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        berth = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "ForagingDecision" and
                     FORAGING_REASONS[e.reason] == "Nest contact")
        self.assertEqual(berth.position, control["ants"][8]["position_m"])
        self.assertTrue(any(e.time > berth.time and e.payload == 2 and KINDS[e.kind] == "NutritionTransferred" and
                            e.mass[0] for e in events))
        self.assertTrue(any(e.actor == 2 and KINDS[e.kind] == "PhysiologyUpdated" and e.payload == 1 << 16 and
                            e.mass[0] for e in events))
        self.assertEqual(frame["introduced"], rejected["introduced"])
        verify_continuation(core, slot, world, start + MINUTE, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_loaded_worker_reaches_a_stable_chamber_floor(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.stable_floor:
            self.skipTest("Build the stable chamber floor Core")
        self.live.write("single-nest", {"model": "stable-chamber-floor", "seed": 1,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (110, 117))
        fixture = ROOT / "research/single_nest/evidence/SEED1_FLOOR_TRANSITION_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "139b44efc12b80cdc2559b3d4f06d918d418296085d00af2dcd2ecdd8da12226")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        saved = folder / (slot + ".awstate")
        world = "00000000-0000-028d-0000-01a300002649"
        saved.write_bytes(original)
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = start["time_ms"], start["cursor"]
        self.assertEqual(start["ants"][10]["crop_ug"][0], 836)
        limit = cut + 500
        stalled = checkpoint(core.call(f"ADVANCE {limit}"))
        old_moves = [e.position for e in facts(core, stalled["cursor"], cursor)
                     if e.actor == 10 and KINDS[e.kind] == "Moved"]
        self.assertEqual(len(old_moves), 19)
        self.assertEqual(len(set(old_moves)), 2)

        saved.write_bytes(fork_cut(core, folder, original, 117, reference=116))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(selected[field], start[field])
        arrived = checkpoint(core.call(f"ADVANCE {limit}"))
        moves = [e.position for e in facts(core, arrived["cursor"], cursor)
                 if e.actor == 10 and KINDS[e.kind] == "Moved"]
        self.assertEqual(len(moves), 3)
        self.assertEqual(moves[-1], (-.00075, -.004, .0025))
        self.assertEqual(core.call("CHAMBER_FLOOR_STEP 10"), b"")
        stop = cut + 3 * HOUR
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        self.assertTrue(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                            for e in events))
        self.assertTrue(any(KINDS[e.kind] == "PhysiologyUpdated" and e.actor == 2 and
                            e.payload == 1 << 16 and e.mass[0] for e in events))
        verify_continuation(core, slot, world, cut + MINUTE, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_mouth_contact_can_complete_before_next_task(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.oral_offer:
            self.skipTest("Build the complete oral offer Core")
        self.live.write("single-nest", {"model": "complete-oral-offer", "seed": 2,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (111, 118))
        fixture = ROOT / "research/single_nest/evidence/SEED2_ORAL_OFFER_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "972a00549e844624480d8ae34a75790a5ce3d656769faa6654f1310a3a74ea79")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01a30000264a"
        slot = "a" * 32
        saved = folder / (slot + ".awstate")
        saved.write_bytes(fork_cut(core, folder, original, 117, reference=116))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = baseline["time_ms"], baseline["cursor"]
        self.assertEqual(baseline["ants"][18]["crop_ug"][0], 355)
        stop = cut + 10 * MINUTE
        rejected = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2
                             for e in facts(core, rejected["cursor"], cursor)))

        saved.write_bytes(fork_cut(core, folder, original, 118, reference=116))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(selected[field], baseline[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        meals = [e for e in facts(core, frame["cursor"], cursor)
                 if KINDS[e.kind] == "NutritionTransferred" and e.payload == 2]
        self.assertEqual([(e.actor, e.mass[0]) for e in meals], [(18, 100), (18, 100), (18, 79)])
        self.assertEqual(frame["introduced"], rejected["introduced"])
        verify_continuation(core, slot, world, cut + 34_000, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_worker_responds_to_a_local_water_cue_with_a_paid_wick_sip(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.sensed_wick:
            self.skipTest("Build the local water cue Core")
        self.live.write("single-nest", {"model": "sensed-wick-demand", "seed": 2,
                                        "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (112, 119))
        fixture = ROOT / "research/single_nest/evidence/SEED2_ORAL_OFFER_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01a30000264a"
        slot = "a" * 32
        saved = folder / (slot + ".awstate")
        saved.write_bytes(fork_cut(core, folder, original, 118, reference=116))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = baseline["time_ms"], baseline["cursor"]
        stop = cut + MINUTE
        rejected = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "WorkerWaterIngested"
                             for e in facts(core, rejected["cursor"], cursor)))

        saved.write_bytes(fork_cut(core, folder, original, 119, reference=116))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(selected[field], baseline[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        sips = [e for e in facts(core, frame["cursor"], cursor) if KINDS[e.kind] == "WorkerWaterIngested"]
        self.assertEqual([(e.actor, e.resource, e.mass[2]) for e in sips], [(9, 3, 25)])
        self.assertEqual(frame["sources"][3]["stock_ug"][2], baseline["sources"][3]["stock_ug"][2] - 25)
        self.assertEqual(frame["introduced"], rejected["introduced"])
        verify_continuation(core, slot, world, cut + 15_500, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_worker_returns_its_paid_crop_when_the_surface_is_blocked(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.blocked_retreat:
            self.skipTest("Build the blocked entrance return Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01af0000264b"
        fixture = ROOT / "research/single_nest/evidence/SEED3_SURFACE_LOCK_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "53007f0bbf7ba7ab7f3cf8040deed4c7405739889e9cdd4548295a7a897bcb4a")
        path = folder / (slot + ".awstate")
        path.write_bytes(original)
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = baseline["time_ms"], baseline["cursor"]
        self.assertEqual(baseline["ants"][10]["crop_ug"][0], 237)
        stop = cut + HOUR
        refused = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "Moved" and e.actor == 10
                             for e in facts(core, refused["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 120, reference=119))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((selected["schema"], selected["physics"]), (113, 120))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(selected[field], baseline[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        moves = [e for e in events if e.actor == 10 and KINDS[e.kind] == "Moved"]
        self.assertEqual(moves[0].position, (0.0, .00075, .002))
        meals = [e.mass[0] for e in events if KINDS[e.kind] == "NutritionTransferred"
                 and e.actor == 10 and e.payload == 2]
        self.assertEqual(meals, [100, 93])
        self.assertEqual(frame["introduced"], refused["introduced"])
        verify_continuation(core, slot, world, cut + 32_000, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_compact_recovery_at_a_quiet_need_timer(self):
        from tools.verify_supply_continuity import verify_continuation

        core = self.live.core()
        if not core.blocked_retreat:
            self.skipTest("Build the quiet need timer checkpoint reader")
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01af0000264b"
        fixture = ROOT / "research/single_nest/evidence/SEED3_SURFACE_LOCK_CUT.awstate.gz"
        (Path(self.live.workdir.name) / (slot + ".awstate")).write_bytes(decompress(fixture.read_bytes()))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        quiet = 5_414_400_000
        before = checkpoint(core.call(f"ADVANCE {quiet - 1}"))
        at = checkpoint(core.call(f"ADVANCE {quiet}"))
        self.assertEqual(before["cursor"], at["cursor"])
        stop = quiet + MINUTE
        final = core.call(f"ADVANCE {stop}")
        verify_continuation(core, slot, world, quiet, stop, final, checkpoint(final)["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_returning_workers_can_clear_a_local_surface_queue(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.return_lane:
            self.skipTest("Build the return lane yielding Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        control_slot = "c" * 32
        world = "00000000-0000-028d-0000-01af0000264b"
        evidence = ROOT / "research/single_nest/evidence/SEED3_SURFACE_LOCK_CUT.awstate.gz"
        original = decompress(evidence.read_bytes())
        path = folder / (slot + ".awstate")
        path.write_bytes(fork_cut(core, folder, original, 120, reference=119))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        cut = 64 * DAY
        baseline = checkpoint(core.call(f"ADVANCE {cut}"))
        core.call(f"SAVE_SNAPSHOT {control_slot}")
        cursor = baseline["cursor"]
        stop = cut + 5 * MINUTE
        refused = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "Moved" and e.actor in (8, 9, 11, 12)
                             for e in facts(core, refused["cursor"], cursor)))

        control = (folder / (control_slot + ".awstate")).read_bytes()
        path.write_bytes(fork_cut(core, folder, control, 121, reference=120))
        selected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((selected["schema"], selected["physics"]), (114, 121))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(selected[field], baseline[field])
        final = core.call(f"ADVANCE {stop}")
        resumed = checkpoint(final)
        self.assertLess(resumed["ants"][8]["position_m"][1], 0)
        self.assertLess(resumed["ants"][11]["position_m"][1], 0)
        self.assertEqual(resumed["introduced"], refused["introduced"])
        verify_continuation(core, slot, world, cut + 850, stop, final, resumed["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_worker_yields_the_wick_to_a_locally_blocked_foundress(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wick_lane:
            self.skipTest("Build the wick lane yielding Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01b700002659"
        fixture = ROOT / "research/single_nest/evidence/SEED17_WICK_OCCUPANCY_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "e0062518d5a23a563923b9875abae1fbf74ddd9996f7b95740abf29020df7bb2")
        path = folder / (slot + ".awstate")
        path.write_bytes(original)
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = baseline["time_ms"], baseline["cursor"]
        stop = cut + HOUR
        refused = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "FoundressWaterIngested"
                             for e in facts(core, refused["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 122, reference=121))
        corrected = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((corrected["schema"], corrected["physics"]), (115, 122))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(corrected[field], baseline[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        yielded = next(e for e in events if e.actor == 14 and KINDS[e.kind] == "Moved")
        drank = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "FoundressWaterIngested")
        self.assertLess(yielded.time, drank.time)
        self.assertEqual((drank.resource, drank.mass[2]), (3, 25))
        self.assertTrue(any(e.actor == 2 and KINDS[e.kind] == "Moved" and e.time <= drank.time
                            for e in events))
        wick_debits = sum(e.mass[2] for e in events if e.resource == 3 and
                         KINDS[e.kind] in ("FoundressWaterIngested", "WorkerWaterIngested"))
        self.assertEqual(frame["sources"][3]["stock_ug"][2],
                         baseline["sources"][3]["stock_ug"][2] - wick_debits)
        self.assertEqual(frame["introduced"], baseline["introduced"])
        self.assertGreater(frame["ants"][2]["hydration_ug"], baseline["ants"][2]["hydration_ug"])
        verify_continuation(core, slot, world, cut + 167_082, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_foundress_can_turn_toward_an_existing_wick(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wick_facing:
            self.skipTest("Build the wick facing Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01b700002665"
        fixture = ROOT / "research/single_nest/evidence/SEED29_WICK_TURN_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "d4fc0208ae0d9fcddc6189b0fc0f741f847ad70535ebca57d33d8356fe641a15")
        path = folder / (slot + ".awstate")
        path.write_bytes(fork_cut(core, folder, original, 122, reference=121))
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = control["time_ms"], control["cursor"]
        stop = cut + 2 * HOUR
        refused = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "FoundressWaterIngested"
                             for e in facts(core, refused["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 123, reference=121))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((baseline["schema"], baseline["physics"]), (116, 123))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(baseline[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = list(facts(core, frame["cursor"], cursor))
        move = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "Moved")
        drink = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "FoundressWaterIngested")
        self.assertEqual(tuple(round(value * 1_000_000, 1) for value in move.position), (-500, -4_000, -4_437.5))
        self.assertEqual((move.time, drink.resource, drink.mass[2]), (drink.time, 3, 25))
        self.assertLess(move.id, drink.id)
        self.assertTrue(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2
                            and e.mass[0] > 0 and e.time > drink.time for e in events))
        wick_debits = sum(e.mass[2] for e in events if e.resource == 3 and
                         KINDS[e.kind] in ("FoundressWaterIngested", "WorkerWaterIngested"))
        self.assertEqual(frame["sources"][3]["stock_ug"][2],
                         baseline["sources"][3]["stock_ug"][2] - wick_debits)
        self.assertEqual(frame["introduced"], baseline["introduced"])
        self.assertGreater(frame["ants"][2]["hydration_ug"], refused["ants"][2]["hydration_ug"])
        verify_continuation(core, slot, world, move.time - 1, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_blocked_outbound_worker_can_yield_to_a_loaded_return(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.connector_yield:
            self.skipTest("Build the connector yield Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01bf0000264a"
        fixture = ROOT / "research/single_nest/evidence/SEED2_CONNECTOR_QUEUE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "bc92f568621f8006941c895b209b45d58a4f82e566b78bd236b80bd90080fbfd")
        path = folder / (slot + ".awstate")
        path.write_bytes(original)
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = control["time_ms"], control["cursor"]
        stop = cut + HOUR
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.actor in (8, 9) and KINDS[e.kind] == "Moved"
                             for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 124, reference=123))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((baseline["schema"], baseline["physics"]), (117, 124))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(baseline[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        yield_move = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        descent = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "Moved")
        delivery = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "FoodDelivered")
        gift = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "NutritionTransferred"
                    and e.payload == 2 and e.mass[0])
        self.assertEqual(yield_move.position, (0.0005, -0.004, -0.00025))
        self.assertLess(descent.position[1], control["ants"][8]["position_m"][1])
        self.assertEqual(delivery.mass[1], 25)
        self.assertEqual(gift.mass[0], 100)
        self.assertEqual([yield_move.id, descent.id, delivery.id, gift.id],
                         sorted((yield_move.id, descent.id, delivery.id, gift.id)))
        verify_continuation(core, slot, world, yield_move.time - 1, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_departing_worker_can_back_off_a_blocked_straight_passage(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.connector_backoff:
            self.skipTest("Build the connector backoff Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01c30000264a"
        fixture = ROOT / "research/single_nest/evidence/SEED2_CONNECTOR_BACKOFF_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "2df12c845c612c01da781555bda7b11a9cb327b552a5c4ffe8d462a09dd9d7a3")
        path = folder / (slot + ".awstate")
        path.write_bytes(original)
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = control["time_ms"], control["cursor"]
        stop = cut + MINUTE
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(blocked["ants"][8]["position_m"], control["ants"][8]["position_m"])
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                             for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 125, reference=124))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((baseline["schema"], baseline["physics"]), (118, 125))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(baseline[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        retreat = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "Moved")
        gift = next(e for e in events if KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual(retreat.position, (-0.0015, -0.004, 0.00025))
        self.assertEqual((gift.actor, gift.mass[0]), (23, 100))
        self.assertLess(retreat.id, gift.id)
        verify_continuation(core, slot, world, retreat.time - 1, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_returning_worker_can_make_room_for_a_climbing_worker(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.cross_level_yield:
            self.skipTest("Build the cross-level yield Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        world = "00000000-0000-028d-0000-01c70000264a"
        fixture = ROOT / "research/single_nest/evidence/SEED2_ENTRANCE_LEVELS_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "38976b7257b451b7547ad4fda5defd8055912c5cbb4227b748245bbd05037a5b")
        path = folder / (slot + ".awstate")
        path.write_bytes(original)
        control = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = control["time_ms"], control["cursor"]
        stop = cut + 2 * HOUR
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "FoodCollected" for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 126, reference=125))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((baseline["schema"], baseline["physics"]), (119, 126))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(baseline[field], control[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        sidestep = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        collection = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "FoodCollected")
        self.assertEqual(sidestep.position, (-0.004, 0.001, 0))
        self.assertEqual((collection.resource, collection.mass), (6, (0, 0, 100, 0)))
        self.assertLess(sidestep.id, collection.id)
        verify_continuation(core, slot, world, sidestep.time - 1, stop, final, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_loaded_return_uses_a_clear_prefix_and_a_blocker_yields_the_wick(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wick_passage:
            self.skipTest("Build the wick passage Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01c70000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_STALLED_RETURN_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "db010cc34be25f66cb3cd44d8ef2ba5d269769d764bda9f6e95e26480d4811eb")
        path.write_bytes(original)
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cut, cursor = start["time_ms"], start["cursor"]
        short = checkpoint(core.call(f"ADVANCE {cut + 2 * MINUTE}"))
        self.assertFalse(any(KINDS[e.kind] == "Moved" and e.actor in (10, 28)
                             for e in facts(core, short["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 127, reference=126))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (120, 127))
        stop = cut + HOUR
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        path_moves = [e for e in events if KINDS[e.kind] == "Moved"]
        approach = next(e for e in path_moves if e.actor == 10)
        yield_step = next(e for e in path_moves if e.actor == 28)
        descent = next(e for e in path_moves if e.actor == 10 and e.position[1] < start["surface"]["origin_m"][1])
        self.assertEqual(approach.position, (-0.0014375, 0.001, 0.0013125))
        self.assertLess(approach.id, yield_step.id)
        self.assertLess(yield_step.id, descent.id)
        verify_continuation(core, slot, world, approach.time - 1, stop, end, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

        core.call("COMPACT_HISTORY")
        rest_slot = "c" * 32
        core.call(f"SAVE_SNAPSHOT {rest_slot}")
        rest = (folder / (rest_slot + ".awstate")).read_bytes()
        end_control = checkpoint(core.call(f"ADVANCE {stop + HOUR}"))
        control = tuple(facts(core, end_control["cursor"], frame["cursor"]))
        self.assertFalse(any(e.actor == 2 and KINDS[e.kind] == "FoundressWaterIngested" for e in control))

        path.write_bytes(fork_cut(core, folder, rest, 128, reference=127))
        begin = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((begin["schema"], begin["physics"]), (121, 128))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(begin[field], frame[field])
        end = core.call(f"ADVANCE {stop + HOUR}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], begin["cursor"]))
        yield_step = next(e for e in events if e.actor == 26 and KINDS[e.kind] == "Moved")
        walk = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "Moved")
        water = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "FoundressWaterIngested")
        self.assertEqual(yield_step.position, (-0.0005, -0.004, -0.001))
        self.assertEqual((water.resource, water.mass), (3, (0, 0, 25, 0)))
        self.assertLess(yield_step.id, walk.id)
        self.assertLess(walk.id, water.id)
        self.assertGreater(frame["ants"][2]["hydration_ug"], begin["ants"][2]["hydration_ug"])
        wick_debits = sum(e.mass[2] for e in events if e.resource == 3 and
                         KINDS[e.kind] in ("FoundressWaterIngested", "WorkerWaterIngested"))
        self.assertEqual(frame["sources"][3]["stock_ug"][2], begin["sources"][3]["stock_ug"][2] - wick_debits)
        verify_continuation(core, slot, world, yield_step.time - 1, stop + HOUR, end, frame["cursor"], restart_slot="e" * 32)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_a_stalled_return_can_clear_the_way_for_an_actual_meal(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.mouth_passage:
            self.skipTest("Build the mouth passage Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01c70000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_ORAL_PASSAGE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "a9950942f7a93fed2a4fed70d1de0f89394e5ce9df15700484f9dd9a093e9132")
        path.write_bytes(original)
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + HOUR, baseline["cursor"]
        old = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                             for e in facts(core, old["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 130, reference=129))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (123, 130))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        sidestep = next(e for e in events if KINDS[e.kind] == "Moved" and e.actor == 23)
        meals = [e for e in events if KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]]
        self.assertEqual(sidestep.position, (-0.00175, -0.004, -0.0015))
        self.assertEqual([(e.actor, e.mass[0]) for e in meals[:3]], [(9, 100)] * 3)
        self.assertLess(sidestep.id, meals[0].id)
        self.assertTrue(any(KINDS[e.kind] == "Moved" and e.actor == 2 and sidestep.id < e.id < meals[0].id
                            for e in events))
        self.assertGreater(frame["ants"][2]["crop_ug"][0], 0)
        self.assertLess(frame["ants"][9]["crop_ug"][0], start["ants"][9]["crop_ug"][0])
        verify_continuation(core, slot, world, sidestep.time - 1, stop, end, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_refill_arrival_does_not_shuttle_back_to_the_recruitment_handoff(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.refill_continuation:
            self.skipTest("Build the refill continuation Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01c700002665"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED29_REFILL_SHUTTLE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "c98bfe0391fbc17fda21788b64069445bdfaace41c4873558d743be6cf758a78")

        path.write_bytes(fork_cut(core, folder, original, 130, reference=125))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 2 * MINUTE, baseline["cursor"]
        repeated = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(sum(e.actor == 10 and KINDS[e.kind] == "Moved"
                             for e in facts(core, repeated["cursor"], cursor)), 131)

        path.write_bytes(fork_cut(core, folder, original, 131, reference=125))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (124, 131))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        steps = [e for e in facts(core, frame["cursor"], cursor) if e.actor == 10 and KINDS[e.kind] == "Moved"]
        self.assertEqual(len(steps), 1)
        self.assertEqual(steps[0].position, (0.00025, -0.0045000000000000005, 0.001))
        # Resume with the refill-specific review still pending in the queue.
        verify_continuation(core, slot, world, steps[0].time, stop, end, frame["cursor"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_waiting_excavator_can_clear_a_loaded_return(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.idle_excavation_yield:
            self.skipTest("Build the idle excavation yield Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01db00002649"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED1_IDLE_EXCAVATOR_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "893453bae54ca0ab28863101eef220af639736b5a01951c8bf78dc7b14550ec6")

        path.write_bytes(fork_cut(core, folder, original, 131, reference=130))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 5 * MINUTE, baseline["cursor"]
        self.assertEqual(baseline["ants"][15]["program"], 4)
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.actor in (8, 15) and KINDS[e.kind] == "Moved"
                             for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 132, reference=130))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (125, 132))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        clear = next(e for e in events if e.actor == 15 and KINDS[e.kind] == "Moved")
        descent = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "Moved")
        self.assertEqual(clear.position, (0.001, -0.00375, 0.002))
        self.assertEqual(descent.position, (-0.00125, -0.0015, 0.00175))
        self.assertLess(clear.id, descent.id)
        self.assertEqual(frame["edits"], start["edits"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, clear.time - 1, stop, end, frame["cursor"])

    def test_opposed_workers_clear_a_shaft_and_complete_oral_delivery(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.opposed_connector_yield:
            self.skipTest("Build the opposed connector yield Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01e300002649"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED1_OPPOSED_CONNECTOR_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "0caefb6040ec3754d4444ba4161fbfcc991c2a4e0e4075e81244ee2074c4239b")

        path.write_bytes(original)
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 60 * MINUTE, baseline["cursor"]
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.actor in (9, 10) and KINDS[e.kind] in ("Moved", "NutritionTransferred")
                             for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 133, reference=132))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (126, 133))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        retreat = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        descent = next(e for e in events if e.actor == 10 and KINDS[e.kind] == "Moved")
        meals = [e for e in events if KINDS[e.kind] == "NutritionTransferred" and e.actor == 10 and e.payload == 2]
        self.assertEqual(retreat.position, (-0.0015, -0.00175, 0.002))
        self.assertEqual(descent.position, (-0.00075, 0.0005, 0.002))
        self.assertLess(retreat.id, descent.id)
        self.assertLess(descent.id, meals[0].id)
        self.assertEqual([meal.mass[0] for meal in meals], [100, 100, 87])
        self.assertEqual(frame["edits"], start["edits"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, retreat.time - 1, stop, end, frame["cursor"])

    def test_blocked_carrier_unloads_before_feeding_the_queen(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.depot_alignment:
            self.skipTest("Build the depot alignment Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01db0000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_DEPOT_ALIGNMENT_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "cd4195457dee32586b8fb0e35126156a54ddfb9a8a0006269e4cb15605f8c1c4")

        path.write_bytes(fork_cut(core, folder, original, 133, reference=130))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 2 * MINUTE, baseline["cursor"]
        blocked = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(blocked["ants"][9]["carried_ug"], (0, 126, 0, 0))
        self.assertFalse(any(e.actor == 9 and KINDS[e.kind] in ("Moved", "FoodDelivered", "NutritionTransferred")
                             for e in facts(core, blocked["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 134, reference=130))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (127, 134))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        move = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        delivered, = [e for e in events if e.actor == 9 and KINDS[e.kind] == "FoodDelivered"]
        meals = [e for e in events if e.actor == 9 and e.payload == 2 and KINDS[e.kind] == "NutritionTransferred"]
        self.assertEqual(move.position, (-0.0004375, -0.00375, 0.001875))
        self.assertEqual(delivered.mass, (0, 126, 0, 0))
        self.assertEqual([meal.mass[0] for meal in meals], [100, 100, 76])
        self.assertLess(move.id, delivered.id)
        self.assertLess(delivered.id, meals[0].id)
        self.assertEqual(frame["edits"], start["edits"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, move.time - 1, stop, end, frame["cursor"])

    def test_worker_finishes_a_wick_route_instead_of_reversing(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.checked_wick_route:
            self.skipTest("Build the checked worker wick route Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01df0000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_WICK_ROUTE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "b7774251ea98ae24860f8ed7208fce58c7b293e22cc54bb2293cbac0f727dfd0")

        path.write_bytes(fork_cut(core, folder, original, 134, reference=131))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 60 * MINUTE, baseline["cursor"]
        stalled = checkpoint(core.call(f"ADVANCE {stop}"))
        repeat = tuple(facts(core, stalled["cursor"], cursor))
        self.assertEqual(sum(e.actor == 8 and KINDS[e.kind] == "Moved" for e in repeat), 48)
        self.assertFalse(any(KINDS[e.kind] == "WorkerWaterIngested" for e in repeat))

        path.write_bytes(fork_cut(core, folder, original, 135, reference=131))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (128, 135))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        sips = [e for e in events if KINDS[e.kind] == "WorkerWaterIngested"]
        self.assertEqual({e.actor for e in sips}, {8, 9})
        self.assertTrue(all(e.resource == 3 for e in sips))
        self.assertEqual(sum(e.mass[2] for e in sips), 154)
        self.assertEqual(frame["sources"][3]["stock_ug"][2], start["sources"][3]["stock_ug"][2] - 154)
        self.assertLess(sum(e.actor == 8 and KINDS[e.kind] == "Moved" for e in events), 48)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, sips[0].time - 1, stop, end, frame["cursor"])

    def test_refill_launch_uses_a_reachable_wall_stance(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.checked_refill_launch:
            self.skipTest("Build the checked refill departure Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01df0000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_REFILL_LAUNCH_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "32d211c4a0b8a5767b33768057415e83944acace95b7b90d02358cc4df706009")

        path.write_bytes(original)
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        cursor, begin = baseline["cursor"], baseline["time_ms"]
        stalled = checkpoint(core.call(f"ADVANCE {begin + 10_000}"))
        repeat = [e for e in facts(core, stalled["cursor"], cursor) if e.actor == 28]
        self.assertGreater(sum(KINDS[e.kind] == "Moved" for e in repeat), 200)
        self.assertFalse(any(KINDS[e.kind] == "ForagingStarted" for e in repeat))

        path.write_bytes(fork_cut(core, folder, original, 137, reference=135))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (130, 137))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        after_ten = checkpoint(core.call(f"ADVANCE {begin + 10_000}"))
        moves = [e for e in facts(core, after_ten["cursor"], cursor) if e.actor == 28 and KINDS[e.kind] == "Moved"]
        self.assertEqual(len(moves), 2)
        self.assertEqual(moves[-1].position, (-0.00075, -0.002, 0.0025))
        stop = begin + 30 * MINUTE
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        departures = [e for e in facts(core, frame["cursor"], cursor)
                      if e.actor == 28 and KINDS[e.kind] == "ForagingStarted"]
        self.assertEqual(len(departures), 1)
        self.assertGreater(departures[0].time, moves[-1].time)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, moves[-1].time - 1, stop, end, frame["cursor"])

    def test_worker_feeds_a_thirsty_foundress_across_supported_levels(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.cross_level_oral_contact:
            self.skipTest("Build the cross-level oral contact Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01ef0000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_CROSS_LEVEL_WATER_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "c13e100408f495d1132e88ad3dda068d04df98d1ee56c8a1c191a5ef9794e8ac")

        path.write_bytes(fork_cut(core, folder, original, 137, reference=135))
        baseline = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = baseline["time_ms"] + 5 * MINUTE, baseline["cursor"]
        stalled = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.payload == 2 and e.mass[2] and KINDS[e.kind] == "NutritionTransferred"
                             for e in facts(core, stalled["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 138, reference=135))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((start["schema"], start["physics"]), (131, 138))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(start[field], baseline[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        lift = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "Moved" and
                    e.position[1] != start["ants"][8]["position_m"][1])
        water = next(e for e in events if e.actor == 8 and e.payload == 2 and
                     e.mass[2] and KINDS[e.kind] == "NutritionTransferred")
        self.assertLess(lift.id, water.id)
        self.assertEqual(water.mass, (0, 0, 12, 0))
        self.assertEqual(frame["ants"][2]["crop_ug"][2], 12)
        self.assertEqual(frame["sources"][3]["stock_ug"], start["sources"][3]["stock_ug"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, lift.time - 1, stop, end, frame["cursor"])

    def test_blocked_surface_worker_makes_room_for_an_inbound_carrier(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.surface_conflict_yield:
            self.skipTest("Build the surface conflict yield Core")
        folder = Path(self.live.workdir.name)
        world = "00000000-0000-028d-0000-01df0000264a"
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_ENTRANCE_CONFLICT_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "2872674a5121355e388753a70b6dfd9f61338c95fe46bbb09e39817df84b7bfd")

        path.write_bytes(fork_cut(core, folder, original, 139, reference=137))
        start = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        stop, cursor = start["time_ms"] + 60 * MINUTE, start["cursor"]
        stalled = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.actor in (9, 18) and KINDS[e.kind] in ("Moved", "FoodCollected")
                             for e in facts(core, stalled["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 140, reference=137))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (133, 140))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        yield_move = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        ingress = next(e for e in events if e.actor == 18 and KINDS[e.kind] == "Moved")
        pickup = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "FoodCollected")
        self.assertLess(yield_move.id, ingress.id)
        self.assertEqual(yield_move.position[0], start["ants"][9]["position_m"][0] + .002)
        self.assertLess(frame["ants"][18]["position_m"][1], 0)
        self.assertEqual((pickup.resource, pickup.mass), (4, (124, 0, 186, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, yield_move.time - 1, stop, end, frame["cursor"])

    def test_worker_descends_to_clear_a_loaded_return(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.supported_return_yield:
            self.skipTest("Build the chamber return yield Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_FLOOR_YIELD_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "c119c3e583ca24a4fabbd3c827f5bdd3add9ba1e3bb0f40cf2d0139afffbdf0f")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 15 * MINUTE, start["cursor"]

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(control["ants"][9]["position_m"], start["ants"][9]["position_m"])

        path.write_bytes(fork_cut(core, folder, original, 141, reference=140))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (134, 141))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        moves = [e for e in facts(core, frame["cursor"], cursor) if KINDS[e.kind] == "Moved"]
        yield_step = next(e for e in moves if e.actor == 8)
        descent = next(e for e in moves if e.actor == 9)
        self.assertLess(yield_step.id, descent.id)
        for move in (yield_step, descent):
            before = start["ants"][move.actor]["position_m"]
            self.assertEqual((move.position[0], move.position[2]), (before[0], before[2]))
            self.assertAlmostEqual(before[1] - move.position[1], .00025, places=10)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, yield_step.time - 1, stop, end, frame["cursor"])

    def test_worker_skips_an_adult_offer_it_cannot_start(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.checked_adult_offers:
            self.skipTest("Build the checked adult offer Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_STALLED_ADULT_OFFER_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "84ecc28860d9100079396c993495d50dba7bb1a2d27b8927fd808faa143114e6")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 2 * HOUR, start["cursor"]

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(e.actor == 23 and KINDS[e.kind] == "Moved"
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 142, reference=140))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (135, 142))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        approach = next(e for e in events if e.actor == 23 and KINDS[e.kind] == "Moved")
        self.assertEqual(approach.position, (.000625, -.004, -.000375))
        first_meal = next(e for e in events if KINDS[e.kind] == "NutritionTransferred" and e.payload == 2)
        self.assertEqual((first_meal.actor, first_meal.mass), (16, (99, 0, 1, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, approach.time - 1, stop, end, frame["cursor"])

    def test_worker_climbs_to_clear_a_horizontal_return_leg(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.chamber_return_clearance:
            self.skipTest("Build the chamber return clearance Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_WALL_YIELD_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "36859561091f755a7b641ed05e158de8929744aeae33ca17bf87acf06a9e3580")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 19 * HOUR, start["cursor"]

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {start['time_ms'] + 2 * HOUR}"))
        self.assertEqual(control["ants"][17]["position_m"], start["ants"][17]["position_m"])
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2]
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 143, reference=142))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (136, 143))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        yield_move = next(e for e in events if e.actor == 27 and KINDS[e.kind] == "Moved")
        donor_move = next(e for e in events if e.actor == 17 and KINDS[e.kind] == "Moved")
        self.assertEqual(yield_move.position, (.000625, -.0025, .002375))
        self.assertLess(yield_move.id, donor_move.id)
        feed = next(e for e in events if e.actor == 17 and KINDS[e.kind] == "NutritionTransferred"
                    and e.payload == 2 and e.mass[2])
        self.assertEqual(feed.mass, (91, 0, 9, 0))
        self.assertLess(donor_move.id, feed.id)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, yield_move.time - 1, stop, end, frame["cursor"])

    def test_refill_climb_checks_departure_before_reversing_a_descent(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.checked_refill_climb:
            self.skipTest("Build the checked refill climb Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_REFILL_CLIMB_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "473e2096f6b8b8c54598716f0810605c2c21c1e2a954e9df2738858fb25cee5c")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 15_000, start["cursor"]

        def worker_moves(end):
            return [e for e in facts(core, end, cursor) if e.actor == 20 and KINDS[e.kind] == "Moved"]

        path.write_bytes(fork_cut(core, folder, original, 143, reference=142))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        cycling = worker_moves(control["cursor"])
        self.assertEqual(len(cycling), 193)
        self.assertEqual(len({e.position for e in cycling}), 4)

        path.write_bytes(fork_cut(core, folder, original, 144, reference=142))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (137, 144))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        moves = worker_moves(frame["cursor"])
        self.assertEqual(len(moves), 4)
        self.assertEqual([e.position for e in moves[:2]], [e.position for e in cycling[:2]])
        self.assertTrue(all(e.position[1] < start["ants"][20]["position_m"][1] for e in moves))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, moves[0].time - 1, stop, end, frame["cursor"])

    def test_blocked_feeder_returns_payable_sugar_after_a_water_trip(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.payable_blocked_return:
            self.skipTest("Build the payable blocked return Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_PAID_SUGAR_RETURN_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "db262ae8ba33928267df2add5b26a7b03299c640d346b05bf89c83584e5ac6d0")
        start = checkpoint(original, forager_routes=True)
        self.assertEqual(start["forager_routes"][9]["last_source"], 6)
        self.assertGreater(start["ants"][9]["crop_ug"][0], 0)
        world = start["world"]
        stop, cursor = start["time_ms"] + HOUR, start["cursor"]

        def worker_sugar(end):
            return [e for e in facts(core, end, cursor) if e.actor == 9 and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]]

        path.write_bytes(fork_cut(core, folder, original, 144, reference=143))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(worker_sugar(control["cursor"]), [])
        self.assertEqual(control["ants"][9]["position_m"], start["ants"][9]["position_m"])

        path.write_bytes(fork_cut(core, folder, original, 145, reference=143))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (138, 145))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        returning = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved" and e.position[1] < 0)
        meals = worker_sugar(frame["cursor"])
        self.assertEqual([e.mass[0] for e in meals], [100, 100, 88])
        self.assertLess(returning.id, meals[0].id)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, returning.time - 1, stop, end, frame["cursor"])

    def test_blocked_surface_cue_does_not_prevent_new_collection(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.checked_surface_food:
            self.skipTest("Build the checked surface food Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_PAID_SUGAR_RETURN_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "db262ae8ba33928267df2add5b26a7b03299c640d346b05bf89c83584e5ac6d0")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 6 * HOUR, start["cursor"]

        path.write_bytes(fork_cut(core, folder, original, 145, reference=143))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "FoodCollected" for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 146, reference=143))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (139, 146))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        pickup = next(e for e in events if KINDS[e.kind] == "FoodCollected")
        self.assertEqual((pickup.actor, pickup.resource, pickup.mass[0], pickup.mass[2]), (17, 4, 310, 464))
        ingestion = next(e for e in events if e.actor == 17 and e.id > pickup.id and KINDS[e.kind] == "CargoIngested")
        returning = next(e for e in events if e.actor == 17 and e.id > ingestion.id and
                         KINDS[e.kind] == "Moved" and e.position[1] < 0)
        meal = next(e for e in events if e.actor == 17 and e.id > returning.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2)
        self.assertEqual((meal.mass[0], meal.mass[2]), (10, 43))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, pickup.time - 1, stop, end, frame["cursor"])

    def test_blocked_inbound_backtrack_reopens_water_delivery(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.inbound_backtrack:
            self.skipTest("Build the inbound backtrack Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED17_INBOUND_BACKTRACK_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "5cf44c1bdac189074e0c19aa0f01b21c8b088bfafc691e46a49f678eeb1e6b42")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 2 * DAY, start["cursor"]
        self.assertEqual(start["ants"][8]["carried_ug"], (0, 136, 0, 0))

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(control["ants"][2]["stage"], 4)
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2]
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 147, reference=146))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (140, 147))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        self.assertEqual(frame["ants"][2]["stage"], 3)
        events = tuple(facts(core, frame["cursor"], cursor))
        retreat = next(e for e in events if e.actor == 14 and KINDS[e.kind] == "Moved")
        self.assertEqual(retreat.time, 7_430_406_947)
        self.assertGreater(retreat.position[2], start["ants"][14]["position_m"][2])
        pickup = next(e for e in events if e.actor == 14 and KINDS[e.kind] == "FoodCollected" and e.id > retreat.id)
        self.assertGreater(pickup.mass[2], 0)
        intake = next(e for e in events if e.actor == 14 and KINDS[e.kind] == "CargoIngested" and e.id > pickup.id)
        returned = next(e for e in events if e.actor == 14 and e.id > intake.id and
                        KINDS[e.kind] == "Moved" and e.position[1] < 0)
        meal = next(e for e in events if e.actor == 14 and e.id > returned.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2])
        self.assertEqual(meal.mass[2], 48)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, retreat.time - 1, stop, end, frame["cursor"])

    def test_level_approach_at_shaft_lip_reopens_sugar_delivery(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.horizontal_lip_yield:
            self.skipTest("Build the horizontal shaft lip Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_HORIZONTAL_LIP_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "b20c6261df45b9ab259e802b047820a8576f20a86ec1225088f7ac0d8191170e")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + 3 * HOUR, start["cursor"]
        self.assertEqual((start["ants"][9]["crop_ug"][0], start["ants"][24]["crop_ug"][0]), (575, 673))

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 148, reference=147))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (141, 148))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        sidestep = next(e for e in events if e.actor == 9 and KINDS[e.kind] == "Moved")
        self.assertEqual(sidestep.time, 12_960_015_302)
        returned = next(e for e in events if e.actor == 24 and e.id > sidestep.id and
                        KINDS[e.kind] == "Moved" and e.position[1] < 0)
        meal = next(e for e in events if e.actor == 24 and e.id > returned.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual(meal.mass[0], 100)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, sidestep.time - 1, stop, end, frame["cursor"])

    def test_loaded_waiter_can_clear_the_entrance_before_its_first_inbound_leg(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.loaded_entrance_yield:
            self.skipTest("Build the loaded entrance clearance Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED3_LOADED_ENTRANCE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "81d6b60398cc003a8debf07f7058701649a57c2ea23b43ea0556fee0b449a2e9")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = start["time_ms"] + HOUR, start["cursor"]
        self.assertEqual(start["ants"][24]["carried_ug"], (0, 147, 0, 0))
        self.assertEqual(start["ants"][9]["crop_ug"][0], 416)

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(control["ants"][24]["position_m"], start["ants"][24]["position_m"])
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 149, reference=148))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (142, 149))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        end = core.call(f"ADVANCE {stop}")
        frame = checkpoint(end)
        events = tuple(facts(core, frame["cursor"], cursor))
        sidestep = next(e for e in events if e.actor == 24 and KINDS[e.kind] == "Moved")
        self.assertEqual(sidestep.time, 13_996_829_227)
        following = next(e for e in events if e.actor == 12 and e.id > sidestep.id and KINDS[e.kind] == "Moved")
        self.assertTrue(any(e.actor == 9 and e.id > following.id and KINDS[e.kind] == "Moved" and e.position[1] < 0
                            for e in events))
        meal = next(e for e in events if e.actor == 12 and e.id > following.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual(meal.mass[0], 51)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, sidestep.time - 1, stop, end, frame["cursor"])

    def test_visible_entrance_queue_reopens_seed_two_supply(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.entrance_queue_clearance:
            self.skipTest("Build the entrance queue clearance Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        evidence = ROOT / "research/single_nest/evidence"
        cases = (
            (148, "SEED2_AT_ENTRANCE_QUEUE_CUT.awstate.gz",
             "f28c6362d2f34623f1b7934bf57fb713550a30461d609c95d154c51278606bb2",
             8, 20, 8, 19_699_216_834, 10, 77),
            (149, "SEED2_OCCLUDED_LIP_QUEUE_CUT.awstate.gz",
             "473937707620de61894b61a9f5dc47e1fad624a003e5a1870cd1fbf85fadc724",
             4, 9, 20, 10_886_400_266, 20, 100),
        )
        for reference, fixture, digest, hours, yielding, entering, step_time, donor, dose in cases:
            with self.subTest(reference=reference):
                original = decompress((evidence / fixture).read_bytes())
                self.assertEqual(sha256(original).hexdigest(), digest)
                start = checkpoint(original)
                world = start["world"]
                stop, cursor = start["time_ms"] + hours * HOUR, start["cursor"]

                path.write_bytes(original)
                core.call(f"LOAD_SNAPSHOT {slot} {world}")
                control = checkpoint(core.call(f"ADVANCE {stop}"))
                self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                                     for e in facts(core, control["cursor"], cursor)))

                path.write_bytes(fork_cut(core, folder, original, 150, reference=reference))
                treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
                self.assertEqual((treatment["schema"], treatment["physics"]), (143, 150))
                for field in ("ants", "geometry", "sources", "introduced", "stored"):
                    self.assertEqual(treatment[field], start[field])
                final = core.call(f"ADVANCE {stop}")
                frame = checkpoint(final)
                events = tuple(facts(core, frame["cursor"], cursor))
                sidestep = next(e for e in events if e.actor == yielding and KINDS[e.kind] == "Moved")
                self.assertEqual(sidestep.time, step_time)
                landed = next(e for e in events if e.actor == entering and e.id > sidestep.id and
                              KINDS[e.kind] == "Moved" and e.position[1] < 0)
                meal = next(e for e in events if e.actor == donor and e.id > landed.id and
                            KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
                self.assertEqual(meal.mass[0], dose)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")
                verify_continuation(core, slot, world, sidestep.time - 1, stop, final, frame["cursor"],
                                    restart_slot=f"{reference:032x}")

    def test_pending_connector_drink_restores_without_changing_legacy_facts(self):
        from tools.verify_supply_continuity import verify_continuation

        core = self.live.core()
        if not core.connector_meal_restore:
            self.skipTest("Build the connector meal restore fix")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        fixture = ROOT / "research/single_nest/evidence/SEED17_PENDING_CONNECTOR_MEAL.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "7914ec7c305c8c3a84b18e16a3e6e2b90f54b2e2eb8446a4a889e5a666847abc")
        start = checkpoint(original, forager_routes=True)
        self.assertEqual(start["physics"], 147)
        self.assertEqual(start["forager_routes"][11]["action"], 8_594_552)
        self.assertEqual(start["ants"][11]["carried_ug"], (0, 0, 1, 0))

        world = start["world"]
        (folder / (slot + ".awstate")).write_bytes(original)
        initial = core.call(f"LOAD_SNAPSHOT {slot} {world}")
        self.assertEqual(sha256(initial).hexdigest(),
                         "04e9779c544f37504f19e74211f5b229e0c31a39ce3e2f1790b36134e5af5fb5")
        stop = 20_865_618_954
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], start["cursor"]))
        drink = next(e for e in events if e.actor == 11 and KINDS[e.kind] == "CargoIngested")
        self.assertEqual((drink.time, drink.mass), (stop, (0, 0, 1, 0)))
        self.assertEqual(frame["ants"][11]["carried_ug"], (0, 0, 0, 0))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, stop - 1, stop, final, frame["cursor"])

    def test_supported_step_reopens_sugar_handoff_even_without_thirst(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.cross_level_sugar:
            self.skipTest("Build the supported sugar handoff Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_CROSS_LEVEL_SUGAR_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "de7a3bab7a0aad32a3672a5bbc9cb18a13f49db56189bcca755cf4fde903af12")
        start = checkpoint(original)
        world = start["world"]
        stop, cursor = 15_276_975_917, start["cursor"]
        self.assertLess(start["ants"][8]["position_m"][1], start["ants"][2]["position_m"][1])
        self.assertGreater(start["ants"][8]["crop_ug"][0], 800)

        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(control["ants"][2]["stage"], 4)
        self.assertFalse(any(KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0]
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 151, reference=150))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (144, 151))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        self.assertEqual(frame["ants"][2]["stage"], 3)
        events = tuple(facts(core, frame["cursor"], cursor))
        step = next(e for e in events if e.actor == 8 and KINDS[e.kind] == "Moved" and
                    e.position[1] == start["ants"][2]["position_m"][1])
        self.assertEqual(step.time, 15_255_770_339)
        meal = next(e for e in events if e.actor == 8 and e.id > step.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual((meal.time, meal.mass), (15_255_772_339, (88, 0, 12, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, step.time - 1, stop, final, frame["cursor"])

    def test_same_cell_food_has_a_legal_loaded_pickup_stance(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.contact_pickup_stance:
            self.skipTest("Build the food contact clearance Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_LOADED_PICKUP_STANCE_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "372d72f9016ab6997b36703c5e2c03fce0de72f223f4d33b6c9ab09f26aa92ed")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = start["time_ms"] + 6 * 3_600_000
        self.assertGreater(start["sources"][4]["stock_ug"][0], 300_000)

        path.write_bytes(fork_cut(core, folder, original, 151, reference=150))
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        old_facts = tuple(facts(core, control["cursor"], cursor))
        self.assertFalse(any(KINDS[e.kind] == "FoodCollected" for e in old_facts))
        for worker in (10, 20):
            self.assertGreater(sum(e.actor == worker and e.resource == 4 and
                                   KINDS[e.kind] == "ActionRejected" and OUTCOMES[e.outcome] == "Blocked"
                                   for e in old_facts), 500)

        path.write_bytes(fork_cut(core, folder, original, 153, reference=150))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (146, 153))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        step = next(e for e in events if e.actor == 10 and KINDS[e.kind] == "Moved")
        self.assertEqual(step.position, (-0.005, 0.001, -0.00025))
        pickup = next(e for e in events if e.actor == 10 and e.id > step.id and
                      KINDS[e.kind] == "FoodCollected" and e.resource == 4)
        self.assertGreater(pickup.mass[0], 0)
        returned = next(e for e in events if e.actor == 10 and e.id > pickup.id and
                        KINDS[e.kind] == "Moved" and e.position[1] < start["surface"]["origin_m"][1])
        meal = next(e for e in events if e.actor == 10 and e.id > returned.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual((meal.time, meal.mass), (23_173_145_225, (88, 0, 12, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, step.time - 1, stop, final, frame["cursor"])

    def test_pickup_clearance_preserves_the_first_reachable_food_approach(self):
        from tools.verify_supply_continuity import fork_cut, history_digest

        core = self.live.core()
        if not core.contact_pickup_stance:
            self.skipTest("Build the food contact clearance Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_FIRST_FEEDER_APPROACH_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "8221cf17877d0eee08f183512204284fcbd4cecaa1727f2e1cd8722f0518ba34")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = 3_932_370_495
        digests = {}
        for model in (151, 152, 153):
            path.write_bytes(fork_cut(core, folder, original, model, reference=151))
            core.call(f"LOAD_SNAPSHOT {slot} {world}")
            end = checkpoint(core.call(f"ADVANCE {stop}"))
            collection = [e for e in facts(core, end["cursor"], cursor) if e.actor == 9 and
                          KINDS[e.kind] == "FoodCollected"]
            if model == 152:
                self.assertEqual(collection, [])
            else:
                self.assertEqual([(e.time, e.resource, e.mass) for e in collection],
                                 [(stop, 4, (400, 364, 600, 0))])
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")
            digests[model] = history_digest(core, cursor, end["cursor"])
        self.assertEqual(digests[151], digests[153])

    def test_local_route_clearance_restores_collection_return_and_queen_sugar(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.surface_food_return:
            self.skipTest("Build the local food and return paths Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_SURFACE_ROUTE_RECOVERY_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "875159679ed232baf717de25ada4ab4fdd213c7637517f69128a67f681ca1219")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = start["time_ms"] + 6 * 3_600_000
        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any(KINDS[e.kind] == "FoodCollected" or
                             (KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 154, reference=153))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (147, 154))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        flank = next(e for e in events if e.actor == 17 and KINDS[e.kind] == "Moved" and
                     e.position == (-0.00175, 0.001, -0.00175))
        pickup = next(e for e in events if e.actor == 17 and e.id > flank.id and
                      KINDS[e.kind] == "FoodCollected" and e.resource == 4)
        self.assertEqual((pickup.time, pickup.mass), (54_864_036_812, (401, 0, 599, 0)))
        ingest = next(e for e in events if e.actor == 17 and e.id > pickup.id and
                      KINDS[e.kind] == "CargoIngested" and e.resource == 4)
        returned = next(e for e in events if e.actor == 17 and e.id > ingest.id and
                        KINDS[e.kind] == "Moved" and e.position[1] < 0)
        self.assertEqual(returned.time, 54_864_339_445)
        meal = next(e for e in events if e.actor == 49 and e.id > returned.id and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[0])
        self.assertEqual((meal.time, meal.mass), (54_884_289_137, (100, 0, 0, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, flank.time - 1, stop, final, frame["cursor"])

    def test_wick_prefix_recovers_paid_water_from_seed_three_cut(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.wick_approach_prefix:
            self.skipTest("Build the local wick approach Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED3_WICK_PREFIX_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "e6e112ea420763112cc7768ee8846d9e4afb1ad684d9cc4276ef5e936f356a7e")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = 7_858_080_000
        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertEqual(control["ants"][2]["stage"], 4)
        self.assertFalse(any(e.mass[2] and (KINDS[e.kind] == "FoundressWaterIngested" or
                             (KINDS[e.kind] == "NutritionTransferred" and e.payload == 2))
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 155, reference=154))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (148, 155))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        self.assertEqual(frame["ants"][2]["stage"], 3)
        events = tuple(facts(core, frame["cursor"], cursor))
        step = next(e for e in events if e.actor == 2 and KINDS[e.kind] == "Moved")
        meal = next(e for e in events if e.id > step.id and e.actor == 18 and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2])
        self.assertEqual((meal.time, meal.mass), (7_781_869_191, (26, 0, 12, 0)))
        self.assertEqual(sum(e.mass[2] for e in events if e.actor == 2 and
                             KINDS[e.kind] == "FoundressWaterIngested"), 50)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, step.time - 1, stop, final, frame["cursor"])

    def test_blocked_crop_return_can_yield_then_feed_the_foundress(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.paid_return_yield:
            self.skipTest("Build the crop-loaded entrance yielding Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED3_PAID_RETURN_YIELD_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "24bb970089bccd668a554b5e537c30762e447c39c5d8efc2502ac78eb5e5efc8")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = start["time_ms"] + 3 * 3_600_000
        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any((e.actor in (17, 18) and KINDS[e.kind] == "Moved") or
                             (KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2])
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 156, reference=155))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (149, 156))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        sidestep = next(e for e in events if e.actor == 18 and KINDS[e.kind] == "Moved")
        self.assertEqual((sidestep.time, sidestep.position),
                         (11_404_813_397, (0.006, 0.001, 0.0)))
        surface_y = start["surface"]["origin_m"][1]
        resumed = next(e for e in events if e.actor == 17 and e.id > sidestep.id and
                       KINDS[e.kind] == "Moved" and e.position[1] < surface_y)
        self.assertEqual(resumed.time, 11_404_835_695)
        returned = next(e for e in events if e.actor == 18 and e.id > resumed.id and
                        KINDS[e.kind] == "Moved" and e.position[1] < surface_y)
        meal = next(e for e in events if e.id > returned.id and e.actor == 18 and
                    KINDS[e.kind] == "NutritionTransferred" and e.payload == 2 and e.mass[2])
        self.assertEqual((meal.time, meal.mass), (11_410_963_729, (15, 0, 50, 0)))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, sidestep.time - 1, stop, final, frame["cursor"])

    def test_blocked_departure_allows_paid_wick_intake_and_oral_gift(self):
        from tools.verify_supply_continuity import fork_cut, verify_continuation

        core = self.live.core()
        if not core.blocked_departure_drink:
            self.skipTest("Build the blocked departure drinking Core")
        folder = Path(self.live.workdir.name)
        slot = "a" * 32
        path = folder / (slot + ".awstate")
        fixture = ROOT / "research/single_nest/evidence/SEED2_BLOCKED_DEPARTURE_DRINK_CUT.awstate.gz"
        original = decompress(fixture.read_bytes())
        self.assertEqual(sha256(original).hexdigest(),
                         "1dcdb9aa772473057fdcb410b0e911009623ac428d4a1fa45d6d09f4062e1ed2")
        start = checkpoint(original)
        world, cursor = start["world"], start["cursor"]
        stop = start["time_ms"] + 3 * 3_600_000
        path.write_bytes(original)
        core.call(f"LOAD_SNAPSHOT {slot} {world}")
        control = checkpoint(core.call(f"ADVANCE {stop}"))
        self.assertFalse(any((e.actor == 20 and KINDS[e.kind] == "WorkerWaterIngested") or
                             (KINDS[e.kind] == "NutritionTransferred" and e.payload == 2)
                             for e in facts(core, control["cursor"], cursor)))

        path.write_bytes(fork_cut(core, folder, original, 157, reference=156))
        treatment = checkpoint(core.call(f"LOAD_SNAPSHOT {slot} {world}"))
        self.assertEqual((treatment["schema"], treatment["physics"]), (150, 157))
        for field in ("ants", "geometry", "sources", "introduced", "stored"):
            self.assertEqual(treatment[field], start[field])
        final = core.call(f"ADVANCE {stop}")
        frame = checkpoint(final)
        events = tuple(facts(core, frame["cursor"], cursor))
        drinks = [e for e in events if e.actor == 20 and KINDS[e.kind] == "WorkerWaterIngested"]
        first = drinks[0]
        self.assertEqual((first.time, first.resource, first.mass),
                         (19_440_875_433, 3, (0, 0, 25, 0)))
        meals = [e for e in events if e.id > first.id and e.actor == 20 and
                 KINDS[e.kind] == "NutritionTransferred" and e.payload == 2]
        self.assertEqual((sum(e.mass[2] for e in drinks),
                          sum(e.mass[0] for e in meals),
                          sum(e.mass[2] for e in meals)), (147, 311, 54))
        self.assertEqual(frame["ants"][2]["hydration_ug"], 127)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        verify_continuation(core, slot, world, first.time - 1, stop, final, frame["cursor"])

    def test_observatory_presets_preserve_native_geometry_and_resources(self):
        if not self.live.core().observatory:
            self.skipTest("The native core predates the M1 observatory")
        for name in ("open", "plugged", "absent"):
            with self.subTest(name=name):
                self.live.write("observatory", {"preset": name})
                self.live.write("clock", {"running": False})
                view = self.live.read("view", {})
                volume = self.live.read("volume", {"epoch": str(view["epoch"])})
                self.assertEqual((view["physics"], view["schema_version"], view["seed"]), (36, 29, "2"))
                self.assertEqual(view["external_supply"], name != "absent")
                self.assertEqual(bool(view["terrain"]["openings"]), name != "plugged")
                self.assertEqual((volume["world_id"], volume["revision"]), (view["world_id"], view["terrain"]["revision"]))
                self.assertEqual(len(view["ants"]), 1)
                with self.assertRaises(ValueError):
                    self.live.read("volume", {"epoch": str(view["epoch"] - 1)})

    def test_single_nest_lays_and_transports_brood_before_workers_open_it(self):
        core = self.live.core()
        if not core.single_nest:
            self.skipTest("The native core predates sealed founding")
        self.live.write("single-nest", {"seed": 2, "model": "reference"})
        self.live.write("clock", {"running": False})
        initial = self.live.frame
        self.assertEqual((initial["schema"], initial["physics"], initial["geometry"]["quantum_m"]), (31, 38, .00025))
        self.assertEqual(len(initial["geometry"]["voids"]), 1)
        self.assertFalse(self.live.read("view", {})["terrain"]["openings"])
        queen, = initial["ants"].values()
        self.assertEqual((queen["caste"], queen["stage"]), (1, 3))

        early = checkpoint(core.call(f"ADVANCE {5 * DAY}"))
        early_facts = [fact.packet() for fact in facts(core, early["cursor"])]
        born = next(fact for fact in early_facts if fact["kind"] == "AntBorn")
        self.assertGreater(born["position_m"][0], queen["position_m"][0])
        self.assertEqual(early["ants"][int(born["actor"])]["mother"], queen["id"])
        self.assertTrue(any(fact["kind"] == "Moved" and fact["actor"] == queen["id"]
                            and fact["motion"]["duration_ms"] > 0 for fact in early_facts))
        self.assertTrue(any(fact["kind"] == "BroodMoved" and fact["related"] == queen["id"] for fact in early_facts))
        self.assertFalse(early["edits"])

        later_raw = core.call(f"ADVANCE {60 * DAY}")
        later = checkpoint(later_raw)
        evidence = [fact.packet() for fact in facts(core, later["cursor"])
                    if KINDS[fact.kind] in {"StageChanged", "SoilExcavated", "SoilDropped", "FoodDelivered"}]
        worker = next(fact for fact in evidence if fact["kind"] == "StageChanged" and fact["stage"] == "Adult")
        dig = next(fact for fact in evidence if fact["kind"] == "SoilExcavated")
        delivery = next(fact for fact in evidence if fact["kind"] == "FoodDelivered")
        self.assertEqual(worker["actor"], dig["actor"])
        self.assertEqual(dig["actor"], delivery["actor"])
        self.assertLess(int(worker["id"]), int(dig["id"]))
        self.assertLess(int(dig["id"]), int(delivery["id"]))
        self.assertTrue(later["soil_piles"])
        self.assertTrue(all(pile["volume_mm3"] > 0 for pile in later["soil_piles"]))

    def test_default_viewer_snapshot_keeps_only_a_tail_and_resumes_with_identical_facts(self):
        core = self.live.core()
        if not core.single_nest:
            self.skipTest("The native core predates compact continuation")
        self.live.write("single-nest", {"seed": 2, "model": "reference"})
        with self.live.lock:
            self.live.running = False
            original = core.call(f"ADVANCE {65 * DAY}")
            self.live.publish(original)
            tip = self.live.frame["cursor"]
        self.live.write("save", {"name": "Compact nest", "mode": "snapshot"})
        self.live.write("save", {"name": "Compact nest", "mode": "archive"})
        files = {entry["mode"]: entry for entry in self.live.list_saves()["entries"]}
        floor = files["snapshot"]["history_floor"]
        self.assertEqual(tip - floor, 2048)
        self.assertLess(files["snapshot"]["size_bytes"], files["archive"]["size_bytes"])
        path = self.live.saves / "Compact nest.awstate"
        saved_bytes = path.read_bytes()
        tail = core.call(f"FACTS_AFTER {floor} 8")
        expected = core.call(f"ADVANCE {66 * DAY}")
        end = checkpoint(expected)

        def suffix():
            cursor = tip
            packets = []
            while cursor < end["cursor"]:
                packet = core.call(f"FACTS_AFTER {cursor} 512")
                rows = read_live_events(packet, end, after=cursor)
                self.assertTrue(rows)
                packets.append(packet)
                cursor = int(rows[-1]["id"])
            return packets

        expected_facts = suffix()
        with self.live.lock:
            self.live.publish(expected)
            self.live.load("Compact nest", "archive")
            self.assertEqual(core.call("FRAME"), original)
            self.live.load("Compact nest", "snapshot")
            self.assertEqual(core.call("FRAME"), original)
            self.assertEqual(core.call("FACTS_AFTER 0 8"), tail)
            self.assertEqual(self.live.read("view", {})["history_floor"], floor)
            with self.assertRaisesRegex(ValueError, "predates"):
                self.live.read("fact", {"id": str(floor)})
            with self.assertRaisesRegex(ValueError, "Full history"):
                self.live.save("Cannot archive", False, "archive")
            self.assertEqual(core.call(f"ADVANCE {66 * DAY}"), expected)
            self.assertEqual(suffix(), expected_facts)
        path.write_bytes(saved_bytes[:-9] + bytes([saved_bytes[-9] ^ 1]) + saved_bytes[-8:])
        with self.assertRaisesRegex(ValueError, "checksum"):
            self.live.write("load", {"name": "Compact nest", "mode": "snapshot"})
        self.assertEqual(core.call("FRAME"), expected)

    def test_anatomical_nest_commits_birth_carry_and_exact_continuation(self):
        core = self.live.core()
        if not core.anatomical:
            self.skipTest("The native core predates the anatomical nest")
        # The demonstration fixture has a completed carry on both platforms.
        # The separate platform receipt retains the seed 2 trajectory divergence.
        self.live.write("single-nest", {"seed": 3, "model": "anatomical"})
        self.live.write("clock", {"running": False})
        initial = self.live.frame
        self.assertEqual((initial["schema"], initial["physics"]), (32, 39))
        self.assertEqual(len(initial["geometry"]["voids"]), 1)
        self.assertFalse(self.live.read("view", {})["terrain"]["openings"])
        queen, = initial["ants"].values()
        body = live_bodies(core.call("BODY_STATES"), initial)[queen["id"]]
        self.assertAlmostEqual(dist(body["mouth_m"], body["abdomen_tip_m"]), .0085)
        with self.live.lock:
            original = core.call(f"ADVANCE {12 * DAY}")
            self.live.publish(original)
        cut = self.live.frame
        recorded = [f.packet() for f in facts(core, cut["cursor"])]
        lay = next(e for e in recorded if e["kind"] == "AntBorn")
        self.assertLess(dist(lay["position_m"],body["abdomen_tip_m"]), .0015)
        self.assertGreater(dist(lay["position_m"],queen["position_m"]), .004)
        care = [e for e in recorded if e.get("action", {}).get("phase") == "Completed" and e["actor"] == queen["id"]]
        pickup = next(e for e in care if e["action"]["act"] == "Pick up brood")
        transport = next(e for e in care if e["action"]["act"] == "Transport brood" and e["related"] == pickup["related"])
        place = next(e for e in care if e["action"]["act"] == "Place brood" and e["related"] == pickup["related"]
                     and int(e["id"]) > int(transport["id"]))
        self.assertLess(pickup["time_ms"],transport["time_ms"])
        self.assertLess(transport["time_ms"],place["time_ms"])
        self.assertNotEqual(place["position_m"],pickup["position_m"])
        self.assertGreater(len({e["related"] for e in care if e["related"]}), 2)
        self.assertTrue(any(e["action"]["act"]=="Clean brood" for e in care))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        self.live.write("save", {"name": "Anatomical", "mode": "snapshot"})
        self.live.write("save", {"name": "Anatomical", "mode": "archive"})
        future = core.call(f"ADVANCE {13 * DAY}")
        expected = core.call(f"FACTS_AFTER {cut['cursor']} 512")
        for mode in ("archive", "snapshot"):
            with self.live.lock:
                self.live.load("Anatomical", mode)
                self.assertEqual(core.call("FRAME"), original)
                core.call(f"ADVANCE {12 * DAY + HOUR}")
                self.assertEqual(core.call(f"ADVANCE {13 * DAY}"), future)
                self.assertEqual(core.call(f"FACTS_AFTER {cut['cursor']} 512"), expected)
        self.live.write("single-nest", {"seed": 3, "model": "anatomical"})
        self.live.write("clock", {"running": False})
        with self.live.lock:
            suspended = core.call(f"ADVANCE {pickup['time_ms']}")
            self.live.publish(suspended)
            bodies = live_bodies(core.call("BODY_STATES"), self.live.frame)
            self.assertEqual(bodies[queen["id"]]["held_id"], pickup["related"])
            self.live.save("In custody", False, "snapshot")
            settled = core.call(f"ADVANCE {place['time_ms']+1}")
            self.live.load("In custody", "snapshot")
            self.assertEqual(core.call("FRAME"), suspended)
            self.assertEqual(core.call(f"ADVANCE {place['time_ms']+1}"), settled)

    def test_anatomical_nest_excavates_delivers_and_restores_late(self):
        core = self.live.core()
        if not core.anatomical:
            self.skipTest("The native core predates the anatomical nest")
        self.live.write("single-nest", {"model": "anatomical", "seed": 3})
        self.live.write("clock", {"running": False})
        with self.live.lock:
            original = core.call(f"ADVANCE {60 * DAY}")
            self.live.publish(original)
            cut = self.live.frame
            chain = [f.packet() for f in facts(core, cut["cursor"])
                     if KINDS[f.kind] in ("StageChanged", "SoilExcavated", "SoilDropped", "FoodCollected", "FoodDelivered")]
            dig = next(e for e in chain if e["kind"] == "SoilExcavated")
            drop = next(e for e in chain if e["kind"] == "SoilDropped")
            delivery = next(e for e in chain if e["kind"] == "FoodDelivered")
            collected = next(e for e in chain if e["kind"] == "FoodCollected" and e["actor"] == delivery["actor"])
            self.assertEqual(drop["actor"], dig["actor"])
            self.assertEqual(drop["payload"], dig["payload"])
            self.assertGreater(sum(delivery["mass_ug"]), 0)
            self.assertLess(int(collected["id"]), int(delivery["id"]))
            self.assertTrue(any(e["kind"] == "StageChanged" and e["stage"] == "Adult" and
                                e["actor"] == delivery["actor"] for e in chain))
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")
            for mode in ("archive", "snapshot"):
                self.live.save("After delivery", False, mode)
            expected = core.call(f"ADVANCE {61 * DAY}")
            for mode in ("archive", "snapshot"):
                self.live.load("After delivery", mode)
                self.assertEqual(core.call("FRAME"), original)
                if mode == "snapshot":
                    self.assertEqual(cut["cursor"]-self.live.history_floor, 2048)
                    self.assertEqual(len({e["id"] for e in self.live.actions}), len(self.live.actions))
                self.assertEqual(core.call(f"ADVANCE {61 * DAY}"), expected)

    def test_founder_death_shown_in_the_view_matches_its_terminal_budget(self):
        from tools.qualify_founder_access import death_boundary

        core = self.live.core()
        if not core.mouth_access:
            self.skipTest("Build the Physics 40 Core")
        for command in ("NEW_ANATOMICAL_NEST", "NEW_ORAL_NEST"):
            with self.subTest(command=command):
                request = f"{command} 9201 1 250 80 plugged 1955 reachable finite"
                self.live.install(core.call(request), running=False)
                final = checkpoint(core.call(f"ADVANCE {90 * DAY}"))
                death = next(f.packet() for f in facts(core, final["cursor"])
                             if KINDS[f.kind] == "AntDied" and f.actor == 2)
                before = death_boundary(core, request, death)
                self.assertEqual(before["time_ms"], death["time_ms"] - 1)
                self.live.publish(core.call("FRAME"))
                queen = next(a for a in self.live.read("view", {})["ants"] if a["id"] == "2")
                self.assertEqual((queen["stage"], queen["death_cause"]), ("Dead", death["death_cause"]))
                reserve = {"Dehydration": "hydration_ug", "Energy depleted": "energy_nj"}[queen["death_cause"]]
                self.assertEqual(queen[reserve], 0)

    def test_portable_mouth_approach_keeps_the_first_step_and_canonical_history(self):
        core = self.live.core()
        if not core.mouth_access:
            self.skipTest("Build the Physics 40 Core")
        core.call("NEW_ORAL_NEST 9202 2 250 80 plugged 1955 reachable finite")
        cut = checkpoint(core.call(f"ADVANCE {5 * DAY}"))
        self.assertEqual((cut["physics"], cut["cursor"]), (40, 347))
        digest = sha256(core.call("FACTS_AFTER 0 512")).hexdigest()
        self.assertEqual(digest, "6b6db69fa667c2091a1a2ddeac32b35dd276beaa5e937f06042ca8ba4b36c7c2")

    def test_oral_depot_meal_uptake_and_both_save_modes(self):
        core = self.live.core()
        if not core.mouth_access:
            self.skipTest("Build the Physics 40 Core")
        self.live.install(core.call("NEW_ORAL_NEST 9203 3 250 80 plugged 1955 reachable finite"), running=False)
        end = 90 * DAY
        def next_event(target):
            self.assertEqual(core.call(f"FIND_NEXT_MILESTONE {target} 0"), b"")
            while checkpoint(core.call("FRAME"))["time_ms"] < end:
                reply = core.call(f"ADVANCE_UNTIL {end} {target}")
                self.assertNotEqual(reply, b"exhausted", target)
                if reply:
                    return decode_fact(reply)[1]
            self.fail(f"No {target} by day 90")

        delivery = next_event("delivery")
        self.assertEqual(KINDS[delivery.kind], "FoodDelivered")
        meal = next_event("queen-meal")
        self.assertEqual((KINDS[meal.kind], meal.actor), ("FoundressNestMeal", 2))
        self.assertGreater(sum(meal.mass), 0)
        self.assertGreater(meal.time, delivery.time)
        absorbed = next_event("queen-uptake")
        self.assertGreater(absorbed.time, meal.time)
        self.assertEqual(absorbed.actor, 2)
        self.assertGreater(absorbed.mass[0], 0)
        original = core.call("FRAME")
        self.live.publish(original)
        cut = self.live.frame
        self.assertEqual(cut["time_ms"], absorbed.time)
        self.assertNotEqual(meal.position, cut["colonies"][meal.colony]["position_m"])
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        for mode in ("archive", "snapshot"):
            self.live.save("Oral contact", False, mode)
        expected = core.call(f"ADVANCE {absorbed.time + DAY}")
        after = core.call(f"FACTS_AFTER {cut['cursor']} 512")
        self.assertTrue(after)
        for mode in ("archive", "snapshot"):
            with self.subTest(mode=mode):
                self.live.load("Oral contact", mode)
                self.assertEqual(core.call("FRAME"), original)
                self.assertEqual(core.call(f"ADVANCE {absorbed.time + DAY}"), expected)
                self.assertEqual(core.call(f"FACTS_AFTER {cut['cursor']} 512"), after)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_late_worker_contacts_have_a_portable_canonical_cut(self):
        core = self.live.core()
        if not core.mouth_access:
            self.skipTest("Build the Physics 40 Core")
        core.call("NEW_ORAL_NEST 9203 3 250 80 plugged 1955 reachable finite")
        frame = core.call(f"ADVANCE {90 * DAY}")
        self.assertEqual(checkpoint(frame)["cursor"], 33892)
        self.assertEqual(sha256(frame).hexdigest(), "72d70b9f54a994cff6f7a525693c7bfa111b0fb2e1da9570a4babf0d194ed3fb")
        pages = sha256()
        for cursor in range(0, 33892, 512):
            pages.update(core.call(f"FACTS_AFTER {cursor} 512"))
        self.assertEqual(pages.hexdigest(), "cfdd8dded0b4ff95e52626baf021b450e4bd55879307f3c553def163f645c1db")

    def test_worker_feeds_queen_with_paid_cargo_and_restores_the_next_uptake(self):
        core = self.live.core()
        if not core.adult_offers:
            self.skipTest("Build the Physics 41 Core")
        self.live.install(core.call("NEW_OFFER_NEST 9203 3 250 80 plugged 1955 reachable finite"), running=False)
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (34, 41))
        core.call("ADVANCE 5082175761")
        water = decode_fact(core.call("FIND_MILESTONE queen-gift"))[1]
        self.assertEqual((water.payload, tuple(water.mass)), (2, (0, 0, 20, 0)))
        before = core.call("FRAME")
        self.live.publish(before)
        positions = live_bodies(core.call("BODY_STATES"), self.live.frame)
        self.assertLessEqual(dist(positions["23"]["mouth_m"], positions["2"]["mouth_m"]), .00065)
        donor_before = founding_balance(core, self.live.frame, 23)
        queen_before = self.live.read("life", {"id": "2"})["balance"]
        self.assertEqual(queen_before["time_ms"], 5082175761)
        self.assertEqual(core.call("FRAME"), before)
        for mode in ("archive", "snapshot"):
            self.live.save("Before oral exchange", False, mode)
        self.assertEqual(core.call("FIND_NEXT_MILESTONE queen-gift 0"), b"")
        donor = decode_fact(core.call("ADVANCE_UNTIL 5082175762 queen-gift"))[1]
        transfer_cut = checkpoint(core.call("FRAME"))
        donor_after = founding_balance(core, transfer_cut, 23)
        queen_after = founding_balance(core, transfer_cut, 2)
        self.assertEqual(tuple(b-a for b, a in zip(donor_before["crop_ug"], donor_after["crop_ug"])), tuple(donor.mass))
        self.assertEqual(tuple(a-b for a, b in zip(queen_after["crop_ug"], queen_before["crop_ug"])), tuple(donor.mass))
        expected = core.call("ADVANCE 5097600000")
        self.assertEqual((donor.id, donor.time, donor.actor, donor.payload, tuple(donor.mass)),
                         (18938, 5082175762, 23, 2, (12, 0, 88, 0)))
        for mode in ("archive", "snapshot"):
            with self.subTest(mode=mode):
                self.live.load("Before oral exchange", mode)
                self.assertEqual(core.call("FRAME"), before)
                self.assertEqual(core.call("FIND_NEXT_MILESTONE queen-gift 0"), b"")
                self.assertEqual(decode_fact(core.call(f"ADVANCE_UNTIL {donor.time} queen-gift"))[1], donor)
                self.assertEqual(core.call("FIND_NEXT_MILESTONE queen-uptake 0"), b"")
                uptake = decode_fact(core.call("ADVANCE_UNTIL 5097600000 queen-uptake"))[1]
                self.assertEqual((uptake.time, uptake.actor, tuple(uptake.mass)), (5097600000, 2, (12, 0, 88, 0)))
                self.assertEqual(core.call("FRAME"), expected)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_loaded_worker_unloads_at_its_wall_mouth_and_restores_the_handling_transaction(self):
        core = self.live.core()
        if not core.anatomical_handoff:
            self.skipTest("Build the Physics 43 Core")
        request = "NEW_MOUTH_HANDOFF_NEST 9202 2 250 80 plugged 1955 reachable finite"
        self.live.install(core.call(request), running=False)
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (36, 43))
        handoff_ms = 9_190_050_198  # First positive wall delivery in the published seed-2 receipt.
        before = core.call(f"ADVANCE {handoff_ms - 1}")
        self.live.publish(before)
        cut = self.live.frame
        self.assertEqual(core.call("FIND_MILESTONE wall-delivery"), b"")
        self.live.save("Loaded on wall", False, "snapshot")
        completed = core.call(f"ADVANCE {handoff_ms}")
        match = decode_fact(core.call("FIND_MILESTONE wall-delivery"))[1]
        self.assertEqual((KINDS[match.kind], match.payload, match.actor, match.time), ("FoodDelivered", 1, 13, handoff_ms))
        ant = cut["ants"][match.actor]
        depot = cut["colonies"][match.colony]
        self.live.publish(completed)
        body = live_bodies(core.call("BODY_STATES"), self.live.frame)[str(match.actor)]
        self.assertGreater(dist(ant["position_m"], depot["position_m"]), .002)
        self.assertLessEqual(dist(body["mouth_m"], depot["position_m"]), .00065)
        self.assertEqual(tuple(ant["carried_ug"]), tuple(match.mass))
        self.assertGreater(match.mass[0], 0)
        after = checkpoint(completed)
        self.assertEqual(tuple(after["ants"][match.actor]["carried_ug"]), (0, 0, 0, 0))
        delta = tuple(b - a for a, b in zip(cut["stored"], after["stored"]))
        self.assertEqual(delta, tuple(match.mass))
        self.assertEqual(after["ants"][match.actor]["position_m"], ant["position_m"])
        self.assertEqual(decode_fact(core.call("FIND_MILESTONE wall-delivery"))[1], match)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        page = core.call(f"FACTS_AFTER {cut['cursor']} 512")
        # Publish full history before loading the deliberately bounded snapshot.
        self.live.save("Delivered from wall", False, "archive")
        end = match.time + HOUR
        continued = core.call(f"ADVANCE {end}")
        self.live.load("Loaded on wall", "snapshot")
        self.assertEqual(core.call("FRAME"), before)
        self.assertEqual(core.call(f"ADVANCE {match.time}"), completed)
        self.assertEqual(core.call(f"FACTS_AFTER {cut['cursor']} 512"), page)

        # Full replay must validate the historical mouth pose as well as the current ledger.
        self.live.load("Delivered from wall", "archive")
        self.assertEqual(core.call("FRAME"), completed)
        self.assertEqual(core.call(f"ADVANCE {end}"), continued)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_familiar_return_replays_the_first_reassessment_without_warping_the_worker(self):
        core = self.live.core()
        if not core.familiar_return:
            self.skipTest("Build the Physics 44 Core")
        self.live.install(core.call("NEW_FAMILIAR_RETURN_NEST 9202 2 250 80 plugged 1955 reachable finite"), running=False)
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (37, 44))
        self.assertTrue(self.live.frame["flags"]["founding_habitat"]["familiar_return"])
        arrival = 3_966_699_773
        frame = core.call(f"ADVANCE {arrival - 1}")
        self.live.publish(frame)
        cursor = self.live.frame["cursor"]
        for mode in ("archive", "snapshot"):
            self.live.save("Approaching a familiar berth", False, mode)
        end = arrival + MINUTE
        continued = core.call(f"ADVANCE {end}")
        page = core.call(f"FACTS_AFTER {cursor} 512")
        move = decode_fact(core.call("FACTS_AFTER 10467 1")[4:])[1]
        self.assertEqual((KINDS[move.kind], move.actor, move.time, move.position),
                         ("Moved", 6, arrival, (0, -.00175, .002)))
        self.assertEqual(move.packet()["motion"]["duration_ms"], 50)
        for mode in ("archive", "snapshot"):
            with self.subTest(mode=mode):
                self.live.load("Approaching a familiar berth", mode)
                self.assertEqual(core.call("FRAME"), frame)
                self.assertEqual(core.call(f"ADVANCE {end}"), continued)
                self.assertEqual(core.call(f"FACTS_AFTER {cursor} 512"), page)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_variable_nest_preserves_seeded_laying_and_finite_supply_on_restore(self):
        core = self.live.core()
        if not core.variable_nest:
            self.skipTest("Build the Physics 45 Core")
        request = "NEW_VARIABLE_NEST 9803 3 250 80 plugged 1955 reachable finite sheltered mineral"
        initial = core.call(request)
        self.live.install(initial, running=False)
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (38, 45))
        sources = [source for source in self.live.frame["sources"].values() if source["position_m"][1] == 0]
        self.assertEqual(len(sources), 4)
        self.assertEqual(tuple(map(sum, zip(*(source["stock_ug"] for source in sources)))), (6000, 3000, 18000, 0))

        cut = core.call(f"ADVANCE {4 * DAY + 12 * HOUR}")
        self.live.publish(cut)
        for mode in ("archive", "snapshot"):
            self.live.save("Variable founding", False, mode)
        end = 7 * DAY
        finished = core.call(f"ADVANCE {end}")
        cursor = checkpoint(finished)["cursor"]
        attempts = [event.time for event in facts(core, cursor) if KINDS[event.kind] == "ReproductionAttempt"]
        bout = [time for time in attempts if time < attempts[0] + DAY]
        spacings = [b - a for a, b in zip(bout, bout[1:])]
        self.assertGreater(len(set(spacings)), 5)
        self.assertTrue(all(2 * HOUR * .54 - 1 <= dt <= 2 * HOUR * 1.54 for dt in spacings))
        for mode in ("archive", "snapshot"):
            with self.subTest(mode=mode):
                self.live.load("Variable founding", mode)
                self.assertEqual(core.call("FRAME"), cut)
                self.assertEqual(core.call(f"ADVANCE {end}"), finished)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        self.assertEqual(core.call(request), initial)
        self.assertEqual(core.call(f"ADVANCE {end}"), finished)
        variant = checkpoint(core.call(request.replace("9803 3", "9803 1")))
        self.assertEqual(len(variant["ants"]), 1)
        end_other = checkpoint(core.call(f"ADVANCE {end}"))
        first_other = next(event.time for event in facts(core, end_other["cursor"]) if KINDS[event.kind] == "ReproductionAttempt")
        self.assertNotEqual(attempts[0], first_other)

        self.live.install(core.call(request), running=False)
        late = core.call(f"ADVANCE {51 * DAY}")
        self.live.publish(late)
        self.assertTrue(any(KINDS[event.kind] == "FoundressNestMeal" and event.mass[0] > 0
                            for event in facts(core, self.live.frame["cursor"])))
        self.live.save("After a feeding patch meal", False, "archive")
        self.live.load("After a feeding patch meal", "archive")
        self.assertEqual(core.call("FRAME"), late)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_provisioned_nest_preserves_paid_feeding_and_reproduction_on_restore(self):
        core = self.live.core()
        if not core.provisioned_nest:
            self.skipTest("Build the Physics 46 Core")
        request = "NEW_PROVISIONED_NEST 34359748170 2 250 80 plugged 1955 reachable extended sheltered mineral budget"
        initial = core.call(request)
        self.live.install(initial, running=False)
        self.assertEqual((self.live.frame["schema"], self.live.frame["physics"]), (39, 46))
        self.assertEqual(self.live.frame["flags"]["founding_habitat"]["nutrition"], "budget")
        cut = core.call(f"ADVANCE {66 * DAY}")
        self.live.publish(cut)
        queen = next(identifier for identifier, ant in self.live.frame["ants"].items() if ant["caste"] == CASTES.index("Queen"))
        delivered = fed = deferred = False
        recipients = set()
        for event in facts(core, self.live.frame["cursor"]):
            kind = KINDS[event.kind]
            if kind == "FoodDelivered" and event.mass[0]:
                delivered = True
            if kind == "FoundressNestMeal" and event.mass[0]:
                self.assertTrue(delivered)
                self.assertEqual(event.actor, queen)
                fed = True
            if kind == "NutritionTransferred" and event.actor != queen and event.mass[1] and event.payload != queen:
                recipients.add(event.payload)
            if kind == "ReproductionAttempt" and event.aux == 1:
                self.assertEqual((event.payload, event.mass), (0, (0, 0, 0, 0)))
                deferred = True
        self.assertTrue(fed and deferred)
        self.assertTrue(any(self.live.frame["ants"][ant]["tissue_protein_ug"] > 20 for ant in recipients))
        for mode in ("snapshot", "archive"):
            self.live.save("Provisioned nest", False, mode)
        end = 67 * DAY
        expected = core.call(f"ADVANCE {end}")
        page = core.call(f"FACTS_AFTER {self.live.frame['cursor']} 512")
        for mode in ("snapshot", "archive"):
            with self.subTest(mode=mode):
                self.live.load("Provisioned nest", mode)
                self.assertEqual(core.call("FRAME"), cut)
                self.assertEqual(core.call(f"ADVANCE {end}"), expected)
                self.assertEqual(core.call(f"FACTS_AFTER {self.live.frame['cursor']} 512"), page)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_provisioning_does_not_create_external_food(self):
        core = self.live.core()
        if not core.provisioned_nest:
            self.skipTest("Build the Physics 46 Core")
        for model in ("feeding", "budget"):
            with self.subTest(model=model):
                self.live.write("single-nest", {"model": model, "seed": 2, "supply": "absent"})
                self.assertEqual(self.live.frame["flags"]["founding_habitat"]["nutrition"], model)
                cut = checkpoint(core.call(f"ADVANCE {90 * DAY}"))
                self.assertFalse(any(KINDS[event.kind] in ("FoodDelivered", "FoundressNestMeal")
                                     for event in facts(core, cut["cursor"])))
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_protected_default_and_paid_brood_continue_after_reload(self):
        core = self.live.core()
        if not core.protected_nest:
            self.skipTest("Build the protected founding Core")
        self.live.write("single-nest", {})
        self.live.write("clock", {"running": False})
        start = self.live.frame
        self.assertEqual((start["physics"], start["seed"]), (48, 3))
        feeder, = (s for s in start["sources"].values() if s["initial_ug"][0] and s["position_m"][1] >= 0)
        self.assertAlmostEqual(abs(feeder["position_m"][0]), 0.005 if core.nearby_feeder else 0.030)
        self.assertEqual(len(start["ants"]), 1)
        self.assertTrue(all(b[4] < 0 for b in start["geometry"]["voids"]))
        bands = start["geometry"]["voids"]
        self.assertGreater(len({(b[0], b[3]) for b in bands}), 1)
        self.assertTrue(all(a[5] == b[2] for a, b in zip(bands, bands[1:])))
        below = [s for s in start["sources"].values() if s["position_m"][1] < 0]
        self.assertEqual([s["stock_ug"] for s in below], [(0, 0, 1_500_000, 0)])
        dry = [s for s in start["sources"].values() if s["initial_ug"][1] and not s["initial_ug"][0]]
        self.assertEqual(len(dry), 1)
        self.assertEqual(feeder["initial_ug"][0], 6_000)
        day_one = checkpoint(core.call(f"ADVANCE {DAY}"))
        releases = [f.mass for f in facts(core, day_one["cursor"], start["cursor"])
                    if KINDS[f.kind] == "ResourceReleased"]
        self.assertEqual(sum(mass[0] for mass in releases), 1_500)
        self.assertEqual(sum(mass[1] for mass in releases), 750)
        raw = core.call(f"ADVANCE {49 * DAY}")
        self.live.publish(raw)
        cutoff = self.live.frame["cursor"]
        witnessed = {KINDS[f.kind] for f in facts(core, cutoff)}
        self.assertTrue({"FoundingRation", "FoodDelivered", "SoilDropped"} <= witnessed)
        for mode in ("archive", "snapshot"):
            self.live.save("Protected colony", False, mode)
        future = core.call(f"ADVANCE {50 * DAY}")
        page = core.call(f"FACTS_AFTER {cutoff} 512")
        self.assertTrue(page)
        for mode in ("archive", "snapshot"):
            self.live.load("Protected colony", mode)
            self.assertEqual(core.call("FRAME"), raw)
            self.assertEqual(core.call(f"ADVANCE {50 * DAY}"), future)
            self.assertEqual(core.call(f"FACTS_AFTER {cutoff} 512"), page)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_callow_water_and_nursery_wick_keep_distinct_world_inputs(self):
        core = self.live.core()
        if not core.callow_hydration:
            self.skipTest("Build the Physics 50 Core")
        water_sources = []
        for model, wick, physics in (("protected", "wet-wick", 48), ("protected", "nursery-wick", 48),
                                     ("callow", "wet-wick", 50)):
            self.live.write("single-nest", {"model":model, "wick":wick, "supply":"nearby", "seed":3})
            self.live.write("clock", {"running":False})
            frame = self.live.frame
            self.assertEqual((frame["physics"], frame["flags"]["founding_habitat"]["nutrition"]), (physics, model))
            source, = [s for s in frame["sources"].values() if s["position_m"][1] < 0]
            self.assertEqual(source["initial_ug"], (0, 0, 1_500_000, 0))
            water_sources.append(source["position_m"])
        self.assertEqual(water_sources[0], water_sources[2])
        self.assertNotEqual(water_sources[0], water_sources[1])
        raw = core.call(f"ADVANCE {49 * DAY}")
        self.live.publish(raw)
        cursor = self.live.frame["cursor"]
        self.assertIn("FoundingRation", {KINDS[f.kind] for f in facts(core, cursor)})
        self.live.save("Callow budget", False, "archive")
        expected = core.call(f"ADVANCE {50 * DAY}")
        page = core.call(f"FACTS_AFTER {cursor} 512")
        self.assertTrue(page)
        self.live.load("Callow budget", "archive")
        self.assertEqual(core.call("FRAME"), raw)
        self.assertEqual(core.call(f"ADVANCE {50 * DAY}"), expected)
        self.assertEqual(core.call(f"FACTS_AFTER {cursor} 512"), page)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_social_load_has_a_source_and_survives_both_save_formats(self):
        core = self.live.core()
        if not core.social_crop:
            self.skipTest("Build the social crop Core")
        models = [("social-crop", 52)]
        if core.crop_exchange:
            models.append(("crop-exchange", 53))
        if core.chamber_return:
            models.append(("chamber-return", 54))
        if core.mouth_range:
            models.append(("mouth-range", 55))
        if core.checked_offer:
            models.append(("checked-offer", 56))
        for model, physics in models:
            with self.subTest(model=model):
                self.check_paid_crop_continuation(core, model, physics)

    def check_paid_crop_continuation(self, core, model, physics):
        self.live.write("single-nest", {"model": model, "seed": 3, "supply": "nearby", "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        self.assertEqual(self.live.frame["physics"], physics)
        raw = core.call(f"ADVANCE {49 * DAY}")
        self.live.publish(raw)
        ledger = {}
        last_source = {}
        loads = 0
        cursor = self.live.frame["cursor"]
        for f in facts(core, cursor):
            kind = KINDS[f.kind]
            mass = ledger.setdefault(f.actor, [0] * 4)
            if kind == "FoodCollected":
                last_source[f.actor] = f.resource
                for i, amount in enumerate(f.mass):
                    mass[i] += amount
            elif kind in ("CargoIngested", "FoodDelivered"):
                if kind == "CargoIngested" and f.resource:
                    self.assertEqual(f.resource, last_source[f.actor])
                    self.assertEqual((f.mass[1], f.mass[3]), (0, 0))
                    self.assertGreater(f.mass[0] + f.mass[2], 0)
                    loads += 1
                for i, amount in enumerate(f.mass):
                    mass[i] -= amount
                self.assertGreaterEqual(min(mass), 0)
        self.assertGreater(loads, 0)
        for mode in ("snapshot", "archive"):
            self.live.save(f"Paid liquid load {physics}", False, mode)
        expected = core.call(f"ADVANCE {50 * DAY}")
        events = core.call(f"FACTS_AFTER {cursor} 512")
        self.assertTrue(events)
        for mode in ("snapshot", "archive"):
            self.live.load(f"Paid liquid load {physics}", mode)
            self.assertEqual(core.call("FRAME"), raw)
            self.assertEqual(core.call(f"ADVANCE {50 * DAY}"), expected)
            self.assertEqual(core.call(f"FACTS_AFTER {cursor} 512"), events)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_first_meal_versions_and_read_only_access(self):
        core = self.live.core()
        if not core.responsive_meal:
            self.skipTest("Build the responsive meal Core")
        models = [("local-departure",57), ("meal-rendezvous",58), ("first-meal",59), ("responsive-meal",60)]
        if core.supply_continuity:
            models.append(("familiar-site-detour",80))
        if core.exit_attachment:
            models.append(("exit-attachment",73))
        if core.founder_route:
            models.append(("founder-route",72))
        if core.trip_load:
            models.append(("trip-load",71))
        if core.source_refill:
            models.append(("source-refill",69))
        if core.local_solicitation:
            models.append(("local-solicitation",68))
        if core.body_orientation:
            models.append(("body-orientation",67))
        if core.chamber_handoff:
            models.append(("chamber-handoff",66))
        if core.yielding_return:
            models.append(("yielding-return",65))
        if core.sustained_contact:
            models.append(("sustained-contact",64))
        if core.worked_exit:
            models.append(("worked-exit",63))
        if core.local_crop_return:
            models.append(("local-crop-return",62))
        if core.work_face_search:
            models.append(("work-face",61))
        for model, physics in models:
            with self.subTest(model=model):
                self.live.write("single-nest", {"model":model, "seed":2, "supply":"nearby", "wick":"wet-wick"})
                self.live.write("clock", {"running":False})
                raw = core.call(f"ADVANCE {5*DAY}")
                f = checkpoint(raw)
                self.assertEqual(f["physics"],physics)
                start = core.call("MEAL_ACCESS")
                self.assertEqual(len(start.splitlines()),1)
                self.assertEqual(raw,core.call("FRAME"))
                self.live.publish(raw)
                self.live.save(model, False, "snapshot")
                future = core.call(f"ADVANCE {6*DAY}")
                self.live.load(model, "snapshot")
                self.assertEqual(core.call("MEAL_ACCESS"),start)
                self.assertEqual(core.call(f"ADVANCE {6*DAY}"),future)
                self.assertEqual(core.call("CHECK_LEDGERS"),b"")

    def test_founder_and_worker_both_approach_the_verified_meal_and_resume(self):
        from tools.verify_first_meal import verify

        if not self.live.core().local_crop_return:
            self.skipTest("Build the local crop return Core")
        witness = json.loads((ROOT / "research/single_nest/FIRST_MEAL_ORAL_WITNESS.json").read_bytes())
        actual = verify(BINARY, witness["trial"], self.folder)
        self.assertEqual(json.loads(json.dumps(actual)), witness["verified"])

    def test_local_orientation_supplies_founder_inside_chamber(self):
        from tools.verify_sustained_contact import verify_orientation
        if not self.live.core().body_orientation:
            self.skipTest("Build the local body orientation Core")
        verify_orientation(BINARY, self.folder)

    def test_carriers_clear_occupied_entrance(self):
        from tools.verify_sustained_contact import verify_entrance
        if not self.live.core().yielding_return:
            self.skipTest("Build the yielding return Core")
        verify_entrance(BINARY, self.folder)

    def test_paid_oral_contact_from_identical_six_hour_cut(self):
        from tools.verify_sustained_contact import verify
        if not self.live.core().sustained_contact:
            self.skipTest("Build the local feeding approach Core")
        old, *candidates = verify(BINARY, self.folder)
        self.assertEqual(old["deaths"], [469357])
        for candidate in candidates:
            with self.subTest(physics=candidate["physics"]):
                self.assertTrue(candidate["founder_uptake"])

    def test_close_stance_on_the_same_starving_founder_cut(self):
        from tools.verify_worked_exit import terminal_probe

        core = self.live.core()
        if not core.worked_exit:
            self.skipTest("Build the worked-exit native core")
        folder = ROOT / "research/single_nest"
        trials = map(json.loads,(folder/"FIRST_MEAL_TRIALS.jsonl").read_text().splitlines())
        trial = next(r for r in trials if (r["physics"],r["seed"],r["supply"])==(62,2,"nearby"))
        cuts = map(json.loads,(folder/"FIRST_MEAL_LOCAL_CUTS.jsonl").read_text().splitlines())
        old = next(r["record"] for r in cuts if r["purpose"]=="candidate-founder-last-ms")
        terminal_probe(core,trial,old)

    def test_first_sips_at_own_worked_exit_survive_sqlite_and_compact_resume(self):
        from tools.verify_worked_exit import verify_private_trip

        if not self.live.core().worked_exit:
            self.skipTest("Build the worked-exit native core")
        data = json.loads((ROOT/"research/single_nest/WORKED_EXIT_WITNESSES.json").read_text())
        for witness in data["private_trips"]:
            with self.subTest(seed=witness["seed"]):
                trial = dict(seed=witness["seed"],command=witness["command"],
                             first=dict(FoodCollected=witness["collection"], CargoIngested=witness["intake"]))
                self.assertEqual(verify_private_trip(BINARY,trial,self.folder),witness)

    def test_worked_exit_founder_and_donor_can_each_initiate_a_paid_meal(self):
        from tools.verify_first_meal import verify

        if not self.live.core().worked_exit:
            self.skipTest("Build the worked-exit native core")
        folder = ROOT / "research/single_nest"
        rows = (json.loads(line) for line in (folder / "WORKED_EXIT_TRIALS.jsonl").read_text().splitlines())
        trial = next(r for r in rows if r["seed"] == 2 and r["supply"] == "nearby")
        witnesses = json.loads((folder / "WORKED_EXIT_WITNESSES.json").read_bytes())["oral_payments"]
        for direction, expected in zip(("queen_to_worker", "worker_to_queen"), witnesses, strict=True):
            with self.subTest(direction=direction):
                actual = verify(BINARY, trial, self.folder, direction)
                self.assertEqual(json.loads(json.dumps(actual)), expected)

    def test_collected_meal_reaches_a_newly_eclosed_worker(self):
        from tools.trace_social_crop_meal import trace
        from tools.verify_protected_habitat import rows

        core = self.live.core()
        if not core.chamber_return:
            self.skipTest("Build the chamber return Core")
        trial, = [r for r in rows("SOCIAL_CROP_TRIALS.jsonl")
                  if (r["physics"], r["seed"], r["supply"]) == (54, 3, "nearby")]
        expected = json.loads((ROOT / "research/single_nest/SOCIAL_CROP_CALLOW_MEAL.json").read_bytes())
        self.assertEqual(json.loads(json.dumps(trace(core, trial))), expected)

    def test_local_worker_meal_search_restores_its_next_decisions(self):
        core = self.live.core()
        if not core.meal_search:
            self.skipTest("Build the local meal search Core")
        raw = core.call("NEW_PROVISIONED_NEST 51330 3 250 80 plugged 1955 reachable nearby sheltered mineral meal-search wet-wick")
        self.live.install(raw, running=False)
        self.assertEqual(self.live.frame["physics"], 51)
        raw = core.call(f"ADVANCE {49 * DAY}")
        self.live.publish(raw)
        cursor = self.live.frame["cursor"]
        self.live.save("Local search", False, "snapshot")
        expected = core.call(f"ADVANCE {50 * DAY}")
        page = core.call(f"FACTS_AFTER {cursor} 512")
        self.assertTrue(page)
        self.live.load("Local search", "snapshot")
        self.assertEqual(core.call("FRAME"), raw)
        self.assertEqual(core.call(f"ADVANCE {50 * DAY}"), expected)
        self.assertEqual(core.call(f"FACTS_AFTER {cursor} 512"), page)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_local_roof_bites_preserve_material_and_resume(self):
        core = self.live.core()
        if not core.local_dig:
            self.skipTest("Build the local excavation Core")
        self.live.write("single-nest", {"model": "local-dig", "supply": "extended", "seed": 3, "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        raw = core.call(f"ADVANCE {49 * DAY}")
        self.live.publish(raw)
        frame = self.live.frame
        self.assertEqual((frame["schema"], frame["physics"]), (42, 49))
        initial, remaining, carried, deposited = frame["soil"][:4]
        self.assertEqual(initial, remaining + carried + deposited)
        self.assertGreater(deposited, 0)
        self.assertTrue(frame["soil_piles"])
        self.assertTrue(all(0 < p["volume_mm3"] <= .125 for p in frame["soil_piles"]))
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        for mode in ("snapshot", "archive"):
            self.live.save("Excavated roof", False, mode)
        expected = core.call(f"ADVANCE {49 * DAY + HOUR}")
        page = core.call(f"FACTS_AFTER {frame['cursor']} 512")
        for mode in ("snapshot", "archive"):
            self.live.load("Excavated roof", mode)
            self.assertEqual(core.call("FRAME"), raw)
            self.assertEqual(core.call(f"ADVANCE {49 * DAY + HOUR}"), expected)
            self.assertEqual(core.call(f"FACTS_AFTER {frame['cursor']} 512"), page)

    def test_sustained_nest_pays_for_wick_drinks_and_restores_history(self):
        core = self.live.core()
        if not core.sustained_nest:
            self.skipTest("Build the Physics 47 Core")
        self.live.write("single-nest", {"model": "sustained", "supply": "extended", "seed": 1, "wick": "wet-wick"})
        self.live.write("clock", {"running": False})
        initial = self.live.frame
        self.assertEqual((initial["schema"], initial["physics"]), (40, 47))
        self.assertEqual(initial["flags"]["founding_habitat"]["nutrition"], "sustained")
        wick, = (identifier for identifier, source in initial["sources"].items() if source["position_m"][1] < 0)
        self.assertEqual(initial["sources"][wick]["initial_ug"], (0, 0, 1_500_000, 0))
        raw = core.call(f"ADVANCE {82 * DAY}")
        self.live.publish(raw)
        frame = self.live.frame
        debited = 0
        worker_drinks = 0
        deliveries = 0
        for fact in facts(core, frame["cursor"]):
            kind = KINDS[fact.kind]
            if kind in {"WorkerWaterIngested", "FoundressWaterIngested"}:
                self.assertEqual(fact.resource, wick)
                self.assertTrue(0 < fact.mass[2] <= 25)
                debited += fact.mass[2]
                worker_drinks += kind == "WorkerWaterIngested"
            if kind == "FoodDelivered" and fact.mass[0]:
                deliveries += 1
        self.assertGreater(worker_drinks, 0)
        self.assertGreater(deliveries, 1)
        self.assertEqual(frame["sources"][wick]["stock_ug"][2] + debited, 1_500_000)
        for mode in ("snapshot", "archive"):
            self.live.save("Sustained colony", False, mode)
        with closing(sqlite_inputs(self.live.name_path("Sustained colony", "archive"), immutable=True)) as inputs:
            _, tip, _, records, _ = next(inputs)
            self.assertEqual(tip["physics"], 47)
            _, first = decode_fact(next(records)[1])
            self.assertEqual((first.id, KINDS[first.kind]), (1, "LongTermConfigured"))
        end = 83 * DAY
        next_frame = core.call(f"ADVANCE {end}")
        next_events = core.call(f"FACTS_AFTER {frame['cursor']} 512")
        self.assertTrue(next_events)
        for mode in ("snapshot", "archive"):
            with self.subTest(mode=mode):
                self.live.load("Sustained colony", mode)
                self.assertEqual(core.call("FRAME"), raw)
                self.assertEqual(core.call(f"ADVANCE {end}"), next_frame)
                self.assertEqual(core.call(f"FACTS_AFTER {frame['cursor']} 512"), next_events)
                self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        core.call("COMPACT_HISTORY")
        self.assertEqual(core.call("FRAME"), next_frame)

    def test_reachable_berth_version_and_readonly_history_survive_restore(self):
        worker = self.live.core()
        if not worker.observatory:
            self.skipTest("The native core predates the M1 experiment")
        self.live.install(worker.call("NEW_OBSERVATORY 250 2 250 80 open 1955 reachable finite"), running=False)
        native = worker.call(f"ADVANCE {49 * DAY}")
        self.live.publish(native)
        frame = self.live.frame
        self.assertEqual((frame["schema"], frame["physics"]), (30, 37))
        self.assertTrue(frame["flags"]["founding_habitat"]["alternate_berth"])
        options = {"epoch": str(self.live.epoch)}
        while True:
            timeline = self.live.read("chronicle", options)
            if timeline["through"] == timeline["cursor"]:
                break
        milestones = timeline["landmarks"]
        egg = self.live.read("fact", dict(options, id=milestones["egg"]["id"]))
        self.assertEqual(egg, milestones["egg"])
        self.assertEqual(egg["kind"], "AntBorn")
        life = self.live.read("life", dict(options, id=egg["actor"]))
        self.assertEqual(life["lifecycle"][0], egg)
        self.assertEqual(worker.call("FRAME"), native)
        self.live.write("save", {"name": "M1 reachable"})
        expected = worker.call(f"ADVANCE {50 * DAY}")
        self.live.write("load", {"name": "M1 reachable"})
        self.assertEqual(worker.call("FRAME"), native)
        self.assertEqual(worker.call(f"ADVANCE {50 * DAY}"), expected)
        self.assertEqual(worker.call("CHECK_LEDGERS"), b"")

    def test_nest_dynamics_is_opt_in_and_survives_sqlite(self):
        self.live.write("new", {"nest_dynamics": True})
        self.live.write("clock", {"running": False})
        frame = self.live.worker.call(f"ADVANCE {48 * DAY}")
        self.live.publish(frame)
        view = self.live.read("view", {})
        self.assertEqual((view["schema_version"], view["physics"]), (26, 33))
        self.assertEqual(view["nest_dynamics"], {"worker_motor": True, "excavation": 3})
        self.live.write("save", {"name": "Nest dynamics"})
        expected = self.live.worker.call(f"ADVANCE {49 * DAY}")
        self.live.write("load", {"name": "Nest dynamics"})
        self.assertEqual(self.live.worker.call("FRAME"), frame)
        self.assertEqual(self.live.worker.call(f"ADVANCE {49 * DAY}"), expected)
        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")
        self.live.write("new", {})
        self.assertEqual(self.live.read("view", {})["physics"], 29)

    def test_nursery_view_reports_native_motion_and_preserves_it_through_sqlite(self):
        with patch("op0.live.randbits", return_value=91):
            self.live.write("nursery", {"traffic": False})
            control = self.live.read("view", {})
            self.live.write("nursery", {"traffic": True})
        initial = self.live.read("view", {})
        self.assertEqual((control["physics"], initial["physics"], initial["schema_version"]), (33, 34, 27))
        self.assertEqual((initial["seed"], initial["rate"], initial["time_ms"]), ("17", 1, 0))
        self.assertTrue(initial["seeded_nursery"])
        self.assertEqual([(a["id"], a["position_m"]) for a in control["ants"]],
                         [(a["id"], a["position_m"]) for a in initial["ants"]])
        self.advance(4_050)
        self.live.write("clock", {"running": False})
        frame = self.live.worker.call("FRAME")
        moving = self.live.read("view", {})
        ant = next(a for a in moving["ants"] if 0 < (a["motion_plan"] or {}).get("progress", 0) < 1)
        self.assertEqual(ant["position_m"], ant["motion_plan"]["from_m"])
        self.assertNotEqual(ant["motion_plan"]["to_m"], ant["position_m"])
        self.assertEqual(self.live.worker.call("FRAME"), frame)
        self.live.write("save", {"name": "In motion"})
        expected = self.live.worker.call("ADVANCE 16000")
        self.live.write("load", {"name": "In motion"})
        self.assertEqual(self.live.worker.call("FRAME"), frame)
        self.assertEqual(self.live.read("view", {})["ants"], moving["ants"])
        self.assertEqual(self.live.worker.call("ADVANCE 16000"), expected)
        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")

    def test_nursery_runs_past_the_former_lifetime_event_limit_without_writing(self):
        with closing(NativeCore(BINARY, self.folder)) as core:
            if not core.local_ecology:
                self.skipTest("Build the native live Core with compact history")
            core.call("NEW_NURSERY 91 17 2")
            frame = checkpoint(core.call(f"ADVANCE {54 * HOUR}"))
            total, hot, packed, budget = map(int, core.call("HISTORY_STORAGE").split())
            self.assertEqual((frame["time_ms"], total), (54 * HOUR, frame["cursor"]))
            self.assertGreater(total, 4_000_000)
            self.assertLess(hot, 65_536)
            self.assertLess(0, packed)
            self.assertLess(packed, budget)
            page = read_live_events(core.call("FACTS_AFTER 4000000"), frame)
            self.assertEqual([int(fact["id"]) for fact in page], list(range(4_000_001, 4_000_513)))
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        self.assertEqual(list(self.folder.iterdir()), [])

    def test_compressed_history_continues_across_a_saved_prefix(self):
        with closing(NativeCore(BINARY, self.folder)) as core:
            if not core.local_ecology:
                self.skipTest("Build the native live Core with compact history")
            core.call("NEW_NURSERY 91 17 2")
            saved = core.call(f"ADVANCE {25 * MINUTE}")
            saved_cut = checkpoint(saved)
            save_id = "0" * 32
            core.call(f"SAVE {save_id}")

            def history_hash(cut):
                digest = sha256()
                for after in range(0, cut["cursor"], 512):
                    page = core.call(f"FACTS_AFTER {after}")
                    self.assertTrue(page)
                    digest.update(page)
                return digest.hexdigest()

            final = core.call(f"ADVANCE {60 * MINUTE}")
            expected_history = history_hash(checkpoint(final))
            self.assertEqual(core.call(f"LOAD {save_id} {saved_cut['world']}"), saved)
            self.assertEqual(int(core.call("HISTORY_STORAGE").split()[2]), 0)
            # The resumed runtime packs its new suffix while leaving the
            # verified SQLite prefix accessible through the same history API.
            core.call(f"ADVANCE {45 * MINUTE}")
            self.assertEqual(core.call(f"ADVANCE {60 * MINUTE}"), final)
            self.assertGreater(int(core.call("HISTORY_STORAGE").split()[2]), 0)
            self.assertEqual(history_hash(checkpoint(final)), expected_history)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_local_ecology_observes_physical_supply_and_uptake(self):
        if not self.live.core().local_ecology:
            self.skipTest("Build the native live Core with local ecology")
        for treatment, water, scenario in (("ecology", 4000, "water-fed"), ("ecology-dry", 0, "no-external-water")):
            with self.subTest(treatment=treatment), patch("op0.live.randbits", return_value=91):
                self.live.write("nursery", {"treatment": treatment})
                initial = self.live.read("view", {})
                self.assertEqual((initial["ecology"], initial["physics"], initial["rate"]), (scenario, 35, 1))
                self.assertEqual(initial["sources"][0]["stock_ug"], (4000, 500, water, 0))
                self.assertEqual(initial["feeder_reserve_ug"], (7000, 875, 7 * water // 4, 0))
                self.advance(10 * MINUTE)
                self.live.write("clock", {"running": False})
                with self.live.lock:
                    core, frame = self.live.worker, self.live.frame
                    facts = [fact for after in range(0, frame["cursor"], 512)
                             for fact in read_live_events(core.call(f"FACTS_AFTER {after}"), frame)]
                    delivery = next(f for f in facts if f["kind"] == "FoodDelivered")
                    self.assertEqual(delivery["mass_ug"][2] > 0, bool(water))
                    self.assertTrue(any(f["kind"] == "NutritionTransferred" and sum(f["mass_ug"]) for f in facts))
                    absorbed = [f for f in facts if f["kind"] == "PhysiologyUpdated" and f["actor"] == delivery["actor"]
                                and f["time_ms"] >= delivery["time_ms"]]
                    self.assertTrue(any(f["mass_ug"][0] > 0 for f in absorbed))
                    self.assertEqual(any(f["mass_ug"][2] > 0 for f in absorbed), bool(water))
                    self.assertEqual(core.call("CHECK_LEDGERS"), b"")

        self.live.write("nursery", {"treatment": "ecology"})
        self.live.write("clock", {"running": False})
        self.live.publish(self.live.worker.call(f"ADVANCE {DAY}"))
        view = self.live.read("view", {"group": "food"})
        self.assertEqual(view["feeder_reserve_ug"], (6000, 750, 6000, 0))
        self.assertTrue(any(fact["kind"] == "ResourceReleased" for fact in view["events"]))
        self.live.publish(self.live.worker.call(f"ADVANCE {2 * DAY}"))
        view = self.live.read("view", {"group": "birth"})
        egg, = (ant for ant in view["ants"] if ant["stage"] == "Egg")
        self.assertEqual((egg["mother"], egg["born_ms"]), ("2", 2 * DAY))
        self.assertTrue(any(fact["kind"] == "AntBorn" and fact["actor"] == egg["id"] for fact in view["events"]))
        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")

    def test_foundress_habitat_climate_changes_body_loss_and_hatching(self):
        core = self.live.core()
        if not core.founding_habitat:
            self.skipTest("Build the native live Core with founding habitat")
        results = {}
        for temperature, humidity in ((225, 80), (250, 80), (250, 60)):
            self.live.write("habitat", {"temperature": temperature, "humidity": humidity})
            view = self.live.read("view", {})
            self.assertEqual((view["physics"], view["schema_version"], view["rate"]), (36, 29, 1))
            [queen] = view["ants"]
            self.assertEqual(queen["caste"], "Queen")
            self.assertEqual(queen["position_m"], view["habitat"]["brood_site_m"])
            self.assertNotEqual(queen["position_m"], view["colonies"][0]["position_m"])
            cut = checkpoint(core.call(f"ADVANCE {2 * DAY}"))
            loss = cut["ants"][int(queen["id"])]["lost_water_ug"]
            core.call(f"ADVANCE {26 * DAY}")
            hatch = core.call("FIND_MILESTONE hatch")
            results[temperature, humidity] = (view["climate"], view["worker_activity_timing"], loss,
                                              decode_fact(hatch)[1].time if hatch else None)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")
        cool, warm, dry = (results[regime] for regime in ((225, 80), (250, 80), (250, 60)))
        self.assertGreater(cool[1]["check_ms"], warm[1]["check_ms"])
        self.assertEqual((cool[3], warm[3]), (247 * DAY // 10, 207 * DAY // 10))
        self.assertEqual(dry[0]["larva_loss_ug_day"], 2 * warm[0]["larva_loss_ug_day"])
        self.assertEqual(dry[2], 2 * warm[2])
        self.assertIsNone(dry[3])
        for invalid in ({"temperature": 17}, {"soil_plug": 1}, {"trail_half_life": 100}, {"seed": 0}):
            with self.assertRaises(ValueError):
                self.live.write("habitat", {"temperature": 250, "humidity": 80} | invalid)

    def test_founding_habitat_collects_and_restores_real_history(self):
        if not self.live.core().founding_habitat:
            self.skipTest("Build the native live Core with founding habitat")
        self.live.write("habitat", {"temperature": 250, "humidity": 80, "trail_half_life": 1955})
        self.live.write("clock", {"running": False})
        core = self.live.worker
        self.assertEqual(self.live.read("view", {})["surface"]["trail_half_life_s"], 1955)
        saved = core.call(f"ADVANCE {60 * DAY}")
        saved_cut = checkpoint(saved)
        self.live.publish(saved)
        witnessed = {"FoodCollected", "FoodDelivered", "Moved", "StageChanged", "BiologicalObservation",
                     "RecruitmentCue", "RecruitmentObserved", "RecruitmentActivated", "FoundressWaterIngested"}
        events = [event.packet() for event in facts(core, saved_cut["cursor"]) if KINDS[event.kind] in witnessed]
        food = decode_fact(core.call("FIND_MILESTONE delivery"))[1].packet()
        water = decode_fact(core.call("FIND_MILESTONE water"))[1].packet()
        self.assertGreater(food["mass_ug"][0], 0)
        self.assertEqual(water["mass_ug"][:2], (0, 0))
        self.assertGreater(water["mass_ug"][2], 0)
        self.assertTrue(any(e["kind"] == "FoundressWaterIngested" and e["mass_ug"][2] for e in events))
        for identifier in (food["actor"], water["actor"]):
            history = [e for e in events if e["actor"] == identifier]
            born = next(e for e in history if e["kind"] == "StageChanged" and e["stage"] == "Adult")
            out = next(e for e in history if e["kind"] == "Moved" and e["position_m"][1] >= 0)
            collect = next(e for e in history if e["kind"] == "FoodCollected")
            return_to_nest = next(e for e in history if e["kind"] == "FoodDelivered")
            self.assertLess(born["time_ms"], out["time_ms"])
            self.assertLess(out["time_ms"], collect["time_ms"])
            self.assertLess(collect["time_ms"], return_to_nest["time_ms"])
            self.assertLess(return_to_nest["position_m"][1], 0)
        self.assertTrue(any(e.get("trail_deposited_units", 0) > 0 for e in events))
        self.assertTrue(core.call("FIND_MILESTONE patrol"))
        self.live.write("save", {"name": "Founding habitat"})
        target = 61 * DAY
        expected = core.call(f"ADVANCE {target}")
        expected_facts = core.call(f"FACTS_AFTER {saved_cut['cursor'] - 16}")
        self.live.write("load", {"name": "Founding habitat"})
        self.assertEqual(core.call("FRAME"), saved)
        core.call(f"ADVANCE {60 * DAY + 15 * MINUTE}")
        self.assertEqual(core.call(f"ADVANCE {target}"), expected)
        self.assertEqual(core.call(f"FACTS_AFTER {saved_cut['cursor'] - 16}"), expected_facts)
        self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_recruited_worker_delivers_and_entrance_contact_is_linked_to_an_arrival(self):
        with closing(NativeCore(BINARY, self.folder)) as core:
            if not core.founding_habitat:
                self.skipTest("Build the native live Core with founding habitat")
            core.call("NEW_HABITAT 201 3 250 80 open 60")
            frame = core.call(f"ADVANCE {90 * DAY}")
            cut = checkpoint(frame)
            activation = decode_fact(core.call("FIND_MILESTONE recruitment"))[1]
            contact = decode_fact(core.call("FIND_MILESTONE entrance-contact"))[1]
            journal = {event.id: event for event in facts(core, cut["cursor"])}
            cue, observation = journal[activation.aux], journal[activation.id - 1]
            self.assertEqual((KINDS[cue.kind], KINDS[observation.kind]), ("RecruitmentCue", "RecruitmentObserved"))
            self.assertEqual((cue.actor, observation.actor), (activation.related, activation.actor))
            self.assertNotEqual(cue.actor, activation.actor)
            self.assertGreater(journal[cue.payload].mass[0], 0)
            self.assertTrue(any(e.actor == activation.actor and e.id > activation.id and e.mass[0] > 0 and
                                KINDS[e.kind] == "FoodDelivered" for e in journal.values()))
            arrival = journal[contact.id - 1]
            self.assertEqual((KINDS[arrival.kind], arrival.actor, arrival.source), ("Moved", contact.related, contact.source))
            self.assertLessEqual(dist(arrival.position, contact.position), cut["contact_m"] + 1e-12)
            self.assertNotEqual(contact.actor, contact.related)
            save_id = "1" * 32
            core.call(f"SAVE {save_id}")
            self.assertEqual(core.call(f"LOAD {save_id} {cut['world']}"), frame)
            self.assertEqual(decode_fact(core.call("FIND_MILESTONE entrance-contact"))[1], contact)
            self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_only_a_reachable_soil_plug_can_be_opened_in_the_comparison(self):
        with closing(NativeCore(BINARY, self.folder)) as core:
            if not core.founding_habitat:
                self.skipTest("Build the native live Core with founding habitat")
            for access in ("plugged", "blocked"):
                with self.subTest(access=access):
                    initial = checkpoint(core.call(f"NEW_HABITAT 201 2 250 80 {access} 1955"))
                    self.assertFalse(initial["edits"])
                    final = checkpoint(core.call(f"ADVANCE {75 * DAY}"))
                    worker = decode_fact(core.call("FIND_MILESTONE worker"))[1].packet()
                    self.assertGreater(worker["time_ms"], 0)
                    exit_fact = core.call("FIND_MILESTONE exit")
                    delivery = core.call("FIND_MILESTONE delivery")
                    if access == "blocked":
                        self.assertEqual((exit_fact, delivery), (b"", b""))
                    else:
                        exit_time = decode_fact(exit_fact)[1].time
                        cap = next(e for e in final["edits"] if e["box_q"][4] == initial["geometry"]["solid"][4])
                        self.assertLess(cap["time_ms"], exit_time)
                        self.assertLess(exit_time, decode_fact(delivery)[1].time)
                        self.assertTrue(any(e.payload == cap["parcel"] and KINDS[e.kind] == "SoilDropped"
                                            for e in facts(core, final["cursor"])))
                    self.assertEqual(core.call("CHECK_LEDGERS"), b"")

    def test_fast_forward_stops_at_each_committed_milestone(self):
        expected, positions = {}, {}
        with ZipFile(WITNESS) as witness, witness.open("facts.bin") as stream:
            final = checkpoint(witness.read("final.frame"))
            ants = final["ants"]
            surface_y = final["surface"]["origin_m"][1]
            for _, raw in prefixed(stream):
                _, fact = decode_fact(raw)
                event = fact.packet()
                kind, stage = event["kind"], event["stage"]
                if (kind, stage) == ("AntBorn", "Egg"):
                    expected.setdefault("egg", event)
                elif (kind, stage) == ("StageChanged", "Larva"):
                    expected.setdefault("hatch", event)
                if stage == "Adult" and fact.actor in ants and CASTES[ants[fact.actor]["caste"]] == "Worker":
                    if kind == "StageChanged":
                        expected.setdefault("worker", event)
                    if kind == "FoodDelivered" and sum(fact.mass) > 0:
                        expected.setdefault("delivery", event)
                    if kind == "SoilExcavated":
                        edit = next(e for e in final["edits"] if e["event"] == fact.id)
                        self.assertGreater(edit["volume_q3"], 0)
                        event["geometry_edits"] = [edit | {"actor": event["actor"]}]
                        expected.setdefault("excavation", event)
                    if kind in ("AntSeeded", "StageChanged", "Moved"):
                        previous = positions.get(fact.actor)
                        if kind == "Moved" and previous and previous[1] < surface_y <= fact.position[1]:
                            expected.setdefault("exit", event)
                        positions[fact.actor] = fact.position
                if len(expected) == 6:
                    break
        targets = ("egg", "hatch", "worker", "exit", "delivery", "excavation")
        self.assertEqual(set(expected), set(targets))

        with patch("op0.live.randbits", return_value=270001):
            self.live.write("new", {})
        with self.assertRaisesRegex(ValueError, "Unknown live milestone"):
            self.live.write("seek", {"target": "unknown"})

        self.live.write("seek", {"target": "egg"})
        self.advance(100)
        with self.live.lock:
            current_cut = self.live.worker.call("FRAME")
            cancelled = self.live.write("clock", {"running": False})
            self.assertEqual(self.live.worker.call("FRAME"), current_cut)
        self.assertEqual((cancelled["fast_forward"]["state"], cancelled["running"], cancelled["rate"]),
                         ("cancelled", False, 1))

        with closing(NativeCore(BINARY, self.folder)) as reference:
            reference.call("NEW 270001 1")
            for target in targets:
                with self.subTest(target=target):
                    started = self.live.write("seek", {"target": target})
                    self.assertTrue(started["running"])
                    for _ in range(180):
                        stopped = self.advance(1000)
                        if not stopped["running"]:
                            break
                    self.assertEqual(stopped["fast_forward"], dict(target=target, state="reached", event=expected[target]))
                    stamp = expected[target]["time_ms"]
                    self.assertEqual((stopped["time_ms"], stopped["running"], stopped["rate"]), (stamp, False, 1))
                    self.assertEqual(self.advance(2000)["time_ms"], stamp)
                    with self.live.lock:
                        self.assertEqual(self.live.worker.call("FRAME"), reference.call(f"ADVANCE {stamp}"))
                    self.live.write("clock", {"running": True})
                    self.assertEqual(self.advance(1250)["time_ms"], stamp + 1250)
                    self.live.write("clock", {"running": False})

        past = self.live.write("seek", {"target": "egg"})
        self.assertEqual(past["fast_forward"], dict(target="egg", state="already", event=expected["egg"]))
        self.assertEqual(past["time_ms"], expected["excavation"]["time_ms"] + 1250)
        self.assertEqual(list(self.live.saves.rglob("*.sqlite")), [])

    def test_next_birth_skips_the_first_and_continues_after_restore(self):
        if not self.live.core().next_milestone:
            self.skipTest("Build the native Core with next-event seeking")
        with patch("op0.live.randbits", return_value=270001):
            self.live.write("new", {})

        def seek_birth(occurrence):
            started = self.live.write("seek", {"target": "egg", "occurrence": occurrence})
            self.assertEqual(started["fast_forward"]["state"], "seeking")
            for _ in range(180):
                stopped = self.advance(1000)
                if not stopped["running"]:
                    break
            hit = stopped["fast_forward"]
            self.assertEqual(hit["state"], "reached")
            self.assertEqual((stopped["time_ms"], stopped["rate"]), (hit["event"]["time_ms"], 1))
            return hit["event"]

        first = seek_birth("first")
        second = seek_birth("next")
        self.assertEqual((first["time_ms"], second["time_ms"]), (4 * DAY, 4 * DAY + 2 * HOUR))
        self.assertGreater(int(second["id"]), int(first["id"]))
        before = self.live.status()
        with self.assertRaisesRegex(ValueError, "Choose the first or next event"):
            self.live.write("seek", {"target": "egg", "occurrence": "previous"})
        self.assertEqual(self.live.status(), before)
        self.live.write("save", {"name": "After second birth"})
        third = seek_birth("next")
        self.assertGreater(int(third["id"]), int(second["id"]))
        frame = self.live.worker.call("FRAME")
        self.live.write("load", {"name": "After second birth"})
        self.assertEqual(seek_birth("next"), third)
        self.assertEqual(self.live.worker.call("FRAME"), frame)

    def test_next_group_stops_at_the_first_selected_fact_and_can_be_cancelled(self):
        if not self.live.core().group_milestones:
            self.skipTest("Build the native Core with grouped event seeking")
        with patch("op0.live.randbits", return_value=270001):
            self.live.write("new", {})
        self.live.write("clock", {"running": False})
        before = self.live.status()
        for payload in ({"targets": []}, {"targets": None}, {"targets": "egg"}, {"targets": ["egg", "egg"]},
                        {"targets": ["egg", "unknown"]}, {"targets": ["egg", "wall-delivery"]},
                        {"target": "egg", "targets": ["egg"]}, {"targets": ["egg"], "occurrence": "first"}):
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                self.live.write("seek", payload)
        self.assertEqual(self.live.status(), before)

        # Exercise cancellation before the first search slice; the clock thread
        # can otherwise legitimately commit a slice between these two calls.
        with self.live.lock:
            self.live.write("seek", {"targets": ["hatch", "egg"]})
            cancelled = self.live.write("clock", {"running": False})
        self.assertEqual((cancelled["fast_forward"]["state"], cancelled["time_ms"], cancelled["rate"]),
                         ("cancelled", before["time_ms"], 1))

        with closing(NativeCore(BINARY, self.folder)) as reference:
            reference.call("NEW 270001 1")
            for targets, winner, kind, expected_time in (
                (["hatch", "egg"], "egg", "AntBorn", 4 * DAY),
                (["egg", "hatch"], "egg", "AntBorn", 4 * DAY + 2 * HOUR),
                (["worker", "hatch"], "hatch", "StageChanged", None),
            ):
                with self.subTest(targets=targets):
                    started = self.live.write("seek", {"targets": targets})
                    self.assertEqual(started["fast_forward"], dict(target=None, targets=sorted(targets),
                                                                   occurrence="next", state="seeking", event=None))
                    for _ in range(180):
                        stopped = self.advance(1000)
                        if not stopped["running"]:
                            break
                    hit = stopped["fast_forward"]
                    self.assertEqual((hit["state"], hit["target"], hit["event"]["kind"]), ("reached", winner, kind))
                    stamp = hit["event"]["time_ms"]
                    self.assertEqual((stopped["time_ms"], stopped["running"], stopped["rate"]), (stamp, False, 1))
                    if expected_time is not None:
                        self.assertEqual(stamp, expected_time)
                    else:
                        self.assertEqual(hit["event"]["stage"], "Larva")
                    self.assertEqual(self.live.worker.call("FRAME"), reference.call(f"ADVANCE {stamp}"))

    def test_death_targets_use_committed_causes_and_previous_stages(self):
        core = self.live.core()
        if not core.death_milestones:
            self.skipTest("Build the native Core with death milestones")
        command = "NEW_VARIABLE_NEST 9801 1 250 80 plugged 1955 reachable finite sheltered mineral"
        self.live.install(core.call(command), running=False)
        frame = core.call(f"ADVANCE {90 * DAY}")
        self.live.publish(frame)
        pre_death, expected = {}, {}
        for fact in facts(core, self.live.frame["cursor"]):
            kind = KINDS[fact.kind]
            if kind in ("AntSeeded", "AntBorn", "StageChanged"):
                pre_death[fact.actor] = STAGES[fact.stage]
            if kind != "AntDied":
                continue
            stage = pre_death.pop(fact.actor)
            ant = self.live.frame["ants"][fact.actor]
            event = fact.packet() | {
                "before_death_stage": stage,
                "death_state": {field: ant[field] for field in (
                    "energy_nj", "hydration_ug", "crop_ug", "tissue_protein_ug")},
            }
            self.assertEqual(ant["death_code"], fact.payload)
            caste = CASTES[ant["caste"]]
            expected.setdefault("death", event)
            expected.setdefault((caste if stage == "Adult" else stage).lower() + "-death", event)
            cause = {"Energy depleted": "energy-death", "Dehydration": "dehydration-death"}.get(event["death_cause"])
            if cause:
                expected.setdefault(cause, event)

        targets = {"death", "larva-death", "pupa-death", "worker-death", "queen-death", "energy-death", "dehydration-death"}
        self.assertEqual(set(expected), targets)
        self.assertEqual(core.call("FIND_MILESTONE egg-death"), b"")
        for target, event in expected.items():
            with self.subTest(target=target):
                status = self.live.write("seek", {"target": target})
                self.assertEqual(status["fast_forward"], dict(target=target, event=event, state="already"))
                self.assertEqual(core.call("FRAME"), frame)

    def test_death_group_pauses_at_a_real_egg_death_after_compact_restore(self):
        core = self.live.core()
        if not core.death_milestones:
            self.skipTest("Build the native Core with death milestones")
        command = "NEW_VARIABLE_NEST 9803 3 270 60 plugged 1955 reachable absent sheltered mineral"
        self.live.install(core.call(command), running=False)
        with closing(NativeCore(BINARY, self.folder)) as reference:
            reference.call(command)
            cut = checkpoint(reference.call(f"ADVANCE {20 * DAY}"))
            death = next(f for f in facts(reference, cut["cursor"]) if KINDS[f.kind] == "AntDied")
            self.assertEqual(STAGES[cut["ants"][death.actor]["stage"]], "Dead")
            self.assertEqual(death.packet()["death_cause"], "Dehydration")
            reference.call(command)
            intact = reference.call(f"ADVANCE {death.time}")
        dead = checkpoint(intact)["ants"][death.actor]
        self.assertEqual(dead["hydration_ug"], 0)
        death_state = {field: dead[field] for field in (
            "energy_nj", "hydration_ug", "crop_ug", "tissue_protein_ug")}

        self.live.publish(core.call(f"ADVANCE {death.time - 1}"))
        self.assertEqual(STAGES[self.live.frame["ants"][death.actor]["stage"]], "Egg")
        self.live.write("save", {"name": "Before death", "mode": "snapshot"})
        for request in ({"target": "egg-death", "occurrence": "next"}, {"targets": ["worker", "egg-death"]}):
            with self.subTest(request=request):
                self.live.write("load", {"name": "Before death", "mode": "snapshot"})
                self.assertGreater(self.live.history_floor, 0)
                with self.assertRaisesRegex(ValueError, "Earlier events are unavailable"):
                    self.live.write("seek", {"target": "egg-death"})
                self.live.write("seek", request)
                stopped = self.advance(1000)
                hit = stopped["fast_forward"]
                self.assertEqual((hit["state"], hit["target"]), ("reached", "egg-death"))
                self.assertEqual(hit["event"], death.packet() | {
                    "before_death_stage": "Egg", "death_state": death_state})
                self.assertEqual((stopped["time_ms"], stopped["running"], stopped["rate"]), (death.time, False, 1))
                self.assertEqual(core.call("FRAME"), intact)

    def test_next_exit_uses_current_positions_and_keeps_same_timestamp_matches(self):
        if not self.live.core().next_milestone:
            self.skipTest("Build the native Core with next-event seeking")
        # These two recorded exits were committed in the same atomic timestamp.
        events = []
        with ZipFile(WITNESS) as witness, witness.open("facts.bin") as stream:
            for _, raw in prefixed(stream):
                _, fact = decode_fact(raw)
                if fact.id in (52416, 52420):
                    events.append(fact.packet())
                if fact.id == 52420:
                    break
        self.assertEqual([event["kind"] for event in events], ["Moved", "Moved"])
        first, second = events
        self.assertEqual(first["time_ms"], second["time_ms"])
        stamp = first["time_ms"]
        single = {"target": "exit", "occurrence": "next"}
        requests = [single]
        if self.live.worker.group_milestones:
            requests.append({"targets": ["exit", "delivery"]})
        for request in requests:
            with self.subTest(request=request):
                with patch("op0.live.randbits", return_value=270001):
                    self.live.write("new", {})
                self.live.write("clock", {"running": False})
                self.live.publish(self.live.worker.call(f"ADVANCE {stamp - 1}"))
                started = self.live.write("seek", request)
                self.assertEqual(started["fast_forward"]["state"], "seeking")
                stopped = self.advance(1000)
                self.assertEqual(stopped["fast_forward"]["event"], first)
                self.assertEqual(stopped["fast_forward"]["target"], "exit")
                frame = self.live.worker.call("FRAME")
                followup = {"targets": ["delivery", "exit"]} if "targets" in request else request
                next_stop = self.live.write("seek", followup)
                self.assertEqual(next_stop["fast_forward"], single | followup | dict(state="reached", event=second))
                self.assertEqual((next_stop["time_ms"], next_stop["running"], next_stop["rate"]), (stamp, False, 1))
                self.assertEqual(self.live.worker.call("FRAME"), frame)

    def test_native_clock_save_metadata_and_exact_resume(self):
        started = self.live.write("new", {})
        self.assertTrue(started["running"])
        self.assertEqual((started["rate"], started["time_ms"]), (1, 0))
        first = self.live.read("view", {})
        self.assertEqual([(ant["caste"], ant["stage"]) for ant in first["ants"]], [("Queen", "Adult")])
        self.assertEqual(self.advance(750)["time_ms"], 750)
        self.live.write("clock", {"running": False})
        self.assertEqual(self.advance(2000)["time_ms"], 750)
        self.assertEqual(list(self.live.saves.rglob("*.sqlite")), [])

        self.live.write("clock", {"running": True, "rate": 86400})
        for _ in range(16):
            self.advance(250)
        halted = self.live.write("clock", {"running": False})
        self.assertEqual(halted["time_ms"], 4 * DAY + 750)
        view = self.live.read("view", {"group": "birth"})
        self.assertEqual(view["events"][0]["kind"], "AntBorn")
        self.assertEqual(view["events"][0]["time_ms"], 4 * DAY)
        self.assertTrue(view["terrain"]["openings"])

        name = "First nest \u4e00"
        self.live.write("save", {"name": name})
        path = self.live.saves / (name + ".sqlite")
        saved = self.live.read("saves", {})["entries"][0]
        self.assertEqual((saved["world_id"], saved["time_ms"], saved["size_bytes"], saved["facts"]),
                         (started["world_id"], halted["time_ms"], path.stat().st_size, int(view["cursor"])))
        original = sha256(path.read_bytes()).digest()
        for invalid in ("../escape", "CON", "nested/path"):
            with self.assertRaises(ValueError):
                self.live.write("save", {"name": invalid})
        with self.assertRaises(ValueError):
            self.live.write("save", {"name": name})
        target = 5 * DAY
        with self.live.lock:
            expected = self.live.worker.call(f"ADVANCE {target}")
        restored = self.live.write("load", {"name": name})
        self.assertEqual((restored["world_id"], restored["time_ms"], restored["rate"], restored["running"]),
                         (started["world_id"], halted["time_ms"], 1, False))
        self.assertEqual(sha256(path.read_bytes()).digest(), original)

        # Moving the exported save in Explorer must not break the loaded world.
        path.rename(path.with_name("Moved in Explorer.sqlite"))
        with self.live.lock:
            continued = self.live.worker.call(f"ADVANCE {target}")
            self.assertEqual(continued, expected)
            self.live.publish(continued)
        self.live.write("save", {"name": "Moved in Explorer", "overwrite": True})
        [updated] = self.live.read("saves", {})["entries"]
        self.assertEqual(updated["time_ms"], target)
        with LiveSession(BINARY, self.live.saves, clock=lambda: self.now) as restarted:
            self.assertIsNone(restarted.read("status", {})["world_id"])
            self.assertEqual(restarted.write("load", {"name": "Moved in Explorer"})["time_ms"], target)
            self.assertEqual(restarted.worker.call("FRAME"), continued)
        catalogue = Catalog(self.folder / "replay")
        source = path.with_name("Moved in Explorer.sqlite")
        before_hash = sha256(source.read_bytes()).digest()
        with patch("op0.archive.shutil.copyfile", side_effect=AssertionError("Closed SQLite replay should read the source directly")):
            worlds, _, _ = catalogue.browse(catalogue.register(source))
        self.assertEqual(sha256(source.read_bytes()).digest(), before_hash)
        self.assertFalse(source.with_name(source.name + "-shm").exists())
        self.assertEqual((worlds[0]["world_id"], worlds[0]["end_ms"], worlds[0]["facts"]),
                         (updated["world_id"], target, updated["facts"]))
        broken = self.live.saves / "Broken.sqlite"
        broken.write_bytes(b"not SQLite")
        with self.assertRaises((sqlite3.DatabaseError, ValueError)):
            self.live.write("load", {"name": "Broken"})
        self.assertEqual(self.live.read("status", {})["time_ms"], target)

    def test_shorter_worker_timing_and_completed_actions_persist(self):
        with self.assertRaisesRegex(ValueError, "Unknown worker timing"):
            self.live.write("new", {"timing": "invalid"})
        self.live.write("new", {"timing": "shorter"})
        self.live.write("clock", {"running": False})
        with self.live.lock:
            saved_frame = self.live.worker.call(f"ADVANCE {46 * DAY}")
            self.live.publish(saved_frame)
        view = self.live.read("view", {})
        self.assertEqual((view["schema_version"], view["physics"]), (24, 31))
        self.assertEqual(view["worker_activity_timing"], {"check_ms": 900000, "minimum_program_ms": 3600000})
        self.assertTrue({"NestIngested", "NutritionTransferred", "BiologicalObservation"} <=
                        {event["kind"] for event in view["actions"]})
        cursor = min(int(event["id"]) for event in view["actions"]) - 1
        native = read_live_events(self.live.worker.call(f"FACTS_AFTER {cursor}"), self.live.frame)
        first_page = {event["id"]: event for event in native}
        for event in view["actions"]:
            self.assertEqual(event, first_page[event["id"]])
            self.assertIn(event["outcome"], ("Success", "Partial"))
            if event.get("action"):
                self.assertEqual(event["action"]["phase"], "Completed")
            else:
                self.assertGreater(sum(event["mass_ug"]), 0)
        self.assertEqual(self.live.worker.call("FRAME"), saved_frame)

        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")
        self.live.write("save", {"name": "Shorter timing"})
        expected = self.live.worker.call(f"ADVANCE {47 * DAY}")
        self.live.write("load", {"name": "Shorter timing"})
        self.assertEqual(self.live.worker.call("FRAME"), saved_frame)
        self.assertEqual(self.live.read("view", {})["actions"], view["actions"])
        self.assertEqual(self.live.worker.call(f"ADVANCE {47 * DAY}"), expected)
        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")

        catalogue = Catalog(self.folder / "replay")
        archive = catalogue.register(self.live.saves / "Shorter timing.sqlite")
        worlds, _, _ = catalogue.browse(archive)
        self.assertEqual(worlds[0]["settings"]["physics"], 31)

    def test_local_nest_activity_is_opt_in_and_restorable(self):
        with self.assertRaisesRegex(ValueError, "Unknown local nest activity"):
            self.live.write("new", {"local_nest_activity": "yes"})
        self.live.write("new", {"local_nest_activity": True})
        self.live.write("clock", {"running": False})
        with self.live.lock:
            recorded = self.live.worker.call(f"ADVANCE {60 * DAY}")
            self.live.publish(recorded)
        view = self.live.read("view", {})
        self.assertTrue(view["local_nest_activity"])
        self.assertEqual((view["schema_version"], view["physics"]), (25, 32))
        self.live.write("save", {"name": "Resting sites"})
        expected = self.live.worker.call(f"ADVANCE {61 * DAY}")
        self.live.write("load", {"name": "Resting sites"})
        self.assertEqual(self.live.worker.call("FRAME"), recorded)
        self.assertEqual(self.live.worker.call(f"ADVANCE {61 * DAY}"), expected)
        self.assertEqual(self.live.worker.call("CHECK_LEDGERS"), b"")

    def test_loopback_origin_and_folder_control(self):
        api = ReadAPI(Catalog(self.folder / "cache"))
        server = self.enterContext(bind(api, 0, self.live))
        server_thread = Thread(target=server.serve_forever, daemon=True)
        server_thread.start()
        self.addCleanup(server_thread.join)
        self.addCleanup(server.shutdown)
        port = server.server_port
        origin = f"http://127.0.0.1:{port}"

        def request(method, route, *, from_origin=origin, host=None):
            client = HTTPConnection("127.0.0.1", port, timeout=10)
            try:
                headers = {"Content-Type": "application/json"}
                if from_origin:
                    headers["Origin"] = from_origin
                if host:
                    headers["Host"] = host
                client.request(method, "/api/v1/" + route, b"{}" if method == "POST" else None, headers)
                response = client.getresponse()
                return response.status, json.loads(response.read())
            finally:
                client.close()

        self.assertEqual(request("GET", "live/status")[1]["data"]["world_id"], None)
        self.assertEqual(request("POST", "live/new", from_origin=None)[0], 403)
        self.assertEqual(request("POST", "live/new", from_origin="https://example.test")[0], 403)
        self.assertEqual(request("POST", "live/new", host="example.test")[0], 403)
        self.assertEqual(request("GET", "live/status")[1]["data"]["world_id"], None)
        self.assertEqual(request("POST", "live/new")[0], 200)
        self.assertEqual(request("GET", "catalog"), (200, {"schema": "antworld.observation.v1", "data": []}))
        with patch("op0.live.open_folder") as opener:
            self.assertEqual(request("POST", "live/folder")[0], 200)
            opener.assert_called_once_with(self.live.saves)
