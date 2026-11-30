"use strict";

const liveView = {state: null, epoch: null, request: 0, timer: null, animation: null, busy: false,
    saves: [], eventsKey: null, actionsKey: null, environmentKey: null, climateKey: null, individualKey: null, shownStop: null,
    groupTargets: []};
const liveMotion = new LiveMotion();
const liveMilestones = {egg: "First egg laid", hatch: "First hatch", worker: "First worker eclosed",
    "brood-moved": "First brood move", "brood-cleaned": "First brood cleaning",
    "queen-meal": "First queen meal from nest stores", "queen-uptake": "First queen carbohydrate uptake",
    "queen-gift": "First transfer from a worker to the queen",
    "wall-delivery": "First food delivery from a wall",
    exit: "First worker leaves the nest", delivery: "First food delivered", excavation: "First excavation",
    water: "First collection from the water source", recruitment: "First worker responds to recruitment",
    patrol: "First entrance patrol", "entrance-contact": "First entrance antennal contact",
    death: "First death", "egg-death": "First egg death", "larva-death": "First larval death",
    "pupa-death": "First pupal death", "worker-death": "First worker death", "queen-death": "First queen death",
    "energy-death": "First death from energy depletion", "dehydration-death": "First death from dehydration"};
const liveEventNames = Object.fromEntries(Array.from(document.querySelectorAll("#live-target option"),
    option => [option.value, option.textContent]));
const LIVE_GROUP_KEY = "antworld.op0.event-group";
const followMilestones = new Set(["exit", "delivery", "excavation", "water", "recruitment", "patrol", "entrance-contact",
    "queen-meal", "queen-uptake", "queen-gift", "wall-delivery"]);
const liveActionColors = {"Ingest food": "#efd49a", Trophallaxis: "#b0e3cf", "Brood care": "#e1bdd9",
    "Entrance antennal contact": "#b9d6f5"};
const liveStopLabels = {
    seeking: "Fast-forwarding to {event}…",
    reached: "Reached {event} at {time}. Resume at 1×.",
    already: "{event} already happened at {time}.",
    exhausted: "The colony has no future activity that can reach {event}.",
    cancelled: "Fast-forward cancelled."
};

function duration(ms) {
    if (ms == null) return tr("Not recorded");
    return day(Math.floor(ms / DAY) * DAY) + " · " + clockTime(ms).slice(0, 8);
}

function sealedOptions() {
    const model = $("sealed-model").value;
    const protectedModel = ["protected", "local-dig", "callow", "social-crop", "crop-exchange", "chamber-return", "mouth-range", "checked-offer", "local-departure", "meal-rendezvous", "first-meal", "responsive-meal", "work-face", "local-crop-return", "worked-exit", "sustained-contact", "yielding-return", "chamber-handoff", "body-orientation", "local-solicitation", "source-refill", "trip-load", "founder-route", "exit-attachment", "familiar-site-detour", "rate-limited-uptake", "reachable-refill", "foraging-supply", "foraging-access", "foraging-flank", "chamber-floor-return", "refill-handoff", "surface-traffic", "chamber-arrival", "liquid-berth", "wall-refill-departure", "wick-intake-priority", "floor-berth-delivery", "stable-chamber-floor", "complete-oral-offer", "sensed-wick-demand", "blocked-surface-retreat", "return-lane-yield", "wick-lane-yield", "wick-facing-recovery", "connector-yield", "connector-backoff", "cross-level-yield", "return-approach", "wick-passage", "chamber-traffic", "mouth-passage", "refill-continuation", "idle-excavation-yield", "opposed-connector-yield", "depot-alignment", "checked-wick-route", "multi-leg-refill", "checked-refill-launch", "cross-level-oral-contact", "connector-lip-yield", "surface-conflict-yield", "supported-return-yield", "checked-adult-offers", "chamber-return-clearance", "checked-refill-climb", "payable-blocked-return", "checked-surface-food", "inbound-backtrack", "horizontal-lip-yield", "loaded-entrance-yield", "entrance-queue-clearance", "cross-level-sugar", "loaded-pickup-stance", "contact-pickup-stance", "surface-food-return", "wick-approach-prefix", "paid-return-yield", "blocked-departure-drink"].includes(model);
    const active = protectedModel || ["variable", "feeding", "budget", "sustained"].includes(model);
    for (const element of document.querySelectorAll("[data-variable-nest]")) element.hidden = !active;
    const wick = liveView.state?.sustained_nest_available && (protectedModel || ["feeding", "budget", "sustained"].includes(model));
    for (const element of document.querySelectorAll("[data-live-wick]")) element.hidden = !wick;
    $("sealed-wick").disabled = !wick;
    const nurseryWick = $("sealed-wick").querySelector('[value="nursery-wick"]');
    nurseryWick.hidden = nurseryWick.disabled = !(liveView.state?.callow_available && model === "protected");
    if (nurseryWick.disabled && $("sealed-wick").value === "nursery-wick") $("sealed-wick").value = "wet-wick";
    const supply = $("sealed-supply");
    const extended = supply.querySelector('[value="extended"]');
    extended.hidden = extended.disabled = !active;
    const nearby = supply.querySelector('[value="nearby"]');
    nearby.hidden = nearby.disabled = !(liveView.state?.nearby_feeder_available && protectedModel);
    if (nearby.disabled && supply.value === "nearby") supply.value = active ? "extended" : "finite";
    if (!active && supply.value === "extended") supply.value = "finite";
}

function liveControls() {
    updatePresets();
    const s = liveView.state;
    const active = s?.world_id != null;
    document.body.classList.toggle("live-mode", app.live);
    document.body.classList.toggle("sealed-nest", Boolean(app.live && s?.habitat?.sealed_chamber));
    document.body.classList.toggle("anatomical-nest", Boolean(app.live && s?.habitat?.anatomical));
    document.body.classList.toggle("observatory-active", Boolean(app.live && s?.habitat && s.observatory_available));
    const stop = s?.fast_forward, seeking = stop?.state === "seeking";
    put("live-clock", active ? duration(s.time_ms) : "00:00:00");
    const label = active ? (s.running ? "Simulation running" : "Simulation paused") : "No active colony";
    const follow = active && app.follow && app.selected ? " · " + tr("Following ant #{id}", {id: app.selected}) : "";
    put("live-status", tr(label) + (s?.dirty ? " · " + tr("Unsaved progress") : "") +
        (s?.history_floor ? " · " + tr("Recent history only") : "") + follow);
    put("live-pause", tr(seeking ? "Cancel fast-forward" : (s?.running ? "Pause" : "Resume")));
    $("live-rate").value = String(s?.rate || 1);
    $("colony-timing").disabled = $("nest-activity").disabled = $("nest-dynamics").disabled =
        $("new-colony").disabled = liveView.busy || !s?.core_available;
    $("new-habitat").disabled = $("habitat-temperature").disabled = $("habitat-humidity").disabled =
        $("habitat-trails").disabled = $("habitat-plug").disabled = $("habitat-seed").disabled =
        liveView.busy || !s?.habitat_available;
    $("open-nursery").disabled = $("nursery-treatment").disabled = liveView.busy || !s?.nursery_available;
    $("new-single-nest").hidden = !s?.single_nest_available;
    $("new-single-nest").disabled = liveView.busy;
    $("sealed-model").querySelector('[value="variable"]').disabled = !s?.variable_nest_available;
    for (const option of $("sealed-model").querySelectorAll("[data-provisioned]")) option.disabled = !s?.provisioned_nest_available;
    $("sealed-model").querySelector("[data-sustained]").disabled = !s?.sustained_nest_available;
    $("sealed-model").querySelector("[data-protected]").disabled = !s?.protected_nest_available;
    $("sealed-model").querySelector("[data-local-dig]").disabled = !s?.local_dig_available;
    $("sealed-model").querySelector('[value="callow"]').disabled = !s?.callow_available;
    $("sealed-model").querySelector('[value="chamber-return"]').disabled = !s?.chamber_return_available;
    $("sealed-model").querySelector('[value="familiar-site-detour"]').disabled = !s?.supply_continuity_available;
    $("sealed-model").querySelector('[value="rate-limited-uptake"]').disabled = !s?.rate_limited_uptake_available;
    $("sealed-model").querySelector('[value="reachable-refill"]').disabled = !s?.reachable_refill_available;
    $("sealed-model").querySelector('[value="foraging-supply"]').disabled = !s?.foraging_supply_available;
    $("sealed-model").querySelector('[value="foraging-access"]').disabled = !s?.foraging_access_available;
    $("sealed-model").querySelector('[value="foraging-flank"]').disabled = !s?.foraging_flank_available;
    $("sealed-model").querySelector('[value="chamber-floor-return"]').disabled = !s?.chamber_floor_return_available;
    $("sealed-model").querySelector('[value="refill-handoff"]').disabled = !s?.refill_handoff_available;
    $("sealed-model").querySelector('[value="surface-traffic"]').disabled = !s?.surface_traffic_available;
    $("sealed-model").querySelector('[value="chamber-arrival"]').disabled = !s?.chamber_arrival_available;
    $("sealed-model").querySelector('[value="floor-berth-delivery"]').disabled = !s?.floor_berth_available;
    $("sealed-model").querySelector('[value="stable-chamber-floor"]').disabled = !s?.stable_floor_available;
    $("sealed-model").querySelector('[value="complete-oral-offer"]').disabled = !s?.oral_offer_available;
    $("sealed-model").querySelector('[value="sensed-wick-demand"]').disabled = !s?.sensed_wick_available;
    $("sealed-model").querySelector('[value="blocked-surface-retreat"]').disabled = !s?.blocked_retreat_available;
    $("sealed-model").querySelector('[value="return-lane-yield"]').disabled = !s?.return_lane_available;
    $("sealed-model").querySelector('[value="wick-lane-yield"]').disabled = !s?.wick_lane_available;
    $("sealed-model").querySelector('[value="wick-facing-recovery"]').disabled = !s?.wick_facing_available;
    $("sealed-model").querySelector('[value="connector-yield"]').disabled = !s?.connector_yield_available;
    $("sealed-model").querySelector('[value="connector-backoff"]').disabled = !s?.connector_backoff_available;
    $("sealed-model").querySelector('[value="cross-level-yield"]').disabled = !s?.cross_level_yield_available;
    $("sealed-model").querySelector('[value="return-approach"]').disabled = !s?.return_approach_available;
    $("sealed-model").querySelector('[value="wick-passage"]').disabled = !s?.wick_passage_available;
    $("sealed-model").querySelector('[value="chamber-traffic"]').disabled = !s?.chamber_traffic_available;
    $("sealed-model").querySelector('[value="mouth-passage"]').disabled = !s?.mouth_passage_available;
    $("sealed-model").querySelector('[value="refill-continuation"]').disabled = !s?.refill_continuation_available;
    $("sealed-model").querySelector('[value="checked-surface-food"]').disabled = !s?.checked_surface_food_available;
    $("sealed-model").querySelector('[value="inbound-backtrack"]').disabled = !s?.inbound_backtrack_available;
    $("sealed-model").querySelector('[value="horizontal-lip-yield"]').disabled = !s?.horizontal_lip_yield_available;
    $("sealed-model").querySelector('[value="loaded-entrance-yield"]').disabled = !s?.loaded_entrance_yield_available;
    $("sealed-model").querySelector('[value="entrance-queue-clearance"]').disabled = !s?.entrance_queue_clearance_available;
    $("sealed-model").querySelector('[value="blocked-departure-drink"]').disabled = !s?.blocked_departure_drink_available;
    $("sealed-model").querySelector('[value="paid-return-yield"]').disabled = !s?.paid_return_yield_available;
    $("sealed-model").querySelector('[value="wick-approach-prefix"]').disabled = !s?.wick_approach_prefix_available;
    $("sealed-model").querySelector('[value="surface-food-return"]').disabled = !s?.surface_food_return_available;
    $("sealed-model").querySelector('[value="contact-pickup-stance"]').disabled = !s?.contact_pickup_stance_available;
    $("sealed-model").querySelector('[value="loaded-pickup-stance"]').disabled = !s?.loaded_pickup_stance_available;
    $("sealed-model").querySelector('[value="cross-level-sugar"]').disabled = !s?.cross_level_sugar_available;
    $("sealed-model").querySelector('[value="payable-blocked-return"]').disabled = !s?.payable_blocked_return_available;
    $("sealed-model").querySelector('[value="checked-refill-climb"]').disabled = !s?.checked_refill_climb_available;
    $("sealed-model").querySelector('[value="chamber-return-clearance"]').disabled = !s?.chamber_return_clearance_available;
    $("sealed-model").querySelector('[value="checked-adult-offers"]').disabled = !s?.checked_adult_offers_available;
    $("sealed-model").querySelector('[value="supported-return-yield"]').disabled = !s?.supported_return_yield_available;
    $("sealed-model").querySelector('[value="surface-conflict-yield"]').disabled = !s?.surface_conflict_yield_available;
    $("sealed-model").querySelector('[value="connector-lip-yield"]').disabled = !s?.connector_lip_yield_available;
    $("sealed-model").querySelector('[value="cross-level-oral-contact"]').disabled = !s?.cross_level_oral_contact_available;
    $("sealed-model").querySelector('[value="checked-refill-launch"]').disabled = !s?.checked_refill_launch_available;
    $("sealed-model").querySelector('[value="multi-leg-refill"]').disabled = !s?.multi_leg_refill_available;
    $("sealed-model").querySelector('[value="checked-wick-route"]').disabled = !s?.checked_wick_route_available;
    $("sealed-model").querySelector('[value="depot-alignment"]').disabled = !s?.depot_alignment_available;
    $("sealed-model").querySelector('[value="opposed-connector-yield"]').disabled = !s?.opposed_connector_yield_available;
    $("sealed-model").querySelector('[value="idle-excavation-yield"]').disabled = !s?.idle_excavation_yield_available;
    $("sealed-model").querySelector('[value="wick-intake-priority"]').disabled = !s?.wick_intake_available;
    $("sealed-model").querySelector('[value="wall-refill-departure"]').disabled = !s?.wall_refill_available;
    $("sealed-model").querySelector('[value="liquid-berth"]').disabled = !s?.liquid_berth_available;
    $("sealed-model").querySelector('[value="exit-attachment"]').disabled = !s?.exit_attachment_available;
    $("sealed-model").querySelector('[value="founder-route"]').disabled = !s?.founder_route_available;
    $("sealed-model").querySelector('[value="trip-load"]').disabled = !s?.trip_load_available;
    $("sealed-model").querySelector('[value="source-refill"]').disabled = !s?.source_refill_available;
    $("sealed-model").querySelector('[value="local-solicitation"]').disabled = !s?.local_solicitation_available;
    $("sealed-model").querySelector('[value="body-orientation"]').disabled = !s?.body_orientation_available;
    $("sealed-model").querySelector('[value="chamber-handoff"]').disabled = !s?.chamber_handoff_available;
    $("sealed-model").querySelector('[value="yielding-return"]').disabled = !s?.yielding_return_available;
    $("sealed-model").querySelector('[value="sustained-contact"]').disabled = !s?.sustained_contact_available;
    $("sealed-model").querySelector('[value="worked-exit"]').disabled = !s?.worked_exit_available;
    $("sealed-model").querySelector('[value="local-crop-return"]').disabled = !s?.local_crop_return_available;
    $("sealed-model").querySelector('[value="checked-offer"]').disabled = !s?.checked_offer_available;
    $("sealed-model").querySelector('[value="mouth-range"]').disabled = !s?.mouth_range_available;
    $("sealed-model").querySelector('[value="crop-exchange"]').disabled = !s?.crop_exchange_available;
    $("sealed-model").querySelector('[value="social-crop"]').disabled = !s?.social_crop_available;
    if (!liveView.setupInitialized && s?.single_nest_available) {
        liveView.setupInitialized = true;
        $("sealed-model").value = s.protected_nest_available ? "protected" : "anatomical";
        sealedOptions();
        if (s.protected_nest_available) {
            $("sealed-supply").value = s.nearby_feeder_available ? "nearby" : "extended";
            $("sealed-wick").value = "wet-wick";
        }
    }
    sealedOptions();
    $("new-single-nest").classList.toggle("primary-button", !active);
    put("find-brood", tr(s?.habitat?.sealed_chamber ? "Locate brood area" : "Locate brood chamber"));
    const preset = $("nursery-treatment");
    for (const option of preset.options) if (option.value.startsWith("ecology")) option.disabled = !s?.ecology_available;
    if (preset.selectedOptions[0]?.disabled) preset.value = "provisioned";
    put("open-nursery", tr(preset.value.startsWith("ecology") ? "Open local ecology" : "Watch the nursery"));
    const locked = liveView.busy || !active;
    $("live-pause").disabled = locked;
    $("live-milestone").hidden = Boolean(s?.seeded_nursery && !s.ecology);
    const target = $("live-target");
    for (const option of target.querySelectorAll("[data-habitat]")) option.hidden = option.disabled = !s?.habitat;
    for (const option of target.querySelectorAll("[data-brood]")) option.hidden = option.disabled = !s?.single_nest_available;
    for (const option of target.querySelectorAll("[data-founder]"))
        option.hidden = option.disabled = !(s?.habitat && s.founder_meals_available);
    for (const option of target.querySelectorAll("[data-offer]"))
        option.hidden = option.disabled = !(s?.habitat && s.queen_gifts_available);
    for (const option of target.querySelectorAll("[data-wall]"))
        option.hidden = option.disabled = !s?.habitat?.wall_handoff;
    for (const option of target.querySelectorAll("[data-death]"))
        option.hidden = option.disabled = !s?.death_milestones_available;
    if (target.selectedOptions[0]?.disabled) target.value = "egg";
    $("nursery-delivery").hidden = !active || !s.provisioned_nursery;
    $("live-seek-next").hidden = !s?.next_milestone_available;
    $("live-group-controls").hidden = !s?.group_milestones_available;
    $("nursery-next-delivery").hidden = $("nursery-delivery").hidden || $("live-seek-next").hidden;
    $("nursery-delivery").disabled = $("nursery-next-delivery").disabled = locked || seeking;
    $("live-rate").disabled = $("live-target").disabled = $("live-seek").disabled = $("live-seek-next").disabled = locked || seeking;
    const group = configuredLiveGroup();
    $("live-group-configure").disabled = locked || seeking;
    $("live-seek-group").disabled = locked || seeking || group.length === 0;
    $("live-seek-group").title = group.map(event => tr(liveEventNames[event])).join(" · ");
    $("live-seek").disabled ||= Boolean(s?.history_floor);
    $("save-name").disabled = $("save-form").querySelector("button").disabled = locked;
    const eventName = stop?.targets && !stop.target
        ? new Intl.ListFormat(language, {type: "disjunction"}).format(stop.targets.map(target => tr(liveEventNames[target])))
        : tr((stop?.occurrence === "next" ? liveEventNames : liveMilestones)[stop?.target]);
    let details = stop ? tr(liveStopLabels[stop.state], {
        event: eventName,
        time: stop.event ? duration(stop.event.time_ms) : ""
    }) : "";
    if (stop?.event && (stop.target === "queen-meal" || stop.target === "queen-uptake")) {
        const [carbs, protein, water] = stop.event.mass_ug;
        details += " · " + (stop.target === "queen-meal"
            ? tr("Into crop: {c} µg carbohydrate, {p} µg protein, {w} µg water", {c: carbs, p: protein, w: water})
            : tr("From crop: {c} µg carbohydrate absorbed", {c: carbs}));
    }
    if (stop?.event && stop.target === "queen-gift") {
        const e = stop.event;
        details += " · " + tr("Worker #{donor} to queen #{queen}: {c} µg carbohydrate, {p} µg protein, {w} µg water",
            {donor: e.actor, queen: e.recipient, c: e.mass_ug[0], p: e.mass_ug[1], w: e.mass_ug[2]});
    }
    if (stop?.event && stop.target === "wall-delivery") {
        const [c, p, w] = stop.event.mass_ug;
        details += " · " + tr("Into nest stores: {c} µg carbohydrate, {p} µg protein, {w} µg water", {c, p, w});
    }
    if (stop?.event?.kind === "AntDied") {
        const e = stop.event;
        details += " · " + tr("Ant #{id}", {id: e.actor}) + " · " + tr(e.before_death_stage) + " · " + tr(e.death_cause);
        if (s.time_ms === e.time_ms && s.ants && s.colonies && s.sources && s.surface) {
            const ant = s.ants.find(a => a.id === e.actor);
            const depot = s.colonies.find(c => c.id === ant?.colony);
            if (depot && ant?.crop_ug) {
                const exterior = s.sources.filter(source => source.position_m[1] >= s.surface.origin_m[1]);
                const sugar = exterior.reduce((mass, source) => mass + source.stock_ug[0], 0);
                details += " · " + tr("Carbohydrate at death (µg): crop {crop}, nest {nest}, outside {outside}",
                    {crop: ant.crop_ug[0], nest: depot.stock_ug[0], outside: sugar});
                const wick = s.sources.filter(source => source.position_m[1] < s.surface.origin_m[1]
                    && source.initial_ug?.[2] > 0 && source.initial_ug.every((mass,i) => i === 2 || mass === 0));
                const wickWater = wick.reduce((mass, source) => mass + source.stock_ug[2], 0);
                details += " · " + tr("Water at death (µg): body {body}, crop {crop}, wick {wick}, nest food {food}",
                    {body: ant.hydration_ug, crop: ant.crop_ug[2], wick: wickWater, food: depot.stock_ug[2]});
            }
        }
    }
    if ($("live-stop").textContent !== details) put("live-stop", details);
    $("live-stop").hidden = !details;
    if (s?.error) show(tr(s.error), true);
}

function liveVisibility(active) {
    app.live = active;
    document.body.classList.toggle("live-mode", active);
    if (!active) document.body.classList.remove("sealed-nest");
    if (!active) document.body.classList.remove("anatomical-nest");
    if (!active) document.body.classList.remove("nursery-active");
    if (!active) document.body.classList.remove("observatory-active");
    for (const id of ["archive-timeline", "archive-dashboard", "archive-picker", "compare-tab", "event-range"]) $(id).hidden = active;
    $("live-controls").hidden = $("live-event-note").hidden = !active;
    $("live-activity").hidden = !active;
    if (!active) $("live-chronicle").hidden = $("live-life").hidden = true;
    if (!active) {
        $("live-environment").hidden = $("find-pantry").hidden = $("find-brood").hidden =
            $("find-entrance").hidden = $("trail-control").hidden = true;
        put("worker-location", tr("Eclosed and alive"));
    }
    if (active) $("watch-delivery").hidden = true;
    put("view-source", tr(active ? "Live Core" : "Local archive"));
    put("footer-mode", tr(active ? "Live state published by the Simulation Core" : "Read-only replay of Simulation Core facts"));
    toggle("live-tab", active);
}

function liveIndividual() {
    const ant = liveView.state?.ants?.find(a => a.id === app.selected);
    const events = ant ? liveView.state.events.filter(e => e.actor === ant.id || e.related === ant.id || e.recipient === ant.id) : [];
    const hit = liveView.state?.fast_forward?.event;
    if (ant && hit?.kind === "AntDied" && hit.actor === ant.id && !events.some(e => e.id === hit.id)) events.unshift(hit);
    const key = JSON.stringify([language, ant, events.map(e => e.id)]);
    if (liveView.individualKey === key) return;
    liveView.individualKey = key;
    if (!ant) { renderAnt(null); return; }
    const death = events.find(e => e.kind === "AntDied" && e.actor === ant.id);
    renderAnt({...ant, status: ant.stage === "Dead" ? "Dead" : "Alive", died_ms: death?.time_ms,
        sample: ant.energy_nj == null ? null : {...ant, time_ms: ant.updated_ms}, activity: events});
}

function liveEnvironment(data) {
    $("live-environment").hidden = !(data.ecology || data.habitat);
    if ($("live-environment").hidden) return;
    const total = (items, field) => [0, 1, 2].map(i => items.reduce((n, row) => n + row[field][i], 0));
    const level = data.surface.origin_m[1];
    const chamber = data.sources.filter(s => s.position_m[1] < level);
    const stocks = [
        ["External stock", total(data.sources.filter(s => s.position_m[1] >= level), "stock_ug")],
        ["Nest stock", total(data.colonies, "stock_ug"), data.colonies[0].position_m],
        ["Food and water in living crops", total(data.ants.filter(a => a.stage !== "Dead" && a.crop_ug), "crop_ug")],
        ...chamber.map(s => ["Water in the brood chamber", s.stock_ug, s.position_m]),
        ["Unreleased feeder reserve", data.feeder_reserve_ug?.slice(0, 3)]
    ];
    const dry = data.physics >= 48 ? data.sources.filter(s => s.initial_ug?.[1] &&
        !s.initial_ug[0] && !s.initial_ug[2]) : [];
    const deposits = new Map();
    for (const pile of data.soil_piles || []) {
        const id = pile.position_m.join(",");
        const old = deposits.get(id);
        deposits.set(id, {position:pile.position_m, volume:pile.volume_mm3+(old?.volume || 0)});
    }
    const key = JSON.stringify([language, stocks, dry.map(s => s.stock_ug[1]), [...deposits.values()]]);
    if (liveView.environmentKey !== key) {
        liveView.environmentKey = key;
        $("live-resources").replaceChildren(...stocks.map(([label, values, position]) => {
            const card = node("div");
            card.append(node("strong", tr(label)), keyValues([
                ...["Carbohydrates", "Protein", "Water"].map((name, i) => [name, withUnit(values?.[i], "µg")]),
                ...(position ? [["Location", coords(position)]] : [])
            ]));
            if (position) card.append(button("Locate on map", () => locateLiveSite(position).catch(report)));
            return card;
        }));
        for (const source of dry) {
            const card = node("div");
            card.append(node("strong", tr("Dry food at the feeder")), keyValues([
                ["Protein", withUnit(source.stock_ug[1],"µg")],
                ["Whole 25 µg portions", String(Math.floor(source.stock_ug[1]/25))],
                ["Partial portion", withUnit(source.stock_ug[1]%25,"µg")]
            ]), button("Locate on map", () => locateLiveSite(source.position_m).catch(report)));
            $("live-resources").append(card);
        }
        for (const onSurface of [true,false]) {
            const sites = [...deposits.values()].filter(s => (s.position[1]>=level)===onSurface);
            if (!sites.length) continue;
            const largest = sites.reduce((best,s) => s.volume>best.volume ? s : best);
            const card = node("div");
            card.append(node("strong",tr(onSurface ? "Surface spoil" : "Underground spoil")), keyValues([
                ["Deposited volume", withUnit(sites.reduce((v,s) => v+s.volume,0),"mm³")],
                ["Deposit sites", String(sites.length)]
            ]),button("Locate largest deposit", () => locateLiveSite(largest.position).catch(report)));
            $("live-resources").append(card);
        }
    }
    const climate = data.climate;
    $("live-climate").hidden = !climate;
    const exposure = data.habitat?.variable_conditions;
    const climateKey = JSON.stringify([language, climate, data.worker_activity_timing?.check_ms, data.surface.trail_half_life_s, exposure]);
    if (climate && climateKey !== liveView.climateKey) {
        liveView.climateKey = climateKey;
        $("live-climate").replaceChildren(...[
            ["Temperature", withUnit(climate.temperature_c, "°C")],
            ["Relative humidity", withUnit(climate.humidity_percent, "%")],
            ["Larval development target", withUnit(climate.larva_ms / DAY, "days")],
            ["Larval water loss", withUnit(climate.larva_loss_ug_day, "µg/day")],
            [exposure ? "Nominal worker decision interval" : "Worker decision interval",
                withUnit(data.worker_activity_timing.check_ms / MINUTE, "min")],
            [exposure ? "Trail reference half-life" : "Surface trail half-life",
                withUnit(Math.round(data.surface.trail_half_life_s / 6) / 10, "min")],
            ...(exposure ? [["Surface ventilation", tr(exposure.ventilated ? "Ventilated" : "Sheltered")],
                ["Trail substrate", tr(exposure.porous ? "Porous surface hypothesis" : "Mineral reference")]] : [])
        ].map(([name, value]) => {
            const card = node("div");
            card.append(node("span", tr(name), "metric-label"), node("strong", value));
            return card;
        }));
    }
}

async function locateLiveSite(position) {
    if (!position || !app.live) return;
    app.follow = false;
    app.selectedFact = null;
    app.location = null;
    toggle("follow", false);
    $("axis").value = "y";
    preferView(position);
    if (app.section === "nest") {
        app.layer = null;
        nestView.focus = position;
        nestView.x = nestView.y = 0;
        $("nest-depth").value = 0;
    }
    app.map = {zoom: 1, x: 0, y: 0};
    await refreshLive();
    $("space-title").scrollIntoView({block: "nearest"});
}

function renderLiveEvents() {
    const key = liveView.state.events.map(e => e.id).join(",");
    if (liveView.eventsKey === key) return;
    liveView.eventsKey = key;
    $("event-list").replaceChildren(...liveView.state.events.map(e => eventButton(e, true)));
    if (!liveView.state.events.length) $("event-list").append(node("p", tr("No matching recent events."), "muted"));
    $("more-events").hidden = true;
}

function liveActionGroup(event) {
    if (event.kind === "NutritionTransferred") return "Trophallaxis";
    if (event.action?.act === "Entrance antennal contact") return event.action.act;
    if (event.action || event.kind === "FoundingRation") return "Brood care";
    return "Ingest food";
}

function renderLiveActions() {
    const actions = (liveView.state.actions ?? []).filter(e => !liveView.state.seeded_nursery || liveView.state.time_ms - e.time_ms <= 8000);
    $("live-activity").hidden = liveView.state.seeded_nursery && !actions.length;
    const key = language + ":" + actions.map(e => e.id).join(",");
    if (liveView.actionsKey === key) return;
    liveView.actionsKey = key;
    const groups = new Set();
    const latest = [];
    for (const event of actions) {
        const group = liveActionGroup(event);
        if (groups.has(group)) continue;
        groups.add(group);
        const entry = eventButton(event, true);
        entry.dataset.activity = group;
        latest.push(entry);
    }
    $("live-action-list").replaceChildren(...(latest.length ? latest : [node("p", tr("No in-place actions recorded yet."), "muted")]));
}

function drawLiveActions(ctx, point, fits, time) {
    const actions = liveView.state?.actions ?? [];
    const cells = new Set();
    ctx.save();
    ctx.font = '600 11px "Cascadia Mono", "Microsoft YaHei", monospace';
    for (const event of actions) {
        if (event.time_ms > time || time - event.time_ms > 8000 || !fits(event.position_m)) continue;
        const [x, y] = point(event.position_m);
        const cell = `${Math.floor(x / 85)},${Math.floor(y / 25)}`;
        if (cells.has(cell)) continue;
        cells.add(cell);
        const group = liveActionGroup(event);
        const label = tr(event.action?.act ?? group) + " #" + event.actor;
        const width = ctx.measureText(label).width + 12;
        circle(ctx, x, y, 9, "transparent", liveActionColors[group]);
        ctx.fillStyle = "#263327";
        ctx.fillRect(x + 10, y - 23, width, 19);
        ctx.fillStyle = liveActionColors[group];
        ctx.fillText(label, x + 16, y - 10);
    }
    ctx.restore();
}

function chooseLiveAnt(id) {
    const ant = liveView.state?.ants?.find(a => a.id === id);
    if (!ant) throw Error("This individual is not in the live colony.");
    app.selected = ant.id;
    $("ant-id").value = ant.id;
    if (ant.stage !== "Dead") preferView(ant.position_m);
    inspect(false);
    return refreshLive();
}

async function showLiveFact(id) {
    const epoch = liveView.epoch;
    const fact = await api("live/fact", {epoch, id});
    if (!app.live || epoch !== liveView.epoch) return;
    inspect(true);
    showEvent(fact);
    drawMap();
}

async function refreshLive(alignSection = true) {
    if (!app.live) return;
    const request = ++liveView.request;
    const data = await api("live/view", {axis: $("axis").value, layer_q: app.layer,
        trails: app.section === "surface" && $("show-trails").checked ? 1 : null,
        clearance: app.section === "slice" && $("clearance").checked ? 1 : null, group: $("filter").value});
    if (!app.live || request !== liveView.request) return;
    liveView.state = data;
    document.body.classList.toggle("nursery-active", Boolean(data.seeded_nursery));
    if (!data.world_id) {
        liveMotion.clear();
        liveControls();
        $("live-environment").hidden = true;
        $("viewer").hidden = true;
        put("subtitle", tr(data.core_available ? "Create a colony to start the simulation." : "Build the live Core to start a colony. Archive replay is available."));
        return;
    }
    app.meta = {world_id: data.world_id, settings: {geometry: data.geometry}, surface: data.surface, bounds_m: data.bounds_m,
        colonies: data.colonies, milestones: [], surface_entrances_m: []};
    if (liveView.epoch !== data.epoch) {
        $("colony-settings").open = !(data.seeded_nursery || data.habitat);
        liveView.epoch = data.epoch;
        liveView.eventsKey = null;
        liveView.actionsKey = null;
        liveView.individualKey = null;
        liveView.shownStop = null;
        app.selected = data.ants.find(a => a.caste === "Queen")?.id ?? null;
        app.follow = false;
        app.location = app.selectedFact = null;
        app.map = {zoom: 1, x: 0, y: 0};
        app.layer = null;
        $("axis").value = "y";
        $("ant-id").value = app.selected || "";
        toggle("follow", false);
        $("action-replays").replaceChildren();
        $("action-replays").hidden = true;
        $("event-detail").hidden = true;
        setSection(data.habitat && (data.habitat.sealed_chamber || liveView.nextNest || app.section === "nest") ? "nest" : "slice");
        inspect(false);
    }
    app.time = data.time_ms;
    const chamberTitle = data.terrain?.openings?.length ? "Founding nest with an open entrance" : "Sealed founding chamber";
    put("title", data.habitat?.sealed_chamber ? tr(chamberTitle) : data.habitat ? tr("Single-queen ecology") : data.ecology ? tr("Local ecology") :
        data.seeded_nursery ? tr("Nursery experiment") : "MicroWorld");
    app.geometry = data.terrain;
    app.state = {ants: data.ants.filter(a => a.stage !== "Dead"), sources: data.sources, colonies: data.colonies,
        trails: data.trails, soil_piles: data.soil_piles};
    app.recentMotion = {points: data.motion.filter(event => event.time_ms >= data.time_ms - 5 * MINUTE)};
    const stop = data.fast_forward;
    const key = stop?.event ? `${stop.state}:${stop.event.id}` : null;
    if (key && liveView.shownStop !== key) {
        liveView.shownStop = key;
        if (stop.event.kind === "AntDied") {
            app.selected = stop.event.actor;
            app.follow = false;
            $("ant-id").value = stop.event.actor;
            toggle("follow", false);
        } else if (stop.state === "reached" && followMilestones.has(stop.target)) {
            const actor = app.state.ants.find(a => a.id === stop.event.actor);
            if (actor) {
                app.selected = actor.id;
                app.follow = true;
                app.map.x = app.map.y = 0;
                $("ant-id").value = actor.id;
                toggle("follow", true);
            }
        }
        inspect(true);
        showEvent(stop.event);
    }
    const tracked = app.state.ants.find(a => a.id === app.selected);
    app.path = app.follow ? app.recentMotion.points.filter(e => e.kind === "Moved" && e.actor === app.selected) : [];
    if (app.follow && tracked) {
        preferView(tracked.position_m);
        if (alignSection && app.section === "slice" && app.geometry.slice?.plane_q !== app.layer) return refreshLive(false);
    }
    liveControls();
    const ants = app.state.ants;
    const p = {queens_alive: ants.filter(a => a.stage === "Adult" && a.caste === "Queen"),
        workers: ants.filter(a => a.stage === "Adult" && a.caste === "Worker").length,
        eggs: ants.filter(a => a.stage === "Egg").length, larvae: ants.filter(a => a.stage === "Larva").length,
        pupae: ants.filter(a => a.stage === "Pupa").length};
    const queen = p.queens_alive[0];
    updatePopulation(p, queen && {...queen, time_ms: queen.updated_ms});
    const outside = ants.filter(a => a.stage === "Adult" && a.caste === "Worker" &&
        a.position_m[1] >= data.surface.origin_m[1]).length;
    put("worker-location", tr("{count} on surface", {count: outside}));
    put("map-time", duration(data.time_ms));
    const timing = data.worker_activity_timing;
    const description = data.habitat ? tr(data.external_supply ? "Independent food and water sources" : "No external supply") :
        data.ecology ? tr(data.ecology === "water-fed" ? "Finite food and water" : "Finite food · no external water") :
        data.seeded_nursery ? tr(data.provisioned_nursery ? "Nursery · finite food supply" :
        data.local_traffic ? "Nursery · previous traffic model" : "Nursery · R0-r1 reference") :
        timing ? tr("Worker checks every {minutes} min · experimental", {minutes: timing.check_ms / MINUTE}) : tr("Standard worker timing");
    const nutrition = data.habitat?.nutrition === "blocked-departure-drink" ? tr("Drinking after a blocked departure · Physics 157") :
      data.habitat?.nutrition === "paid-return-yield" ? tr("Crop-loaded entrance yielding · Physics 156") :
      data.habitat?.nutrition === "wick-approach-prefix" ? tr("Find room near the wick · Physics 155") :
      data.habitat?.nutrition === "surface-food-return" ? tr("Local food and return paths · Physics 154") :
      data.habitat?.nutrition === "contact-pickup-stance" ? tr("Local clearance at food contact · Physics 153") :
      data.habitat?.nutrition === "loaded-pickup-stance" ? tr("Clearance for food pickup · Physics 152") :
      data.habitat?.nutrition === "cross-level-sugar" ? tr("Cross-level sugar handoff · Physics 151") :
      data.habitat?.nutrition === "entrance-queue-clearance" ? tr("Entrance queue clearance · Physics 150") :
      data.habitat?.nutrition === "loaded-entrance-yield" ? tr("Loaded entrance clearance · Physics 149") :
      data.habitat?.nutrition === "horizontal-lip-yield" ? tr("Shaft lip clearance · Physics 148") :
      data.habitat?.nutrition === "inbound-backtrack" ? tr("Return passage clearance · Physics 147") :
      data.habitat?.nutrition === "checked-surface-food" ? tr("Reachable surface food · Physics 146") :
      data.habitat?.nutrition === "payable-blocked-return" ? tr("Return with owned sugar · Physics 145") :
      data.habitat?.nutrition === "checked-refill-climb" ? tr("Checked climb for refill · Physics 144") :
      data.habitat?.nutrition === "chamber-return-clearance" ? tr("Chamber passage clearance · Physics 143") :
      data.habitat?.nutrition === "checked-adult-offers" ? tr("Reachable meal offers · Physics 142") :
      data.habitat?.nutrition === "supported-return-yield" ? tr("Chamber return step-aside · Physics 141") :
      data.habitat?.nutrition === "surface-conflict-yield" ? tr("Entrance yield on obstruction · Physics 140") :
      data.habitat?.nutrition === "connector-lip-yield" ? tr("Entrance clearance · Physics 139") :
      data.habitat?.nutrition === "cross-level-oral-contact" ? tr("Cross-level water handoff · Physics 138") :
      data.habitat?.nutrition === "checked-refill-launch" ? tr("Checked refill departure · Physics 137") :
      data.habitat?.nutrition === "multi-leg-refill" ? tr("Multi-leg refill approach · Physics 136") :
      data.habitat?.nutrition === "checked-wick-route" ? tr("Checked route to the wick · Physics 135") :
        data.habitat?.nutrition === "depot-alignment" ? tr("Adjust the unloading stance · Physics 134") :
        data.habitat?.nutrition === "opposed-connector-yield" ? tr("Clear an opposing shaft queue · Physics 133") :
        data.habitat?.nutrition === "idle-excavation-yield" ? tr("Yield while waiting to dig · Physics 132") :
        data.habitat?.nutrition === "refill-continuation" ? tr("Finish the refill approach · Physics 131") :
        data.habitat?.nutrition === "mouth-passage" ? tr("Clear a feeding passage · Physics 130") :
        data.habitat?.nutrition === "chamber-traffic" ? tr("Yield inside the chamber · Physics 129") :
        data.habitat?.nutrition === "wick-passage" ? tr("Clear the route to the wick · Physics 128") :
        data.habitat?.nutrition === "return-approach" ? tr("Approach a blocked entrance · Physics 127") :
        data.habitat?.nutrition === "cross-level-yield" ? tr("Yield across the entrance · Physics 126") :
        data.habitat?.nutrition === "connector-backoff" ? tr("Back away from a blocked passage · Physics 125") :
        data.habitat?.nutrition === "connector-yield" ? tr("Yield in the nest passage · Physics 124") :
        data.habitat?.nutrition === "wick-facing-recovery" ? tr("Turn toward the wick · Physics 123") :
      data.habitat?.nutrition === "wick-lane-yield" ? tr("Wet wick access · Physics 122") :
      data.habitat?.nutrition === "return-lane-yield" ? tr("Return lane yielding · Physics 121") :
      data.habitat?.nutrition === "blocked-surface-retreat" ? tr("Blocked entrance return · Physics 120") :
      data.habitat?.nutrition === "sensed-wick-demand" ? tr("Local water cue · Physics 119") :
        data.habitat?.nutrition === "complete-oral-offer" ? tr("Complete mouth-to-mouth feeding · Physics 118") :
        data.habitat?.nutrition === "stable-chamber-floor" ? tr("Stable chamber floor route · Physics 117") :
        data.habitat?.nutrition === "floor-berth-delivery" ? tr("Chamber floor delivery · Physics 116") :
      data.habitat?.nutrition === "wick-intake-priority" ? tr("Reachable wick intake · Physics 115") :
      data.habitat?.nutrition === "wall-refill-departure" ? tr("Verified refill departure · Physics 114") :
      data.habitat?.nutrition === "liquid-berth" ? tr("Liquid crop entrance clearance · Physics 113") :
      data.habitat?.nutrition === "chamber-arrival" ? tr("Shaft to chamber food return · Physics 112") :
      data.habitat?.nutrition === "surface-traffic" ? tr("Surface traffic and food return · Physics 111") :
      data.habitat?.nutrition === "refill-handoff" ? tr("Chamber descent and refill routing · Physics 110") :
      data.habitat?.nutrition === "chamber-floor-return" ? tr("Chamber descent and feeding · Physics 109") :
      data.habitat?.nutrition === "foraging-flank" ? tr("Local feeding approach and food supply · Physics 108") :
      data.habitat?.nutrition === "foraging-access" ? tr("Exit search and food supply · Physics 107") :
      data.habitat?.nutrition === "foraging-supply" ? tr("Local recruitment and food supply · Physics 106") :
      data.habitat?.nutrition === "reachable-refill" ? tr("Local foraging, refill and gradual uptake · Physics 105") :
      data.habitat?.nutrition === "familiar-site-detour" ? tr("Supply continuity trial · Physics 80") :
      data.habitat?.nutrition === "exit-attachment" ? tr("Local shaft access · Physics 73") :
      data.habitat?.nutrition === "founder-route" ? tr("Founder food and water approach · Physics 72") :
      data.habitat?.nutrition === "trip-load" ? tr("Current-trip food collection · Physics 71") :
      data.habitat?.nutrition === "founder-appetite" ? tr("Founder appetite experiment · Physics 70") :
      data.habitat?.nutrition === "source-refill" ? tr("Experienced forager refill · Physics 69") :
      data.habitat?.nutrition === "local-solicitation" ? tr("Local food solicitation · Physics 68") :
      data.habitat?.nutrition === "body-orientation" ? tr("Approach a sensed nestmate before feeding · Physics 67") :
      data.habitat?.nutrition === "chamber-handoff" ? tr("Carry the social crop into the chamber · Physics 66") :
      data.habitat?.nutrition === "yielding-return" ? tr("Loaded return at a busy entrance · Physics 65") :
      data.habitat?.nutrition === "sustained-contact" ? tr("Local feeding approach · Physics 64") :
      data.habitat?.nutrition === "worked-exit" ? tr("Worked exit and mouth alignment · Physics 63") :
      data.habitat?.nutrition === "local-crop-return" ? tr("First forage and nest feeding · Physics 62") :
      data.habitat?.nutrition === "work-face" ? tr("First forage and nest feeding · Physics 61") :
      data.habitat?.nutrition === "responsive-meal" ? tr("Local food request trial · Physics 60") :
      data.habitat?.nutrition === "first-meal" ? tr("First meal and oral contact trial · Physics 59") :
      data.habitat?.nutrition === "checked-offer" ? tr("Larval contact trial · Physics 56") :
        data.habitat?.nutrition === "mouth-range" ? tr("Oral perception trial · Physics 55") :
        data.habitat?.nutrition === "chamber-return" ? tr("Chamber food sharing · Physics 54") :
        data.habitat?.nutrition === "crop-exchange" ? tr("Local crop exchange · Physics 53") :
        data.habitat?.nutrition === "social-crop" ? tr("Liquid food sharing · Physics 52") :
        data.habitat?.nutrition === "callow" ? tr("New worker hydration trial · Physics 50") :
        data.habitat?.nutrition === "local-dig" ? tr("Local excavation · Physics 49") :
        data.habitat?.nutrition === "protected" ? tr("Protected founding · Physics 48") :
        data.habitat?.nutrition === "sustained" ? tr("Local water and repeat foraging") :
        data.habitat?.nutrition === "budget" ? tr("Brood budget") :
        data.habitat?.nutrition === "feeding" ? tr("Local feeding") : "";
    put("subtitle", [tr("Live Core · Physics {physics} · Seed {seed}", data), nutrition, description, "ENGINEERING_ONLY"]
        .filter(Boolean).join(" · "));
    updateGeometryControls(app.geometry);
    $("viewer").hidden = false;
    liveEnvironment(data);
    liveIndividual();
    renderLiveActions();
    if (!$("event-panel").hidden) renderLiveEvents();
    liveMotion.record(data, performance.now());
    drawMap();
    updateObservatory();
    if (liveMotion.cuts.length && liveView.animation == null) liveView.animation = requestAnimationFrame(animateLiveMotion);
}

function animateLiveMotion() {
    liveView.animation = null;
    if (!app.live || !liveMotion.cuts.length) return;
    drawMap(true);
    liveView.animation = requestAnimationFrame(animateLiveMotion);
}

function scheduleLiveView() {
    clearTimeout(liveView.timer);
    if (!app.live) return;
    liveView.timer = setTimeout(async () => {
        try { if (!liveView.busy) await refreshLive(); }
        catch (error) { if (app.live) report(error); }
        finally { scheduleLiveView(); }
    }, liveView.state?.running ? ((liveView.state.seeded_nursery || liveView.state.habitat) && liveView.state.rate === 1 ? 65 : 200) : 1000);
}

async function openLiveView() {
    ++app.openVersion;
    ++app.referenceVersion;
    ++app.compareVersion;
    ++app.seekVersion;
    ++app.activityVersion;
    ++app.eventListVersion;
    stopPlay();
    delete document.documentElement.dataset.ready;
    app.meta = app.state = app.geometry = null;
    app.path = [];
    app.layer = liveView.epoch = null;
    $("axis").value = "y";
    liveVisibility(true);
    setMode(false);
    $("viewer").hidden = true;
    put("title", "MicroWorld");
    show();
    await refreshLive();
    scheduleLiveView();
}

function leaveLiveView() {
    clearTimeout(liveView.timer);
    cancelAnimationFrame(liveView.animation);
    liveView.animation = null;
    liveMotion.clear();
    ++liveView.request;
    if ($("save-manager").open) $("save-manager").close();
    if ($("live-group-picker").open) $("live-group-picker").close();
    liveVisibility(false);
    app.state = app.meta = null;
    $("viewer").hidden = true;
}

async function liveCommand(resource, data = {}) {
    if (liveView.busy) return;
    liveView.busy = true;
    liveView.nextNest = resource === "observatory" || resource === "single-nest";
    liveControls();
    try {
        await postLive(resource, data);
        if (app.live) {
            show();
            if (resource === "new" || resource === "load") { $("axis").value = "y"; app.layer = null; }
            await refreshLive();
        }
        scheduleLiveView();
    } finally {
        liveView.nextNest = false;
        liveView.busy = false;
        if (app.live) liveControls();
    }
}

function seekLiveEvent(target, occurrence) {
    liveView.shownStop = null;
    return liveCommand("seek", {target, occurrence});
}

function selectedLiveGroup() {
    return Array.from($("live-group-options").querySelectorAll("input:checked"), input => input.value);
}

function availableLiveGroupOptions() {
    return Array.from($("live-target").options).filter(option => !option.disabled && !option.hidden);
}

function configuredLiveGroup() {
    return availableLiveGroupOptions().map(option => option.value).filter(event => liveView.groupTargets.includes(event));
}

function updateLiveGroupCount() {
    put("live-group-count", tr("{count} selected", {count: selectedLiveGroup().length}));
}

function setLiveGroupSelection(checked) {
    for (const input of $("live-group-options").querySelectorAll('input[type="checkbox"]')) {
        input.checked = checked;
    }
    updateLiveGroupCount();
}

function openLiveGroup() {
    $("live-group-options").replaceChildren(...availableLiveGroupOptions().map(option => {
        const input = node("input");
        input.type = "checkbox";
        input.value = option.value;
        input.checked = liveView.groupTargets.includes(option.value);
        const label = node("label");
        label.append(input, tr(liveEventNames[option.value]));
        return label;
    }));
    updateLiveGroupCount();
    $("live-group-picker").showModal();
    ($("live-group-options").querySelector("input:checked") ?? $("live-group-options").querySelector("input"))?.focus();
}

async function postLive(resource, data) {
    const result = await fetch("/api/v1/live/" + resource, {method: "POST", headers: {"Content-Type": "application/json"},
        body: JSON.stringify(data)});
    const payload = await result.json();
    if (!result.ok || payload.schema !== "antworld.observation.v1") throw Error(payload.error || "The live Core command failed.");
    return payload.data;
}

async function replaySave(save) {
    const {archive} = await postLive("replay", {name: save.name});
    if (liveView.state?.running) await liveCommand("clock", {running: false});
    leaveLiveView();
    app.catalog = await api("catalog");
    setOptions($("archive"), app.catalog, archive);
    await openArchive(archive);
}

function fileSize(bytes) {
    if (bytes < 1024) return decimal.format(bytes) + " B";
    if (bytes < 1024 ** 2) return decimal.format(bytes / 1024) + " KiB";
    if (bytes < 1024 ** 3) return decimal.format(bytes / 1024 ** 2) + " MiB";
    return decimal.format(bytes / 1024 ** 3) + " GiB";
}

function saveNotice(message = "") {
    put("save-notice", message);
    $("save-notice").hidden = !message;
}

async function refreshSaves() {
    const data = await api("live/saves");
    liveView.saves = data.entries;
    put("save-folder", data.folder);
    const list = $("saved-colonies");
    list.replaceChildren();
    for (const save of data.entries) {
        const row = node("tr");
        const date = new Date(save.modified_ms).toLocaleString(language);
        row.append(node("td", save.name), node("td", tr(save.mode === "snapshot" ? "Compact save" : "Full replay archive")),
            node("td", duration(save.time_ms)), node("td", fileSize(save.size_bytes)), node("td", date));
        const actions = node("td");
        const load = button("Load", async () => {
            if (liveView.state?.dirty && !confirm(tr("Load this save and replace the current unsaved progress?"))) return;
            load.disabled = true;
            try { await liveCommand("load", {name: save.name, mode: save.mode}); $("save-manager").close(); }
            catch (error) { saveNotice(tr(error.message)); load.disabled = false; }
        });
        load.disabled = !save.loadable || !liveView.state?.core_available;
        const replay = button("Replay", () => replaySave(save).catch(error => saveNotice(tr(error.message))));
        replay.disabled = !save.loadable;
        actions.append(load);
        if (save.mode !== "snapshot") actions.append(replay);
        row.append(actions);
        list.append(row);
    }
    if (!data.entries.length) {
        const row = node("tr"), cell = node("td", tr("No saved colonies yet."), "muted");
        cell.colSpan = 6;
        row.append(cell);
        list.append(row);
    }
}

function bindLive() {
    bindObservatory();
    try {
        const saved = JSON.parse(localStorage.getItem(LIVE_GROUP_KEY));
        if (Array.isArray(saved)) {
            liveView.groupTargets = saved.filter(event => typeof event === "string" && Object.hasOwn(liveEventNames, event));
        }
    } catch { /* The event group is still configurable in the current tab. */ }
    const click = (id, action) => $(id).addEventListener("click", () => Promise.resolve().then(action).catch(report));
    click("live-tab", openLiveView);
    $("sealed-model").addEventListener("change", sealedOptions);
    click("new-single-nest", () => {
        if (!$("sealed-seed").reportValidity()) return;
        if (liveView.state?.dirty && !confirm(tr("Create a colony and replace the current unsaved progress?"))) return;
        return liveCommand("single-nest", {seed: $("sealed-seed").valueAsNumber,
            model: $("sealed-model").value, supply: $("sealed-supply").value,
            wick: $("sealed-wick").disabled ? "small-wick" : $("sealed-wick").value,
            temperature: Number($("habitat-temperature").value), humidity: Number($("habitat-humidity").value),
            trail_half_life: Number($("habitat-trails").value), air: $("surface-air").value,
            substrate: $("surface-substrate").value});
    });
    click("new-colony", () => {
        if (liveView.state?.dirty && !confirm(tr("Create a colony and replace the current unsaved progress?"))) return;
        return liveCommand("new", {timing: $("colony-timing").value, local_nest_activity: $("nest-activity").checked,
            nest_dynamics: $("nest-dynamics").checked});
    });
    click("new-habitat", () => {
        if (!$('habitat-seed').reportValidity()) return;
        if (liveView.state?.dirty && !confirm(tr("Create a colony and replace the current unsaved progress?"))) return;
        return liveCommand("habitat", {temperature: Number($("habitat-temperature").value),
            humidity: Number($("habitat-humidity").value), trail_half_life: Number($("habitat-trails").value),
            soil_plug: $("habitat-plug").checked, seed: $("habitat-seed").valueAsNumber});
    });
    click("find-pantry", () => locateLiveSite(liveView.state?.colonies?.[0]?.position_m));
    click("find-brood", () => locateLiveSite(liveView.state?.habitat?.brood_site_m));
    click("find-entrance", () => locateLiveSite(liveView.state?.terrain?.openings?.[0]));
    $("show-trails").addEventListener("change", () => refreshLive().catch(report));
    click("open-nursery", () => {
        if (liveView.state?.dirty && !confirm(tr("Create a colony and replace the current unsaved progress?"))) return;
        return liveCommand("nursery", {treatment: $("nursery-treatment").value});
    });
    $("nursery-treatment").addEventListener("change", liveControls);
    click("live-pause", () => liveCommand("clock", {running: !liveView.state.running}));
    click("live-seek", () => seekLiveEvent($("live-target").value, "first"));
    click("live-seek-next", () => seekLiveEvent($("live-target").value, "next"));
    click("live-group-configure", openLiveGroup);
    click("live-seek-group", () => {
        const targets = configuredLiveGroup();
        if (!targets.length) return;
        liveView.shownStop = null;
        return liveCommand("seek", {targets});
    });
    click("live-group-select-all", () => setLiveGroupSelection(true));
    click("live-group-deselect-all", () => setLiveGroupSelection(false));
    $("live-group-options").addEventListener("change", updateLiveGroupCount);
    $("live-group-form").addEventListener("submit", event => {
        event.preventDefault();
        const targets = selectedLiveGroup();
        const preference = JSON.stringify(targets);
        if (preference !== JSON.stringify(liveView.groupTargets)) {
            liveView.groupTargets = targets;
            try { localStorage.setItem(LIVE_GROUP_KEY, preference); } catch { /* Keep the choice for this tab. */ }
        }
        $("live-group-picker").close();
        liveControls();
    });
    click("nursery-delivery", () => seekLiveEvent("delivery", "first"));
    click("nursery-next-delivery", () => seekLiveEvent("delivery", "next"));
    $("live-rate").addEventListener("change", () => liveCommand("clock", {rate: Number($("live-rate").value)}).catch(report));
    click("open-saves", async () => {
        $("save-name").value = liveView.state?.saved_name || "";
        const modes = $("save-mode");
        modes.options[0].disabled = !liveView.state?.single_nest_available;
        modes.options[1].disabled = Boolean(liveView.state?.history_floor);
        modes.value = modes.options[0].disabled ? "archive" : "snapshot";
        saveNotice();
        $("save-manager").showModal();
        try { await refreshSaves(); } catch (error) { saveNotice(tr(error.message)); }
    });
    click("close-saves", () => $("save-manager").close());
    click("refresh-saves", () => refreshSaves().catch(error => saveNotice(tr(error.message))));
    click("open-save-folder", () => liveCommand("folder").catch(error => saveNotice(tr(error.message))));
    $("save-form").addEventListener("submit", async event => {
        event.preventDefault();
        const name = $("save-name").value.trim();
        const mode = $("save-mode").value;
        const overwrite = liveView.saves.some(save => save.mode === mode && save.name.toLowerCase() === name.toLowerCase());
        if (overwrite && !confirm(tr("Replace the existing save {name}?", {name}))) return;
        saveNotice(tr("Saving colony…"));
        try {
            await liveCommand("save", {name, overwrite, mode});
            await refreshSaves();
            saveNotice(tr("Colony saved."));
        } catch (error) { saveNotice(tr(error.message)); }
    });
}
