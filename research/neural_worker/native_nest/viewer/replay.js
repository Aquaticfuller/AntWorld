"use strict";

import { lowerIndex, positionAt, recordedWalk } from "./recorded-motion.mjs";

const node = (id) => document.getElementById(id);
const DAY_MS = 86400000;
const MAX_TRACE_BYTES = 16 * 1024 * 1024;
const PAGE_SIZE = 45;
const arms = [];
const recordings = new Map();
const english = {
  title: "Nest replay", subtitle: "Follow hydration, larval feeding and recorded movement on a shared clock.",
  open: "Open recording", recording: "Recording", loading: "Loading recordings…",
  unavailable: "No recording is available here. Open a trace JSON file, or start the local server from the repository.",
  invalid: "This file is not a supported native renewal replay.", projection: "View", section: "Depth view",
  plan: "Top view", worker: "Worker", queen: "Queen", brood: "Brood", dead: "Dead", water: "Water source", food: "Nutrient source",
  play: "Play timeline", pause: "Pause", previous: "Jump to previous event", next: "Jump to next event", speed: "Speed", begin: "Recording starts",
  movement: "Recorded movement", following: "Followed ant", ant: "Ant",
  watchWalk: "Watch the worker walk", replayWalk: "Replay the walk", pauseWalk: "Pause the walk", resumeWalk: "Resume the walk",
  returnEvent: "Return to selected event", walkHelp: "The outlined ant is the one you are following. Watch a recorded walk with the camera held still.",
  noWalk: "This ant has no timed walk in this recording.",
  segments: "recorded segments", beforeSelected: "before the selected event", capturedDuration: "recorded time",
  walkReady: "Ready at the recorded start", separateWalk: "Separate from the selected event",
  walking: "Playing", walkStopped: "Paused", walkComplete: "At the recorded endpoint", slowMotion: "slow motion",
  scale: "Scale", focusView: "Follow ant", fullView: "Full map", highlight: "Jump to",
  firstFeed: "First larval meal", firstWick: "First wick payment", firstOwnWick: "First own-thirst intake", firstUptake: "First body uptake",
  cycle: "Hydration and care", cycleFirst: "First recovery uptake", cycleFeed: "Feeding after recovery", cycleSecond: "Second recovery uptake",
  events: "Events", eventTip: "Event buttons jump to recorded times. Use Watch the worker walk to see movement unfold.", filter: "Filter", noEvents: "No recorded events match this filter.",
  more: "Show more", spatialNote: "The map is a 2D projection. Ant symbols are schematic. It shows the last known position between observations and animates only timed movements recorded by the Core.",
  report: "Study report and receipts", bodyWater: "Body water", cropWater: "Crop water", recoveries: "Water intakes", broodPayments: "Larval transfers",
  native: "Native", rule: "Same-interface Rule", east: "East shaft", north: "North shaft", all: "All events", intake: "Water intake", ownIntake: "Intake during own thirst", mixedIntake: "Water in food intake", uptake: "Body uptake",
  transfer: "Nutrition transfer", larvalMeal: "Larval feeding", failure: "Failures", life: "Life stages", other: "Other events", surface: "Surface", slice: "Measured voids",
  carbs: "carbs", protein: "protein", waterMass: "water", otherMass: "other material",
  positions: "Recorded positions", frame: "Recorded frame", physics: "Physics", seed: "Seed", focus: "Focal worker", selected: "Selected",
  adult: "Adult", larva: "Larva", egg: "Egg", pupa: "Pupa", absent: "Not yet in a recorded frame", samples: "recorded events",
  chineseLanguage: "ZH", omitted: "events omitted from replay",
  steeringView: "Watch the short-step steering comparison",
  relay63: "Crop-only return", relay69: "Depot and larval payments", "relay-choice": "A drinking decision",
  "relay-brood": "Choice of exchange or brood care",
  relayNote: "The totals follow the focal worker. Crop intake, depot credit and mouth-to-mouth payment are separate transactions.",
  relayPairNote: "The two panels start from the same saved decision. Each selects its displayed first response, then follows the native policy.",
  relayNoLarvae: "The lifecycle record contains no live larvae in this window.",
  relayChoiceJump: "First recorded choice", relayFoodJump: "First collection", relayCropJump: "First crop intake",
  relayQueenJump: "First queen payment", relayChoiceHeading: "Latest focal-worker choice", relayWaiting: "No earlier decision in this recording",
  relayPickup: "Collected", relayDepot: "Delivered to depot", relayQueen: "Paid to queen", relayLarvae: "Paid to larvae",
  relayLegal: "Options", relayDeficit: "Water deficit fraction", relayPayable: "Payable larvae", relayReady: "Ready at contact",
  relayOmittedCare: "care or task records omitted", relayOmittedChoices: "later decision records omitted",
  relayCollection: "Food collected", relayCargo: "Crop intake", relayDeposit: "Depot delivery", relayCare: "Care and contact",
  relayObservation: "Recorded care", relayStage: "Stage change", relayBirth: "Birth", relayNutrients: "Nutrients absorbed",
  relayProgram: "Behavior program", intentPaused: "Paused", intentRest: "Rest", intentForage: "Forage",
  intentExchange: "Exchange", intentExcavate: "Excavate",
  intentBrood: "Care for brood", intentDrink: "Drink", intentEat: "Eat",
  intentSearchWater: "Scout for water", priorityWater: "Own hydration first",
  waterStudyNote: "Both lanes start at the same saved decision. The right lane may take one legal scouting step and reassess. Compare a source debit and body uptake separately.",
  "water-nursery-onset": "Nursery · first water scout", "water-eclosion-onset": "Eclosion area · repeated backtracking",
  "water-eclosion-contact": "Eclosion area · existing wick approach",
  "water-directional-nursery-onset": "Nursery · directional water probe",
  "water-directional-eclosion-onset": "Eclosion area · directional water probe",
  careScout: "Local repositioning", careDepot: "Supply approach", autonomyReviewed: "Autonomy review",
  careApproach: "Approach brood", careFeeding: "Feed brood", careContact: "Contact nestmate",
  careApproachNestmate: "Approach nestmate", careTransfer: "Transfer nutrients",
  observedOpportunity: "opportunity", observedSelected: "selected", observedStarted: "started",
  observedCompleted: "completed", observedInterrupted: "interrupted",
  "switch-pair": "Switching nutrition tasks", "switch-early": "Early larval meals", "switch-late": "Later own-water recovery",
  reviewExcerptStart: "Age since eclosion at excerpt start", provisionReview: "Focal worker's last recorded options",
  firstThirstReview: "First decision while thirsty", nextThirstReview: "Next decision while thirsty",
  onlyResponse: "Only legal response", reviewDeficit: "Own water deficit", reviewHeld: "Care review held by",
  reviewTransit: "current journey", reviewOwnership: "action or cargo ownership", reviewUpkeep: "immediate physiological needs",
  reviewTraffic: "handling or traffic", reviewCommitment: "existing local commitment", reviewClear: "Free to review alternatives",
  reviewBroodUnknown: "Brood not examined at this request", reviewBroodSeen: "Visible unlocked larvae",
  reviewWick: "Wick in mouth reach", reviewWickStep: "Local route toward wick", reviewNoWick: "No immediate wick action recorded",
  reviewCrop: "Crop at this request", reviewOmitted: "other decision contexts omitted by the recording limit",
};
const intents = ["intentRest", "intentForage", "intentExchange", "intentExcavate", "intentBrood", "intentDrink", "intentEat", "intentSearchWater"];
const programs = ["intentPaused", "intentRest", "intentBrood", "intentForage", "intentExcavate"];
const observations = {2: "careApproach", 7: "careFeeding", 8: "careContact", 12: "careTransfer", 19: "careScout", 20: "careDepot", 21: "careApproachNestmate"};
const phases = ["observedOpportunity", "observedSelected", "observedStarted", "observedCompleted", "observedInterrupted"];
const reviewBlocks = ["reviewTransit", "reviewOwnership", "reviewUpkeep", "reviewTraffic", "reviewCommitment"];
let labels = english;
let language = "en";
let chinese = null;
let replay = null;
let position = 0;
let playing = false;
let animation = 0;
let lastPaint = 0;
let lastTime = 0;
let projection = "plan";
let mapScale = "focus";
let visibleEvents = [];
let activeEvent = null;
let displayed = PAGE_SIZE;
let walk = null;
let watchedArm = null;

function t(key) { return labels[key] || english[key] || key; }
function timeCode(ms, precise = false) {
  const clock = Math.max(0, Math.floor(ms));
  const days = Math.floor(clock / DAY_MS);
  const hours = Math.floor(clock / 3600000) % 24;
  const minutes = Math.floor(clock / 60000) % 60;
  const seconds = Math.floor(clock / 1000) % 60;
  const pad = (value) => String(value).padStart(2, "0");
  return `${days}d ${pad(hours)}:${pad(minutes)}:${pad(seconds)}${precise ? `.${String(clock % 1000).padStart(3, "0")}` : ""}`;
}
function point(positionM) {
  if (!Array.isArray(positionM) || positionM.length !== 3 || !positionM.every((part) => Number.isFinite(part) && Math.abs(part) <= 10000)) return null;
  return positionM;
}
function normalized(value, name) {
  if (value?.schema !== "antworld.native-renewal.replay.v1" || !Number.isSafeInteger(value.begin_ms) ||
      !Number.isSafeInteger(value.end_ms) || value.begin_ms >= value.end_ms || !value.arms || value.worker == null ||
      (value.resources && !Array.isArray(value.resources)) || (value.geometry?.voids && !Array.isArray(value.geometry.voids))) {
    throw new Error(t("invalid"));
  }
  let eventCount = 0;
  const entries = Object.entries(value.arms);
  if (!entries.length || entries.length > 4) throw new Error(t("invalid"));
  const safeTime = (item) => Number.isSafeInteger(item?.time_ms) && item.time_ms >= value.begin_ms && item.time_ms <= value.end_ms;
  const ordered = (items) => items.slice().sort((a, b) => a.time_ms - b.time_ms || Number(a.id || 0) - Number(b.id || 0));
  const studyArms = entries.map(([key, arm]) => {
    if (!Array.isArray(arm.frames) || !arm.frames.length || !arm.frames.every((row) => safeTime(row) && Array.isArray(row.ants)) ||
        !Array.isArray(arm.events) || !arm.events.every(safeTime)) throw new Error(t("invalid"));
    const frames = ordered(arm.frames);
    const events = arm.events.slice();
    const eventIds = new Set(events.map((event) => String(event.id)));
    const motionByActor = new Map();
    for (const motion of arm.motions || []) {
      if (motion.fact_id == null || !Number.isSafeInteger(motion.start_ms) || !Number.isSafeInteger(motion.end_ms) ||
          motion.start_ms < value.begin_ms || motion.end_ms > value.end_ms || motion.start_ms > motion.end_ms ||
          !point(motion.from_m) || !point(motion.to_m)) continue;
      const id = String(motion.actor);
      if (!motionByActor.has(id)) motionByActor.set(id, []);
      motionByActor.get(id).push(motion);
      if (motion.end_ms >= value.begin_ms && motion.end_ms <= value.end_ms && !eventIds.has(String(motion.fact_id))) {
        events.push({id: motion.fact_id, actor: motion.actor, kind: "Moved", time_ms: motion.end_ms, position_m: motion.to_m});
      }
    }
    for (const motions of motionByActor.values()) motions.sort((a, b) => a.start_ms - b.start_ms);
    const indexedEvents = ordered(events).map((item) => ({...item, arm: key, uid: eventCount++}));
    const decisions = Array.isArray(arm.decisions) ? ordered(arm.decisions.filter(safeTime)) : [];
    const audit = value.provisionAudit?.[key];
    const reviews = audit?.requests ?? decisions.flatMap(row => row.provision_review || []);
    const reviewCount = Array.isArray(audit?.request_counts) ? audit.request_counts.reduce((a, b) => a + Number(b), 0) : 0;
    return {key, label: arm.label || key, waterPolicy: arm.water_policy, frames, events: indexedEvents, motionByActor, omitted: arm.omitted_events,
      firstIntent: arm.first_intent, decisions, reviews: Array.isArray(reviews) ? ordered(reviews.filter(safeTime)) : [],
      omittedReviews: Math.max(0, reviewCount - (reviews?.length ?? 0)), omittedCare: arm.omitted_care ?? 0, omittedChoices: arm.omitted_decisions ?? 0};
  });
  return {...value, name, studyArms, events: ordered(studyArms.flatMap((arm) => arm.events))};
}
function kind(event) {
  if (["Moved", "WorkerMovement", "MovementCommitted"].includes(event.kind)) return "movement";
  if (["WorkerWaterIngested", "FoundressWaterIngested", "WaterIntake"].includes(event.kind) ||
      (event.kind === "CargoIngested" && event.mass_ug?.[2] > 0)) return "intake";
  if (["WaterUptake", "WaterAbsorbed"].includes(event.kind) ||
      (["FoundingBoundaryUptake", "PhysiologyUpdated"].includes(event.kind) && event.mass_ug?.[2] > 0)) return "uptake";
  if (["NutritionTransferred", "FoundingRation", "LarvalTransfer", "BroodFed"].includes(event.kind)) return "transfer";
  if (replay?.relay && ["FoodCollected", "CargoIngested", "FoodDelivered"].includes(event.kind)) return "relayCollection";
  if (["CareObservation", "BehaviorChanged"].includes(event.kind)) return "relayCare";
  if (["AntDied", "ActionRejected", "Failure"].includes(event.kind)) return "failure";
  if (["Born", "AntBorn", "StageChanged", "Hatched"].includes(event.kind)) return "life";
  return "other";
}
function eventLabel(event) {
  if (event.kind === "AntDied") return t("dead");
  if (replay?.relay) {
    const label = {FoodCollected: "relayCollection", CargoIngested: "relayCargo", FoodDelivered: "relayDeposit",
      StageChanged: "relayStage", AntBorn: "relayBirth", NutrientsAbsorbed: "relayNutrients", AutonomyReviewed: "autonomyReviewed"}[event.kind];
    if (label) return event.stage ? `${t(label)} · ${t(event.stage.toLowerCase())}` : t(label);
    if (event.kind === "CareObservation")
      return `${t(observations[event.act] || "relayObservation")} · ${t(phases[event.phase] || "relayObservation")}`;
    if (event.kind === "BehaviorChanged" && programs[event.behavior])
      return `${t("relayProgram")} · ${t(programs[event.behavior])}`;
  }
  const group = kind(event);
  if (group === "intake" && event.own_deficit_ug > 0) return t("ownIntake");
  if (group === "intake" && event.kind === "CargoIngested" && event.mass_ug.some((mass, index) => index !== 2 && mass > 0)) return t("mixedIntake");
  if (group === "transfer" && isLarvalTransfer(event)) return t("larvalMeal");
  return group === "other" || group === "life" ? (event.label || event.kind) : t(group);
}
function isLarvalTransfer(event) {
  return ["LarvalTransfer", "BroodFed"].includes(event.kind) ||
    (kind(event) === "transfer" && String(event.related_stage).toLowerCase() === "larva");
}
function eventDose(event) {
  const group = kind(event);
  const amount = ["intake", "uptake"].includes(group) && event.kind !== "CargoIngested"
    ? event.mass_ug?.[2] ?? event.dose_ug : event.dose_ug;
  const parts = (group === "transfer" || replay?.relay && group === "relayCollection") && Array.isArray(event.mass_ug)
    ? ["carbs", "protein", "waterMass", "otherMass"].flatMap((name, index) =>
      event.mass_ug[index] > 0 ? [`${event.mass_ug[index]} µg ${t(name)}`] : []) : [];
  return parts.length ? parts.join(" + ") : Number.isFinite(amount) && amount > 0 ? `${amount} µg` : "";
}
function armLabel(arm) {
  if (arm.waterPolicy === "priority") return t("priorityWater");
  return intents[arm.firstIntent] ? t(intents[arm.firstIntent]) : english[arm.key] ? t(arm.key) : arm.label;
}
function applyLanguage(selected) {
  labels = selected === "zh-CN" && chinese ? {...english, ...chinese} : english;
  language = labels === english ? "en" : "zh-CN";
  document.documentElement.lang = language;
  document.title = `AntWorld · ${t("title")}`;
  node("lang").textContent = language === "en" && chinese ? chinese.chineseLanguage : "EN";
  node("lang").setAttribute("aria-label", language === "en" ? "Switch to Simplified Chinese" : "Switch to English");
  node("lang").lang = language === "en" ? "zh-CN" : "en";
  node("lang").disabled = !chinese;
  document.querySelectorAll("[data-text]").forEach((element) => { element.textContent = t(element.dataset.text); });
  setOptions();
  if (replay) {
    const previous = node("filter").value;
    setFilters(previous);
    describe();
    paint(true);
  }
}
function setOptions() {
  const select = node("scenario");
  const current = select.value;
  select.replaceChildren();
  for (const [name, data] of recordings) {
    const title = [t(name === "cycle" || data.relay && english[name] ? name : data.layout || name),
      data.seed == null ? "" : `${t("seed")} ${data.seed}`].filter(Boolean).join(" · ");
    select.add(new Option(name === "local" ? data.name : title, name));
  }
  select.disabled = recordings.size === 0;
  if (recordings.has(current)) select.value = current;
}
function setFilters(current = "all") {
  const select = node("filter");
  const groups = new Set(replay.events.map(kind));
  select.replaceChildren(new Option(t("all"), "all"));
  for (const group of ["intake", "uptake", "transfer", "relayCollection", "relayCare", "failure", "life", "movement", "other"]) {
    if (groups.has(group)) select.add(new Option(t(group), group));
  }
  select.value = groups.has(current) ? current : "all";
  renderEvents();
}
function describe() {
  const fields = [`${t("physics")} ${replay.physics ?? "—"}`, `${t("focus")} #${replay.worker}`];
  if (replay.seed != null) fields.splice(1, 0, `${t("seed")} ${replay.seed}`);
  if (replay.layout) fields.push(t(replay.layout));
  if (Number.isSafeInteger(replay.eclosion_ms))
    fields.push(`${t("reviewExcerptStart")} ${timeCode(replay.begin_ms - replay.eclosion_ms)}`);
  if (replay.world) fields.push(replay.world);
  node("case-details").textContent = fields.join(" · ");
  for (const entry of arms) {
    entry.title.textContent = armLabel(entry.data);
    const slice = replay.geometry?.slice_y_m;
    entry.mapBadge.textContent = projection === "plan" && replay.geometry?.voids?.length
      ? `${t("slice")}${Number.isFinite(slice) ? ` · y ${Number((slice * 1000).toFixed(2))} mm` : ""}` : t("positions");
  }
  const wick = node("jump-wick");
  wick.textContent = t(replay.events.some((event) => event.kind === "WorkerWaterIngested" && event.own_deficit_ug > 0) ? "firstOwnWick" : "firstWick");
  const note = node("relay-note");
  note.hidden = !replay.relay;
  note.textContent = t(replay.water_search_study ? "waterStudyNote" : replay.paired_decision ? "relayPairNote" : "relayNote");
  if (replay.peak_live_larvae && Object.values(replay.peak_live_larvae).every(value => value === 0))
    note.textContent += ` ${t("relayNoLarvae")}`;
  const group = replay.water_search_study ? ["local-water-search", "LOCAL_WATER_SEARCH_RESULTS"] :
    replay.provisionAudit || replay.switch_category ? ["nutrition-switch", "NUTRITION_SWITCH_RESULTS"] :
    replay.relay ? ["nutrition-relay", "NUTRITION_RELAY_RESULTS"] : ["native-renewal", "RENEWAL_CONTINUATION_RESULTS"];
  node("replay-report").href =
    `https://github.com/Aquaticfuller/AntWorld/blob/codex/neural-worker-${group[0]}/research/neural_worker/native_nest/${group[1]}.md`;
}
function open(data) {
  pause();
  replay = data;
  walk = null;
  watchedArm = data.studyArms[0].key;
  position = replay.begin_ms;
  activeEvent = null;
  displayed = PAGE_SIZE;
  projection = document.querySelector('[name="projection"]:checked').value;
  mapScale = document.querySelector('[name="scale"]:checked').value;
  node("status").hidden = true;
  node("workspace").hidden = false;
  node("time").max = replay.end_ms - replay.begin_ms;
  node("span").textContent = timeCode(replay.end_ms - replay.begin_ms);
  node("arms").replaceChildren();
  arms.length = 0;
  for (const dataArm of replay.studyArms) {
    const card = node("arm-template").content.firstElementChild.cloneNode(true);
    card.dataset.arm = dataArm.key;
    const entry = {
      data: dataArm, card, selected: String(replay.worker), hits: [], map: card.querySelector("canvas"),
      title: card.querySelector("h2"), mapBadge: card.querySelector(".map-badge"), sample: card.querySelector(".arm-sample"),
      identity: card.querySelector(".identity"), body: card.querySelector(".body-water"), crop: card.querySelector(".crop-water"),
      intakes: card.querySelector(".recovery-count"), provisions: card.querySelector(".brood-count"),
    };
    card.querySelector(".relay-readout").hidden = !replay.relay;
    card.querySelector(".provision-review").hidden = !dataArm.reviews.length;
    if (dataArm.reviews.length) entry.review = Object.fromEntries(["response", "context", "blocks", "omissions"]
      .map(name => [name, card.querySelector(`.provision-${name}`)]));
    if (replay.relay) {
      entry.relay = Object.fromEntries(["choice", "local", "omissions", "collected", "delivered", "queen", "larvae"]
        .map(name => [name, card.querySelector(`.relay-${name}`)]));
      entry.queenIds = new Set(dataArm.frames.flatMap(frame => frame.ants.filter(ant => ant.caste === "Queen").map(ant => ant.id)));
    }
    entry.map.addEventListener("click", (event) => {
      const bounds = entry.map.getBoundingClientRect();
      const ranked = entry.hits.map((hit) => ({...hit, distance: Math.hypot(hit.x - event.clientX + bounds.left, hit.y - event.clientY + bounds.top)}));
      ranked.sort((a, b) => a.distance - b.distance);
      if (ranked[0]?.distance < 14) {
        pause();
        walk = null;
        watchedArm = entry.data.key;
        entry.selected = ranked[0].id;
      }
      paint(true);
    });
    node("arms").append(card);
    arms.push(entry);
  }
  applyLanguage(language);
  const cycleFact = (key) => replay.events.find((event) => event.arm === "native" && event.id === replay.cycle_facts?.[key]);
  const relayFact = predicate => replay.relay && replay.events.find(event => event.arm === "native" &&
    event.actor === replay.worker && predicate(event));
  const presets = [
    ["jump-feed", replay.events.find(isLarvalTransfer)],
    ["jump-wick", replay.events.find((event) => event.kind === "WorkerWaterIngested" && event.own_deficit_ug > 0) ||
      replay.events.find((event) => event.kind === "WorkerWaterIngested")],
    ["jump-uptake", replay.events.find((event) => kind(event) === "uptake")],
    ["jump-cycle-first", cycleFact("firstRecovery")],
    ["jump-cycle-feed", cycleFact("feedAfterRecovery")],
    ["jump-cycle-second", cycleFact("secondRecovery")],
    ["jump-relay-food", relayFact(event => event.kind === "FoodCollected")],
    ["jump-relay-crop", relayFact(event => event.kind === "CargoIngested")],
    ["jump-relay-queen", relayFact(event => event.kind === "NutritionTransferred" && arms[0]?.queenIds?.has(event.related))],
  ];
  for (const [id, event] of presets) {
    node(id).hidden = !event;
    node(id).onclick = event ? () => { setFilters(kind(event)); jump(event); } : null;
  }
  const seekRequest = (request) => {
    pause();
    walk = null;
    activeEvent = null;
    node("events").querySelector('[aria-current="true"]')?.removeAttribute("aria-current");
    position = request.time_ms;
    for (const entry of arms) entry.selected = String(replay.worker);
    paint(true);
  };
  const firstChoice = replay.relay && replay.studyArms[0].decisions[0];
  node("jump-relay-choice").hidden = !firstChoice;
  node("jump-relay-choice").onclick = firstChoice ? () => seekRequest(firstChoice) : null;
  const thirstReviews = replay.studyArms[0].reviews.filter(row => row.own_deficit_ug > 0);
  node("jump-first-thirst-review").hidden = !thirstReviews.length;
  node("jump-next-thirst-review").hidden = thirstReviews.length < 2;
  node("jump-first-thirst-review").onclick = () => seekRequest(thirstReviews[0]);
  node("jump-next-thirst-review").onclick = () => {
    const request = thirstReviews.find(row => row.time_ms > position);
    if (request) seekRequest(request);
  };
  node("highlights").hidden = !firstChoice && !thirstReviews.length && presets.every(([, event]) => !event);
  const ticks = node("ticks");
  ticks.replaceChildren();
  const seen = new Set();
  for (const event of replay.events) {
    const group = kind(event);
    if (group === "other" || group === "movement") continue;
    const percent = 100 * (event.time_ms - replay.begin_ms) / (replay.end_ms - replay.begin_ms);
    const key = `${group}:${Math.round(percent * 2)}`;
    if (seen.has(key)) continue;
    seen.add(key);
    const tick = document.createElement("i");
    tick.className = `tick ${group === "transfer" ? "brood" : group}`;
    tick.style.left = `${percent}%`;
    ticks.append(tick);
  }
}
function renderEvents() {
  const filter = node("filter").value;
  visibleEvents = replay.events.filter((event) => filter === "all" || kind(event) === filter);
  const list = node("events");
  list.replaceChildren();
  for (const event of visibleEvents.slice(0, displayed)) {
    const li = document.createElement("li");
    const button = document.createElement("button");
    button.type = "button";
    button.dataset.event = String(event.uid);
    if (activeEvent === event.uid) button.setAttribute("aria-current", "true");
    const text = document.createElement("span");
    text.className = "event-label";
    text.textContent = eventLabel(event);
    const time = document.createElement("span");
    time.className = "event-time";
    time.textContent = timeCode(event.time_ms - replay.begin_ms, true);
    time.title = `${event.time_ms} ms`;
    const arm = document.createElement("span");
    arm.className = "event-arm";
    arm.textContent = armLabel(replay.studyArms.find((candidate) => candidate.key === event.arm));
    const meta = document.createElement("span");
    meta.className = "event-meta";
    const participants = `${event.actor == null ? "" : `#${event.actor}`}${event.related ? ` → #${event.related}` : ""}`;
    meta.textContent = [participants, eventDose(event), event.id == null ? "" : `#${event.id}`].filter(Boolean).join(" · ");
    button.append(time, arm, text, meta);
    button.addEventListener("click", () => jump(event));
    li.append(button);
    list.append(li);
  }
  node("empty").hidden = visibleEvents.length !== 0;
  node("more").hidden = visibleEvents.length <= displayed;
  node("event-count").textContent = `${visibleEvents.length} ${t("samples")}`;
}
function jump(event) {
  pause();
  walk = null;
  activeEvent = event.uid;
  position = event.time_ms;
  const entry = arms.find((candidate) => candidate.data.key === event.arm);
  if (event.actor && frameAt(entry.data, position)?.ants.some((ant) => String(ant.id) === String(event.actor))) {
    entry.selected = String(event.actor);
    watchedArm = entry.data.key;
  }
  if (visibleEvents.indexOf(event) >= displayed) {
    displayed = visibleEvents.indexOf(event) + 1;
    renderEvents();
  }
  const list = node("events");
  list.querySelector('[aria-current="true"]')?.removeAttribute("aria-current");
  const active = list.querySelector(`[data-event="${event.uid}"]`);
  if (active) {
    active.setAttribute("aria-current", "true");
    if (active.offsetTop < list.scrollTop || active.offsetTop + active.offsetHeight > list.scrollTop + list.clientHeight)
      list.scrollTop = active.offsetTop - list.offsetTop - list.clientHeight / 3;
  }
  paint(true);
}
function moveEvent(direction) {
  const current = visibleEvents.findIndex((item) => item.uid === activeEvent && item.time_ms === position);
  if (current >= 0) {
    const event = visibleEvents[current + direction];
    if (event) jump(event);
    return;
  }
  const candidates = direction > 0 ? visibleEvents : visibleEvents.slice().reverse();
  const next = candidates.find((item) => direction * (item.time_ms - position) > 0);
  if (next) jump(next);
}
function frameAt(arm, clock) { return arm.frames[lowerIndex(arm.frames, clock)]; }
function stageOf(ant) { return String(ant.stage || "").toLowerCase(); }
function individualName(ant, id) {
  const caste = String(ant?.caste || "").toLowerCase();
  const stage = ant ? stageOf(ant) : "";
  const role = ["egg", "larva", "pupa"].includes(stage) ? stage : ["worker", "queen"].includes(caste) ? caste : "ant";
  return `${t(role)} #${id}`;
}
function armPosition(arm, ant, frameTime, clock) {
  const recorded = point(ant.position_m);
  return stageOf(ant) === "dead" ? recorded : positionAt(arm.motionByActor.get(String(ant.id)), recorded, frameTime, clock);
}
function drawAnt(g, x, y, ant, direction, axis, followed) {
  const stage = stageOf(ant);
  const queen = String(ant.caste || "").toLowerCase() === "queen";
  const adult = stage === "adult";
  const size = queen ? 1.33 : 1;
  const radius = adult ? 9 * size : 3.2;
  const color = stage === "dead" ? "#ad8884" : queen ? "#e7b5d9" : adult ? "#a8e9c3" : "#efd5a0";
  g.save();
  g.translate(x, y);
  if (followed) {
    g.fillStyle = "#12251ed4";
    g.strokeStyle = "#f3fff3";
    g.lineWidth = 1.5;
    g.beginPath();
    g.arc(0, 0, radius + 4, 0, 2 * Math.PI);
    g.fill();
    g.stroke();
  }
  g.fillStyle = color;
  g.strokeStyle = color;
  if (adult) {
    const heading = point(direction) || point(ant.forward);
    if (heading) g.rotate(Math.atan2(heading[axis] * (axis === 1 ? -1 : 1), heading[0]));
    g.scale(size, size);
    g.lineWidth = 1;
    g.lineCap = "round";
    g.beginPath();
    for (const side of [-1, 1]) {
      for (const [root, foot] of [[-2, -7], [0, -2], [2, 4]]) {
        g.moveTo(root, 0);
        g.lineTo(foot + 1, side * 3.0);
        g.lineTo(foot, side * 5.4);
      }
      g.moveTo(5.7, side * .8);
      g.lineTo(7.9, side * 3.4);
      g.lineTo(10, side * 2.7);
    }
    g.stroke();
    g.beginPath();
    for (const [part, depth, width] of [[-5.9, 3.6, 2.8], [0, 2.35, 1.75], [4.2, 2.3, 2.1]]) {
      g.moveTo(part + depth, 0);
      g.ellipse(part, 0, depth, width, 0, 0, 2 * Math.PI);
    }
    g.fill();
  } else if (stage === "dead") {
    g.lineWidth = 1.6;
    g.beginPath(); g.moveTo(-2.8, -2.8); g.lineTo(2.8, 2.8); g.moveTo(-2.8, 2.8); g.lineTo(2.8, -2.8); g.stroke();
  } else {
    g.beginPath(); g.ellipse(0, 0, radius, 1.8, -.32, 0, 2 * Math.PI); g.fill();
  }
  g.restore();
  return radius;
}
function drawWalk(g, view, clip) {
  g.save();
  g.lineWidth = 2;
  g.lineCap = "round";
  for (const step of clip.steps) {
    const from = view.map(step.from_m);
    const to = view.map(step.to_m);
    g.setLineDash([3, 4]);
    g.strokeStyle = "#e9b96e";
    g.beginPath(); g.moveTo(...from); g.lineTo(...to); g.stroke();
    if (position <= step.start_ms) continue;
    const progress = Math.min(1, (position - step.start_ms) / (step.end_ms - step.start_ms));
    g.setLineDash([]);
    g.strokeStyle = "#a1e5ba";
    g.beginPath();
    g.moveTo(...from);
    g.lineTo(from[0] + (to[0] - from[0]) * progress, from[1] + (to[1] - from[1]) * progress);
    g.stroke();
  }
  g.restore();
}
function coordinates(points, rect, axis, focus, extent) {
  if (focus) {
    const scale = Math.min(Math.max(1, rect.width - 80) / Math.max(.014, (extent?.[0] ?? 0) + .004),
      Math.max(1, rect.height - 50) / Math.max(.010, (extent?.[axis] ?? 0) + .004));
    return {scale, map: (pointM) => [rect.width / 2 + (pointM[0] - focus[0]) * scale,
      rect.height / 2 + (pointM[axis] - focus[axis]) * scale * (axis === 1 ? -1 : 1)]};
  }
  let left = -.010;
  let right = .010;
  let upper = axis === 1 ? -.007 : -.010;
  let lower = .010;
  for (const positionM of points) {
    left = Math.min(left, positionM[0]); right = Math.max(right, positionM[0]);
    upper = Math.min(upper, positionM[axis]); lower = Math.max(lower, positionM[axis]);
  }
  const padding = {x: 44, y: 40};
  const sx = Math.max(1, (rect.width - 2 * padding.x)) / (right - left);
  const sy = Math.max(1, (rect.height - 2 * padding.y)) / (lower - upper);
  const scale = Math.min(sx, sy);
  const cx = (left + right) / 2;
  const cy = (upper + lower) / 2;
  return {scale, map: (pointM) => [rect.width / 2 + (pointM[0] - cx) * scale,
    rect.height / 2 + (pointM[axis] - cy) * scale * (axis === 1 ? -1 : 1)]};
}
function bounds(axis) {
  const points = (replay.resources || []).map((resource) => point(resource.position_m)).filter(Boolean);
  for (const arm of replay.studyArms) for (const frame of arm.frames) for (const ant of frame.ants) {
    const where = point(ant.position_m);
    if (where) points.push(where);
  }
  if (axis === 2) for (const box of replay.geometry?.voids || []) {
    const ends = [point(box.min_m), point(box.max_m)].filter(Boolean);
    points.push(...ends);
  }
  return points;
}
let lastBounds = {replay: null, axis: 0, points: []};
function draw(entry, frame) {
  const map = entry.map;
  const rect = map.getBoundingClientRect();
  const pixelRatio = Math.min(2, window.devicePixelRatio || 1);
  const width = Math.max(1, Math.round(rect.width * pixelRatio));
  const height = Math.max(1, Math.round(rect.height * pixelRatio));
  if (width !== map.width || height !== map.height) { map.width = width; map.height = height; }
  const g = map.getContext("2d");
  if (!g) return;
  g.setTransform(pixelRatio, 0, 0, pixelRatio, 0, 0);
  const axis = projection === "plan" ? 2 : 1;
  if (lastBounds.replay !== replay || lastBounds.axis !== axis) lastBounds = {replay, axis, points: bounds(axis)};
  const selectedEvent = activeEvent == null ? null : replay.events.find((event) => event.uid === activeEvent);
  const liveEvent = selectedEvent?.arm === entry.data.key && selectedEvent.time_ms === position ? selectedEvent : null;
  const target = (frame?.ants || []).find((ant) => String(ant.id) === entry.selected);
  const frameTime = frame?.time_ms ?? replay.begin_ms;
  const recordedEventLocation = target && String(liveEvent?.actor) === String(target.id) ? point(liveEvent.position_m) : null;
  const focus = mapScale === "focus" ? walk?.center || recordedEventLocation ||
    (target && armPosition(entry.data, target, frameTime, position)) : null;
  const view = coordinates(lastBounds.points, rect, axis, focus, walk?.span);
  const [axisLeft, surface] = view.map([0, 0, 0]);
  g.fillStyle = "#172520";
  g.fillRect(0, 0, rect.width, rect.height);
  if (axis === 1) {
    g.fillStyle = "#27362d";
    g.fillRect(0, 0, rect.width, Math.max(0, surface));
  }
  const grid = Math.max(8, stepSize(view.scale));
  g.strokeStyle = "#30423a";
  g.lineWidth = 1;
  g.beginPath();
  for (let x = axisLeft % grid; x < rect.width; x += grid) { g.moveTo(x, 0); g.lineTo(x, rect.height); }
  for (let y = surface % grid; y < rect.height; y += grid) { g.moveTo(0, y); g.lineTo(rect.width, y); }
  g.stroke();
  if (axis === 2 && replay.geometry?.voids?.length) {
    g.fillStyle = "#3b5546";
    for (const box of replay.geometry.voids) {
      if (!point(box.min_m) || !point(box.max_m)) continue;
      const [x, y] = view.map(box.min_m);
      const [endX, endY] = view.map(box.max_m);
      g.fillRect(x, y, endX - x + .5, endY - y + .5);
    }
  }
  if (axis === 1 && surface > 14 && surface < rect.height - 8) {
    g.strokeStyle = "#80a189";
    g.setLineDash([4, 5]);
    g.beginPath(); g.moveTo(0, surface + .5); g.lineTo(rect.width, surface + .5); g.stroke(); g.setLineDash([]);
    g.fillStyle = "#c0d1be";
    g.font = "11px system-ui";
    g.fillText(t("surface"), rect.width - g.measureText(t("surface")).width - 13, surface - 5);
  }
  for (const supply of replay.resources || []) {
    const where = point(supply.position_m);
    if (!where) continue;
    const [x, y] = view.map(where);
    g.fillStyle = /water|wick/i.test(supply.kind || "") ? "#77c9f4" : "#f4b55c";
    g.beginPath(); g.moveTo(x, y - 5); g.lineTo(x + 5, y); g.lineTo(x, y + 5); g.lineTo(x - 5, y); g.closePath(); g.fill();
  }
  const arm = entry.data;
  if (walk?.arm === arm.key) drawWalk(g, view, walk);
  entry.hits = [];
  let followed;
  for (const ant of frame?.ants || []) {
    const id = String(ant.id);
    const focal = id === entry.selected;
    const where = (focal && recordedEventLocation) || armPosition(arm, ant, frameTime, position);
    if (!where) continue;
    const [x, y] = view.map(where);
    if (focal) followed = {x, y, ant, id};
    else drawAnt(g, x, y, ant, null, axis, false);
    entry.hits.push({x, y, id});
  }
  if (followed) {
    const {x, y, ant, id} = followed;
    const step = walk?.arm === arm.key && walk.actor === id ? walk.steps[lowerIndex(walk.steps, position, "start_ms")] : null;
    const heading = step?.to_m.map((part, index) => part - step.from_m[index]);
    const radius = drawAnt(g, x, y, ant, heading, axis, true);
    const label = individualName(ant, id);
    g.fillStyle = "#f3fff3";
    g.font = "600 12px system-ui";
    const labelWidth = g.measureText(label).width;
    g.fillText(label, x + radius + 7 + labelWidth < rect.width - 8 ? x + radius + 7 : x - radius - 7 - labelWidth, y - 7);
  }
  const eventPoint = point(liveEvent?.position_m);
  if (eventPoint) {
    const [x, y] = view.map(eventPoint);
    g.strokeStyle = kind(liveEvent) === "failure" ? "#ec957d" : "#deeb9d";
    g.beginPath(); g.arc(x, y, 11, 0, 2 * Math.PI); g.stroke();
    const recipient = entry.hits.find((item) => item.id === String(liveEvent.related));
    if (recipient && isLarvalTransfer(liveEvent)) {
      g.strokeStyle = "#f9df93";
      g.beginPath(); g.arc(recipient.x, recipient.y, 7, 0, 2 * Math.PI); g.stroke();
      g.fillStyle = "#f9df93";
      g.font = "600 11px system-ui";
      g.fillText(`#${recipient.id}`, recipient.x + 9, recipient.y + 11);
    }
  }
  g.strokeStyle = "#daeadb";
  g.lineWidth = 1.6;
  g.beginPath(); g.moveTo(14, rect.height - 15); g.lineTo(14 + grid, rect.height - 15); g.stroke();
  g.fillStyle = "#d4e5d5";
  g.font = "11px system-ui";
  g.fillText(`${Math.round(grid / view.scale * 1000)} mm`, 14, rect.height - 20);
}
function stepSize(scale) {
  const meters = [.001, .002, .005, .01, .02].find((part) => part * scale >= 21) || .05;
  return meters * scale;
}
function formatMass(value) { return Number.isFinite(value) ? `${value} µg` : "—"; }
function paintProvisionReview(entry) {
  const review = entry.data.reviews[lowerIndex(entry.data.reviews, position)];
  const fields = entry.review;
  fields.omissions.hidden = !(entry.data.omittedReviews > 0);
  if (!fields.omissions.hidden) fields.omissions.textContent = `${entry.data.omittedReviews} ${t("reviewOmitted")}`;
  if (!review) {
    fields.response.textContent = t("relayWaiting");
    fields.context.textContent = "";
    fields.blocks.textContent = "";
    return;
  }
  const options = intents.filter((_, index) => review.legal & (1 << index)).map(t);
  fields.response.textContent = `${t("focus")} #${replay.worker} · ${t(intents[review.selected])} · ${timeCode(review.time_ms - replay.begin_ms, true)} · #${review.scheduled}`;
  fields.context.textContent = [
    `${t(options.length === 1 ? "onlyResponse" : "relayLegal")} ${options.join(", ")}`,
    `${t("bodyWater")} ${formatMass(review.body_water_ug)}`,
    `${t("reviewDeficit")} ${formatMass(review.own_deficit_ug)}`,
    t(review.wick_contact ? "reviewWick" : review.wick_approach ? "reviewWickStep" : "reviewNoWick"),
    `${t("reviewCrop")} ${formatMass(review.crop_ug?.[0])} ${t("carbs")} / ${formatMass(review.crop_ug?.[1])} ${t("protein")}`,
  ].join(" · ");
  const holds = reviewBlocks.filter((_, index) => review.blocked & (1 << index)).map(t);
  const brood = review.brood_examined
    ? `${t("reviewBroodSeen")} ${review.visible_unlocked_brood} · ${t("relayPayable")} ${review.payable_brood}` : t("reviewBroodUnknown");
  fields.blocks.textContent = `${holds.length ? `${t("reviewHeld")} ${holds.join(", ")}` : t("reviewClear")} · ${brood}`;
}
function paintRelay(entry) {
  const data = entry.data;
  const choice = data.decisions[lowerIndex(data.decisions, position)];
  const fields = entry.relay;
  fields.omissions.textContent = [[data.omittedCare, "relayOmittedCare"], [data.omittedChoices, "relayOmittedChoices"]]
    .filter(([count]) => count > 0).map(([count, key]) => `${count} ${t(key)}`).join(" · ");
  fields.choice.textContent = choice ? `${t(intents[choice.selected])} · ${timeCode(choice.time_ms-replay.begin_ms, true)}` : t("relayWaiting");
  const legal = mask => intents.filter((_, i) => mask & (1 << i)).map(t).join(", ");
  fields.local.textContent = choice ? [
    `${t("relayLegal")} ${legal(choice.legal)}`,
    `${t("relayDeficit")} ${(100*choice.own_water_deficit_fraction).toFixed(2)}%`,
    `${t("relayPayable")} ${choice.payable_brood}`,
    ...(choice.contact_ready ? [`${t("relayReady")} ${legal(choice.contact_ready)}`] : []),
  ].join(" · ") : "";
  const facts = data.events.filter(event => event.time_ms <= position && event.actor === replay.worker && event.dose_ug);
  const sum = predicate => formatMass(facts.filter(predicate).reduce((value,event) => value+event.dose_ug,0));
  fields.collected.textContent = sum(event => event.kind === "FoodCollected");
  fields.delivered.textContent = sum(event => event.kind === "FoodDelivered");
  fields.queen.textContent = sum(event => event.kind === "NutritionTransferred" && entry.queenIds.has(event.related));
  fields.larvae.textContent = sum(isLarvalTransfer);
}
function watchTarget() { return arms.find((entry) => entry.data.key === watchedArm) || arms[0]; }
function watchedEvent(entry) {
  return activeEvent == null ? null : entry.data.events.find((item) =>
    item.uid === activeEvent && item.time_ms === position && String(item.actor) === entry.selected);
}
function describeWalk() {
  const entry = watchTarget();
  const ant = frameAt(entry.data, position)?.ants.find((item) => String(item.id) === entry.selected);
  const button = node("watch-walk");
  const timed = entry.data.motionByActor.get(entry.selected)?.some((step) => step.end_ms > step.start_ms);
  button.disabled = !timed;
  button.textContent = t(!walk ? "watchWalk" : playing ? "pauseWalk" : position >= walk.end ? "replayWalk" : "resumeWalk");
  node("return-event").hidden = !walk?.returnEvent;
  let status = `${armLabel(entry.data)} · ${individualName(ant, entry.selected)}`;
  if (!timed) status += ` · ${t("noWalk")}`;
  const event = walk?.returnEvent || watchedEvent(entry);
  if (event) {
    const related = isLarvalTransfer(event) && event.related ? ` #${event.related}` : "";
    const dose = eventDose(event);
    status += ` · ${eventLabel(event)}${related}${dose ? ` · ${dose}` : ""}`;
  }
  if (walk) {
    const phase = playing ? "walking" : position >= walk.end ? "walkComplete" : position === walk.start ? "walkReady" : "walkStopped";
    status += ` · ${walk.steps.length} ${t("segments")} · ${(walk.distance * 1000).toFixed(2)} mm` +
      ` · ${((walk.end - walk.start) / 1000).toFixed(3)} s ${t("capturedDuration")} · 1/${walk.slowdown}× ${t("slowMotion")} · ${t(phase)}`;
    const lead = walk.returnEvent?.time_ms - walk.end;
    if (lead > 0 && lead <= 5000) status += ` · ${(lead / 1000).toFixed(3)} s ${t("beforeSelected")}`;
    else if (walk.returnEvent && lead !== 0) status += ` · ${t("separateWalk")}`;
  }
  const output = node("walk-status");
  if (output.textContent !== status) output.textContent = status;
}
function paint(force = false) {
  if (!replay) return;
  const now = performance.now();
  if (!force && now - lastPaint < (walk ? 15 : 35)) return;
  lastPaint = now;
  const offset = Math.round(position - replay.begin_ms);
  node("time").value = offset;
  node("clock").textContent = timeCode(offset, Boolean(walk));
  node("play").textContent = t(playing && !walk ? "pause" : "play");
  node("play").setAttribute("aria-pressed", String(playing && !walk));
  node("jump-next-thirst-review").disabled = !replay.studyArms[0].reviews.some(row => row.own_deficit_ug > 0 && row.time_ms > position);
  describeWalk();
  for (const entry of arms) {
    const frame = frameAt(entry.data, position);
    const ant = frame?.ants.find((item) => String(item.id) === entry.selected);
    entry.identity.textContent = individualName(ant, entry.selected);
    const omitted = entry.data.omitted > 0 ? ` · ${entry.data.omitted} ${t("omitted")}` : "";
    entry.sample.textContent = frame ? `${t("frame")} ${timeCode(frame.time_ms - replay.begin_ms)}${ant ? ` · ${t(stageOf(ant))}` : ""}${omitted}` : t("absent");
    const focal = entry.selected === String(replay.worker);
    entry.body.textContent = formatMass(ant?.hydration_ug ?? ant?.body_water_ug ?? (focal ? frame?.worker_water_ug : null));
    entry.crop.textContent = formatMass(ant?.crop_ug?.[2] ?? (focal ? frame?.worker_crop_water_ug : null));
    const recorded = entry.data.events.filter((event) => event.time_ms <= position && String(event.actor) === entry.selected);
    entry.intakes.textContent = recorded.filter((event) => kind(event) === "intake").length;
    entry.provisions.textContent = recorded.filter(isLarvalTransfer).length;
    if (entry.relay) paintRelay(entry);
    if (entry.review) paintProvisionReview(entry);
    draw(entry, frame);
  }
}
function loop(now) {
  if (!playing) return;
  const limit = walk?.end ?? replay.end_ms;
  const rate = walk ? 1 / walk.slowdown : Number(node("speed").value);
  if (lastTime) position = Math.min(limit, position + (now - lastTime) * rate);
  lastTime = now;
  if (position >= limit) { pause(); paint(true); return; }
  paint();
  animation = requestAnimationFrame(loop);
}
function pause() {
  playing = false;
  cancelAnimationFrame(animation);
  lastTime = 0;
}

node("scenario").addEventListener("change", (event) => open(recordings.get(event.target.value)));
node("trace").addEventListener("change", async (event) => {
  const file = event.target.files[0];
  if (!file) return;
  try {
    if (file.size > MAX_TRACE_BYTES) throw new Error(t("invalid"));
    const data = normalized(JSON.parse(await file.text()), file.name);
    recordings.set("local", data);
    setOptions();
    node("scenario").value = "local";
    open(data);
  } catch {
    node("status").hidden = false;
    node("status").textContent = t("invalid");
  } finally { event.target.value = ""; }
});
node("lang").addEventListener("click", () => applyLanguage(language === "en" ? "zh-CN" : "en"));
document.querySelectorAll('[name="projection"]').forEach((input) => input.addEventListener("change", () => {
  if (!replay) return;
  projection = input.value; describe(); paint(true);
}));
document.querySelectorAll('[name="scale"]').forEach((input) => input.addEventListener("change", () => {
  mapScale = input.value;
  paint(true);
}));
node("time").addEventListener("input", () => {
  pause(); walk = null; activeEvent = null; position = replay.begin_ms + Number(node("time").value);
  node("events").querySelector('[aria-current="true"]')?.removeAttribute("aria-current"); paint(true);
});
node("previous").addEventListener("click", () => moveEvent(-1));
node("next").addEventListener("click", () => moveEvent(1));
node("watch-walk").addEventListener("click", () => {
  if (walk && playing) { pause(); paint(true); return; }
  pause();
  if (!walk) {
    const entry = watchTarget();
    const event = watchedEvent(entry);
    const clip = recordedWalk(entry.data.motionByActor.get(entry.selected), position,
      event && kind(event) === "movement" ? event.id : null, Boolean(event));
    if (!clip) return;
    walk = {...clip, arm: entry.data.key, actor: entry.selected, returnEvent: event};
    position = walk.start;
  } else if (position >= walk.end) {
    position = walk.start;
  }
  playing = true;
  animation = requestAnimationFrame(loop);
  paint(true);
});
node("return-event").addEventListener("click", () => { if (walk?.returnEvent) jump(walk.returnEvent); });
node("play").addEventListener("click", () => {
  if (playing && !walk) pause();
  else {
    pause();
    walk = null;
    if (position >= replay.end_ms) position = replay.begin_ms;
    activeEvent = null;
    node("events").querySelector('[aria-current="true"]')?.removeAttribute("aria-current");
    playing = true;
    animation = requestAnimationFrame(loop);
  }
  paint(true);
});
node("filter").addEventListener("change", () => { displayed = PAGE_SIZE; renderEvents(); });
node("more").addEventListener("click", () => { displayed += PAGE_SIZE; renderEvents(); });
window.addEventListener("resize", () => paint(true));

async function jsonFile(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  if (path.endsWith(".gz")) return new Response(response.body.pipeThrough(new DecompressionStream("gzip"))).json();
  return response.json();
}
async function boot() {
  const bundled = [["east", "east.json"], ["north", "north.json"], ["cycle", "cycle.json"],
    ["relay63", "relay-63.json.gz"], ["relay69", "relay-69.json.gz"], ["relay-choice", "relay-choice.json.gz"],
    ["relay-brood", "relay-brood.json.gz"], ["switch-pair", "switch-pair.json.gz"],
    ["switch-early", "switch-early.json.gz"], ["switch-late", "switch-late.json.gz"],
    ["water-nursery-onset", "water-nursery-onset.json.gz"], ["water-eclosion-onset", "water-eclosion-onset.json.gz"],
    ["water-eclosion-contact", "water-eclosion-contact.json.gz"],
    ["water-directional-nursery-onset", "water-directional-nursery-onset.json.gz"],
    ["water-directional-eclosion-onset", "water-directional-eclosion-onset.json.gz"]];
  const [locale, overlay, ...results] = await Promise.allSettled([jsonFile("zh-CN.json"), jsonFile("cycle-review.json"),
    ...bundled.map(([, path]) => jsonFile(path))]);
  if (locale.status === "fulfilled") chinese = locale.value;
  for (const [i, [name]] of bundled.entries()) {
    const result = results[i];
    if (result.status !== "fulfilled") continue;
    const review = overlay.value;
    if (name === "cycle" && review?.schema === "antworld.native-worker-nutrition-switch.v1" &&
        review.world === result.value.world && review.begin_ms === result.value.begin_ms && review.end_ms === result.value.end_ms) {
      result.value.provisionAudit = review.audit;
    }
    try { recordings.set(name, normalized(result.value, name)); } catch { /* Leave invalid bundled cases out of the selector. */ }
  }
  applyLanguage(chinese ? "zh-CN" : "en");
  const query = new URLSearchParams(location.search);
  const requested = query.get("case");
  const selection = recordings.has(requested) ? requested : recordings.has("cycle") ? "cycle" : recordings.keys().next().value;
  if (selection) {
    node("scenario").value = selection;
    open(recordings.get(selection));
    const fact = query.get("event");
    const arm = query.get("arm");
    const match = fact && replay.events.find((event) => String(event.id) === fact && (!arm || event.arm === arm));
    if (match) {
      setFilters(kind(match));
      jump(match);
    }
  } else {
    node("status").dataset.text = "unavailable";
    node("status").textContent = t("unavailable");
  }
}
boot();
