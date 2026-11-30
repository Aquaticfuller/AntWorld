#pragma once
#include "checkpoint_codec.hpp"
#include "surface_internal.hpp"
#include "spatial_navigation.hpp"
#include "ecological_internal.hpp"
#include "behavior_rng.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace antworld::detail {
inline constexpr std::array counter_fields{
    &ForagingCounters::decisions, &ForagingCounters::moves, &ForagingCounters::explore_moves,
    &ForagingCounters::trail_moves, &ForagingCounters::memory_moves, &ForagingCounters::return_moves,
    &ForagingCounters::trips_started, &ForagingCounters::collections, &ForagingCounters::collection_attempts,
    &ForagingCounters::deliveries, &ForagingCounters::revisits, &ForagingCounters::failed_actions,
    &ForagingCounters::memory_failures, &ForagingCounters::collected_outbound_moves
};
template <typename S> void write_surface(Writer& w, const S& s) {
    w.put(s.surface != nullptr, 1); if (!s.surface) return;
    const auto& c = s.surface->config; const auto& p = s.surface->behavior;
    w.position(c.origin_m); w.put(c.width, 4); w.put(c.height, 4); w.real(c.cell_size_m);
    w.put(p.trails_enabled, 1); w.put(p.memory_enabled, 1);
    w.put(p.sensing_radius_cells, 4); w.put(p.route_capacity, 4); w.put(p.max_trip_moves, 4);
    w.time(p.step_duration); w.time(p.decision_delay); w.time(p.memory_lifetime); w.time(p.field_interval);
    w.real(p.trail_half_life_s); w.real(p.deposit_units); w.real(p.trail_cap_units); w.real(p.trail_cutoff_units);
    w.put(p.explore_weight, 4); w.put(p.persistence_weight, 4); w.put(p.trail_weight, 4);
    w.put(s.surface->walkable.size()); for (const auto b : s.surface->walkable) w.put(b, 1);
    for (const auto member : counter_fields) w.put(s.m.foraging.*member);
    w.real(s.m.foraging.deposited_units); w.put(s.m.maintenance.value);
    w.put(s.foragers.size());
    for (const auto& [id, f] : s.foragers) {
        w.put(id.value); w.put(f.enabled, 1); w.put(static_cast<unsigned>(f.mode) | (f.current_trip_liquid ? 0x80U : 0U), 1); w.put(static_cast<std::uint8_t>(f.heading), 1);
        w.put(f.decisions); w.put(f.trip_moves); w.put(f.collections); w.put(f.path_size, 4); w.put(f.memory_size, 4);
        for (const auto cell : f.path) w.cell(cell);
        for (const auto cell : f.memory) w.cell(cell);
        w.time(f.learned_at); w.put(f.last_collected.value); w.put(f.wake.value); w.put(f.action.value);
    }
    w.put(s.trails.size());
    for (const auto& [k, t] : s.trails) { w.put(k.colony.value); w.cell(k.cell); w.real(t.units); w.time(t.updated); }
    w.put(s.visits.size()); for (const auto& [cell, n] : s.visits) { w.cell(cell); w.put(n); }
    w.put(s.edges.size()); for (const auto& [edge, n] : s.edges) { w.cell(edge.a); w.cell(edge.b); w.put(n); }
    w.put(s.discoveries.size()); for (const auto& [id, d] : s.discoveries) { w.put(id.value); w.time(d.time); w.put(d.actor.value); }
}
template <typename S> void read_surface(Reader& r, S& s, const RuntimeLimits& limits) {
    if (!r.flag()) return;
    auto surface = std::make_shared<SurfaceDefinition>(); auto& c = surface->config; auto& p = surface->behavior;
    c.origin_m = r.position(); c.width = static_cast<std::uint32_t>(r.get(4)); c.height = static_cast<std::uint32_t>(r.get(4)); c.cell_size_m = r.real();
    p.trails_enabled = r.flag(); p.memory_enabled = r.flag();
    p.sensing_radius_cells = static_cast<std::uint32_t>(r.get(4)); p.route_capacity = static_cast<std::uint32_t>(r.get(4));
    p.max_trip_moves = static_cast<std::uint32_t>(r.get(4));
    p.step_duration = r.time(); p.decision_delay = r.time(); p.memory_lifetime = r.time(); p.field_interval = r.time();
    p.trail_half_life_s = r.real(); p.deposit_units = r.real(); p.trail_cap_units = r.real(); p.trail_cutoff_units = r.real();
    p.explore_weight = static_cast<std::uint32_t>(r.get(4)); p.persistence_weight = static_cast<std::uint32_t>(r.get(4));
    p.trail_weight = static_cast<std::uint32_t>(r.get(4)); validate_surface(c, p, s.config, limits);
    const auto cells = r.count(limits.surface_cells, 1);
    ensure(cells == std::uint64_t{c.width}*c.height, "surface cell count mismatch"); surface->walkable.resize(cells);
    for (auto& value : surface->walkable) value = static_cast<std::uint8_t>(r.flag());
    ensure(std::any_of(surface->walkable.begin(), surface->walkable.end(), [](auto v) { return v != 0; }), "empty walkable surface");
    s.surface = surface;
    for (const auto member : counter_fields) s.m.foraging.*member = r.get();
    s.m.foraging.deposited_units = r.real(); s.m.maintenance = {r.get()};
    ensure(std::isfinite(s.m.foraging.deposited_units) && s.m.foraging.deposited_units >= 0, "invalid cumulative trail quantity");
    const auto agents = r.count(limits.entities, 1099);
    for (std::size_t i = 0; i < agents; ++i) {
        const EntityId id{r.get()}; ForagerState f;
        f.enabled = r.flag();
        auto mode = r.get(1);
        if (tracks_trip_load(s)) {
            f.current_trip_liquid = (mode & 0x80U) != 0;
            mode &= 0x7fU;
        }
        f.mode = static_cast<BehaviorMode>(mode); f.heading = static_cast<Direction>(r.get(1));
        f.decisions = r.get(); f.trip_moves = r.get(); f.collections = r.get();
        f.path_size = static_cast<std::uint32_t>(r.get(4)); f.memory_size = static_cast<std::uint32_t>(r.get(4));
        for (auto& cell : f.path) cell = r.cell();
        for (auto& cell : f.memory) cell = r.cell();
        f.learned_at = r.time(); f.last_collected = {r.get()}; f.wake = {r.get()}; f.action = {r.get()};
        ensure(s.ants.index.contains(id) && f.mode <= BehaviorMode::Rest && f.heading <= Direction::West && (!f.current_trip_liquid || (f.enabled && f.collections && f.last_collected.value)) && f.path_size &&
            f.path_size <= p.route_capacity && f.memory_size <= p.route_capacity && f.learned_at <= s.m.now &&
            (p.memory_enabled || f.memory_size == 0) && (!f.last_collected.value || s.foods.index.contains(f.last_collected)) &&
            s.foragers.emplace(id, f).second, "invalid forager state");
    }
    const auto trail_count = r.count(limits.trail_cells, 32);
    ensure(p.trails_enabled || trail_count == 0, "trail cells in disabled treatment");
    for (std::size_t i = 0; i < trail_count; ++i) {
        const TrailKey key{{r.get()}, r.cell()}; const Trail t{r.real(), r.time()};
        ensure(s.colonies.index.contains(key.colony) && surface->open(key.cell) && std::isfinite(t.units) &&
            t.units > 0 && t.units <= p.trail_cap_units && t.updated <= s.m.now && s.trails.emplace(key, t).second, "invalid sparse trail");
    }
    const auto visits = r.count(limits.surface_cells, 16);
    for (std::size_t i = 0; i < visits; ++i) {
        const auto cell = r.cell(); const auto n = r.get();
        ensure(surface->open(cell) && s.visits.emplace(cell, n).second, "invalid coverage cell");
    }
    const auto edges = r.count(cells*2, 24);
    for (std::size_t i = 0; i < edges; ++i) {
        const EdgeKey edge{r.cell(), r.cell()}; const auto n = r.get();
        ensure(surface->open(edge.a) && surface->open(edge.b) && edge.a < edge.b && adjacent(edge.a, edge.b) && n &&
            s.edges.emplace(edge, n).second, "invalid traversed edge");
    }
    const auto discoveries = r.count(limits.entities, 24);
    for (std::size_t i = 0; i < discoveries; ++i) {
        const ResourceId resource{r.get()}; const Discovery d{r.time(), {r.get()}};
        ensure(s.foods.index.contains(resource) && s.foragers.contains(d.actor) && d.time <= s.m.now &&
            s.discoveries.emplace(resource, d).second, "invalid discovery record");
    }
    if (!s.config.continuous_spatial_motion) for (const auto& colony:s.colonies.rows)
        ensure(surface->locate(colony.nest_position).has_value(),"nest outside walkable surface");
    for (const auto& food : s.foods.rows) {
        const auto cell=ground_cell(*surface,food.position,s.config.continuous_spatial_motion);
        ensure(cell ? s.food_cells.emplace(*cell, food.id).second : sip_source(s,food.position,food.initial),
               "invalid surface food placement");
    }
    ensure(p.trails_enabled == (s.m.maintenance.value != 0), "field schedule flag mismatch");
    if (p.trails_enabled) {
        ensure(s.queue_index.contains(s.m.maintenance) && s.queue.at(s.queue_index.at(s.m.maintenance)).kind == ScheduledEvent::Kind::TrailMaintenance,
            "missing field maintenance event");
    }
    for (const auto& [id, f] : s.foragers) {
        const auto ant = s.ants.get(s.ants.index.at(id));
        const auto home=s.config.continuous_spatial_motion?std::optional{f.path[0]}:
            surface->locate(s.colonies.rows[s.colonies.index.at(ant.colony)].nest_position);
        ensure(ant.caste == Caste::Worker && (ant.stage == LifeStage::Adult || ant.stage == LifeStage::Dead) &&
            (!f.enabled || ant.alive()) && home && f.path[0]==*home, "invalid individual route origin");
        auto check_route = [&](const auto& route, std::uint32_t size) {
            for (std::size_t i = 0; i < route.size(); ++i) {
                if (i >= size) { ensure(route[i] == Cell{}, "noncanonical unused memory slot"); continue; }
                ensure(surface->open(route[i]) && (!i || adjacent(route[i-1], route[i])), "route crosses a blocked/nonlocal step");
                for (std::size_t j = 0; j < i; ++j) ensure(route[j] != route[i], "loop in erased route");
            }
        };
        check_route(f.path, f.path_size); check_route(f.memory, f.memory_size);
        if (f.memory_size) ensure(f.memory[0] == *home && f.last_collected.value &&
            ground_cell(*surface,s.foods.rows[s.foods.index.at(f.last_collected)].position,s.config.continuous_spatial_motion)==f.memory[f.memory_size-1],
            "memory has no experienced food endpoint");
        ensure(f.enabled ? ((f.wake.value != 0) != (f.action.value != 0)) : (!f.wake.value && !f.action.value), "invalid individual wake/action ownership");
        for (const auto pending : {f.wake, f.action}) if (pending.value) {
            ensure(s.queue_index.contains(pending), "missing individual pending event");
            const auto& e = s.queue.at(s.queue_index.at(pending));
            ensure(e.actor == id && ((pending == f.wake && e.kind == ScheduledEvent::Kind::Wake) ||
                (pending == f.action && e.key.phase == Phase::Resolution && e.observed_position_revision == ant.position_revision)), "foreign or stale individual event");
        }
    }
}
inline bool locally_reachable(const SurfaceDefinition& surface, Cell from, Cell to) {
    std::array<std::pair<Cell, std::uint32_t>, perception_storage_capacity> work{}; work[0] = {from, 0}; std::size_t size = 1;
    for (std::size_t i = 0; i < size; ++i) {
        if (work[i].first == to) return true;
        if (work[i].second == surface.behavior.sensing_radius_cells) continue;
        for (unsigned d = 0; d < 4; ++d) {
            const auto next = neighbor(work[i].first, static_cast<Direction>(d)); if (!surface.open(next)) continue;
            bool seen = false; for (std::size_t j = 0; j < size; ++j) if (work[j].first == next) seen = true;
            if (!seen) { ensure(size < work.size(), "perception audit overflow"); work[size++] = {next, work[i].second+1}; }
        }
    }
    return false;
}
// An occupied floor berth can shorten an individual's route. Its earlier legal
// steps are still in the journal. Rebuild that discarded prefix from committed
// outward motion, then join it to the surviving checkpoint suffix.
struct ConnectorReplay {
    std::vector<PositionM> points;
    std::size_t cursor{}, anchor{};
    bool found_suffix{}, retain_suffix{true};

    void join_suffix(const SurfaceConnector& saved) {
        if (points.back()!=saved.points[0]) return;
        if (points.size()>1) {
            for (std::uint32_t i=1;i<saved.size;++i)
                ensure(std::find(points.begin(),points.end(),saved.points[i])==points.end(),
                       "historical connector prefix overlaps its retained suffix");
        }
        points.insert(points.end(),saved.points.begin()+1,saved.points.begin()+saved.size);
        found_suffix=true;
    }
};

template <typename S> void validate_surface_evidence(const S& s) {
    if (!s.surface) {
        for (const auto& e : s.journal) ensure(e.deposited_units == 0 && !e.forgot_memory, "surface evidence without configuration");
        return;
    }
    const auto& surface = *s.surface; const auto& p = surface.behavior;
    // Social/geometry sections follow the surface section in the codec. Validate
    // mixed-space endpoints only after all authoritative configuration is read.
    const bool spatial=s.config.continuous_spatial_motion;
    const bool mixed=s.social && s.geometry;
    const bool connector=mixed_navigation(s);
    if (spatial) for (const auto& c:s.colonies.rows)
        ensure(surface_allows(surface,s.geometry!=nullptr,c.nest_position,c.nest_position),"nest outside terrain");
    for (std::size_t i=0;i<s.ants.size();++i) {
        const auto ant=s.ants.get(i);
        const bool active=s.foragers.contains(ant.id) && s.foragers.at(ant.id).enabled;
        if (spatial) ensure(surface_allows(surface,s.geometry!=nullptr,ant.position,ant.position),"ant outside terrain");
        else if (!mixed || active) ensure(surface.locate(ant.position).has_value(),"ant outside walkable surface");
    }
    for (const auto& [id,f]:s.foragers) if (f.enabled || (!mixed &&
        !(s.care_profile && s.care_profile->motion && s.care_profile->motion->integrate_autonomy && s.care.contains(id)))) {
        if (connector && s.connectors.at(id).cursor+1<s.connectors.at(id).size) continue;
        const auto cell=navigation_cell(s,s.ants.get(s.ants.index.at(id)).position);
        ensure(cell && f.path[f.path_size-1]==*cell,"invalid individual route endpoint");
    }
    typename S::Foragers audit_agents; typename S::Trails audit_trails; typename S::Visits audit_visits;
    typename S::Edges audit_edges; typename S::Discoveries audit_discoveries;
    std::map<EntityId, PositionM> positions; std::map<EntityId, FoodMass> cargo;
    std::map<ResourceId, FoodMass> remaining;
    std::map<EntityId,ConnectorReplay> routes;
    std::map<EntityId,EventId> last_connector_origin;
    if (sustained_supply(s)) for (const auto& e:s.journal)
        if (e.kind==FactKind::ForagingStarted) last_connector_origin[e.actor]=e.id;
    std::set<EntityId> soil_delivered;
    ForagingCounters counts; bool configured = false;
    const auto portable=s.ecological && s.ecological->portable_field;
    for (const auto& e : s.journal) {
        if (e.kind == FactKind::SurfaceConfigured) {
            ensure(!configured && (e.id == EventId{1} || (s.long_term && e.id==EventId{2} && s.journal.front().kind==FactKind::LongTermConfigured)) && e.position == surface.config.origin_m && !e.actor.value && !e.colony.value &&
                !e.resource.value, "invalid surface configuration evidence"); configured = true;
        }
        if (e.kind == FactKind::AntSeeded || e.kind==FactKind::AntBorn) positions[e.actor] = e.position;
        if (e.kind == FactKind::BehaviorChanged && audit_agents.contains(e.actor)) {
            auto& f=audit_agents.at(e.actor);
            f.enabled = e.payload == static_cast<std::uint64_t>(IndividualBehavior::Forage);
            f.current_trip_liquid=false;
        }
        if (e.kind == FactKind::CargoIngested) {
            if (e.resource.value) {
                ensure(social_crop(s) && audit_agents.contains(e.actor) &&
                       audit_agents.at(e.actor).last_collected == e.resource && remaining.contains(e.resource),
                       "social crop intake lacks a preceding collection from the same source");
                if (tracks_trip_load(s) && paid_liquid_sample(s,e)) audit_agents.at(e.actor).current_trip_liquid=true;
                const auto& source = s.foods.rows[s.foods.index.at(e.resource)].initial;
                ensure(liquid_food_source(s,source) && !e.transferred.protein_ug &&
                       e.transferred.total_ug() == e.transferred.water_ug + e.transferred.carbs_ug,
                       "social crop intake requires a liquid food component");
            }
            cargo[e.actor] = subtract(cargo[e.actor], e.transferred);
        }
        if (e.kind == FactKind::FoodSeeded || e.kind == FactKind::FoodPlaced) remaining[e.resource] = e.transferred;
        if (worked_exit(s) && e.kind==FactKind::SoilDropped) soil_delivered.insert(e.actor);
        if (e.kind==FactKind::ResourceReleased) remaining[e.resource]=sum(remaining[e.resource],e.transferred);
        if (e.kind==FactKind::FoundressWaterIngested || e.kind==FactKind::WorkerWaterIngested)
            remaining[e.resource]=subtract(remaining[e.resource],e.transferred);
        if (e.kind == FactKind::ForagingStarted) {
            const bool reanchored=sustained_supply(s) && e.random_value==1;
            ensure(configured && s.foragers.contains(e.actor) &&
                   audit_agents.contains(e.actor)==reanchored &&
                   e.position == positions[e.actor], "invalid autonomy activation evidence");
            if (reanchored)
                ensure(!audit_agents.at(e.actor).enabled && audit_agents.at(e.actor).path_size==1 &&
                       !cargo[e.actor].total_ug(), "connector reanchor interrupts an active trip");
            const auto home=connector?std::optional{connector_cell(e.payload)}:navigation_cell(s,e.position);
            ensure(home && surface.open(*home) && (connector || !e.payload),"invalid forager home cell");
            if (connector) {
                const auto& link=s.connectors.at(e.actor);
                const auto depot=s.colonies.rows[s.colonies.index.at(e.colony)].nest_position;
                const bool retained=!sustained_supply(s) || last_connector_origin.at(e.actor)==e.id;
                const bool nearby_refill=reachable_refill(s) && reanchored && audit_agents.at(e.actor).collections &&
                    (foraging_supply(s) ?
                       liquid_food_source(s,s.foods.rows[s.foods.index.at(audit_agents.at(e.actor).last_collected)].initial) :
                       s.foods.rows[s.foods.index.at(audit_agents.at(e.actor).last_collected)].initial.carbs_ug!=0) &&
                    within_distance(e.position,routes.at(e.actor).points[routes.at(e.actor).anchor],
                                    s.care_profile->perception_radius_m,true);
                ensure((retained && link.points[0]==e.position) ||
                       nearby_refill ||
                       (sealed_chamber(s) && within_contact(e.position,depot,s.config)) ||
                       (soil_delivered.contains(e.actor) && at_worked_site(s,e.actor,e.position)),"connector lacks local origin evidence");
                if (retained) ensure(navigation_cell(s,link.entrance())==home,"connector reaches the wrong surface cell");
                auto& route=routes[e.actor];
                route={};
                route.retain_suffix=retained;
                route.points.push_back(e.position);
                if (retained) route.join_suffix(link);
            }
            auto& f = audit_agents[e.actor];
            if (reanchored) {
                if (f.path[0]!=*home) { f.memory={}; f.memory_size=0; }
                f.trip_moves=0;
            } else {
                f.enabled=true;
                f.heading=initial_heading(s.seed,e.actor);
            }
            f.path[0]=*home; f.path_size=1;
            audit_visits.try_emplace(*home,0);
        }
        if (e.kind == FactKind::ForagingDecision) {
            if (s.ecological) {
                const auto seen=(e.random_value&1)!=0, weighted=(e.random_value&2)!=0, followed=(e.random_value&4)!=0;
                ensure((!weighted || (seen && p.trails_enabled && p.trail_weight)) &&
                       followed==(e.mode==BehaviorMode::FollowTrail) && followed==(e.reason==DecisionReason::Trail) &&
                       (!followed || weighted), "inconsistent local trail evidence");
            }
            ensure(audit_agents.contains(e.actor) && audit_agents.at(e.actor).enabled && e.position == positions[e.actor] &&
                e.reason != DecisionReason::None, "invalid individual decision evidence");
            if (connector && sealed_chamber(s) && e.mode==BehaviorMode::Deliver && e.reason==DecisionReason::NestContact) {
                auto& route=routes.at(e.actor);
                const auto depot=s.colonies.rows[s.colonies.index.at(e.colony)].nest_position;
                if (route.cursor>route.anchor && (e.position.y==depot.y || !anatomical_handoff(s))) {
                    ensure(cargo.at(e.actor).total_ug() && route.points[route.cursor]==e.position &&
                        within_contact(e.position,depot,s.config),"connector handoff lacks local paid cargo");
                    route.anchor=route.cursor;
                }
            }
            auto& f = audit_agents.at(e.actor); ++f.decisions; ++counts.decisions; f.mode = e.mode;
            if (chamber_arrival(s) && connector && e.mode==BehaviorMode::Rest && e.reason==DecisionReason::NestContact) {
                auto& route=routes.at(e.actor);
                const auto depot=s.colonies.rows[s.colonies.index.at(e.colony)].nest_position;
                ensure(route.cursor>route.anchor && route.points[route.cursor]==e.position &&
                       !cargo.at(e.actor).total_ug() && f.path_size==1 &&
                       (within_contact(e.position,depot,s.config) || (f.last_collected.value &&
                        liquid_food_source(s,s.foods.rows[s.foods.index.at(f.last_collected)].initial) &&
                        within_distance(e.position,depot,2*s.config.contact_distance_m,true))),
                       "crop handoff has no local connector berth");
                route.anchor=route.cursor;
            }
            ensure(e.payload == f.decisions, "individual RNG/decision counter mismatch");
            if (e.forgot_memory) { f.memory = {}; f.memory_size = 0; ++counts.memory_failures; }
            if (e.mode == BehaviorMode::Collect) ++counts.collection_attempts;
            if (e.resource.value) {
                const auto from=navigation_cell(s,e.position);
                ensure(remaining.contains(e.resource) && remaining[e.resource].total_ug() && from &&
                    locally_reachable(surface,*from,*ground_cell(surface,s.foods.rows[s.foods.index.at(e.resource)].position,spatial)),
                    "discovery has no local reachable food evidence");
                audit_discoveries.try_emplace(e.resource, Discovery{e.time, e.actor});
            }
        }
        if (e.kind==FactKind::BroodMoved) {
            if (spatial) ensure(surface_allows(surface,s.geometry!=nullptr,positions.at(e.actor),e.position),
                                "carried brood crossed the terrain mask");
            positions[e.actor]=e.position;
        }
        if (e.kind == FactKind::Moved) {
            const auto old=navigation_cell(s,positions[e.actor]),to=navigation_cell(s,e.position);
            const bool active=audit_agents.contains(e.actor) && audit_agents.at(e.actor).enabled;
            const bool on_connector=connector && active && e.payload==connector_move_fact;
            if (spatial) {
                ensure(surface_allows(surface,s.geometry!=nullptr,positions[e.actor],e.position) &&
                    (on_connector || !e.payload),"continuous movement history crosses the terrain mask");
                if (active && !on_connector) ensure(old && to && (*old==*to || adjacent(*old,*to)),"invalid foraging surface segment");
            } else if (!mixed || active) ensure(old && to && adjacent(*old,*to),"movement history crosses blocked/nonlocal surface");
            if (on_connector) {
                auto& route=routes.at(e.actor);
                auto& cursor=route.cursor;
                if (e.mode==BehaviorMode::Explore && cursor+1==route.points.size() && !route.found_suffix) {
                    const auto& g=s.geometry->config;
                    const auto a=quantized(route.points.back(),g), b=quantized(e.position,g);
                    const bool adjacent_cells=a && b && std::abs(a->x-b->x)+std::abs(a->y-b->y)+std::abs(a->z-b->z)==1;
                    ensure(b && (adjacent_cells || (cursor==0 && within_distance(e.position,route.points[0],g.quantum_m,true))) &&
                        std::find(route.points.begin(),route.points.end(),e.position)==route.points.end(),
                        "invalid historical connector waypoint");
                    route.points.push_back(e.position);
                    if (route.retain_suffix) route.join_suffix(s.connectors.at(e.actor));
                    ensure(route.points.size()<=p.route_capacity,"historical connector exceeds its route limit");
                }
                ensure((e.mode==BehaviorMode::Return && cursor>route.anchor) ||
                    (e.mode==BehaviorMode::Explore && cursor+1<route.points.size()),"connector history has no next waypoint");
                const auto next=e.mode==BehaviorMode::Return?cursor-1:cursor+1;
                ensure(route.points[cursor]==positions[e.actor] && route.points[next]==e.position &&
                    audit_agents.at(e.actor).mode==e.mode && e.deposited_units==0,"connector history skips a physical segment");
                cursor=next;
                if (e.mode==BehaviorMode::Return && cursor==route.anchor) audit_agents.at(e.actor).current_trip_liquid=false;
            } else if (active && (!spatial || old!=to)) {
                auto& f = audit_agents.at(e.actor); ensure(f.enabled && e.mode == f.mode, "movement behavior evidence mismatch");
                const bool loaded=cargo[e.actor].total_ug() ||
                    (foraging_supply(s) && f.current_trip_liquid && f.mode==BehaviorMode::Return);
                f.heading = direction(*old, *to); ++f.trip_moves; ++counts.moves;
                if (e.mode == BehaviorMode::Return) ++counts.return_moves;
                else if (e.mode == BehaviorMode::FollowMemory) ++counts.memory_moves;
                else if (e.mode == BehaviorMode::FollowTrail) ++counts.trail_moves;
                else ++counts.explore_moves;
                if (*old == f.path[0] && cargo[e.actor].total_ug() == 0) { ++counts.trips_started; f.trip_moves = 1; }
                auto found = std::find(f.path.begin(), f.path.begin()+f.path_size, *to);
                if (found != f.path.begin()+f.path_size) {
                    const auto n = static_cast<std::uint32_t>(found-f.path.begin()+1);
                    std::fill(f.path.begin()+n, f.path.end(), Cell{}); f.path_size = n;
                } else {
                    ensure(f.path_size < p.route_capacity, "historical return trace overflow"); f.path[f.path_size++] = *to;
                }
                if (*to == f.path[0] && !cargo[e.actor].total_ug()) { f.mode = BehaviorMode::Explore; f.trip_moves = 0; f.current_trip_liquid=false; }
                ++audit_visits[*to]; ++audit_edges[{std::min(*old, *to), std::max(*old, *to)}];
                if (e.deposited_units > 0) {
                    // The exact saturated arithmetic below validates quantity; subtraction can
                    // round slightly above deposit_units even for a valid addition.
                    ensure(p.trails_enabled && loaded, "deposit without carried food");
                    const TrailKey key{e.colony, *to}; const auto it = audit_trails.find(key);
                    const auto old_amount = it == audit_trails.end() ? 0 : trail_at(s,key.cell,it->second,e.time,portable);
                    const auto next = next_trail(p,old_amount,portable);
                    ensure(e.deposited_units == next-old_amount, "invalid saturated deposit evidence");
                    audit_trails[key] = {next, e.time}; counts.deposited_units += e.deposited_units;
                } else if (p.trails_enabled && loaded) {
                    const TrailKey key{e.colony, *to}; const auto it = audit_trails.find(key);
                    ensure(it != audit_trails.end(), "missing deposit evidence");
                    const auto old_amount=trail_at(s,key.cell,it->second,e.time,portable);
                    const auto next=next_trail(p,old_amount,portable);
                    ensure((portable ? old_amount==next : old_amount==p.trail_cap_units), "missing deposit evidence");
                    audit_trails[key] = {next, e.time};
                }
            } else ensure(e.deposited_units == 0, "non-forager deposited a trail");
            positions[e.actor] = e.position;
        }
        if (e.kind == FactKind::FoodCollected) {
            if (spatial) {
                const auto& food=s.foods.rows[s.foods.index.at(e.resource)];
                ensure(within_contact(e.position,food.position,s.config) &&
                    surface_allows(surface,s.geometry!=nullptr,e.position,food.position),"collection crosses physical surface reach");
            }
            remaining[e.resource] = subtract(remaining[e.resource], e.transferred);
            if (audit_agents.contains(e.actor)) {
                auto& f = audit_agents.at(e.actor); ensure(f.enabled, "dead forager collected");
                ++counts.collections; ++f.collections; counts.collected_outbound_moves = add(counts.collected_outbound_moves, f.trip_moves);
                if (f.last_collected == e.resource) ++counts.revisits;
                f.last_collected = e.resource; f.mode = BehaviorMode::Return;
                if (p.memory_enabled) { f.memory = f.path; f.memory_size = f.path_size; f.learned_at = e.time; }
            }
            cargo[e.actor] = sum(cargo[e.actor], e.transferred);
        }
        if (e.kind == FactKind::FoodDelivered) {
            if (!spatial) ensure(surface.locate(e.position)==surface.locate(s.colonies.rows[s.colonies.index.at(e.colony)].nest_position),
                                 "delivery crosses surface cells");
            cargo[e.actor] = subtract(cargo[e.actor], e.transferred);
            if (audit_agents.contains(e.actor)) { auto& f = audit_agents.at(e.actor); ++counts.deliveries; f.mode = BehaviorMode::Explore; f.trip_moves = 0; }
        }
        if (e.kind == FactKind::ActionRejected && audit_agents.contains(e.actor) && audit_agents.at(e.actor).enabled) {
            // Lifecycle rejections are not autonomous action attempts.
            if (e.outcome != Outcome::InvalidTransition && e.outcome != Outcome::AlreadyDead && e.outcome != Outcome::DeadActor) ++counts.failed_actions;
        }
        if (e.kind == FactKind::AntDied && audit_agents.contains(e.actor)) {
            auto& f=audit_agents.at(e.actor); f.enabled=false; f.current_trip_liquid=false;
        }
        if (e.kind == FactKind::TrailMaintenance) {
            ensure(p.trails_enabled && !e.actor.value && !e.colony.value && !e.resource.value, "invalid field maintenance fact");
            std::uint64_t removed = 0;
            for (auto i = audit_trails.begin(); i != audit_trails.end();) {
                const auto value = trail_at(s,i->first.cell,i->second,e.time,portable);
                if (value == 0) { i = audit_trails.erase(i); ++removed; }
                else { i->second = {value, e.time}; ++i; }
            }
            ensure(e.payload == removed, "invalid sparse field cleanup count");
        }
        if (e.kind != FactKind::Moved) ensure(e.deposited_units == 0, "deposit outside a real movement fact");
        if (e.kind != FactKind::ForagingDecision) ensure(!e.forgot_memory && e.reason == DecisionReason::None, "decision metadata on non-decision fact");
    }
    ensure(configured && audit_agents.size() == s.foragers.size() && counts == s.m.foraging &&
        audit_trails == s.trails && audit_visits == s.visits && audit_edges == s.edges && audit_discoveries == s.discoveries,
        "surface counters/fields disagree with committed evidence");
    for (const auto& [id, f] : s.foragers) {
        auto expected = audit_agents.at(id); expected.wake = f.wake; expected.action = f.action;
        ensure(f == expected, "individual memory/path disagrees with experienced history");
        if (connector) {
            const auto& route=routes.at(id);
            const auto& saved=s.connectors.at(id);
            ensure(route.found_suffix && route.points.size()-route.anchor==saved.size &&
                route.cursor==route.anchor+saved.cursor,"connector berth or cursor differs from committed motion");
        }
    }
}
} // namespace antworld::detail
