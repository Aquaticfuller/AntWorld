"""Gate, fit and assess the native worker renewal policy on frozen compact cuts."""

import argparse
from hashlib import sha256
import json
from math import comb, isfinite, sqrt
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic

from op0 import DAY
from op0.codec import CASTES, STAGES, checkpoint, require
from op0.live import ROOT, core_path
from tools.run_native_worker_nest import digest


PANEL = "antworld.native-worker-renewal.panel.v1"
MANIFEST = "antworld.native-worker-renewal.training.v1"
FREEZE = "antworld.native-worker-renewal.weights.v1"
OPEN_CASES = ("east-open", "north-open")
BARRIER_CASES = ("east-barrier", "north-barrier")
SOCIAL_WICK_CASE = "archived-wick"
PANEL_WINDOW_MS = 26 * DAY
INITIALIZATIONS = (109073, 320713, 814777)
EXPERIENCE_BUDGET = 2048
MAX_EPISODE_EXPERIENCES = 512
FEATURES = 32
ACTIONS = 7
BROOD_CARE = 4
DRINK = 5
CAPTURE_LIMIT = 16 * 1024 * 1024
LEARNING_RATE = 0.03  # ENGINEERING_FIXTURE. Same step as the native policy updater.
WEIGHT_HEADER = b"antworld-native-renewal-mlp-v1 32 12 7\n"


def encoded(value):
    return (json.dumps(value, allow_nan=False, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")


def load_json(path):
    value = json.loads(path.read_bytes())
    require(isinstance(value, dict), "Expected a JSON object")
    return value


def put(path, data):
    with path.open("xb") as stream:
        stream.write(data)


def positive_int(value):
    return type(value) is int and value > 0


def integrity(case, window=PANEL_WINDOW_MS):
    result = case.get("result", {})
    return (case.get("status") == "COMPLETED" and isinstance(result, dict)
            and result.get("contract") == "native-worker-renewal-v1"
            and result.get("echo_exact") is True and result.get("ledgers_checked") is True
            and result.get("world") == case.get("world")
            and str(result.get("worker")) == str(case.get("worker_id"))
            and result.get("begin_ms") == case.get("cut_time_ms")
            and case.get("horizon_ms") == window
            and case.get("warmup_ms", 0) == 0
            and result.get("end_ms") == case.get("cut_time_ms", 0) + case["horizon_ms"]
            and all(isinstance(result.get(arm), dict) for arm in ("native", "rule")))


def linked_decisions(arm):
    choices = {row["scheduled"]: row for row in arm.get("nutrition_choice_examples", [])}

    def owner(witness):
        return witness.get("choice_scheduled") or witness.get("scheduled")

    def chosen(witness, action):
        choice = choices.get(owner(witness))
        return (choice is not None and choice["selected"] == action and choice["legal"].bit_count() > 1
                and choice["legal"] & (1 << action) and choice["time_ms"] <= witness["time_ms"])

    drinks = [receipt for receipt in arm.get("recovery_examples", []) if chosen(receipt, DRINK)]
    feeds = [receipt for receipt in arm.get("brood_examples", []) if chosen(receipt, BROOD_CARE)]
    return {identity for drink in drinks for feed in feeds if drink["reconciled_ms"] < feed["time_ms"]
            for identity in (owner(drink), owner(feed))}


def joint_rewind(result):
    joint = result.get("joint_rewind")
    rewind = joint or result.get("paired_rewind") or {}
    first_key, second_key = ("first", "second") if joint else ("native", "alternate")
    first = rewind.get("first_intent" if joint else "native_intent")
    alternate = rewind.get("second_intent" if joint else "alternate_intent")
    joint_mask = (1 << DRINK) | (1 << BROOD_CARE)
    if {first, alternate} != {BROOD_CARE, DRINK} or (rewind.get("legal", 0) & joint_mask) != joint_mask:
        return None
    hydrate, feed = (rewind[first_key], rewind[second_key]) if first == DRINK else (rewind[second_key], rewind[first_key])
    decision = rewind["scheduled"]

    def paid_by_forced_choice(witnesses):
        return any((row.get("choice_scheduled") or row.get("scheduled")) == decision
                   and rewind["time_ms"] <= row["time_ms"] <= rewind["end_ms"] for row in witnesses)

    if (positive_int(hydrate.get("recoveries")) and paid_by_forced_choice(hydrate.get("recovery_examples", []))
            and positive_int(feed.get("paid_brood")) and paid_by_forced_choice(feed.get("brood_examples", []))):
        return decision
    return None


def training_gate(panel):
    require(panel.get("schema") == PANEL, "Unknown native renewal panel")
    rows = panel.get("cases", [])
    cases = {case["case"]: case for case in rows}
    require(len(cases) == len(rows), "Duplicate native renewal panel case")
    checks = dict(frozen_panel=panel.get("evaluation") == "DEVELOPMENT_PANEL"
                  and set(cases) == {*OPEN_CASES, *BARRIER_CASES, SOCIAL_WICK_CASE},
                  open_integrity=all(integrity(cases.get(name, {})) for name in OPEN_CASES),
                  independent_open_worlds=False, clean_barriers=True, clean_social_wick=False,
                  qualified_worlds=0, completed_worlds=0, independent_choice_lower_bound=0)
    open_worlds, evidence = set(), {}
    open_seeds = set()
    for name in OPEN_CASES:
        case = cases.get(name, {})
        if not integrity(case) or case.get("water") != "open" or case.get("layout") != name.split("-")[0]:
            evidence[name] = dict(status=case.get("status", "MISSING"), qualifying_arms=[])
            continue
        require(isinstance(case.get("world"), str) and positive_int(case.get("seed")), "Missing founded-world identity")
        open_worlds.add(case["world"])
        open_seeds.add(case["seed"])
        arms = case["result"]
        # Count one path per independent founding world, not both paired arms.
        # The scorer already inner-joins actual material facts with native own thirst.
        joint = joint_rewind(arms)
        linked = {name: linked_decisions(arms[name]) for name in ("native", "rule")}
        if joint is not None:
            for choices in linked.values():
                choices.add(joint)
        qualified = [name for name in ("native", "rule") if positive_int(arms[name].get("recoveries"))
                     and arms[name].get("qualifying_brood") is True and positive_int(arms[name].get("paid_brood"))
                     and positive_int(arms[name].get("renewal_choices"))
                     and linked[name]
                     and arms[name].get("recovery_examples") and arms[name].get("brood_examples")]
        choices = max((len(linked[arm]) for arm in qualified), default=0)
        complete = any(arms[arm].get("complete") is True and arms[arm]["recoveries"] >= 2 for arm in qualified)
        evidence[name] = dict(status="COMPLETED", qualifying_arms=qualified, choice_lower_bound=choices, complete=complete,
                              linked_choices={arm: sorted(linked[arm]) for arm in linked},
                              measured={arm: {key: arms[arm].get(key) for key in (
                                  "recoveries", "paid_brood", "qualifying_brood", "thirst_observations",
                                  "renewal_choices", "owned_drink_reviews", "brood_reviews",
                                  "drink_choice_reviews", "brood_choice_reviews")}
                                  for arm in ("native", "rule")})
        checks["qualified_worlds"] += bool(qualified)
        checks["completed_worlds"] += complete
        checks["independent_choice_lower_bound"] += choices

    for name in BARRIER_CASES:
        case = cases.get(name, {})
        source = str(case.get("surface_water_id", ""))
        clean = (integrity(case) and case.get("water") == "barrier" and source.isdecimal() and int(source) > 0
                 and case.get("barrier_no_debit") is True
                 and all(isinstance(case["result"][arm].get("world_water_debits_ug"), dict)
                         and case["result"][arm]["world_water_debits_ug"].get(source, 0) == 0
                         for arm in ("native", "rule")))
        evidence[name] = dict(status=case.get("status", "MISSING"), clean=clean)
        checks["clean_barriers"] &= clean

    checks["independent_open_worlds"] = len(open_worlds) == 2 and len(open_seeds) == 2
    social = cases.get(SOCIAL_WICK_CASE, {})
    checks["clean_social_wick"] = (integrity(social, DAY // 8)
                                   and all(positive_int(social["result"][arm].get("direct_draws"))
                                           and social["result"][arm].get("wick_draws_in_own_need") == 0
                                           and social["result"][arm].get("recoveries") == 0 for arm in ("native", "rule")))
    evidence[SOCIAL_WICK_CASE] = dict(status=social.get("status", "MISSING"), clean=checks["clean_social_wick"])
    gates = (("FROZEN_PANEL_REQUIRED", checks["frozen_panel"]),
             ("OPEN_CASE_INTEGRITY", checks["open_integrity"]),
             ("INDEPENDENT_FOUNDED_WORLDS", checks["independent_open_worlds"]),
             ("BARRIER_CONTROL", checks["clean_barriers"]),
             ("SOCIAL_WICK_CONTROL", checks["clean_social_wick"]),
             ("TWO_QUALIFIED_WORLDS", checks["qualified_worlds"] >= 2),
             ("ONE_FULL_NATIVE_CHAIN", checks["completed_worlds"] >= 1),
             ("FOUR_NATIVE_DECISIONS", checks["independent_choice_lower_bound"] >= 4))
    reasons = [reason for reason, passed in gates if not passed]
    return dict(status="TRAINING_NO_GO" if reasons else "TRAINING_ADMITTED", reasons=reasons, checks=checks,
                cases=evidence)


def load_plan(path, panel_hash, panel, binary_hash):
    plan = load_json(path)
    require(plan["schema"] == MANIFEST and plan["panel_sha256"] == panel_hash
            and plan["worker_sha256"] == binary_hash, "Training manifest, admission panel or binary digest mismatch")
    require(type(plan["episodes_per_initialization"]) is int and 2 <= plan["episodes_per_initialization"] <= 32
            and type(plan["fit_seconds"]) is int and 0 < plan["fit_seconds"] <= 7200
            and type(plan["assessment_seconds"]) is int and 0 < plan["assessment_seconds"] <= 7200,
            "Expected frozen finite rollout and wall-clock budgets")
    require(plan["selected_initialization"] in INITIALIZATIONS, "Select one initialization before assessment")
    require(2 <= len(plan["training"]) <= 16 and 1 <= len(plan["holdout"]) <= 32,
            "Expected multiple training worlds and a prospectively declared holdout")

    developed_families = {case.get("layout") for case in panel["cases"] if case.get("layout")}
    developed_worlds = {case.get("world") for case in panel["cases"]}
    developed_seeds = {case.get("seed") for case in panel["cases"]}
    known_geometry = {case["geometry_sha256"] for case in panel["cases"] if case.get("geometry_sha256")}
    identifiers, snapshots = set(), set()
    for split in ("training", "holdout"):
        case_worlds, case_seeds, case_ancestry = set(), set(), set()
        for case in plan[split]:
            require(all(isinstance(case[key], str) and case[key] for key in ("case", "world", "family", "ancestry")),
                    "Every cut needs a case ID, world, family and ancestry")
            require(case["case"] not in identifiers and case["compact_sha256"] not in snapshots,
                    "Case identity or compact duplicated in the frozen plan")
            identifiers.add(case["case"])
            snapshots.add(case["compact_sha256"])
            require(positive_int(case["worker"]) and positive_int(case["seed"]) and positive_int(case["span_ms"])
                    and case["span_ms"] <= 60 * DAY, "Invalid cut worker, seed or rollout horizon")
            compact = (path.parent / case["compact"]).resolve(strict=True)
            require(compact.is_relative_to(ROOT) and compact.is_file() and compact.stat().st_size <= CAPTURE_LIMIT,
                    "A materialized compact training cut must be a bounded file inside the workspace")
            require(digest(compact) == case["compact_sha256"], "Frozen cut digest changed")
            frame = checkpoint(compact.read_bytes())
            ant = frame["ants"].get(case["worker"], {})
            queen = frame["ants"].get(int(ant.get("mother") or 0), {})
            require(frame["world"] == case["world"] and frame["seed"] == case["seed"] and frame["physics"] == 157
                    and frame["geometry"] and not frame["framed"] and ant and queen
                    and STAGES[ant["stage"]] == "Adult" and CASTES[ant["caste"]] == "Worker"
                    and CASTES[queen["caste"]] == "Queen", "Cut identity or native founding lineage differs from the plan")
            geometry = sha256(encoded(frame["geometry"])).hexdigest()
            require(geometry == case["geometry_sha256"], "Frozen base geometry changed")
            case["begin_ms"] = frame["time_ms"]
            if split == "holdout":
                require(case["family"] not in developed_families and case["world"] not in developed_worlds
                        and case["seed"] not in developed_seeds and geometry not in known_geometry,
                        "Holdout overlaps a declared development world, seed or nest geometry")
                require(case["world"] not in case_worlds and case["seed"] not in case_seeds
                        and case["ancestry"] not in case_ancestry and case["ancestry"] not in training_ancestry,
                        "Holdout observations need independently founded ancestry")
            else:
                developed_families.add(case["family"])
                developed_worlds.add(case["world"])
                developed_seeds.add(case["seed"])
                known_geometry.add(geometry)
            case_worlds.add(case["world"])
            case_seeds.add(case["seed"])
            case_ancestry.add(case["ancestry"])
            case["compact_path"] = compact
        if split == "training":
            require(min(len(case_worlds), len(case_seeds), len(case_ancestry)) >= 2,
                    "Training needs two independently founded worlds")
            training_ancestry = case_ancestry
    return plan


def run(binary, arguments, deadline, *, payload=None, cwd=None):
    remaining = deadline - monotonic()
    if remaining <= 0:
        raise TimeoutError("Frozen experiment wall-clock budget exhausted")
    result = subprocess.run([str(binary), *map(str, arguments)], input=payload, capture_output=True,
                            timeout=min(600, remaining), cwd=cwd)
    if result.returncode:
        raise ValueError(result.stderr.decode("utf-8", errors="replace")[:2048] or f"Native exit {result.returncode}")
    return result.stdout


def weights(data):
    data = data.replace(b"\r\n", b"\n")  # Native Windows stdout is text mode.
    require(data.startswith(WEIGHT_HEADER) and len(data) <= 64 * 1024, "Incorrect native policy weight format")
    return data


def policy_args(case, *extra):
    return (case["compact_path"], case["world"], case["worker"], case["span_ms"], *extra)


def check_cut(case):
    require(digest(case["compact_path"]) == case["compact_sha256"], "Frozen cut changed during the experiment")


def same_run(result, case, contract):
    return (result.get("contract") == contract and result.get("world") == case["world"]
            and result.get("worker") == case["worker"] and result.get("begin_ms") == case["begin_ms"]
            and result.get("end_ms") == case["begin_ms"] + case["span_ms"] and result.get("ledgers_checked") is True)


def returned_policy(output, case):
    result = json.loads(output)
    require(same_run(result, case, "native-renewal-policy-v1") and isinstance(result["result"], dict)
            and isfinite(result["episode_return"]) and isinstance(result["experiences"], list)
            and len(result["experiences"]) <= MAX_EPISODE_EXPERIENCES, "Invalid native policy rollout receipt")
    return result


def experience_input(experiences):
    lines = [str(len(experiences))]
    for sample in experiences:
        mask, action, features, target = (sample[k] for k in ("legal", "action", "features", "return"))
        require(positive_int(mask) and mask < (1 << ACTIONS) and mask.bit_count() > 1
                and type(action) is int and 0 <= action < ACTIONS and mask & (1 << action)
                and len(features) == FEATURES and all(isfinite(value) for value in features) and isfinite(target),
                "Invalid or forced action supplied as native policy experience")
        lines.append(" ".join(map(str, (mask, action, target, *features))))
    return ("\n".join(lines) + "\n").encode("ascii")


def rollout_note(result):
    evidence = result["result"]
    require(type(evidence.get("complete")) is bool and isinstance(evidence.get("state"), str)
            and isinstance(evidence.get("trace"), str), "Missing native completion or authority identity")
    return evidence


def training(binary, plan, target, plan_hash, panel_hash, binary_hash):
    target.mkdir(parents=True)
    deadline = monotonic() + plan["fit_seconds"]
    fixed_episodes = plan["episodes_per_initialization"]
    per_initialization = EXPERIENCE_BUDGET // len(INITIALIZATIONS)
    totals = {}
    with TemporaryDirectory(prefix="native-renewal-fit-", dir=target) as scratch, (target / "fit.jsonl").open("xb") as log:
        scratch = Path(scratch)
        live = scratch / "live.weights"
        for initial in INITIALIZATIONS:
            fitted = weights(run(binary, ("renewal-policy-init", initial), deadline))
            put(target / f"{initial}-initial.weights", fitted)
            samples, updates = 0, 0
            sampled_origins = set()
            middle = None
            reason = "EPISODE_LIMIT"
            for episode in range(fixed_episodes):
                # Reserve the entire native tape bound before launching the next rollout.
                if samples + MAX_EPISODE_EXPERIENCES > per_initialization:
                    reason = "EXPERIENCE_RESERVATION_LIMIT"
                    break
                case = plan["training"][episode % len(plan["training"])]
                check_cut(case)
                seed = int.from_bytes(sha256(f"{initial}/{episode}/{case['case']}".encode()).digest()[:8], "little")
                live.write_bytes(fitted)
                output = returned_policy(run(binary, policy_args(case, "renewal-policy", live, seed), deadline, cwd=scratch), case)
                check_cut(case)
                batch = output["experiences"]
                before = sha256(fitted).hexdigest()
                if batch:
                    sampled_origins.add(case["ancestry"])
                    fitted = weights(run(binary, ("renewal-policy-update", live), deadline,
                                         payload=experience_input(batch), cwd=scratch))
                    updates += sha256(fitted).hexdigest() != before
                samples += len(batch)
                log.write(encoded(dict(initialization=initial, episode=episode + 1, case=case["case"], seed=seed,
                                       experiences=len(batch), episode_return=output["episode_return"], before=before,
                                       after=sha256(fitted).hexdigest(), result=rollout_note(output))))
                log.flush()
                if (episode + 1) * 2 >= fixed_episodes and middle is None:
                    middle = fitted
            if middle is not None:
                put(target / f"{initial}-middle.weights", middle)
            put(target / f"{initial}-final.weights", fitted)
            totals[str(initial)] = dict(experiences=samples, changed_updates=updates, stop_reason=reason,
                                        informative_worlds=len(sampled_origins), midpoint_observed=middle is not None)

    selection = plan["selected_initialization"]
    selected = target / f"{selection}-final.weights"
    successful = all(row["changed_updates"] > 0 and row["informative_worlds"] >= 2 and row["midpoint_observed"]
                     for row in totals.values())
    result = dict(schema=FREEZE, status="TRAINING_FROZEN" if successful else "INSUFFICIENT_TRAINING_SIGNAL",
                  manifest_sha256=plan_hash, panel_sha256=panel_hash, binary_sha256=binary_hash,
                  fit_log_sha256=digest(target / "fit.jsonl"), selected_initialization=selection,
                  selected_sha256=digest(selected), learning_rate=LEARNING_RATE, totals=totals)
    put(target / "freeze.json", encoded(result))
    return result


def wilson_interval(successes, cases):
    if not cases:
        return None
    z = 1.959963984540054
    p = successes / cases
    denominator = 1 + z * z / cases
    center = (p + z * z / (2 * cases)) / denominator
    margin = z * sqrt(p * (1 - p) / cases + z * z / (4 * cases * cases)) / denominator
    return [max(0, center - margin), min(1, center + margin)]


def exact_paired_p(tally):
    discordant = tally["learned_only"] + tally["opponent_only"]
    tail = min(tally["learned_only"], tally["opponent_only"])
    return min(1.0, 2 * sum(comb(discordant, n) for n in range(tail + 1)) / 2**discordant)


def assess(binary, plan, target, plan_hash, panel_hash, binary_hash):
    frozen = load_json(target / "freeze.json")
    selection = plan["selected_initialization"]
    model = target / f"{selection}-final.weights"
    require(frozen["schema"] == FREEZE and frozen["manifest_sha256"] == plan_hash and frozen["panel_sha256"] == panel_hash
            and frozen["binary_sha256"] == binary_hash and frozen["fit_log_sha256"] == digest(target / "fit.jsonl")
            and frozen["selected_initialization"] == selection and frozen["selected_sha256"] == digest(model)
            and frozen["status"] == "TRAINING_FROZEN", "Expected the independently frozen trained artifact")
    deadline = monotonic() + plan["assessment_seconds"]
    counts = dict(native=0, rule=0, learned=0)
    paired_difference = {opponent: dict(learned_only=0, opponent_only=0, tied=0) for opponent in ("native", "rule")}
    paired = 0
    eligible = 0
    eligible_families = set()
    with (target / "assessment.jsonl").open("xb") as log:
        for case in plan["holdout"]:
            row = dict(case=case["case"], seed=case["seed"], family=case["family"], status="COMPLETE")
            try:
                check_cut(case)
                ordinary = json.loads(run(binary, policy_args(case, "renewal"), deadline, cwd=target))
                learned = returned_policy(run(binary, policy_args(case, "renewal-policy", model, "greedy"), deadline, cwd=target), case)
                check_cut(case)
                require(digest(model) == frozen["selected_sha256"] and same_run(ordinary, case, "native-worker-renewal-v1")
                        and ordinary["echo_exact"] is True and not learned["experiences"],
                        "Invalid paired assessment or changed frozen model")
                row.update(native=rollout_note(dict(result=ordinary["native"])),
                           rule=rollout_note(dict(result=ordinary["rule"])), learned=rollout_note(learned))
                row["eligible_from_reference"] = any(actionable(row[arm]) for arm in ("native", "rule"))
                if row["eligible_from_reference"]:
                    eligible += 1
                    eligible_families.add(case["family"])
                for arm in counts:
                    counts[arm] += row[arm]["complete"] is True
                for opponent, tally in paired_difference.items():
                    won = row["learned"]["complete"] and not row[opponent]["complete"]
                    lost = row[opponent]["complete"] and not row["learned"]["complete"]
                    tally["learned_only" if won else "opponent_only" if lost else "tied"] += 1
                paired += 1
            except (ValueError, OSError, KeyError, subprocess.SubprocessError) as error:
                row.update(status="UNAVAILABLE", detail=str(error)[:2048])
            log.write(encoded(row))
            log.flush()
    result = dict(schema="antworld.native-worker-renewal.assessment.v1", frozen_weights_sha256=frozen["selected_sha256"],
                  allocated=len(plan["holdout"]), paired=paired, completions=counts, paired_difference=paired_difference,
                  eligible_paired=eligible, eligible_families=sorted(eligible_families),
                  completion_wilson_95={arm: wilson_interval(count, paired) for arm, count in counts.items()},
                  paired_two_sided_exact_p={arm: exact_paired_p(tally) if paired else None
                                           for arm, tally in paired_difference.items()},
                  assessment_log_sha256=digest(target / "assessment.jsonl"),
                  status="ASSESSMENT_COMPLETED" if paired == len(plan["holdout"]) else "ASSESSMENT_INCOMPLETE",
                  scope="BOUNDED_HELDOUT_PILOT" if eligible >= 8 and len(eligible_families) >= 2 else "EXPLORATORY")
    put(target / "assessment.json", encoded(result))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("gate", "train", "assess"))
    parser.add_argument("panel", type=Path)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--target", type=Path)
    parser.add_argument("--worker", type=Path)
    options = parser.parse_args()
    try:
        panel_path = options.panel.resolve(strict=True)
        panel = load_json(panel_path)
        panel_hash = digest(panel_path)
        result = training_gate(panel) | dict(panel_sha256=panel_hash)
        admitted = result["status"] == "TRAINING_ADMITTED"
        if options.command == "gate" or not admitted:
            print(json.dumps(result, indent=2))
            return int(not admitted)

        require(options.manifest is not None and options.target is not None, "Use a frozen manifest and an explicit artifact target")
        manifest = options.manifest.resolve(strict=True)
        target = options.target.resolve()
        out = (ROOT / "out").resolve()
        require(target.is_relative_to(out) and target != out, "Training artifacts must be in a dedicated directory under out")
        core = core_path()
        binary = (options.worker or core.with_name("antworld_native_worker" + core.suffix)).resolve(strict=True)
        binary_hash = digest(binary)
        require(panel["worker_sha256"] == binary_hash, "Use the native binary that produced the admitted panel")
        manifest_hash = digest(manifest)
        plan = load_plan(manifest, panel_hash, panel, binary_hash)
        task = training if options.command == "train" else assess
        result = task(binary, plan, target, manifest_hash, panel_hash, binary_hash)
        print(json.dumps(result, indent=2))
        return int(result["status"] not in ("TRAINING_FROZEN", "ASSESSMENT_COMPLETED"))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print(json.dumps(dict(status="RUNNER_FAILED", detail=str(error)), indent=2))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
