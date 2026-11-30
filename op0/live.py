"""Host the native MicroWorld clock and its explicit continuation and archive saves."""

from collections import OrderedDict
from contextlib import closing
import os
from math import isfinite
from pathlib import Path
import re
from secrets import randbits
from shutil import copyfile
import sqlite3
import stat
import subprocess
import sys
from tempfile import TemporaryDirectory
from threading import Event, RLock, Thread
from time import monotonic_ns
from uuid import UUID, uuid4

from .archive import SQLITE_ID, key
from .chronicle import Chronicle, LANDMARKS
from .codec import (ACTS, CASTES, DEATHS, FACETS, HIGHLIGHTS, KINDS, MICROWORLD_VERSIONS, PROGRAMS, STAGES, U32, Reader,
                    checkpoint, checkpoint_header, decode_fact, label, require, world_id)
from .geometry import AXES, focused_window, nest_volume, terrain_view
from .query import HOUR, integer


ROOT = Path(__file__).resolve().parent.parent
RATES = (1, 10, 60, 600, 3600, 86400)
HABITAT_MILESTONES = {"water", "recruitment", "patrol", "entrance-contact"}
BROOD_MILESTONES = {"brood-moved", "brood-cleaned"}
FOUNDER_MILESTONES = {"queen-meal", "queen-uptake"}
DEATH_MILESTONES = {"death", "egg-death", "larva-death", "pupa-death", "worker-death", "queen-death",
                    "energy-death", "dehydration-death"}
MILESTONES = {"egg", "hatch", "worker", "exit", "delivery", "wall-delivery", "excavation", "queen-gift", *HABITAT_MILESTONES,
              *BROOD_MILESTONES, *FOUNDER_MILESTONES, *DEATH_MILESTONES}
NEW_COLONY_TIMINGS = {"standard": "", "shorter": " 900000 3600000"}
HABITAT_TEMPERATURES = (225, 250, 270)
HABITAT_HUMIDITIES = (60, 80, 90)
OBSERVATORY_PRESETS = {"open": ("open", "finite"), "plugged": ("plugged", "finite"), "absent": ("open", "absent")}
SAVE_SUFFIXES = {"snapshot": ".awstate", "archive": ".sqlite"}
FRAME_LIMIT = 128 * 1024 * 1024
NATIVE_PROTOCOL_VERSION = 103
ECOLOGY_WORLD_TAGS = {651: "water-fed", 652: "no-external-water"}
NURSERY_WORLD_TAGS = {649, 650, *ECOLOGY_WORLD_TAGS}  # Matches the native nursery fixtures.
NURSERY_TREATMENTS = {"reference": 0, "traffic": 1, "provisioned": 2, "ecology": 5, "ecology-dry": 6}
LIVE_GROUPS = {name: {KINDS[kind] for kind in kinds} for name, kinds in FACETS.items()}
LIVE_GROUPS["highlights"] = {KINDS[kind] for kind in HIGHLIGHTS}


def core_path():
    name = "antworld_m0_live.exe" if os.name == "nt" else "antworld_m0_live"
    installed = ROOT / "out/m0-live-bin" / name
    versions = (*range(NATIVE_PROTOCOL_VERSION, 27, -1), *range(26, 5, -1))
    paths = [installed.with_stem(f"{installed.stem}_v{version}") for version in versions]
    paths.extend((ROOT / "build/m0-live" / name, ROOT / "build/m0-live/Release" / name,
                  installed.with_stem("antworld_m0_live_v5")))
    return next((path for path in paths if path.is_file()), paths[0])


def is_nursery(frame):
    return frame is not None and UUID(frame["world"]).int >> 64 in NURSERY_WORLD_TAGS


class NativeCore:
    def __init__(self, binary, workdir):
        self.process = subprocess.Popen([str(binary)], cwd=workdir, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        try:
            version = self.call("HELLO")
            protocols = tuple(f"antworld.m0.live.v{i}".encode("ascii") for i in range(4, NATIVE_PROTOCOL_VERSION + 1))
            require(version in protocols,
                    "Rebuild the live Core for this viewer version.")
            generation = 4 + protocols.index(version)
            self.worker_motor = generation >= 5
            self.nursery = generation >= 6
            self.provisioned_nursery = generation >= 7
            self.local_ecology = generation >= 8
            self.founding_habitat = generation >= 9
            self.observatory = generation >= 10
            self.next_milestone = generation >= 11
            self.single_nest = generation >= 12
            self.anatomical = generation >= 13
            self.mouth_access = generation >= 14
            self.adult_offers = generation >= 15
            self.wall_handoff = generation >= 16
            self.anatomical_handoff = generation >= 17
            self.familiar_return = generation >= 18
            self.group_milestones = generation >= 19
            self.variable_nest = generation >= 20
            self.death_milestones = generation >= 21
            self.provisioned_nest = generation >= 22
            self.sustained_nest = generation >= 23
            self.protected_nest = generation >= 24
            self.local_dig = generation >= 25
            self.nearby_feeder = generation >= 26
            self.callow_hydration = generation >= 27
            self.meal_search = generation >= 28
            self.social_crop = generation >= 29
            self.crop_exchange = generation >= 30
            self.chamber_return = generation >= 31
            self.mouth_range = generation >= 32
            self.local_crop_return = generation >= 37
            self.body_orientation = generation >= 42
            self.local_solicitation = generation >= 43
            self.source_refill = generation >= 44
            self.trip_load = generation >= 45
            self.founder_route = generation >= 46
            self.exit_attachment = generation >= 47
            self.supply_continuity = generation >= 48
            self.rate_limited_uptake = generation >= 49
            self.reachable_refill = generation >= 50
            self.foraging_supply = generation >= 51
            self.foraging_access = generation >= 52
            self.foraging_flank = generation >= 53
            self.chamber_floor_return = generation >= 54
            self.refill_handoff = generation >= 55
            self.surface_traffic = generation >= 56
            self.chamber_arrival = generation >= 57
            self.floor_berth = generation >= 61
            self.stable_floor = generation >= 62
            self.oral_offer = generation >= 63
            self.sensed_wick = generation >= 64
            self.blocked_retreat = generation >= 65
            self.return_lane = generation >= 66
            self.wick_lane = generation >= 67
            self.wick_facing = generation >= 68
            self.connector_yield = generation >= 69
            self.connector_backoff = generation >= 70
            self.cross_level_yield = generation >= 71
            self.return_approach = generation >= 72
            self.wick_passage = generation >= 73
            self.chamber_traffic = generation >= 74
            self.mouth_passage = generation >= 75
            self.refill_continuation = generation >= 76
            self.idle_excavation_yield = generation >= 77
            self.opposed_connector_yield = generation >= 78
            self.depot_alignment = generation >= 79
            self.checked_wick_route = generation >= 80
            self.multi_leg_refill = generation >= 81
            self.checked_refill_launch = generation >= 82
            self.cross_level_oral_contact = generation >= 83
            self.connector_lip_yield = generation >= 84
            self.surface_conflict_yield = generation >= 85
            self.supported_return_yield = generation >= 86
            self.checked_adult_offers = generation >= 87
            self.chamber_return_clearance = generation >= 88
            self.checked_refill_climb = generation >= 89
            self.payable_blocked_return = generation >= 90
            self.checked_surface_food = generation >= 91
            self.inbound_backtrack = generation >= 92
            self.horizontal_lip_yield = generation >= 93
            self.loaded_entrance_yield = generation >= 94
            self.entrance_queue_clearance = generation >= 95
            self.connector_meal_restore = generation >= 96
            self.cross_level_sugar = generation >= 97
            self.loaded_pickup_stance = generation >= 98
            self.contact_pickup_stance = generation >= 99
            self.surface_food_return = generation >= 100
            self.wick_approach_prefix = generation >= 101
            self.paid_return_yield = generation >= 102
            self.blocked_departure_drink = generation >= 103
            self.wick_intake = generation >= 60
            self.wall_refill = generation >= 59
            self.liquid_berth = generation >= 58
            self.chamber_handoff = generation >= 41
            self.yielding_return = generation >= 40
            self.sustained_contact = generation >= 39
            self.worked_exit = generation >= 38
            self.work_face_search = generation >= 36
            self.responsive_meal = generation >= 35
            self.first_meal = generation >= 34
            self.checked_offer = generation >= 33
        except Exception:
            self.close()
            raise

    def call(self, command):
        pipe = self.process
        pipe.stdin.write(command.encode("ascii") + b"\n")
        pipe.stdin.flush()
        header = pipe.stdout.readline(128).split()
        require(len(header) == 2 and header[0] in (b"OK", b"ERR") and header[1].isdigit(),
                "The live Core did not return a valid reply")
        size = int(header[1])
        require(size <= FRAME_LIMIT, "Live Core reply exceeds the observation limit")
        data = pipe.stdout.read(size)
        require(len(data) == size, "The live Core closed during its reply")
        if header[0] == b"ERR":
            raise ValueError(data.decode("utf-8", errors="replace"))
        return data

    def close(self):
        try:
            try:
                self.process.stdin.close()
            except BrokenPipeError:
                pass
            self.process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        finally:
            self.process.stdout.close()


def founding_balance(core, frame, identifier):
    raw = core.call(f"FOUNDING_BALANCE {identifier}")
    if not raw:
        return None
    values = list(map(int, raw.split()))
    require(len(values) == 9 and values[0] == frame["time_ms"] and min(values) >= 0,
            "Invalid founding physiology observation")
    time, energy, water, lipid, protein, *crop = values
    return dict(time_ms=time, energy_nj=energy, water_ug=water, lipid_ug=lipid, mobile_protein_ug=protein, crop_ug=crop)


def live_bodies(data, frame):
    bodies = {}
    for row in data.splitlines():
        ant, count, held, act, target, began, *columns = row.decode("ascii").split()
        count, ant_id = int(count), int(ant)
        act, began = int(act), int(began)
        values = list(map(float, columns))
        require(ant_id in frame["ants"] and ant not in bodies and count in (1, 3) and
                len(values) == 12 + 4 * count and all(map(isfinite, values)) and
                (held == "0" or int(held) in frame["ants"]) and (target == "0" or int(target) in frame["ants"]) and
                0 <= act < len(ACTS) and 0 <= began <= frame["time_ms"], "Invalid native body observation")
        bodies[ant] = dict(forward=values[:3], up=values[3:6], mouth_m=values[6:9], abdomen_tip_m=values[9:12],
                           segments=[values[i:i+4] for i in range(12, len(values), 4)],
                           held_id=None if held == "0" else held,
                           care=dict(act=ACTS[act], target=target, began_ms=began) if act else None)
    return bodies


def live_fact_packet(fact, frame):
    packet = fact.packet()
    if packet["kind"] == "AntDied":
        ant = frame["ants"].get(fact.actor)
        if ant and ant.get("death_code") == fact.payload and ant.get("energy_nj") is not None:
            packet["death_state"] = {field: ant[field] for field in (
                "energy_nj", "hydration_ug", "crop_ug", "tissue_protein_ug")}
    return packet


def read_live_events(data, frame, *, contiguous=False, after=None):
    offset, previous = 0, after
    events = []
    expected = UUID(frame["world"]).int
    while offset < len(data):
        size = U32.unpack_from(data, offset)[0]
        start = offset + U32.size
        end = start + size
        require(end <= len(data), "Truncated live event")
        identity, fact = decode_fact(data[start:end])
        require(expected == ((identity[0] << 64) | identity[1]) and fact.time <= frame["time_ms"] and
                0 < fact.id <= frame["cursor"] and (previous is None or
                (fact.id == previous + 1 if contiguous or after is not None else fact.id > previous)),
                "Live event does not belong to the published cut")
        events.append(live_fact_packet(fact, frame))
        previous, offset = fact.id, end
    if contiguous:
        require(previous == (frame["cursor"] or None), "Live events do not reach the published cut")
    return events


def live_motion(data, frame):
    result = {}
    now = frame["time_ms"]
    for line in data.splitlines():
        fields = line.split()
        require(len(fields)==12, "Malformed native movement lease")
        actor,begin,travel,end,heading,direction = map(int,fields[:6])
        points=tuple(map(float,fields[6:]))
        require(actor in frame["ants"] and actor not in result and begin<=now<end and begin<=travel<end and
                0<=heading<=10 and 1<=direction<=10 and all(map(isfinite,points)) and
                points[:3]==frame["ants"][actor]["position_m"] and points[:3]!=points[3:],
                "Movement lease disagrees with the native frame")
        progress = min(1,max(0,(now-travel)/(end-travel)))
        result[actor] = dict(from_m=points[:3], to_m=points[3:], begins_ms=begin, translates_ms=travel, ends_ms=end,
                             heading=heading, target_heading=direction, progress=progress,
                             evidence="CORE_MOTION_LEASE")
    return result


def regular_file(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if stat.S_ISREG(info.st_mode) and not getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        return info
    return None


def stable_save(path):
    return all(not side.exists() or (regular_file(side) and side.stat().st_size == 0)
               for side in (path.with_name(path.name + "-wal"), path.with_name(path.name + "-journal")))


def discard_stage(path):
    for suffix in ("", "-wal", "-shm", "-journal"):
        path.with_name(path.name + suffix).unlink(missing_ok=True)


def save_details(path):
    info = regular_file(path)
    require(info is not None and stable_save(path), "Open a finished MicroWorld save file")
    if path.suffix.lower() == SAVE_SUFFIXES["snapshot"]:
        with path.open("rb") as source:
            header = Reader(source.read(140))
            framed, snapshot, floor, tip, outer, _, _, _, hi, lo, _, stamp, _ = checkpoint_header(header)
        require(snapshot and not framed and outer in MICROWORLD_VERSIONS and tip < 1 << 53,
                "Expected a MicroWorld continuation snapshot")
        return dict(name=path.stem, world_id=world_id(hi, lo), time_ms=stamp, facts=tip, history_floor=floor,
                    size_bytes=info.st_size, modified_ms=info.st_mtime_ns // 1_000_000, mode="snapshot", loadable=True)
    with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        require(db.execute("PRAGMA application_id").fetchone() == (SQLITE_ID,) and
                db.execute("PRAGMA user_version").fetchone() == (2,), "Expected an AntWorld SQLite save")
        rows = db.execute("SELECT w.world,w.time_ms,w.cursor,substr(g.checkpoint,1,24) FROM worlds w "
                          "JOIN generations g ON g.world=w.world AND g.generation=w.generation LIMIT 2").fetchall()
    require(len(rows) == 1, "Expected a single MicroWorld colony")
    world, stamp, cursor, header = rows[0]
    require(type(stamp) is int and 0 <= stamp < 1 << 53 and isinstance(header, bytes) and len(header) == 24 and
            header[:16] == b"AWSTATE1AWCKPTM\0" and
            (U32.unpack_from(header, 16)[0], U32.unpack_from(header, 20)[0]) in MICROWORLD_VERSIONS,
            "Expected a MicroWorld checkpoint")
    require(isinstance(world, str) and str(UUID(world)) == world and isinstance(cursor, str) and key(cursor) < 1 << 53,
            "Invalid save identity")
    return dict(name=path.stem, world_id=world, time_ms=stamp, facts=key(cursor), size_bytes=info.st_size,
                modified_ms=info.st_mtime_ns // 1_000_000, mode="archive", loadable=True)


def open_folder(path):
    if os.name == "nt":
        os.startfile(str(path), "explore")
    else:
        subprocess.Popen(["open" if sys.platform == "darwin" else "xdg-open", str(path)],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class LiveSession:
    def __init__(self, binary, saves, *, clock=monotonic_ns):
        self.binary = binary.resolve()
        self.saves = saves.resolve()
        self.clock = clock
        self.lock = RLock()
        self.stopping = Event()
        self.thread = None
        self.worker = None
        self.founding_capabilities = (False,) * 76
        self.workdir = None
        self.loaded_copy = None
        self.frame = None
        self.recent = []
        self.actions = []
        self.sections = OrderedDict()
        self.volume = None
        self.chronicle = Chronicle()
        self.history_floor = 0
        self.epoch = 0
        self.running = False
        self.rate = 1
        self.fast_forward = None
        self.anchor_ns = self.anchor_ms = 0
        self.saved = None
        self.climate = None
        self.error = None

    def __enter__(self):
        if self.binary.is_file():
            # HELLO creates no simulation or save. A custom or older build
            # must advertise its treatments before the viewer selects one.
            try:
                with closing(NativeCore(self.binary, self.binary.parent)) as probe:
                    self.founding_capabilities = (probe.protected_nest, probe.local_dig, probe.nearby_feeder,
                                                  probe.callow_hydration, probe.social_crop, probe.crop_exchange,
                                                  probe.chamber_return, probe.mouth_range, probe.checked_offer, probe.first_meal, probe.responsive_meal, probe.work_face_search, probe.local_crop_return, probe.worked_exit, probe.sustained_contact, probe.yielding_return, probe.chamber_handoff, probe.body_orientation, probe.local_solicitation, probe.source_refill, probe.trip_load, probe.founder_route, probe.exit_attachment, probe.supply_continuity, probe.rate_limited_uptake, probe.reachable_refill, probe.foraging_supply, probe.foraging_access, probe.foraging_flank,
                                                  probe.chamber_floor_return, probe.refill_handoff, probe.surface_traffic, probe.chamber_arrival, probe.liquid_berth, probe.wall_refill, probe.wick_intake, probe.floor_berth, probe.stable_floor, probe.oral_offer, probe.sensed_wick, probe.blocked_retreat, probe.return_lane, probe.wick_lane, probe.wick_facing, probe.connector_yield, probe.connector_backoff, probe.cross_level_yield, probe.return_approach, probe.wick_passage, probe.chamber_traffic, probe.mouth_passage, probe.refill_continuation, probe.idle_excavation_yield, probe.opposed_connector_yield, probe.depot_alignment, probe.checked_wick_route, probe.multi_leg_refill, probe.checked_refill_launch, probe.cross_level_oral_contact, probe.connector_lip_yield, probe.surface_conflict_yield, probe.supported_return_yield, probe.checked_adult_offers, probe.chamber_return_clearance, probe.checked_refill_climb, probe.payable_blocked_return, probe.checked_surface_food, probe.inbound_backtrack, probe.horizontal_lip_yield, probe.loaded_entrance_yield, probe.entrance_queue_clearance, probe.cross_level_sugar, probe.loaded_pickup_stance, probe.contact_pickup_stance, probe.surface_food_return, probe.wick_approach_prefix, probe.paid_return_yield, probe.blocked_departure_drink)
            except (ValueError, OSError) as exc:
                self.error = str(exc)
        self.thread = Thread(target=self.run_clock, name="m0-core-clock", daemon=True)
        self.thread.start()
        return self

    def __exit__(self, *exc):
        self.stopping.set()
        self.thread.join()
        try:
            if self.worker:
                self.worker.close()
        finally:
            if self.workdir:
                self.workdir.cleanup()

    def core(self):
        require(self.binary.is_file(), "Build the live Core before creating or loading a colony.")
        if self.worker is None:
            self.saves.mkdir(parents=True, exist_ok=True)
            self.workdir = TemporaryDirectory(prefix=".m0-session-", dir=self.saves)
            try:
                self.worker = NativeCore(self.binary, self.workdir.name)
            except Exception:
                self.workdir.cleanup()
                self.workdir = None
                raise
        return self.worker

    def publish(self, raw, reset=False):
        # The pipe is private to this process. On-disk stores are validated by Store::load.
        frame = checkpoint(raw, verify_hash=False)
        if reset or not self.frame or self.frame["cursor"] != frame["cursor"]:
            cursor = self.frame["cursor"] if self.frame and not reset else 0
            self.recent = read_live_events(self.worker.call("RECENT"), frame, contiguous=True)
            actions = read_live_events(self.worker.call(f"RECENT_ACTIONS {cursor}"), frame)
            self.actions = (([] if reset else self.actions) + actions)[-12:]
        self.frame = frame

    def reanchor(self):
        self.anchor_ns, self.anchor_ms = self.clock(), self.frame["time_ms"]

    def install(self, raw, *, running, saved=None, copy=None):
        if self.loaded_copy:
            discard_stage(self.loaded_copy)
        self.loaded_copy = copy
        self.publish(raw, reset=True)
        self.climate = None
        if self.frame["flags"].get("founding_habitat"):
            fields = self.worker.call("HABITAT_PARAMETERS").split()
            require(len(fields) == 8, "Invalid native climate parameters")
            temperature, humidity = map(float, fields[:2])
            egg, larva, pupa, larva_loss, queen_loss, worker_loss = map(int, fields[2:])
            require(isfinite(temperature) and 0 <= humidity <= 1 and
                    min(egg, larva, pupa, larva_loss, queen_loss) > 0 and worker_loss >= 0, "Invalid native climate parameters")
            self.climate = dict(temperature_c=temperature, humidity_percent=round(humidity * 100),
                                egg_ms=egg, larva_ms=larva, pupa_ms=pupa,
                                larva_loss_ug_day=larva_loss, queen_loss_ug_day=queen_loss,
                                worker_loss_ug_day=worker_loss)
        self.epoch += 1
        self.sections.clear()
        self.volume = None
        self.chronicle = Chronicle()
        self.history_floor = saved.get("history_floor", 0) if saved else 0
        self.chronicle.cursor = self.history_floor
        self.running, self.rate, self.saved, self.error = running, 1, saved, None
        self.fast_forward = None
        self.reanchor()

    def seeking(self):
        return self.fast_forward is not None and self.fast_forward["state"] == "seeking"

    def milestone_event(self, raw, target):
        death_stage = None
        if target in DEATH_MILESTONES:
            # The protocol prefixes death hits with the stage before death, or 255 if unknown.
            require(bool(raw) and (raw[0] < len(STAGES) - 1 or raw[0] == 255), "Invalid live death stage.")
            death_stage, raw = label(STAGES, raw[0]), raw[1:]
        identity, event = decode_fact(raw)
        require(UUID(self.frame["world"]).int == ((identity[0] << 64) | identity[1]) and
                event.id <= self.frame["cursor"] and event.time <= self.frame["time_ms"],
                "Live milestone does not belong to the published cut")
        packet = live_fact_packet(event, self.frame)
        if death_stage is not None:
            require(packet["kind"] == "AntDied", "Expected a committed death fact.")
            packet["before_death_stage"] = death_stage
        if packet["kind"] == "SoilExcavated":
            packet["geometry_edits"] = [edit | {"actor": str(edit["actor"])}
                                        for edit in self.frame["edits"] if edit["event"] == event.id]
        return packet

    def validate_milestone(self, target):
        require(isinstance(target, str) and target in MILESTONES, "Unknown live milestone")
        require(target not in DEATH_MILESTONES or self.worker.death_milestones,
                "Build the updated Core to seek deaths.")
        require(target not in BROOD_MILESTONES or self.worker.single_nest, "Build the updated Core to seek brood actions.")
        habitat = (self.frame["flags"] or {}).get("founding_habitat")
        require(target not in HABITAT_MILESTONES or habitat, "Unknown live milestone")
        require(target not in FOUNDER_MILESTONES or (self.worker.mouth_access and habitat),
                "Founder meal milestones need the updated Core and a founding habitat.")
        require(target != "queen-gift" or (self.worker.adult_offers and habitat),
                "Queen transfer milestones need the updated Core and a founding habitat.")
        require(target != "wall-delivery" or (self.worker.wall_handoff and habitat and habitat.get("wall_handoff")),
                "Wall deliveries require a wall-handoff nest.")

    def start_group_seek(self, targets):
        require(isinstance(targets, list) and 1 <= len(targets) <= len(MILESTONES), "Choose at least one target event.")
        for target in targets:
            self.validate_milestone(target)
        require(len(set(targets)) == len(targets), "Choose distinct target events.")
        require(self.worker.group_milestones, "Build the updated Core to seek a group of events.")
        self.start_seek(None, "next", targets=sorted(targets))

    def start_seek(self, target, occurrence, *, targets=None):
        grouped = targets is not None
        if not grouped:
            self.validate_milestone(target)
        require(not self.seeking(), "Cancel the current fast-forward first.")
        require(occurrence in ("first", "next"), "Choose the first or next event")
        next_event = occurrence == "next"
        if next_event:
            require(self.worker.next_milestone, "Build the updated Core to seek the next event.")
            previous = self.fast_forward or {}
            event = previous.get("event")
            same_search = previous.get("targets") == targets and (grouped or previous.get("target") == target)
            after = 0
            if (event and previous["state"] == "reached" and same_search and
                    event["time_ms"] == self.frame["time_ms"]):
                after = event["id"]
            command = (f"FIND_NEXT_MILESTONES {after} {' '.join(targets)}" if grouped
                       else f"FIND_NEXT_MILESTONE {target} {after}")
            raw = self.worker.call(command)
        else:
            require(not self.history_floor, "Earlier events are unavailable in this compact save. Search for the next event.")
            raw = self.worker.call(f"FIND_MILESTONE {target}")
        search = dict(target=target, state="seeking", event=None)
        if grouped:
            search["targets"] = targets
        if next_event:
            search["occurrence"] = occurrence
        if raw:
            match, event = self.seek_hit(raw, search)
        self.fast_forward = search
        if not raw:
            self.running, self.rate, self.error = True, RATES[-1], None
            self.reanchor()
        elif next_event:
            self.stop_seek("reached", event, match)
            self.error = None
        else:
            self.fast_forward.update(state="already", event=event)

    def seek_hit(self, raw, search):
        targets = search.get("targets")
        target = search["target"]
        if targets is not None:
            require(len(raw) > 1 and raw[0] < len(targets), "Invalid live milestone group result.")
            target, raw = targets[raw[0]], raw[1:]
        return target, self.milestone_event(raw, target)

    def stop_seek(self, state, event=None, target=None):
        self.fast_forward = self.fast_forward | dict(state=state, event=event)
        if target is not None:
            self.fast_forward["target"] = target
        self.running, self.rate = False, 1

    def advance(self):
        if not self.running:
            return
        stamp = self.frame["time_ms"]
        desired = self.anchor_ms + (self.clock() - self.anchor_ns) * self.rate // 1_000_000
        # Bound one Core call so a pause or save can still take the controller lock.
        # Event search advances to the next committed event at the Core's pace.
        # The native request also caps work at 256 indivisible timestamps.
        target = stamp + 12 * HOUR if self.seeking() else min(desired, stamp + 12 * HOUR)
        if target <= stamp:
            return
        if not self.seeking():
            self.publish(self.worker.call(f"ADVANCE {target}"))
            return
        search = self.fast_forward
        targets = search.get("targets")
        command = (f"ADVANCE_UNTIL_ANY {target} {' '.join(targets)}" if targets is not None
                   else f"ADVANCE_UNTIL {target} {search['target']}")
        reply = self.worker.call(command)
        self.publish(self.worker.call("FRAME"))
        if reply == b"exhausted":
            self.stop_seek("exhausted")
        elif reply:
            match, event = self.seek_hit(reply, search)
            require(event["time_ms"] == self.frame["time_ms"], "The Core did not stop at the live milestone")
            self.stop_seek("reached", event, match)

    def run_clock(self):
        while not self.stopping.wait(.02 if self.seeking() else .05 if is_nursery(self.frame) and self.rate == 1 else .10):
            with self.lock:
                try:
                    self.advance()
                except Exception as err:
                    if self.seeking():
                        self.stop_seek("cancelled")
                    self.running, self.error = False, str(err)
                    # A Core exception can occur after earlier cuts have committed.
                    try:
                        self.publish(self.worker.call("FRAME"), reset=True)
                    except (OSError, ValueError):
                        pass

    def status(self):
        frame = self.frame
        dirty = bool(frame and (not self.saved or self.saved["time_ms"] != frame["time_ms"] or
                                self.saved["facts"] != frame["cursor"]))
        return dict(enabled=True, core_available=self.binary.is_file(), time_ms=frame["time_ms"] if frame else None,
                    nursery_available=self.binary.is_file() and (self.worker is None or self.worker.nursery),
                    ecology_available=self.binary.is_file() and (self.worker is None or self.worker.local_ecology),
                    habitat_available=self.binary.is_file() and (self.worker is None or self.worker.founding_habitat),
                    observatory_available=self.binary.is_file() and (self.worker is None or self.worker.observatory),
                    single_nest_available=self.binary.is_file() and (self.worker is None or self.worker.single_nest),
                    founder_meals_available=bool(self.worker and self.worker.mouth_access),
                    queen_gifts_available=bool(self.worker and self.worker.adult_offers),
                    history_floor=self.history_floor,
                    next_milestone_available=bool(self.worker and self.worker.next_milestone),
                    group_milestones_available=bool(self.worker and self.worker.group_milestones),
                    death_milestones_available=bool(self.worker and self.worker.death_milestones),
                    variable_nest_available=self.binary.is_file() and (self.worker is None or self.worker.variable_nest),
                    provisioned_nest_available=self.binary.is_file() and (self.worker is None or self.worker.provisioned_nest),
                    protected_nest_available=self.worker.protected_nest if self.worker else self.founding_capabilities[0],
                    local_dig_available=self.worker.local_dig if self.worker else self.founding_capabilities[1],
                    nearby_feeder_available=self.worker.nearby_feeder if self.worker else self.founding_capabilities[2],
                    callow_available=self.worker.callow_hydration if self.worker else self.founding_capabilities[3],
                    chamber_return_available=self.worker.chamber_return if self.worker else self.founding_capabilities[6],
                    supply_continuity_available=self.worker.supply_continuity if self.worker else self.founding_capabilities[23],
                    rate_limited_uptake_available=self.worker.rate_limited_uptake if self.worker else self.founding_capabilities[24],
                    reachable_refill_available=self.worker.reachable_refill if self.worker else self.founding_capabilities[25],
                    foraging_supply_available=self.worker.foraging_supply if self.worker else self.founding_capabilities[26],
                    foraging_access_available=self.worker.foraging_access if self.worker else self.founding_capabilities[27],
                    foraging_flank_available=self.worker.foraging_flank if self.worker else self.founding_capabilities[28],
                    chamber_floor_return_available=self.worker.chamber_floor_return if self.worker else self.founding_capabilities[29],
                    refill_handoff_available=self.worker.refill_handoff if self.worker else self.founding_capabilities[30],
                    surface_traffic_available=self.worker.surface_traffic if self.worker else self.founding_capabilities[31],
                    chamber_arrival_available=self.worker.chamber_arrival if self.worker else self.founding_capabilities[32],
                    floor_berth_available=self.worker.floor_berth if self.worker else self.founding_capabilities[36],
                    stable_floor_available=self.worker.stable_floor if self.worker else self.founding_capabilities[37],
                    oral_offer_available=self.worker.oral_offer if self.worker else self.founding_capabilities[38],
                    sensed_wick_available=self.worker.sensed_wick if self.worker else self.founding_capabilities[39],
                    blocked_retreat_available=self.worker.blocked_retreat if self.worker else self.founding_capabilities[40],
                    return_lane_available=self.worker.return_lane if self.worker else self.founding_capabilities[41],
                    wick_lane_available=self.worker.wick_lane if self.worker else self.founding_capabilities[42],
                    wick_facing_available=self.worker.wick_facing if self.worker else self.founding_capabilities[43],
                    connector_yield_available=self.worker.connector_yield if self.worker else self.founding_capabilities[44],
                    connector_backoff_available=self.worker.connector_backoff if self.worker else self.founding_capabilities[45],
                    cross_level_yield_available=self.worker.cross_level_yield if self.worker else self.founding_capabilities[46],
                    return_approach_available=self.worker.return_approach if self.worker else self.founding_capabilities[47],
                    wick_passage_available=self.worker.wick_passage if self.worker else self.founding_capabilities[48],
                    chamber_traffic_available=self.worker.chamber_traffic if self.worker else self.founding_capabilities[49],
                    mouth_passage_available=self.worker.mouth_passage if self.worker else self.founding_capabilities[50],
                    refill_continuation_available=self.worker.refill_continuation if self.worker else self.founding_capabilities[51],
                    idle_excavation_yield_available=self.worker.idle_excavation_yield if self.worker else self.founding_capabilities[52],
                    opposed_connector_yield_available=self.worker.opposed_connector_yield if self.worker else self.founding_capabilities[53],
                    depot_alignment_available=self.worker.depot_alignment if self.worker else self.founding_capabilities[54],
                    checked_wick_route_available=self.worker.checked_wick_route if self.worker else self.founding_capabilities[55],
                    multi_leg_refill_available=self.worker.multi_leg_refill if self.worker else self.founding_capabilities[56],
                    checked_refill_launch_available=self.worker.checked_refill_launch if self.worker else self.founding_capabilities[57],
                    cross_level_oral_contact_available=self.worker.cross_level_oral_contact if self.worker else self.founding_capabilities[58],
                    connector_lip_yield_available=self.worker.connector_lip_yield if self.worker else self.founding_capabilities[59],
                    surface_conflict_yield_available=self.worker.surface_conflict_yield if self.worker else self.founding_capabilities[60],
                    supported_return_yield_available=self.worker.supported_return_yield if self.worker else self.founding_capabilities[61],
                    checked_adult_offers_available=self.worker.checked_adult_offers if self.worker else self.founding_capabilities[62],
                    chamber_return_clearance_available=self.worker.chamber_return_clearance if self.worker else self.founding_capabilities[63],
                    checked_refill_climb_available=self.worker.checked_refill_climb if self.worker else self.founding_capabilities[64],
                    payable_blocked_return_available=self.worker.payable_blocked_return if self.worker else self.founding_capabilities[65],
                    checked_surface_food_available=self.worker.checked_surface_food if self.worker else self.founding_capabilities[66],
                    inbound_backtrack_available=self.worker.inbound_backtrack if self.worker else self.founding_capabilities[67],
                    horizontal_lip_yield_available=self.worker.horizontal_lip_yield if self.worker else self.founding_capabilities[68],
                    loaded_entrance_yield_available=self.worker.loaded_entrance_yield if self.worker else self.founding_capabilities[69],
                    entrance_queue_clearance_available=self.worker.entrance_queue_clearance if self.worker else self.founding_capabilities[70],
                    cross_level_sugar_available=self.worker.cross_level_sugar if self.worker else self.founding_capabilities[71],
                    loaded_pickup_stance_available=self.worker.loaded_pickup_stance if self.worker else self.founding_capabilities[72],
                    contact_pickup_stance_available=self.worker.contact_pickup_stance if self.worker else self.founding_capabilities[73],
                    surface_food_return_available=self.worker.surface_food_return if self.worker else self.founding_capabilities[74],
                    blocked_departure_drink_available=self.worker.blocked_departure_drink if self.worker else self.founding_capabilities[77],
                    paid_return_yield_available=self.worker.paid_return_yield if self.worker else self.founding_capabilities[76],
                    wick_approach_prefix_available=self.worker.wick_approach_prefix if self.worker else self.founding_capabilities[75],
                    wick_intake_available=self.worker.wick_intake if self.worker else self.founding_capabilities[35],
                    wall_refill_available=self.worker.wall_refill if self.worker else self.founding_capabilities[34],
                    liquid_berth_available=self.worker.liquid_berth if self.worker else self.founding_capabilities[33],
                    exit_attachment_available=self.worker.exit_attachment if self.worker else self.founding_capabilities[22],
                    founder_route_available=self.worker.founder_route if self.worker else self.founding_capabilities[21],
                    trip_load_available=self.worker.trip_load if self.worker else self.founding_capabilities[20],
                    source_refill_available=self.worker.source_refill if self.worker else self.founding_capabilities[19],
                    local_solicitation_available=self.worker.local_solicitation if self.worker else self.founding_capabilities[18],
                    body_orientation_available=self.worker.body_orientation if self.worker else self.founding_capabilities[17],
                    chamber_handoff_available=self.worker.chamber_handoff if self.worker else self.founding_capabilities[16],
                    yielding_return_available=self.worker.yielding_return if self.worker else self.founding_capabilities[15],
                    sustained_contact_available=self.worker.sustained_contact if self.worker else self.founding_capabilities[14],
                    worked_exit_available=self.worker.worked_exit if self.worker else self.founding_capabilities[13],
                    local_crop_return_available=self.worker.local_crop_return if self.worker else self.founding_capabilities[12],
                    work_face_available=self.worker.work_face_search if self.worker else self.founding_capabilities[11],
                    responsive_meal_available=self.worker.responsive_meal if self.worker else self.founding_capabilities[10],
                    first_meal_available=self.worker.first_meal if self.worker else self.founding_capabilities[9],
                    checked_offer_available=self.worker.checked_offer if self.worker else self.founding_capabilities[8],
                    mouth_range_available=self.worker.mouth_range if self.worker else self.founding_capabilities[7],
                    crop_exchange_available=self.worker.crop_exchange if self.worker else self.founding_capabilities[5],
                    social_crop_available=self.worker.social_crop if self.worker else self.founding_capabilities[4],
                    sustained_nest_available=self.binary.is_file() and (self.worker is None or self.worker.sustained_nest),
                    world_id=frame["world"] if frame else None, epoch=self.epoch, running=self.running, rate=self.rate,
                    fast_forward=self.fast_forward, saved_name=self.saved["name"] if self.saved else None,
                    dirty=dirty, error=self.error)

    def advance_chronicle(self, frame):
        for _ in range(2):
            after = self.chronicle.cursor
            if after >= frame["cursor"]:
                break
            events = read_live_events(self.worker.call(f"FACTS_AFTER {after}"), frame, after=after)
            require(events, "Missing canonical chronicle page")
            for event in events:
                self.chronicle.accept(event, frame)

    def exact_fact(self, frame, identifier):
        require(identifier > self.history_floor, "This event predates the saved history window")
        command = f"FACTS_AFTER {identifier-1}" + (" 1" if self.worker.observatory else "")
        events = read_live_events(self.worker.call(command), frame, after=identifier-1)
        require(events, "The selected fact is not present in the published cut")
        event = events[0]
        if event["kind"] in {"SoilExcavated", "SoilDropped"}:
            event["geometry_edits"] = [edit | {field: str(edit[field]) for field in ("event", "actor", "source", "parcel")}
                                       for edit in frame["edits"] if edit["event"] == identifier]
        return event

    def read(self, resource, options):
        with self.lock:
            if resource == "status":
                return self.status()
            if resource == "saves":
                return self.list_saves()
            if resource in {"volume", "chronicle", "life", "fact"}:
                frame = self.frame
                require(frame is not None and options.get("epoch", str(self.epoch)) == str(self.epoch),
                        "This observation belongs to a different live colony")
                if resource == "volume":
                    revision = len(frame["edits"])
                    if self.volume is None or self.volume["revision"] != revision:
                        focus = next(iter(frame["colonies"].values()))["position_m"]
                        self.volume = nest_volume(frame["geometry"], frame["edits"], focus,
                                                  radius=44 if frame["physics"] >= 39 else 32)
                    return self.volume | {"epoch": self.epoch, "world_id": frame["world"]}
                if resource == "fact":
                    identifier = integer(options, "id", 0, 1, frame["cursor"])
                    return self.exact_fact(frame, identifier)
                self.advance_chronicle(frame)
                progress = dict(through=str(self.chronicle.cursor), cursor=str(frame["cursor"]))
                if resource == "chronicle":
                    return progress | {"landmarks": {name: self.chronicle.first.get(name) for name in LANDMARKS}}
                identifier = integer(options, "id", 0, 1, (1 << 64) - 1)
                require(identifier in frame["ants"], "Unknown ant in the live colony")
                key = str(identifier)
                life = [self.exact_fact(frame, e) for e in self.chronicle.life.get(key, ())]
                balance = founding_balance(self.worker, frame, identifier) if (
                    self.worker.adult_offers and (frame["flags"] or {}).get("founding_habitat")) else None
                return progress | {"lifecycle": life, "recent_activity": list(self.chronicle.recent.get(key, ())),
                                   "balance": balance}
            require(resource == "view", "Unknown live view")
            data = self.status()
            if self.frame is None:
                return data
            frame = self.frame
            geometry, surface = frame["geometry"], frame["surface"]
            colonies = list(frame["colonies"].values())
            nursery = is_nursery(frame)
            tag = UUID(frame["world"]).int >> 64
            ecology = ECOLOGY_WORLD_TAGS.get(tag)
            habitat = frame["flags"].get("founding_habitat")
            reserve = None
            if (ecology or habitat) and self.worker.local_ecology:
                reserve = tuple(map(int, self.worker.call("RESOURCE_RESERVES").split()))
                require(len(reserve) == 4 and min(reserve) >= 0, "Invalid native resource reserve")
            trails = []
            if habitat and options.get("trails") == "1":
                for line in self.worker.call("SURFACE_TRAILS").splitlines():
                    x, z, units = line.split()
                    x, z, units = int(x), int(z), float(units)
                    require(0 <= x < surface["width"] and 0 <= z < surface["height"] and isfinite(units) and units > 0,
                            "Invalid native trail observation")
                    trails.append((x, z, units))
            focus = (0,colonies[0]["position_m"][1],0) if nursery else colonies[0]["position_m"]
            axis = options.get("axis", "y")
            require(axis in AXES, "Unknown slice axis")
            u, v, n = AXES[axis]
            solid = geometry["solid"]
            default = round((focus[n] - geometry["origin_m"][n]) / geometry["quantum_m"])
            layer = integer(options, "layer_q", default, solid[n], solid[n + 3] - 1)
            clearance = options.get("clearance") == "1"
            key = len(frame["edits"]), axis, layer, clearance
            if key not in self.sections:
                window = focused_window(geometry, focus, (u, v), 36 if nursery else 22)
                self.sections[key] = terrain_view(geometry, frame["edits"], axis, layer, window,
                                                   roof_focus=focus, clearance=clearance)
                if len(self.sections) > 8:
                    self.sections.popitem(last=False)
            group = options.get("group", "highlights")
            require(group == "all" or group in LIVE_GROUPS, "Unknown event category")
            dynamics=frame["flags"].get("nest_dynamics", {})
            plans = live_motion(self.worker.call("WORKER_MOTION"),frame) if dynamics.get("worker_motor") else {}
            bodies = live_bodies(self.worker.call("BODY_STATES"), frame) if habitat and habitat.get("anatomical") else {}
            traffic = frame["flags"].get("local_traffic",False)
            data.update(physics=frame["physics"], schema_version=frame["schema"], seed=str(frame["seed"]),
                        local_traffic=traffic, seeded_nursery=nursery,
                        provisioned_nursery=tag == 650 or ecology is not None,
                        ecology=ecology, habitat=habitat, climate=self.climate, feeder_reserve_ug=reserve, trails=trails,
                        soil_piles=frame["soil_piles"],
                        external_supply=any(s["position_m"][1] >= surface["origin_m"][1] for s in frame["sources"].values()),
                        worker_activity_timing=frame["flags"].get("worker_activity_timing"),
                        local_nest_activity=bool(frame["flags"].get("local_nest_activity")),
                        nest_dynamics=dynamics,
                        cursor=str(frame["cursor"]), recent_from_id=self.recent[0]["id"] if self.recent else str(frame["cursor"] + 1),
                        colonies=colonies, geometry=geometry, terrain=self.sections[key],
                        surface={k: v for k, v in surface.items() if k != "walkable"} |
                        {"blocked": [i for i, value in enumerate(surface["walkable"]) if not value]},
                        bounds_m=(frame["world_min_m"], frame["world_max_m"]), sources=list(frame["sources"].values()),
                        ants=[dict(ant, motion_plan=plans.get(int(ant["id"])), body=bodies.get(ant["id"]),
                                   soil_load=ant["id"] in frame["soil_carriers"],
                                   loaded=bool(any(ant["carried_ug"]) or ant["id"] in frame["soil_carriers"]),
                                   stage=label(STAGES, ant["stage"]), caste=label(CASTES, ant["caste"]),
                                   program=label(PROGRAMS, ant.get("program")), death_cause=label(DEATHS, ant.get("death_code")))
                              for ant in frame["ants"].values()],
                        events=[e for e in reversed(self.recent) if group == "all" or e["kind"] in LIVE_GROUPS[group]][:16],
                        motion=[e for e in self.recent if e["kind"] in ("Moved", "BroodMoved")],
                        actions=list(reversed(self.actions)))
            return data

    def name_path(self, name, mode="archive"):
        require(isinstance(name, str) and 1 <= len(name) <= 64 and name == name.strip() and
                not name.startswith(".") and not name.endswith(".") and
                all(ord(c) >= 32 and c not in '<>:"/\\|?*' for c in name) and
                not re.fullmatch(r"CON|PRN|AUX|NUL|(?:COM|LPT)[1-9¹²³]", name.split(".")[0].strip(), re.IGNORECASE),
                "Use a save name with 1–64 characters and no path separators or reserved names.")
        require(isinstance(mode, str) and mode in SAVE_SUFFIXES, "Unknown save format")
        return self.saves / (name + SAVE_SUFFIXES[mode])

    def list_saves(self):
        entries = []
        for path in self.saves.iterdir() if self.saves.is_dir() else ():
            mode = next((mode for mode, suffix in SAVE_SUFFIXES.items() if suffix == path.suffix.lower()), None)
            if mode is None:
                continue
            info = regular_file(path)
            if info is None:
                continue
            try:
                self.name_path(path.stem, mode)
                entries.append(save_details(path))
            except (OSError, ValueError, sqlite3.Error):
                entries.append(dict(name=path.stem, size_bytes=info.st_size, modified_ms=info.st_mtime_ns // 1_000_000,
                                    time_ms=None, mode=mode, loadable=False))
        return dict(folder=str(self.saves), entries=sorted(entries, key=lambda row: row["modified_ms"], reverse=True))

    def save(self, name, overwrite, mode):
        path = self.name_path(name, mode)
        snapshot = mode == "snapshot"
        require(not snapshot or self.worker.single_nest, "Build the updated Core to save a compact snapshot.")
        require(snapshot or not self.history_floor, "Full history is unavailable for this colony")
        exists = os.path.lexists(path)
        if exists:
            require(regular_file(path) and stable_save(path), "The destination is not a finished save slot")
            require(overwrite, "A save with this name already exists.")
            save_details(path)
        self.advance()
        token = uuid4().hex
        stage = Path(self.workdir.name) / (token + path.suffix)
        try:
            self.worker.call(("SAVE_SNAPSHOT " if snapshot else "SAVE ") + token)
            info = save_details(stage)
            if snapshot:
                with stage.open("r+b") as saved:
                    os.fsync(saved.fileno())
            if exists:
                os.replace(stage, path)
            elif os.name == "nt":
                stage.rename(path)
            else:
                os.link(stage, path)
            self.saved = info | {"name": name}
        finally:
            discard_stage(stage)
            self.reanchor()

    def load(self, name, mode="archive"):
        path = self.name_path(name, mode)
        save_details(path)
        worker = self.core()
        snapshot = mode == "snapshot"
        require(not snapshot or worker.single_nest, "Build the updated Core to load a compact snapshot.")
        token = uuid4().hex
        stage = Path(self.workdir.name) / (token + path.suffix)
        try:
            # A loaded Core has a read handle to its history prefix. Keep it
            # independent of the file that the player manages in Explorer.
            copyfile(path, stage)
            details = save_details(stage) | {"name": name}
            command = "LOAD_SNAPSHOT" if snapshot else "LOAD"
            raw = worker.call(f"{command} {token} {details['world_id']}")
            self.install(raw, running=False, saved=details, copy=None if snapshot else stage)
        finally:
            if self.loaded_copy != stage:
                discard_stage(stage)

    def write(self, resource, data):
        with self.lock:
            if resource == "single-nest":
                core = self.core()
                require(core.single_nest, "Build the updated Core to start a sealed founding chamber.")
                models = {"reference": "NEW_SINGLE_NEST"}
                if core.anatomical:
                    models["anatomical"] = "NEW_ANATOMICAL_NEST"
                if core.mouth_access:
                    models["oral"] = "NEW_ORAL_NEST"
                if core.adult_offers:
                    models["offers"] = "NEW_OFFER_NEST"
                if core.wall_handoff:
                    models["wall"] = "NEW_WALL_HANDOFF_NEST"
                if core.anatomical_handoff:
                    models["mouth-handoff"] = "NEW_MOUTH_HANDOFF_NEST"
                if core.familiar_return:
                    models["familiar"] = "NEW_FAMILIAR_RETURN_NEST"
                if core.variable_nest:
                    models["variable"] = "NEW_VARIABLE_NEST"
                if core.provisioned_nest:
                    models["feeding"] = models["budget"] = "NEW_PROVISIONED_NEST"
                if core.sustained_nest:
                    models["sustained"] = "NEW_PROVISIONED_NEST"
                if core.protected_nest:
                    models["protected"] = "NEW_PROVISIONED_NEST"
                if core.local_dig:
                    models["local-dig"] = "NEW_PROVISIONED_NEST"
                if core.callow_hydration:
                    models["callow"] = "NEW_PROVISIONED_NEST"
                if core.supply_continuity:
                    models["familiar-site-detour"] = "NEW_PROVISIONED_NEST"
                if core.rate_limited_uptake:
                    models["rate-limited-uptake"] = "NEW_PROVISIONED_NEST"
                if core.reachable_refill:
                    models["reachable-refill"] = "NEW_PROVISIONED_NEST"
                if core.foraging_supply:
                    models["foraging-supply"] = "NEW_PROVISIONED_NEST"
                if core.foraging_access:
                    models["foraging-access"] = "NEW_PROVISIONED_NEST"
                if core.foraging_flank:
                    models["foraging-flank"] = "NEW_PROVISIONED_NEST"
                if core.chamber_floor_return:
                    models["chamber-floor-return"] = "NEW_PROVISIONED_NEST"
                if core.floor_berth:
                    models["floor-berth-delivery"] = "NEW_PROVISIONED_NEST"
                if core.stable_floor:
                    models["stable-chamber-floor"] = "NEW_PROVISIONED_NEST"
                if core.oral_offer:
                    models["complete-oral-offer"] = "NEW_PROVISIONED_NEST"
                if core.sensed_wick:
                    models["sensed-wick-demand"] = "NEW_PROVISIONED_NEST"
                if core.blocked_retreat:
                    models["blocked-surface-retreat"] = "NEW_PROVISIONED_NEST"
                if core.return_lane:
                    models["return-lane-yield"] = "NEW_PROVISIONED_NEST"
                if core.wick_lane:
                    models["wick-lane-yield"] = "NEW_PROVISIONED_NEST"
                if core.idle_excavation_yield:
                    models["idle-excavation-yield"] = "NEW_PROVISIONED_NEST"
                if core.opposed_connector_yield:
                    models["opposed-connector-yield"] = "NEW_PROVISIONED_NEST"
                if core.depot_alignment:
                    models["depot-alignment"] = "NEW_PROVISIONED_NEST"
                if core.surface_conflict_yield:
                    models["surface-conflict-yield"] = "NEW_PROVISIONED_NEST"
                if core.supported_return_yield:
                    models["supported-return-yield"] = "NEW_PROVISIONED_NEST"
                if core.checked_surface_food:
                    models["checked-surface-food"] = "NEW_PROVISIONED_NEST"
                if core.inbound_backtrack:
                    models["inbound-backtrack"] = "NEW_PROVISIONED_NEST"
                if core.horizontal_lip_yield:
                    models["horizontal-lip-yield"] = "NEW_PROVISIONED_NEST"
                if core.loaded_entrance_yield:
                    models["loaded-entrance-yield"] = "NEW_PROVISIONED_NEST"
                if core.entrance_queue_clearance:
                    models["entrance-queue-clearance"] = "NEW_PROVISIONED_NEST"
                if core.blocked_departure_drink:
                    models["blocked-departure-drink"] = "NEW_PROVISIONED_NEST"
                if core.paid_return_yield:
                    models["paid-return-yield"] = "NEW_PROVISIONED_NEST"
                if core.wick_approach_prefix:
                    models["wick-approach-prefix"] = "NEW_PROVISIONED_NEST"
                if core.surface_food_return:
                    models["surface-food-return"] = "NEW_PROVISIONED_NEST"
                if core.contact_pickup_stance:
                    models["contact-pickup-stance"] = "NEW_PROVISIONED_NEST"
                if core.loaded_pickup_stance:
                    models["loaded-pickup-stance"] = "NEW_PROVISIONED_NEST"
                if core.cross_level_sugar:
                    models["cross-level-sugar"] = "NEW_PROVISIONED_NEST"
                if core.payable_blocked_return:
                    models["payable-blocked-return"] = "NEW_PROVISIONED_NEST"
                if core.checked_refill_climb:
                    models["checked-refill-climb"] = "NEW_PROVISIONED_NEST"
                if core.chamber_return_clearance:
                    models["chamber-return-clearance"] = "NEW_PROVISIONED_NEST"
                if core.checked_adult_offers:
                    models["checked-adult-offers"] = "NEW_PROVISIONED_NEST"
                if core.connector_lip_yield:
                    models["connector-lip-yield"] = "NEW_PROVISIONED_NEST"
                if core.cross_level_oral_contact:
                    models["cross-level-oral-contact"] = "NEW_PROVISIONED_NEST"
                if core.checked_refill_launch:
                    models["checked-refill-launch"] = "NEW_PROVISIONED_NEST"
                if core.multi_leg_refill:
                    models["multi-leg-refill"] = "NEW_PROVISIONED_NEST"
                if core.checked_wick_route:
                    models["checked-wick-route"] = "NEW_PROVISIONED_NEST"
                if core.refill_continuation:
                    models["refill-continuation"] = "NEW_PROVISIONED_NEST"
                if core.mouth_passage:
                    models["mouth-passage"] = "NEW_PROVISIONED_NEST"
                if core.chamber_traffic:
                    models["chamber-traffic"] = "NEW_PROVISIONED_NEST"
                if core.wick_passage:
                    models["wick-passage"] = "NEW_PROVISIONED_NEST"
                if core.return_approach:
                    models["return-approach"] = "NEW_PROVISIONED_NEST"
                if core.cross_level_yield:
                    models["cross-level-yield"] = "NEW_PROVISIONED_NEST"
                if core.connector_backoff:
                    models["connector-backoff"] = "NEW_PROVISIONED_NEST"
                if core.connector_yield:
                    models["connector-yield"] = "NEW_PROVISIONED_NEST"
                if core.wick_facing:
                    models["wick-facing-recovery"] = "NEW_PROVISIONED_NEST"
                if core.wick_intake:
                    models["wick-intake-priority"] = "NEW_PROVISIONED_NEST"
                if core.wall_refill:
                    models["wall-refill-departure"] = "NEW_PROVISIONED_NEST"
                if core.liquid_berth:
                    models["liquid-berth"] = "NEW_PROVISIONED_NEST"
                if core.chamber_arrival:
                    models["chamber-arrival"] = "NEW_PROVISIONED_NEST"
                if core.surface_traffic:
                    models["surface-traffic"] = "NEW_PROVISIONED_NEST"
                if core.refill_handoff:
                    models["refill-handoff"] = "NEW_PROVISIONED_NEST"
                if core.exit_attachment:
                    models["exit-attachment"] = "NEW_PROVISIONED_NEST"
                if core.founder_route:
                    models["founder-route"] = "NEW_PROVISIONED_NEST"
                if core.trip_load:
                    models["trip-load"] = "NEW_PROVISIONED_NEST"
                if core.source_refill:
                    models["source-refill"] = "NEW_PROVISIONED_NEST"
                if core.local_solicitation:
                    models["local-solicitation"] = "NEW_PROVISIONED_NEST"
                if core.body_orientation:
                    models["body-orientation"] = "NEW_PROVISIONED_NEST"
                if core.chamber_handoff:
                    models["chamber-handoff"] = "NEW_PROVISIONED_NEST"
                if core.yielding_return:
                    models["yielding-return"] = "NEW_PROVISIONED_NEST"
                if core.sustained_contact:
                    models["sustained-contact"] = "NEW_PROVISIONED_NEST"
                if core.worked_exit:
                    models["worked-exit"] = "NEW_PROVISIONED_NEST"
                if core.local_crop_return:
                    models["local-crop-return"] = "NEW_PROVISIONED_NEST"
                if core.work_face_search:
                    models["work-face"] = "NEW_PROVISIONED_NEST"
                if core.responsive_meal:
                    models["responsive-meal"] = "NEW_PROVISIONED_NEST"
                if core.first_meal:
                    for trial in ("local-departure", "meal-rendezvous", "first-meal"):
                        models[trial] = "NEW_PROVISIONED_NEST"
                if core.checked_offer:
                    models["checked-offer"] = "NEW_PROVISIONED_NEST"
                if core.mouth_range:
                    models["mouth-range"] = "NEW_PROVISIONED_NEST"
                if core.chamber_return:
                    models["chamber-return"] = "NEW_PROVISIONED_NEST"
                if core.crop_exchange:
                    models["crop-exchange"] = "NEW_PROVISIONED_NEST"
                if core.social_crop:
                    models["social-crop"] = "NEW_PROVISIONED_NEST"
                model = data.get("model", "protected" if core.protected_nest else "anatomical" if core.anatomical else "reference")
                protected = model in ("protected", "local-dig", "callow", "social-crop", "crop-exchange", "chamber-return", "mouth-range", "checked-offer", "local-departure", "meal-rendezvous", "first-meal", "responsive-meal", "work-face", "local-crop-return", "worked-exit", "sustained-contact", "yielding-return", "chamber-handoff", "body-orientation", "local-solicitation", "source-refill", "trip-load", "founder-route", "exit-attachment", "familiar-site-detour", "rate-limited-uptake", "reachable-refill", "foraging-supply", "foraging-access", "foraging-flank", "chamber-floor-return", "refill-handoff", "surface-traffic", "chamber-arrival", "liquid-berth", "wall-refill-departure", "wick-intake-priority", "floor-berth-delivery", "stable-chamber-floor", "complete-oral-offer", "sensed-wick-demand", "blocked-surface-retreat", "return-lane-yield", "wick-lane-yield", "wick-facing-recovery", "connector-yield", "connector-backoff", "cross-level-yield", "return-approach", "wick-passage", "chamber-traffic", "mouth-passage", "refill-continuation", "idle-excavation-yield", "opposed-connector-yield", "depot-alignment", "checked-wick-route", "multi-leg-refill", "checked-refill-launch", "cross-level-oral-contact", "connector-lip-yield", "surface-conflict-yield", "supported-return-yield", "checked-adult-offers", "chamber-return-clearance", "checked-refill-climb", "payable-blocked-return", "checked-surface-food", "inbound-backtrack", "horizontal-lip-yield", "loaded-entrance-yield", "entrance-queue-clearance", "cross-level-sugar", "loaded-pickup-stance", "contact-pickup-stance", "surface-food-return", "wick-approach-prefix", "paid-return-yield", "blocked-departure-drink")
                seed = data.get("seed", 3 if protected else 2)
                require(type(seed) is int and 1 <= seed <= 2147483647, "Enter a valid software seed")
                default_supply = "extended" if protected else "finite"
                if protected and model != "local-dig" and core.nearby_feeder:
                    default_supply = "nearby"
                supply = data.get("supply", default_supply)
                require(isinstance(model, str) and model in models, "Build the updated Core to start this nest model.")
                variable = protected or model in ("variable", "feeding", "budget", "sustained")
                require(supply in ("finite", "absent") or (variable and supply == "extended") or
                        (core.nearby_feeder and protected and supply=="nearby"),
                        "Unknown supply setting")
                temperature, humidity, half_life = 250, 80, 1955
                exposure = ""
                wick = data.get("wick", "wet-wick" if protected else "small-wick")
                require(wick == "small-wick" or
                        (wick == "wet-wick" and core.sustained_nest and (protected or model in ("feeding", "budget", "sustained"))) or
                        (wick == "nursery-wick" and core.callow_hydration and model == "protected"),
                        "Unsupported founding water setting")
                if variable:
                    temperature, humidity, half_life = (data.get("temperature", 250), data.get("humidity", 80),
                                                        data.get("trail_half_life", 1955))
                    require(type(temperature) is int and temperature in HABITAT_TEMPERATURES and
                            type(humidity) is int and humidity in HABITAT_HUMIDITIES and
                            type(half_life) is int and half_life in (60, 1955), "Unsupported trail climate")
                    air, substrate = data.get("air", "sheltered"), data.get("substrate", "mineral")
                    require(air in ("sheltered", "ventilated") and substrate in ("mineral", "porous"),
                            "Unsupported trail exposure")
                    exposure = f" {air} {substrate}"
                    if model != "variable":
                        exposure += f" {model}"
                    if wick != "small-wick":
                        exposure += f" {wick}"
                command = (f"{models[model]} {randbits(63) or 1} {seed} {temperature} {humidity} "
                           f"plugged {half_life} reachable {supply}{exposure}")
                self.install(core.call(command), running=True)
            elif resource == "observatory":
                preset = data.get("preset")
                require(isinstance(preset, str) and preset in OBSERVATORY_PRESETS, "Unknown observatory preset")
                entrance, supply = OBSERVATORY_PRESETS[preset]
                core = self.core()
                require(core.observatory, "Build the updated Core to start a live observatory.")
                command = f"NEW_OBSERVATORY {randbits(63) or 1} 2 250 80 {entrance} 1955 reference {supply}"
                self.install(core.call(command), running=True)
            elif resource == "habitat":
                temperature, humidity = data.get("temperature"), data.get("humidity")
                require(type(temperature) is int and temperature in HABITAT_TEMPERATURES and
                        type(humidity) is int and humidity in HABITAT_HUMIDITIES,
                        "Choose a supported founding temperature and humidity")
                sealed, trail = data.get("soil_plug", False), data.get("trail_half_life", 1955)
                seed = data.get("seed", 2)
                require(type(sealed) is bool and type(trail) is int and trail in (60, 1955),
                        "Choose a supported entrance and trail setting")
                require(type(seed) is int and 1 <= seed <= 2**31 - 1, "Choose a whole number between 1 and 2147483647 for the world seed")
                core = self.core()
                require(core.founding_habitat, "Build the updated Core to start a founding habitat.")
                access = "plugged" if sealed else "open"
                self.install(core.call(f"NEW_HABITAT {randbits(63) or 1} {seed} {temperature} {humidity} {access} {trail}"), running=True)
            elif resource == "nursery":
                treatment = data.get("treatment")
                if treatment is None:
                    traffic = data.get("traffic", True)
                    require(type(traffic) is bool, "Unknown nursery traffic setting")
                    treatment = "traffic" if traffic else "reference"
                require(isinstance(treatment, str) and treatment in NURSERY_TREATMENTS, "Unknown nursery treatment")
                core = self.core()
                require(core.nursery and (treatment != "provisioned" or core.provisioned_nursery),
                        "Build the native Core to open the nursery experiment.")
                require(not treatment.startswith("ecology") or core.local_ecology,
                        "Build the updated native Core to open the ecology experiment.")
                self.install(core.call(f"NEW_NURSERY {randbits(63) or 1} 17 {NURSERY_TREATMENTS[treatment]}"), running=True)
            elif resource == "new":
                timing = data.get("timing", "standard")
                require(isinstance(timing, str) and timing in NEW_COLONY_TIMINGS, "Unknown worker timing")
                activity = data.get("local_nest_activity", False)
                require(type(activity) is bool, "Unknown local nest activity setting")
                dynamics=data.get("nest_dynamics",False)
                require(type(dynamics) is bool, "Unknown nest dynamics setting")
                require(not dynamics or self.core().worker_motor, "Build the R0-r1 Core to start this experiment.")
                command = "NEW_MOTOR" if dynamics else "NEW_NEST" if activity else "NEW"
                self.install(self.core().call(f"{command} {randbits(63) or 1} 1{NEW_COLONY_TIMINGS[timing]}"), running=True)
            elif resource == "load":
                self.load(data.get("name"), data.get("mode", "archive"))
            elif resource == "folder":
                self.saves.mkdir(parents=True, exist_ok=True)
                open_folder(self.saves)
            else:
                require(self.frame is not None, "Create or load a colony first")
                if resource == "save":
                    mode = data.get("mode", "archive")
                    self.save(data.get("name"), data.get("overwrite") is True, mode)
                elif resource == "seek":
                    if "targets" in data:
                        require("target" not in data and data.get("occurrence", "next") == "next",
                                "Choose either one event or a group of next events.")
                        self.start_group_seek(data["targets"])
                    else:
                        self.start_seek(data.get("target"), data.get("occurrence", "first"))
                elif resource == "clock":
                    rate, running = data.get("rate", self.rate), data.get("running", self.running)
                    require(type(rate) is int and rate in RATES and type(running) is bool, "Invalid live clock settings")
                    if self.seeking():
                        self.stop_seek("cancelled")
                    else:
                        self.advance()
                    self.running = data.get("running", self.running)
                    self.rate = data.get("rate", self.rate)
                    if self.running:
                        self.fast_forward = None
                    self.error = None
                    self.reanchor()
                else:
                    raise ValueError("Unknown live command")
            return self.status()
