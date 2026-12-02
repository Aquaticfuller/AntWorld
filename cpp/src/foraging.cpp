#include "state.hpp"
#include "antworld/core/native_worker.hpp"
#include "antworld/core/native_steering.hpp"
#include "antworld/core/worker_pilot.hpp"
#include "anatomy.hpp"
#include "behavior_rng.hpp"
#include "care_internal.hpp"
#include "spatial_navigation.hpp"
#include "ecological_internal.hpp"
#include "founding_internal.hpp"
#include "social_internal.hpp"
#include "worker_motion.hpp"
#include <algorithm>

namespace antworld {
using namespace detail;
namespace {
SimTime later(SimTime now, SimTime delay) {
    if (delay.milliseconds <= 0 || now.milliseconds > INT64_MAX-delay.milliseconds)
        throw std::overflow_error("foraging schedule time exhausted");
    return {now.milliseconds+delay.milliseconds};
}
std::uint64_t next_count(std::uint64_t n) { bump(n); return n; }
}
namespace detail {
void validate_surface(const SurfaceConfig& c, const BehaviorConfig& p, const WorldConfig& world, const RuntimeLimits& limits) {
    const auto cells = std::uint64_t{c.width}*c.height;
    if (!c.width || !c.height || c.width >= static_cast<std::uint32_t>(INT32_MAX) || c.height >= static_cast<std::uint32_t>(INT32_MAX) ||
        cells > limits.surface_cells || !std::isfinite(c.cell_size_m) || c.cell_size_m <= 0 ||
        !inside(c.origin_m, world) || !inside({c.origin_m.x+(c.width-1)*c.cell_size_m, c.origin_m.y,
            c.origin_m.z+(c.height-1)*c.cell_size_m}, world)) throw std::invalid_argument("invalid surface fixture or host cell budget");
    if (p.sensing_radius_cells < 1 || p.sensing_radius_cells > 3 || p.route_capacity < 2 || p.route_capacity > route_storage_capacity ||
        p.max_trip_moves < p.route_capacity || p.max_trip_moves > 1000000 || p.step_duration.milliseconds <= 0 ||
        p.decision_delay.milliseconds <= 0 || p.field_interval.milliseconds <= 0 || p.memory_lifetime.milliseconds < 0 ||
        c.cell_size_m/(static_cast<double>(p.step_duration.milliseconds)/1000.0) > world.max_speed_m_per_s ||
        !std::isfinite(p.trail_half_life_s) || p.trail_half_life_s <= 0 ||
        !std::isfinite(p.deposit_units) || p.deposit_units <= 0 || !std::isfinite(p.trail_cap_units) || p.trail_cap_units <= 0 ||
        p.trail_cap_units > 1000000 || p.deposit_units > p.trail_cap_units || !std::isfinite(p.trail_cutoff_units) ||
        p.trail_cutoff_units <= 0 || p.trail_cutoff_units > p.trail_cap_units || !p.explore_weight ||
        p.explore_weight > 1000000 || p.persistence_weight > 1000000 || p.trail_weight > 1000000)
        throw std::invalid_argument("invalid ENGINEERING_FIXTURE behavior parameters");
}
}
void WorldRuntime::configure_surface(const SurfaceConfig& config, std::span<const Cell> blocked, const BehaviorConfig& behavior) {
    auto& s = *state_;
    if (s.surface || s.geometry || s.social || s.m.now != SimTime{} || s.m.watermark || !s.queue.empty() || !s.colonies.rows.empty() ||
        s.ants.size() || !s.foods.rows.empty()) throw std::invalid_argument("configure the surface before seeding entities or events");
    validate_surface(config, behavior, s.config, limits_);
    auto surface = std::make_shared<SurfaceDefinition>(); surface->config = config; surface->behavior = behavior;
    surface->walkable.resize(static_cast<std::size_t>(config.width)*config.height, 1);
    for (const auto cell : blocked) {
        if (!surface->contains(cell)) throw std::invalid_argument("blocked cell outside surface");
        surface->walkable[static_cast<std::size_t>(cell.z)*config.width+static_cast<std::size_t>(cell.x)] = 0;
    }
    if (std::none_of(surface->walkable.begin(), surface->walkable.end(), [](auto v) { return v != 0; }))
        throw std::invalid_argument("surface has no walkable cell");
    Transaction tx(s, limits_); s.surface = surface;
    WorldEvent fact; fact.kind = FactKind::SurfaceConfigured; fact.position = config.origin_m; tx.fact(fact);
    if (behavior.trails_enabled) {
        ScheduledEvent e; e.kind = ScheduledEvent::Kind::TrailMaintenance;
        e.key = {later(s.m.now, behavior.field_interval), Phase::Environment, 1, 0, 0}; e.issued_at = s.m.now;
        s.m.maintenance = tx.insert(e);
    }
    tx.commit();
}
void WorldRuntime::start_foraging(AntRef ref) {
    if (state_->physiology.contains(ref.id) && ref.world == state_->world) { set_behavior(ref, IndividualBehavior::Forage); return; }
    auto& s = *state_; const auto ant = query_ant(ref);
    if (!s.surface || !ant || s.foragers.contains(ref.id) ||
        ant->stage != LifeStage::Adult || ant->caste != Caste::Worker || ant->carried_food.total_ug() || !ant->carrying_capacity_ug)
        throw std::invalid_argument("invalid autonomous worker seed");
    for (const auto& [key, e] : s.queue) {
        (void)key;
        if (e.actor == ant->id && e.key.phase == Phase::Resolution)
            throw std::invalid_argument("cannot activate a worker with externally pending actions");
    }
    Transaction tx(s, limits_);
    ForagerState f;
    prepare_forager(tx,*ant,f);
    f.enabled=true;
    ScheduledEvent wake; wake.kind = ScheduledEvent::Kind::Wake; wake.actor = ant->id;
    // Initial setup retains its zero-time wake. A dormant individual's first
    // activation later in the run cannot reopen an already executed phase.
    const auto wake_time = s.m.now == SimTime{} && !s.m.watermark ? s.m.now : later(s.m.now, s.surface->behavior.decision_delay);
    wake.key = {wake_time, Phase::Perception, 0, 0, 0}; wake.issued_at = s.m.now;
    f.wake = tx.insert(wake); tx.foragers.set(ant->id, f);
    tx.fact(forager_started(*ant,f.path[0],mixed_navigation(s)));
    tx.commit();
}
LocalObservation WorldRuntime::sense(AntRef ref) const {
    const auto& s = *state_; const auto ant = query_ant(ref);
    if (!s.surface || !ant) throw std::invalid_argument("local sensing requires an existing surface ant");
    const auto at=navigation_cell(s,ant->position);
    if (!at) throw std::invalid_argument("ant is not at a walkable surface cell");
    const auto& p = s.surface->behavior;
    const auto portable = s.ecological && s.ecological->portable_field;
    LocalObservation result; result.time = s.m.now; result.current = *at;
    if (s.config.continuous_spatial_motion) {
        const auto f=s.foragers.find(ref.id);
        if (f!=s.foragers.end() && f->second.path_size>1 && f->second.heading<Direction::None)
            result.previous_step=static_cast<Direction>((static_cast<unsigned>(f->second.heading)+2)%4);
    }
    for (unsigned d = 0; d < 4; ++d) {
        const auto dir = static_cast<Direction>(d); const auto c = neighbor(*at, dir);
        if (!s.surface->open(c) || !spatially_clear(ant->position,navigation_waypoint(s,ref.id,c),body_half(ant->id))) continue;
        double trail = 0;
        if (p.trails_enabled) {
            const auto found = s.trails.find({ant->colony, c});
            if (found != s.trails.end()) trail = trail_at(s, c, found->second, s.m.now, portable);
        }
        result.steps[result.step_count++] = {c, dir, trail};
    }
    struct Sample { Cell cell; std::uint32_t distance; Direction first; };
    std::array<Sample, perception_storage_capacity> sampled{};
    sampled[0] = {*at, 0, Direction::None}; std::uint32_t size = 1;
    for (std::uint32_t i = 0; i < size; ++i) {
        const auto sample = sampled[i];
        const auto physical_sample=s.config.continuous_spatial_motion && !i?ant->position:
            navigation_waypoint(s,ref.id,sample.cell);
        // A bounded local index lookup, never a scan or nearest-neighbor query of all food.
        const auto found = s.food_cells.find(sample.cell);
        if (found!=s.food_cells.end()) {
            const auto& food=s.foods.rows[s.foods.index.at(found->second)];
            if (food.remaining.total_ug() && (!s.config.continuous_spatial_motion || spatially_clear(physical_sample,food.position)))
                result.food[result.food_count++]={found->second,sample.cell,sample.distance,sample.first};
        }
        if (sample.distance == p.sensing_radius_cells) continue;
        for (unsigned d = 0; d < 4; ++d) {
            const auto dir = static_cast<Direction>(d); const auto cell = neighbor(sample.cell, dir);
            if (!s.surface->open(cell) || !spatially_clear(physical_sample,navigation_waypoint(s,ref.id,cell),
                s.config.continuous_spatial_motion?body_half(ref.id):0)) continue;
            bool seen = false; for (std::uint32_t j = 0; j < size; ++j) if (sampled[j].cell == cell) seen = true;
            if (seen) continue;
            if (size == sampled.size()) throw std::logic_error("local perception capacity exceeded");
            sampled[size++] = {cell, sample.distance+1, sample.distance ? sample.first : dir};
        }
    }
    result.sampled_cells = size; return result;
}
void WorldRuntime::resolve_wakes(Transaction& tx, const std::vector<ScheduledEvent>& wakes) {
    auto& s = *state_; const auto& config = s.surface->behavior;
    struct Ready {
        ScheduledEvent event;
        LocalObservation local;
        BehaviorDecision decision;
        PositionM destination;
        bool connector_return{},connector_clock{},dock_here{},wall_delivery{},leave_berth{};
        bool depot_alignment_step{};
        std::uint64_t cargo_meal_ug{};
    };
    std::vector<Ready> ready(0); ready.reserve(wakes.size());
    // Freeze all local observations before committing any decisions or proposals.
    for (const auto& e : wakes) {
        const auto& f = s.foragers.at(e.actor); const auto ant = s.ants.get(s.ants.index.at(e.actor));
        if (!f.enabled || !ant.alive() || f.wake != e.id) throw std::logic_error("stale autonomous wake");
        Ready r;
        r.event=e;
        const auto it=s.connectors.find(ant.id);
        const auto* link=it==s.connectors.end() || it->second.size==1?nullptr:&it->second;
        const bool loaded=ant.carried_food.total_ug()!=0;
        const auto connector=[&](bool returning) {
            r.connector_return=returning;
            r.connector_clock=true;
            if (returning && link->cursor==0) {
                r.decision.action=loaded?ActionKind::DeliverFood:ActionKind::Rest;
                r.decision.mode=loaded?BehaviorMode::Deliver:BehaviorMode::Rest;
                r.decision.reason=loaded?DecisionReason::NestContact:DecisionReason::NoLegalStep;
                if (loaded && depot_alignment(s)) {
                    const auto depot=s.colonies.rows[s.colonies.index.at(ant.colony)].nest_position;
                    r.wall_delivery=depot_alignment_leg(link->points[1],ant.position,depot,s.geometry->config.quantum_m,s.config);
                }
                return;
            }
            const auto at_entrance=link->cursor+1==link->size;
            r.destination=returning && at_entrance && ant.position!=link->entrance()?link->entrance():
                link->points[returning?link->cursor-1:link->cursor+1];
            if (sustained_supply(s) && !returning && !loaded &&
                (!spatially_clear(ant.position,r.destination,body_half(ant.id)) ||
                 !clear_worker_traffic(ant,r.destination,body_half(ant.id)))) {
                if (link->cursor) {
                    const auto previous=link->points[link->cursor-1];
                    if (spatially_clear(ant.position,previous,body_half(ant.id)) &&
                        clear_worker_traffic(ant,previous,body_half(ant.id))) {
                        r.destination=previous;
                        r.connector_return=true;
                        r.decision.action=ActionKind::Move;
                        r.decision.mode=BehaviorMode::Return;
                        r.decision.reason=DecisionReason::HomeTrace;
                        return;
                    }
                }
                r.decision.reason=DecisionReason::NoLegalStep;
                return;
            }
            if (familiar_return(s) && returning && !loaded && !at_entrance && at_foraging_home(ant) &&
                !clear_worker_traffic(ant,r.destination,body_half(ant.id))) {
                const auto outward=link->points[link->cursor+1];
                if (spatially_clear(ant.position,outward,body_half(ant.id)) &&
                    clear_worker_traffic(ant,outward,body_half(ant.id))) {
                    r.destination=outward;
                    r.decision.action=ActionKind::Move;
                    r.decision.mode=BehaviorMode::Explore;
                    r.decision.reason=DecisionReason::NestContact;
                    r.leave_berth=true;
                    return;
                }
            }
            if (sealed_chamber(s) && returning && loaded && !at_entrance) {
                const auto depot=s.colonies.rows[s.colonies.index.at(ant.colony)].nest_position;
                const bool off_floor=ant.position.y!=depot.y;
                const bool center_contact=within_contact(ant.position,depot,s.config);
                const auto contact=sustained_supply(s)?depot_mouth_target(ant,depot):depot;
                const bool can_unload=off_floor ? wall_handoff(s) && (anatomical_handoff(s) || center_contact) &&
                    mouth_at_supply(ant,contact) : center_contact;
                const bool chamber_bound=chamber_return(s) && off_floor && s.physiology.at(ant.id).crop.carbs_ug &&
                    spatially_clear(ant.position,r.destination,body_half(ant.id)) &&
                    clear_worker_traffic(ant,r.destination,body_half(ant.id));
                if (!chamber_bound && can_unload && spatially_clear(ant.position,depot) &&
                    (protected_founding(s) || !clear_worker_traffic(ant,r.destination,body_half(ant.id)))) {
                    // The carrier has already reached the local handoff
                    // area. Reuse its real ingress route from this berth.
                    r.decision.action=ActionKind::DeliverFood;
                    r.decision.mode=BehaviorMode::Deliver;
                    r.decision.reason=DecisionReason::NestContact;
                    r.dock_here=!(off_floor && anatomical_handoff(s));
                    r.wall_delivery=off_floor;
                    return;
                }
                if (depot_alignment(s) && link->cursor==1 && !chamber_bound && !can_unload && off_floor && center_contact &&
                    ant.carried_food.protein_ug==ant.carried_food.total_ug() && spatially_clear(ant.position,depot)) {
                    // ENGINEERING_FIXTURE. The last vertical leg may be
                    // occupied. Check a short lateral placement at the same
                    // pantry with the loaded body and the actual mouth reach.
                    const auto view=geometry_view(s,limits_);
                    const auto quantum=s.geometry->config.quantum_m;
                    constexpr auto rings=static_cast<int>(depot_alignment_limit_m/micro_step_m);
                    for (int ring=1;ring<=rings;++ring) for (int x=-ring;x<=ring;++x) for (int z=-ring;z<=ring;++z) {
                        if (std::max(std::abs(x),std::abs(z))!=ring) continue;
                        auto stance=ant;
                        stance.position=snap_micro(translated(ant.position,{x*micro_step_m,0,z*micro_step_m}));
                        if (!depot_alignment_leg(ant.position,stance.position,depot,quantum,s.config) ||
                            !clear_worker_site(ant,stance.position,true) || !spatially_clear(stance.position,depot)) continue;
                        const auto facing=segment_heading(s,ant.id,ant.position,stance.position);
                        const auto pose=body_pose(stance,facing,attachment(view,stance,facing));
                        const auto patch=feeding_patch_point(pose.mouth_m,depot);
                        const auto tip=variable_conditions(s) && spatially_clear(depot,patch) ? patch : depot;
                        if (!supply_in_reach(pose,tip) || !spatially_clear(pose.mouth_m,tip)) continue;
                        r.destination=stance.position;
                        r.decision.action=ActionKind::Move;
                        r.decision.mode=BehaviorMode::Return;
                        r.decision.reason=DecisionReason::NestContact;
                        r.depot_alignment_step=true;
                        return;
                    }
                }
            }
            if (spatially_clear(ant.position,r.destination,body_half(ant.id))) {
                r.decision.action=ActionKind::Move;
                r.decision.mode=returning?BehaviorMode::Return:BehaviorMode::Explore;
                r.decision.reason=returning?DecisionReason::HomeTrace:DecisionReason::Search;
            }
        };
        if (mouth_access(s) && loaded && f.last_collected.value && s.founding_reserves.contains(ant.id) &&
            (f.mode==BehaviorMode::Return || sustained_supply(s))) {
            const auto& source=s.foods.rows[s.foods.index.at(f.last_collected)];
            const bool at_source=f.mode==BehaviorMode::Return && within_contact(ant.position,source.position,s.config) &&
                spatially_clear(ant.position,source.position);
            if (at_source || sustained_supply(s)) {
                const auto p=*query_physiology({s.world,ant.id});
                const auto demand=at_source?nutrient_demand(p,ant.stage):
                    founding_resupply_shortfall(s.founding->profile,p,*query_founding({s.world,ant.id}),false,p.config.absorption_period);
                auto need=social_crop_intake(s,ant,p);
                if (!need.total_ug()) need=ingredient_min(ant.carried_food,demand);
                r.cargo_meal_ug=std::min({need.total_ug(),p.config.transfer_limit_ug,p.config.crop_capacity_ug-p.crop.total_ug()});
            }
        }
        if (r.cargo_meal_ug) {
            // Debit owned cargo during an individual feeding stop.
            r.decision.mode=BehaviorMode::Rest;
            r.decision.reason=DecisionReason::LocalFood;
        } else if (link && (link->returning || link->cursor+1<link->size)) connector(link->returning);
        else {
            r.local=sense({s.world,e.actor});
            std::optional<std::pair<ResourceId,PositionM>> pickup_stance;
            if (private_sampling_trip(s,ant)) {
                auto& cues=r.local;
                const auto end=cues.food.begin()+cues.food_count;
                cues.food_count=static_cast<std::uint32_t>(std::remove_if(cues.food.begin(),end,[&](const FoodCue& cue) {
                    const auto& source=s.foods.rows[s.foods.index.at(cue.resource)];
                    return !liquid_food_source(s,source.remaining);
                })-cues.food.begin());
            }
            if (checked_surface_food(s) && !loaded) {
                // Distance zero means the food shares the raster cell.
                // A blocked physical approach must not eclipse the other
                // local choices. Check this cue again at the next wake.
                auto& cues=r.local;
                const auto half=body_half(ant.id);
                const auto end=cues.food.begin()+cues.food_count;
                const auto admitted=std::remove_if(cues.food.begin(),end,[&](const FoodCue& cue) {
                    if (cue.distance_cells) return false;
                    const auto& food=s.foods.rows[s.foods.index.at(cue.resource)];
                    const PositionM approach{food.position.x,ant.position.y,food.position.z};
                    const bool at_food=within_contact(ant.position,food.position,s.config) &&
                        spatially_clear(ant.position,food.position);
                    if (s.geometry && loaded_pickup_stance(s) && (!contact_pickup_stance(s) || at_food)) {
                        // CollectFood validates the footprint after pickup. A worker
                        // that can touch the food may lack room to take the load.
                        const auto loaded_half=s.geometry->config.loaded_half_q;
                        const auto can_pick_up=[&](PositionM site) {
                            auto stance=ant;
                            stance.position=site;
                            return within_contact(site,food.position,s.config) &&
                                spatially_clear(site,food.position) && spatially_clear(site,site,loaded_half) &&
                                clear_worker_traffic(stance,site,loaded_half);
                        };
                        if (can_pick_up(ant.position)) return false;
                        const auto try_stance=[&](PositionM site) {
                            if (site==ant.position || navigation_cell(s,site)!=cue.cell ||
                                !can_pick_up(site) || !spatially_clear(ant.position,site,half) ||
                                !clear_worker_traffic(ant,site,half)) return false;
                            pickup_stance.emplace(cue.resource,site);
                            return true;
                        };
                        // Local pose search in the observed food cell.
                        for (const auto steps:{1,2,4,8,16}) {
                            for (std::uint8_t direction=1;direction<=8;++direction) {
                                const auto offset=scale(body_heading(direction),steps*micro_step_m);
                                if (try_stance(snap_micro(translated(ant.position,offset)))) return false;
                            }
                        }
                        return !try_stance(approach);
                    }
                    if (at_food) return false;
                    return !within_contact(approach,food.position,s.config) ||
                        !spatially_clear(ant.position,approach,half) ||
                        !spatially_clear(approach,food.position) || !clear_worker_traffic(ant,approach,half);
                });
                cues.food_count=static_cast<std::uint32_t>(admitted-cues.food.begin());
            }
            const auto decide=[&](const ForagerState& routes,const LocalObservation& cues) {
                if (local_crop_return(s) && !loaded && local_founding_provisioning(s,ant.id) &&
                    routes.trip_moves && routes.last_collected.value && (!tracks_trip_load(s) || routes.current_trip_liquid) &&
                    cues.current!=routes.path[0] &&
                    (foraging_supply(s) ? liquid_food_source(s,s.foods.rows[s.foods.index.at(routes.last_collected)].initial) :
                       s.foods.rows[s.foods.index.at(routes.last_collected)].initial.carbs_ug!=0) &&
                    ((reachable_refill(s) && routes.current_trip_liquid) ||
                     founding_gift_supply(s.founding->profile,*query_physiology({s.world,ant.id})).carbs_ug)) {
                    // A liquid social load is internal. Retrace the worker's own outbound path.
                    auto returning=routes;
                    returning.mode=BehaviorMode::Return;
                    return choose_behavior(s.seed,e.actor,false,returning,cues,config,s.ecological.has_value());
                }
                return choose_behavior(s.seed,e.actor,loaded,routes,cues,config,s.ecological.has_value());
            };
            const auto pick_surface_action=[&] {
                if (pilot_controls(ant.id)) return pilot_foraging(e,ant,r.local);
                if (!local_founding_feeding(s) || loaded || !local_founding_provisioning(s,ant.id))
                    return decide(f,r.local);
                const auto p=*query_physiology({s.world,ant.id});
                const auto needs=founding_resupply_shortfall(s.founding->profile,p,*query_founding({s.world,ant.id}),
                                                            false,p.config.absorption_period);
                if (foraging_supply(s) && !f.current_trip_liquid && f.mode!=BehaviorMode::Return) {
                    const auto room=p.config.crop_capacity_ug-p.crop.total_ug();
                    auto routes=f;
                    if (!room && private_sampling_trip(s,ant)) {
                        if (link && r.local.current==f.path[0]) {
                            connector(true);
                            return r.decision;
                        }
                        routes.mode=BehaviorMode::Return;
                        return decide(routes,r.local);
                    }
                    // ENGINEERING_FIXTURE. A bounded portion of outings
                    // samples another kind of food. A short-lived objective
                    // uses this worker's own intake count and sensed food.
                    const bool water=needs.water_ug || (!needs.carbs_ug && room && f.collections%4==2);
                    const bool protein=!needs.carbs_ug && !water && f.collections%4==1 &&
                        !private_sampling_trip(s,ant);
                    if ((water || protein) && f.trip_moves<config.route_capacity/2) {
                        const auto suitable=[&](FoodMass stock) {
                            return water ? pure_water_stock(stock) : stock.protein_ug && !stock.carbs_ug && !stock.water_ug;
                        };
                        auto cues=r.local;
                        const auto end=cues.food.begin()+cues.food_count;
                        const auto found=std::remove_if(cues.food.begin(),end,[&](const FoodCue& cue) {
                            return !suitable(s.foods.rows[s.foods.index.at(cue.resource)].remaining);
                        });
                        cues.food_count=static_cast<std::uint32_t>(found-cues.food.begin());
                        if (routes.last_collected.value && !suitable(s.foods.rows[s.foods.index.at(routes.last_collected)].initial))
                            routes.memory_size=0;
                        return decide(routes,cues);
                    }
                }
                if (rate_limited_uptake(s) && (needs.water_ug || needs.carbs_ug)) {
                    // An empty crop is not a cue for an arbitrary dry load.
                    // Only currently sensed sources can qualify by available
                    // ingredients. Memory contains the last source's type.
                    const auto satisfies=[&](FoodMass contents) {
                        return needs.water_ug ? contents.water_ug!=0 : contents.carbs_ug!=0;
                    };
                    auto cues=r.local;
                    const auto end=cues.food.begin()+cues.food_count;
                    const auto matching=std::remove_if(cues.food.begin(),end,[&](const FoodCue& cue) {
                        return !satisfies(s.foods.rows[s.foods.index.at(cue.resource)].remaining);
                    });
                    cues.food_count=static_cast<std::uint32_t>(matching-cues.food.begin());
                    auto routes=f;
                    if (routes.last_collected.value && !satisfies(s.foods.rows[s.foods.index.at(routes.last_collected)].initial))
                        routes.memory_size=0;
                    return decide(routes,cues);
                }
                if ((!needs.carbs_ug && !sustained_supply(s)) || needs.water_ug) return decide(f,r.local);
                // Water need takes priority for a dehydrating worker.
                // Hydrated workers can continue searching beyond pure water.
                const auto pure_water=[&](ResourceId id) {
                    const auto stock=s.foods.rows[s.foods.index.at(id)].initial;
                    return stock.water_ug && stock.total_ug()==stock.water_ug;
                };
                auto cues=r.local;
                const auto end=cues.food.begin()+cues.food_count;
                cues.food_count=static_cast<std::uint32_t>(std::remove_if(cues.food.begin(),end,
                    [&](const FoodCue& cue){return pure_water(cue.resource);})-cues.food.begin());
                auto routes=f;
                if (routes.last_collected.value && pure_water(routes.last_collected)) routes.memory_size=0;
                return decide(routes,cues);
            };
            const auto pick_payable_surface_action=[&] {
                const auto selected=pick_surface_action();
                if (selected.action!=ActionKind::CollectFood || loaded || !crop_exchange(s)) return selected;
                const auto* policy=NativeWorkerSession::active_for(*this,ant.id);
                if (!policy || !policy->capacity_guard_) return selected;
                const auto body=query_physiology({s.world,ant.id});
                if (!body || body->crop.total_ug()!=body->config.crop_capacity_ug) return selected;
                const auto& source=s.foods.rows[s.foods.index.at(selected.resource)];
                if (!liquid_food_source(s,source.initial)) return selected;
                if (!private_sampling_trip(s,ant)) {
                    const auto soil=carried_soil_ug(ant.id);
                    const auto room=soil<ant.carrying_capacity_ug ? ant.carrying_capacity_ug-soil : 0U;
                    const auto sample=portion(source.remaining,std::min(room,source.remaining.total_ug()));
                    // The ordinary collector may still pay for the dry part of a mixed source.
                    if (sample.protein_ug || sample.other_ug) return selected;
                }
                // This intake is already capacity-blocked. Keep the loaded
                // crop and use the worker's own return trace. With no local
                // return segment, an ordinary rest preserves the next review.
                if (r.local.current==f.path[0]) {
                    if (!link) return BehaviorDecision{};
                    r.decision={};
                    connector(true);
                    return r.decision;
                }
                auto returning=f;
                returning.mode=BehaviorMode::Return;
                return choose_behavior(s.seed,e.actor,false,returning,r.local,config,s.ecological.has_value());
            };
            r.decision=pick_payable_surface_action();
            const auto half=body_half(ant.id);
            const auto alternate_landing=[&](Cell cell,PositionM direct,double stride) -> std::optional<PositionM> {
                for (std::uint8_t direction=1;direction<=8;++direction) {
                    const auto site=snap_micro(translated(direct,scale(body_heading(direction),stride)));
                    if (navigation_cell(s,site)==cell && spatially_clear(ant.position,site,half) &&
                        clear_worker_traffic(ant,site,half)) return site;
                }
                return {};
            };
            std::optional<PositionM> landing;
            if (surface_traffic(s) && r.decision.action==ActionKind::Move && !r.connector_clock) {
                const auto direct=navigation_waypoint(s,ant.id,r.decision.destination);
                if (!clear_worker_traffic(ant,direct,half)) {
                    if (r.decision.mode==BehaviorMode::Return ||
                        (surface_food_return(s) && r.decision.reason==DecisionReason::LocalFood)) {
                        // ENGINEERING_FIXTURE. The trace identifies a cell.
                        // Try a physically clear stance within that cell.
                        landing=alternate_landing(r.decision.destination,direct,s.surface->config.cell_size_m/4);
                    }
                    if (!landing && r.decision.mode!=BehaviorMode::Return) {
                        // A food cue whose only observed first step is occupied
                        // cannot monopolize every wake. Re-evaluate the remaining
                        // local choices without revealing new food or drawing RNG state.
                        auto& local=r.local;
                        const auto steps_end=local.steps.begin()+local.step_count;
                        const auto clear_end=std::remove_if(local.steps.begin(),steps_end,[&](const LocalStep& step) {
                            return !clear_worker_traffic(ant,navigation_waypoint(s,ant.id,step.cell),half);
                        });
                        local.step_count=static_cast<std::uint32_t>(clear_end-local.steps.begin());
                        const auto food_end=local.food.begin()+local.food_count;
                        local.food_count=static_cast<std::uint32_t>(std::remove_if(local.food.begin(),food_end,[&](const FoodCue& food) {
                            return food.distance_cells && std::none_of(local.steps.begin(),clear_end,[&](const LocalStep& step) {
                                return step.direction==food.first_step;
                            });
                        })-local.food.begin());
                        r.decision=pick_payable_surface_action();
                    }
                }
            }
            if (link && r.decision.action==ActionKind::DeliverFood) connector(true);
            else if (r.decision.action==ActionKind::Move && !r.connector_return)
                r.destination=landing.value_or(navigation_waypoint(s,ant.id,r.decision.destination));
            else if (s.config.continuous_spatial_motion && r.decision.action==ActionKind::CollectFood) {
                const auto& food=s.foods.rows[s.foods.index.at(r.decision.resource)];
                if (pickup_stance && pickup_stance->first==r.decision.resource) {
                    r.destination=pickup_stance->second;
                    r.decision.action=ActionKind::Move;
                    r.decision.mode=BehaviorMode::Explore;
                    r.decision.reason=DecisionReason::LocalFood;
                } else if (!within_contact(ant.position,food.position,s.config)) {
                    r.destination={food.position.x,ant.position.y,food.position.z};
                    const bool reach=within_contact(r.destination,food.position,s.config) &&
                        spatially_clear(ant.position,r.destination,body_half(ant.id)) &&
                        spatially_clear(r.destination,food.position);
                    r.decision.action=reach?ActionKind::Move:ActionKind::Rest;
                    r.decision.mode=reach?BehaviorMode::Explore:BehaviorMode::Rest;
                    r.decision.reason=reach?DecisionReason::LocalFood:DecisionReason::NoLegalStep;
                }
            } else if (s.config.continuous_spatial_motion && r.decision.action==ActionKind::DeliverFood) {
                const auto nest=s.colonies.rows[s.colonies.index.at(ant.colony)].nest_position;
                if (!within_contact(ant.position,nest,s.config)) {
                    r.destination=nest;
                    r.decision.action=ActionKind::Move;
                    r.decision.mode=BehaviorMode::Return;
                    r.decision.reason=DecisionReason::HomeTrace;
                }
            }
            if (surface_food_return(s) && !r.connector_clock && f.path_size>2 &&
                (loaded || f.current_trip_liquid) && (r.decision.action==ActionKind::Rest ||
                 (r.decision.mode==BehaviorMode::Return && !clear_worker_traffic(ant,r.destination,half)))) {
                // A blocked predecessor need not hide a different,
                // presently reachable stretch of this worker's own trace.
                const auto end=r.local.steps.begin()+r.local.step_count;
                for (auto i=f.path_size-2;i>0;--i) {
                    const auto cell=f.path[i-1];
                    if (std::none_of(r.local.steps.begin(),end,[&](const LocalStep& step){return step.cell==cell;}))
                        continue;
                    const auto direct=navigation_waypoint(s,ant.id,cell);
                    std::optional<PositionM> site;
                    for (const double fraction:{0.,.1,.25,.375}) {
                        site=alternate_landing(cell,direct,fraction*s.surface->config.cell_size_m);
                        if (site) break;
                    }
                    if (!site) continue;
                    r.destination=*site;
                    r.decision.action=ActionKind::Move;
                    r.decision.destination=cell;
                    r.decision.mode=BehaviorMode::Return;
                    r.decision.reason=DecisionReason::HomeTrace;
                    break;
                }
            }
        }
        // An outbound collector at its own entrance can carry an already
        // paid social crop home when the approach to a local feeder is busy.
        // Reuse the private return trace and every ordinary collision check.
        if (yielding_return(s) && link && !link->returning && link->cursor+1==link->size &&
            ant.position==link->entrance() && !loaded && f.last_collected.value &&
            (!tracks_trip_load(s) || f.current_trip_liquid) && local_founding_provisioning(s,ant.id) &&
            r.decision.action==ActionKind::Move && r.decision.reason==DecisionReason::LocalFood &&
            !clear_worker_traffic(ant,r.destination,body_half(ant.id)) &&
            founding_gift_supply(s.founding->profile,*query_physiology({s.world,ant.id})).carbs_ug &&
            spatially_clear(ant.position,link->points[link->cursor-1],body_half(ant.id)) &&
            clear_worker_traffic(ant,link->points[link->cursor-1],body_half(ant.id)))
            connector(true);
        const bool blocked_at_entrance=blocked_surface_retreat(s) && link && ant.position==link->entrance() &&
            f.path_size==1 && r.decision.action==ActionKind::Rest && r.decision.reason==DecisionReason::NoLegalStep;
        if (blocked_feeder_return(s) && link && !r.connector_return && !link->returning && link->cursor+1==link->size &&
            !loaded && f.last_collected.value && local_founding_provisioning(s,ant.id) &&
            (blocked_at_entrance || (r.decision.action==ActionKind::Move && r.decision.reason==DecisionReason::LocalFood &&
             !clear_worker_traffic(ant,r.destination,body_half(ant.id)))) &&
            (payable_blocked_return(s) || s.foods.rows[s.foods.index.at(f.last_collected)].initial.carbs_ug) &&
            founding_gift_supply(s.founding->profile,*query_physiology({s.world,ant.id})).carbs_ug) {
            // Return the usable remnant of a paid cargo when a local pickup
            // or all available steps from the entrance are blocked.
            // A pure-water pickup can be the latest source of a worker
            // that still has paid sugar from an earlier collection.
            const auto at_entrance=ant.position==link->entrance();
            const auto steps_end=r.local.steps.cbegin()+r.local.step_count;
            const auto home_on_trace=f.path_size==2 && std::any_of(r.local.steps.cbegin(),steps_end,
                [&](const LocalStep& step) {return step.cell==f.path[0];});
            const auto to=at_entrance?link->points[link->cursor-1]:link->entrance();
            if ((home_on_trace || within_distance(ant.position,to,s.care_profile->perception_radius_m,true)) &&
                spatially_clear(ant.position,to,body_half(ant.id)) && clear_worker_traffic(ant,to,body_half(ant.id)))
                connector(true);
        }
        // ENGINEERING_FIXTURE. A worker can keep proposing the same surface
        // move even when its body cannot execute it. Treat that occupied
        // leg as waiting when considering a checked ingress sidestep.
        const bool blocked_on_raster=surface_conflict_yield(s) && link && !link->returning &&
            link->cursor+1==link->size && !loaded && f.mode==BehaviorMode::Rest &&
            r.decision.action==ActionKind::Move && !r.connector_return &&
            navigation_cell(s,ant.position)==f.path[0] &&
            !clear_worker_traffic(ant,r.destination,body_half(ant.id));
        // An occupied return step is still a Move proposal here. The
        // transaction will turn it into a wait. Let a crop-only carrier
        // clear a visible nestmate's shaft lip before claiming its own.
        const bool blocked_crop_return=paid_return_yield(s) && f.current_trip_liquid &&
            r.decision.action==ActionKind::Move && r.decision.mode==BehaviorMode::Return &&
            !r.connector_return && !clear_worker_traffic(ant,r.destination,body_half(ant.id));
        const bool waiting_at_surface=liquid_berth_yield(s) &&
            (r.decision.action==ActionKind::Rest || blocked_on_raster || blocked_crop_return) &&
            navigation_cell(s,ant.position).has_value();
        // A loaded worker can be waiting to enter before a return step
        // succeeds and marks the connector as inbound. Allow the same
        // checked clearance movement while retaining the real cargo.
        const bool blocked_entry_intent=loaded_entrance_yield(s) && loaded && f.mode==BehaviorMode::Rest;
        const bool waiting_to_enter=return_lane_yield(s) && link && (link->returning || blocked_entry_intent) &&
            link->cursor+1==link->size &&
            (ant.position!=link->entrance() || (entrance_queue_clearance(s) && link->returning)) &&
            navigation_cell(s,ant.position)==f.path[0] && r.connector_return && !r.cargo_meal_ug &&
            (r.decision.action==ActionKind::Rest || (r.decision.action==ActionKind::Move &&
             !clear_worker_traffic(ant,r.destination,body_half(ant.id))));
        const auto approach_entrance=[&]() -> std::optional<PositionM> {
            if (!return_approach(s) || !waiting_to_enter) return {};
            const auto entrance=link->entrance();
            const auto half=body_half(ant.id);
            if (!spatially_clear(ant.position,entrance,half)) return {};
            const auto remaining=displacement(entrance,ant.position);
            // ENGINEERING_FIXTURE. Advance along the clear prefix of a
            // known surface leg before waiting for a nearby body to move.
            // Stop short of the entrance until its whole sweep is clear.
            for (const double fraction:entrance_approach_fractions) {
                const auto site=snap_micro(translated(ant.position,scale(remaining,fraction)));
                if (site==ant.position || site==entrance || navigation_cell(s,site)!=f.path[0] ||
                    !spatially_clear(ant.position,site,half) || !clear_worker_traffic(ant,site,half)) continue;
                return site;
            }
            return {};
        };
        if (waiting_to_enter ||
            (berth_yield(s) && link && !r.connector_return && !link->returning && link->cursor+1==link->size &&
             (ant.position==link->entrance() || waiting_at_surface) && !loaded)) {
            auto step=surface_berth_yield(ant);
            const bool yielding=step.has_value();
            if (!step) step=approach_entrance();
            if (step) {
                // These short surface movements retain the return
                // trace, cursor and all cargo.
                if (waiting_to_enter) {
                    r.connector_clock=false;
                    r.connector_return=false;
                }
                r.destination=*step;
                r.decision.action=ActionKind::Move;
                r.decision.mode=yielding?BehaviorMode::Explore:BehaviorMode::Return;
                r.decision.reason=yielding?DecisionReason::Search:DecisionReason::HomeTrace;
            }
        }
        // A return to the chamber can end at a valid contact berth when the
        // remaining connector is blocked and a local recipient can be reached.
        if (chamber_contact_return(s) && link && link->returning && link->cursor && link->cursor+1<link->size &&
            !loaded && f.path_size==1 && (f.current_trip_liquid || (chamber_arrival(s) && experienced_liquid_collector(s,ant.id))) &&
            local_founding_provisioning(s,ant.id) &&
            s.autonomy.contains(ant.id) && ant.position==link->points[link->cursor] &&
            (r.decision.action==ActionKind::Rest || (r.decision.action==ActionKind::Move &&
             !clear_worker_traffic(ant,r.destination,body_half(ant.id))))) {
            const auto depot=s.colonies.rows[s.colonies.index.at(ant.colony)].nest_position;
            const bool floor_berth=ant.position.y==depot.y && within_contact(ant.position,depot,s.config);
            // A collector already inside the chamber can leave an occupied
            // connector if it can see the handoff area and find a supported
            // route to the floor. A mouth approach can follow from the floor.
            const bool chamber_berth=chamber_arrival(s) && experienced_liquid_collector(s,ant.id) &&
                within_distance(ant.position,depot,2*s.config.contact_distance_m,true) &&
                spatially_clear(ant.position,depot) &&
                founding_gift_supply(s.founding->profile,*query_physiology({s.world,ant.id})).total_ug() &&
                (query_chamber_floor_step({s.world,ant.id}) ||
                 (floor_berth_delivery(s) && ant.position.y==depot.y && local_food_offer(ant,true)));
            const bool guarded_berth=[&] {
                if (ant.position.y!=depot.y) return false;
                const auto* policy=NativeWorkerSession::active_for(*this,ant.id);
                if (!policy || !policy->capacity_guard_ || !experienced_liquid_collector(s,ant.id) ||
                    !within_distance(ant.position,depot,2*s.config.contact_distance_m,true) ||
                    !spatially_clear(ant.position,depot)) return false;
                const AntRef ref{s.world,ant.id};
                const auto pose=query_body(ref);
                return pose && support_normal(geometry_view(s,limits_),ant.position,pose->forward,.00125)==floor_normal &&
                    clear_worker_traffic(ant,ant.position,body_half(ant.id)) &&
                    founding_gift_supply(s.founding->profile,*query_physiology(ref)).total_ug()!=0;
            }();
            // A valid chamber berth can finish a blocked crop return even
            // when no local ant needs the food. Intake still needs a later
            // payable contact and goes through the ordinary native path.
            if (chamber_berth || (floor_berth && spatially_clear(ant.position,depot) && local_food_offer(ant,true)) || guarded_berth) {
                r.decision.action=ActionKind::Rest;
                r.decision.mode=BehaviorMode::Rest;
                r.decision.reason=DecisionReason::NestContact;
                r.connector_return=true;
                r.dock_here=true;
            }
        }
        // ENGINEERING_FIXTURE. A crop-only returner can backtrack along its
        // own connector after a blocked review. Keep physical cargo on its
        // delivery path. The reverse step has the ordinary movement checks.
        if (inbound_backtrack(s) && link && link->returning && !loaded && f.mode==BehaviorMode::Rest &&
            link->cursor && link->cursor+1<link->size && f.path_size==1 &&
            ant.position==link->points[link->cursor] && !r.dock_here && r.connector_return &&
            (r.decision.action==ActionKind::Rest || (r.decision.action==ActionKind::Move &&
             !clear_worker_traffic(ant,r.destination,body_half(ant.id))))) {
            const auto previous=link->points[link->cursor+1];
            if (clear_worker_site(ant,previous,true)) {
                r.destination=previous;
                r.decision.action=ActionKind::Move;
                r.decision.mode=BehaviorMode::Explore;
                r.decision.reason=DecisionReason::HomeTrace;
                r.leave_berth=true;
            }
        }
        const auto* steering=NativeSteering::active_for(*this,ant.id);
        if (steering && !loaded && !f.current_trip_liquid && f.mode!=BehaviorMode::Return &&
            !r.connector_clock && r.decision.action==ActionKind::Move && r.decision.mode!=BehaviorMode::Return &&
            f.heading<Direction::None && r.local.step_count && f.path_size &&
            r.local.current==f.path[f.path_size-1] && r.local.current!=r.decision.destination) {
            const auto half=body_half(ant.id);
            const auto path_end=f.path.begin()+f.path_size;
            const auto memory_end=f.memory.begin()+f.memory_size;
            const auto memory=std::find(f.memory.begin(),memory_end,r.local.current);
            const bool memory_current=config.memory_enabled && memory!=memory_end && memory+1!=memory_end &&
                s.m.now.milliseconds-f.learned_at.milliseconds<=config.memory_lifetime.milliseconds;
            const auto heading=static_cast<unsigned>(f.heading);
            const auto slot_for=[heading](Direction direction) {return (static_cast<unsigned>(direction)+4-heading)%4;};
            std::array<const LocalStep*,4> steps{};
            SteeringReview review{{},s.m.now,e.id,ant.position,r.destination,f.heading,SteeringStep::Forward};
            std::optional<SteeringStep> original;
            for (std::size_t i=0;i<r.local.step_count;++i) {
                const auto& step=r.local.steps[i];
                const auto slot=slot_for(step.direction);
                const auto site=navigation_waypoint(s,ant.id,step.cell);
                const bool visited=std::find(f.path.begin(),path_end,step.cell)!=path_end;
                if ((!visited && f.path_size>=config.route_capacity) || distance(ant.position,site)>.015 ||
                    !spatially_clear(ant.position,site,half) || !clear_worker_traffic(ant,site,half)) continue;
                steps[slot]=&step;
                review.local.legal=static_cast<std::uint8_t>(review.local.legal|(1U<<slot));
                review.local.relative[slot]={0,static_cast<float>(step.trail_units/config.trail_cap_units),visited,
                    f.path_size>1 && step.cell==f.path[f.path_size-2],memory_current && step.cell==*(memory+1)};
                if (step.cell==r.decision.destination && site==r.destination) original=static_cast<SteeringStep>(slot);
            }
            if (original) {
                review.original=*original;
                for (std::size_t i=0;i<r.local.food_count;++i) {
                    const auto& food=r.local.food[i];
                    review.sensed_food[i].resource=food.resource;
                    if (!food.distance_cells) continue;
                    const auto slot=slot_for(food.first_step);
                    if (!steps[slot]) continue;
                    review.sensed_food[i].toward=static_cast<SteeringStep>(slot);
                    auto& signal=review.local.relative[slot].food;
                    signal=std::max(signal,1.0F/static_cast<float>(food.distance_cells));
                }
                const auto next=steering->controller_(review);
                if (next && !review.local.allows(*next))
                    throw std::invalid_argument("native steering direction is not admitted");
                if (next && *next!=*original) {
                    r.decision.destination=steps[static_cast<unsigned>(*next)]->cell;
                    r.decision.mode=BehaviorMode::Explore;
                    r.decision.reason=DecisionReason::Search;
                    r.decision.resource={};
                    r.decision.trail_evidence=0;
                    r.destination=navigation_waypoint(s,ant.id,r.decision.destination);
                }
            }
        }
        ready.push_back(r);
    }
    std::sort(ready.begin(), ready.end(), [](const auto& a, const auto& b) { return a.event.actor < b.event.actor; });
    for (const auto& r : ready) {
        const auto ant = s.ants.get(s.ants.index.at(r.event.actor)); auto f = s.foragers.at(ant.id);
        f.wake = {}; f.mode = r.decision.mode; bump(f.decisions); bump(s.m.foraging.decisions);
        if (r.decision.forget_memory) { f.memory_size = 0; f.memory = {}; bump(s.m.foraging.memory_failures); }
        ScheduledEvent action; action.actor = ant.id; action.issued_at = s.m.now;
        action.observed_position_revision = ant.position_revision;
        const auto physical_clock = s.ecological && s.ecological->distance_clock;
        auto duration=r.connector_clock && !physical_clock?s.geometry->config.move_duration:config.step_duration;
        if (physical_clock && r.decision.action==ActionKind::Move)
            duration=with_worker_turn(s,ant.id,ant.position,r.destination,
                segment_duration(*s.ecological,ant.position,r.destination,ant.carried_food.total_ug()!=0));
        else if (s.config.continuous_spatial_motion && r.decision.action==ActionKind::Move) {
            const auto travel_ms=std::ceil(1000*distance(ant.position,r.destination)/s.config.max_speed_m_per_s);
            if (!std::isfinite(travel_ms) || travel_ms>=static_cast<double>(INT64_MAX))
                throw std::overflow_error("spatial travel exceeds the simulation clock");
            duration.milliseconds=std::max(duration.milliseconds,static_cast<std::int64_t>(travel_ms));
        }
        if (pilot_navigation(ant.id)) {
            if (r.decision.action==ActionKind::Rest) duration=worker_probe_duration;
            if (r.decision.action==ActionKind::Move) {
                const auto edge=direction(r.local.current,r.decision.destination);
                const auto relative=(static_cast<unsigned>(edge)+4-static_cast<unsigned>(f.heading))%4;
                const auto turn=worker_turn_duration(static_cast<WorkerIntent>(static_cast<unsigned>(WorkerIntent::Forward)+relative));
                if (turn.milliseconds) duration=later(duration,turn);
            }
        }
        action.key={later(s.m.now,duration),Phase::Resolution,0,0,0};
        switch (r.decision.action) {
        case ActionKind::Move: action.kind=ScheduledEvent::Kind::Move; action.destination=r.destination; break;
        case ActionKind::CollectFood: {
            action.kind = ScheduledEvent::Kind::CollectFood; action.resource = r.decision.resource;
            action.requested_ug = ant.carrying_capacity_ug;
            if (protected_founding(s)) {
                const auto stock=s.foods.rows[s.foods.index.at(action.resource)].initial;
                // The dry feeder dispenses discrete 25 ug fragments. Pure
                // water is sampled for crop intake within the current need.
                if (stock.protein_ug && stock.total_ug()==stock.protein_ug)
                    action.requested_ug=std::min<std::uint64_t>(action.requested_ug,25);
                if (stock.water_ug && stock.total_ug()==stock.water_ug && s.physiology.contains(ant.id)) {
                    const auto p=*query_physiology({s.world,ant.id});
                    const auto demand=foraging_supply(s) ? p.config.transfer_limit_ug : nutrient_demand(p,ant.stage).water_ug;
                    action.requested_ug=std::min({action.requested_ug,demand,
                                                 p.config.crop_capacity_ug-p.crop.total_ug(),p.config.transfer_limit_ug});
                    if (!action.requested_ug) {
                        f.mode=BehaviorMode::Rest;
                        action.kind=ScheduledEvent::Kind::Rest;
                        action.resource={};
                        break;
                    }
                }
            }
            bump(s.m.foraging.collection_attempts); break;
        }
        case ActionKind::DeliverFood:
            action.kind=ScheduledEvent::Kind::DeliverFood;
            if (r.wall_delivery) action.payload=wall_delivery_payload;
            break;
        case ActionKind::Rest:
            action.kind=r.cargo_meal_ug ? ScheduledEvent::Kind::IngestCargo : ScheduledEvent::Kind::Rest;
            action.requested_ug=r.cargo_meal_ug;
            break;
        }
        const bool yielding=action.kind==ScheduledEvent::Kind::Move && !clear_worker_traffic(ant,action.destination,body_half(ant.id));
        if (yielding) {
            action.kind=ScheduledEvent::Kind::Rest;
            action.destination={};
            action.key.time=later(s.m.now,config.step_duration);
            f.mode=BehaviorMode::Rest;
        }
        f.action = tx.insert(action); tx.foragers.set(ant.id, f);
        if (!yielding && r.connector_return && (r.leave_berth || r.dock_here || r.depot_alignment_step || !s.connectors.at(ant.id).returning)) {
            auto link=s.connectors.at(ant.id);
            if (r.depot_alignment_step) link.points[0]=r.destination;
            if (r.dock_here) {
                std::move(link.points.begin()+link.cursor,link.points.begin()+link.size,link.points.begin());
                link.size-=link.cursor;
                link.cursor=0;
            }
            // A crop-only handoff ends the inbound path at its current berth.
            // A dry carrier still owns its delivery to the pantry.
            link.returning=!r.leave_berth && (!r.dock_here || ant.carried_food.total_ug());
            tx.connectors.set(ant.id,link);
        }
        WorldEvent fact; fact.source = r.event.id; fact.kind = FactKind::ForagingDecision;
        fact.actor = ant.id; fact.colony = ant.colony; fact.position = ant.position; fact.stage = ant.stage;
        fact.mode = f.mode; fact.reason = yielding?DecisionReason::NoLegalStep:r.decision.reason; fact.payload = f.decisions;
        fact.forgot_memory = r.decision.forget_memory;
        fact.random_value = yielding?0:r.decision.trail_evidence;
        // Count the explicitly recorded local food cue, never an unrecorded global discovery.
        fact.resource = r.decision.resource;
        if (s.care_profile) {
            const auto act=action.kind==ScheduledEvent::Kind::Move?CareAct::Walk:action.kind==ScheduledEvent::Kind::CollectFood?
                CareAct::CollectFood:action.kind==ScheduledEvent::Kind::DeliverFood?CareAct::DeliverFood:
                action.kind==ScheduledEvent::Kind::IngestCargo?CareAct::IngestFood:CareAct::Inactive;
            observe(tx,ant.id,r.event.id,{ObservationPhase::Selected,act,{},f.action,s.m.now,false,
                physical_clock && act==CareAct::Walk ? action.destination : PositionM{}});
        }
        if (!fact.resource.value && r.local.food_count) fact.resource = r.local.food[0].resource;
        if (fact.resource.value && !s.discoveries.contains(fact.resource)) tx.discoveries.set(fact.resource, {s.m.now, ant.id});
        tx.fact(fact);
        if (action.kind==ScheduledEvent::Kind::Move || action.kind==ScheduledEvent::Kind::CollectFood ||
            action.kind==ScheduledEvent::Kind::DeliverFood || r.cargo_meal_ug) set_activity_work(tx,ant.id,f.action);
    }
}
void WorldRuntime::after_action(Transaction& tx, const ScheduledEvent& e, WorldEvent& fact, const AntState& before) {
    auto& s = *state_; const auto it = s.foragers.find(e.actor);
    if (it == s.foragers.end() || !it->second.enabled) return;
    auto f = it->second;
    if (f.action != e.id) throw std::logic_error("autonomous action ownership mismatch");
    const auto ant = s.ants.get(s.ants.index.at(e.actor)); const auto& p = s.surface->behavior;
    fact.mode = f.mode; f.action = {};
    const auto connector=s.connectors.find(ant.id);
    if (tracks_trip_load(s) && paid_liquid_sample(s,fact))
        f.current_trip_liquid=true;
    const auto transit=connector!=s.connectors.end() && connector->second.size>1 &&
        (connector->second.cursor+1<connector->second.size ||
         (connector->second.returning && before.position==connector->second.entrance()));
    // At the exact entrance, a surface yield retains the cursor. The
    // scheduler marks that short exploratory move separately from Return.
    const bool yielding_at_entrance=entrance_queue_clearance(s) && transit && connector->second.returning &&
        connector->second.cursor+1==connector->second.size && before.position==connector->second.entrance() &&
        f.mode==BehaviorMode::Explore;
    if (fact.kind==FactKind::Moved && transit && !yielding_at_entrance) {
        auto link=connector->second;
        const auto cursor=link.returning?link.cursor-1:link.cursor+1;
        if (ant.position!=link.points[cursor]) throw std::logic_error("movement differs from the local connector");
        link.cursor=cursor;
        if (!cursor && !ant.carried_food.total_ug()) link.returning=false;
        if (!cursor) f.current_trip_liquid=false;
        tx.connectors.set(ant.id,link);
        fact.payload=connector_move_fact;
    } else if (fact.kind==FactKind::Moved && navigation_cell(s,before.position)!=navigation_cell(s,ant.position)) {
        const bool crop_trail=foraging_supply(s) && f.current_trip_liquid && f.mode==BehaviorMode::Return;
        const auto from=*navigation_cell(s,before.position),to=*navigation_cell(s,ant.position);
        f.heading = direction(from, to); bump(f.trip_moves); bump(s.m.foraging.moves);
        if (f.mode == BehaviorMode::Return) bump(s.m.foraging.return_moves);
        else if (f.mode == BehaviorMode::FollowMemory) bump(s.m.foraging.memory_moves);
        else if (f.mode == BehaviorMode::FollowTrail) bump(s.m.foraging.trail_moves);
        else bump(s.m.foraging.explore_moves);
        if (from == f.path[0] && !before.carried_food.total_ug()) { bump(s.m.foraging.trips_started); f.trip_moves = 1; }
        bool found = false;
        for (std::uint32_t i = 0; i < f.path_size; ++i) if (f.path[i] == to) {
            for (auto j = i+1; j < f.path_size; ++j) f.path[j] = {};
            f.path_size = i+1; found = true; break;
        }
        if (!found) {
            if (f.path_size >= p.route_capacity) throw std::logic_error("bounded return trace overflow");
            f.path[f.path_size++] = to;
        }
        if (to==f.path[0] && !ant.carried_food.total_ug()) {
            // Entering the remembered home cell used to reach the nest on the
            // planar motor. Complete that encounter through the physical link.
            if (connector!=s.connectors.end() && connector->second.size>1) {
                auto link=connector->second;
                link.returning=true;
                tx.connectors.set(ant.id,link);
            }
            f.mode=BehaviorMode::Explore; f.trip_moves=0; f.current_trip_liquid=false;
        }
        tx.visits.set(to, next_count(s.visits.contains(to) ? s.visits.at(to) : 0));
        const EdgeKey edge{std::min(from, to), std::max(from, to)};
        tx.edges.set(edge, next_count(s.edges.contains(edge) ? s.edges.at(edge) : 0));
        if (p.trails_enabled && (before.carried_food.total_ug() || crop_trail)) {
            const TrailKey key{ant.colony, to}; const auto old = s.trails.find(key);
            if (old == s.trails.end() && s.trails.size() >= limits_.trail_cells) throw std::length_error("sparse trail host budget exceeded");
            const auto portable=s.ecological && s.ecological->portable_field;
            const auto amount = old == s.trails.end() ? 0 : trail_at(s, key.cell, old->second, s.m.now, portable);
            const auto next = next_trail(p,amount,portable);
            fact.deposited_units = next-amount; s.m.foraging.deposited_units += fact.deposited_units;
            if (!std::isfinite(s.m.foraging.deposited_units)) throw std::overflow_error("trail accounting overflow");
            tx.trails.set(key, {next, s.m.now});
        }
    } else if (worked_exit(s) && paid_liquid_sample(s,fact) &&
               !ant.carried_food.total_ug() && connector!=s.connectors.end() &&
               connector->second.size>1 && connector->second.cursor+1==connector->second.size &&
               f.path_size==1 && navigation_cell(s,ant.position)==f.path[0]) {
        // A paid liquid sample completes the surface leg, including a small
        // portion that rounds to water only. Return through the actual exit.
        auto link=connector->second;
        link.returning=true;
        tx.connectors.set(ant.id,link);
    } else if (fact.kind == FactKind::FoodCollected) {
        bump(s.m.foraging.collections); bump(f.collections);
        s.m.foraging.collected_outbound_moves = add(s.m.foraging.collected_outbound_moves, f.trip_moves);
        if (f.last_collected == e.resource) bump(s.m.foraging.revisits);
        f.last_collected = e.resource; f.mode = BehaviorMode::Return;
        if (p.memory_enabled) { f.memory = f.path; f.memory_size = f.path_size; f.learned_at = s.m.now; }
    } else if (fact.kind == FactKind::FoodDelivered) {
        bump(s.m.foraging.deliveries); f.mode = BehaviorMode::Explore; f.trip_moves = 0;
        if (connector!=s.connectors.end() && connector->second.returning) {
            auto link=connector->second;
            link.returning=chamber_handoff(s) && link.cursor && local_founding_provisioning(s,ant.id) &&
                founding_gift_supply(s.founding->profile,*query_physiology({s.world,ant.id})).carbs_ug;
            tx.connectors.set(ant.id,link);
        }
    } else if (fact.kind == FactKind::ActionRejected) bump(s.m.foraging.failed_actions);
    auto wake_delay=p.decision_delay;
    if (fact.kind==FactKind::Rested && f.mode==BehaviorMode::Rest && connector!=s.connectors.end() &&
        connector->second.size>1 && !connector->second.cursor && !connector->second.returning &&
        ant.position==connector->second.points[0] && !ant.carried_food.total_ug() && !s.carriers.contains(ant.id) &&
        s.long_term && sustained_supply(s) && s.autonomy.contains(ant.id) && s.autonomy.at(ant.id).enabled) {
        const auto* policy=NativeWorkerSession::active_for(*this,ant.id);
        if (policy && policy->capacity_guard_ && at_foraging_home(ant) && experienced_liquid_collector(s,ant.id)) {
            // Keep the +1 ms local return review ahead of any new movement.
            const auto body=query_physiology({s.world,ant.id});
            if (body && body->crop.total_ug()) wake_delay=std::max(wake_delay,SimTime{2});
        }
    }
    ScheduledEvent wake; wake.kind = ScheduledEvent::Kind::Wake; wake.actor = ant.id; wake.issued_at = s.m.now;
    wake.key = {later(s.m.now, wake_delay), Phase::Perception, 0, 0, 0};
    f.wake = tx.insert(wake); tx.foragers.set(ant.id, f);
}
void WorldRuntime::stop_dead_forager(Transaction& tx, EntityId actor) {
    auto& s = *state_; const auto it = s.foragers.find(actor); if (it == s.foragers.end()) return;
    auto f = it->second;
    for (const auto scheduled : {f.wake, f.action}) if (scheduled.value) {
        const auto found = s.queue_index.find(scheduled); if (found != s.queue_index.end()) tx.remove(found->second);
    }
    f.enabled = false; f.current_trip_liquid=false; f.wake = {}; f.action = {}; tx.foragers.set(actor, f);
}
void WorldRuntime::maintain_trails(Transaction& tx, const ScheduledEvent& e) {
    auto& s = *state_; const auto& p = s.surface->behavior; std::uint64_t removed = 0;
    const auto portable=s.ecological && s.ecological->portable_field;
    for (auto i = s.trails.begin(); i != s.trails.end();) {
        const auto key = i->first; const auto value = trail_at(s,key.cell,i->second,s.m.now,portable); ++i;
        if (value == 0) { tx.trails.erase(key); ++removed; }
        else tx.trails.set(key, {value, s.m.now});
    }
    auto next = e; next.key.time = later(s.m.now, p.field_interval); next.issued_at = s.m.now;
    s.m.maintenance = tx.insert(next);
    WorldEvent fact; fact.source = e.id; fact.kind = FactKind::TrailMaintenance; fact.payload = removed; tx.fact(fact);
}
std::optional<ForagerState> WorldRuntime::query_forager(AntRef ref) const {
    if (ref.world != state_->world) return {};
    const auto it = state_->foragers.find(ref.id); return it == state_->foragers.end() ? std::optional<ForagerState>{} : it->second;
}
std::vector<TrailSample> WorldRuntime::trails() const {
    std::vector<TrailSample> result(0); const auto& s = *state_; if (!s.surface) return result;
    result.reserve(s.trails.size());
    const auto portable=s.ecological && s.ecological->portable_field;
    for (const auto& [key, value] : s.trails) {
        const auto amount = trail_at(s,key.cell,value,s.m.now,portable);
        if (amount > 0) result.push_back({key.colony, key.cell, amount});
    }
    return result;
}
std::vector<CellVisit> WorldRuntime::visits() const {
    std::vector<CellVisit> result(0); result.reserve(state_->visits.size());
    for (const auto& [cell, n] : state_->visits) result.push_back({cell, n});
    return result;
}
SurfaceSnapshot WorldRuntime::surface_snapshot() const {
    const auto& s = *state_; SurfaceSnapshot result; if (!s.surface) return result;
    result.configured = true; result.surface = s.surface->config; result.behavior = s.surface->behavior;
    result.counters = s.m.foraging;
    for (const auto v : s.surface->walkable) if (v) ++result.walkable_cells;
    result.visited_cells = s.visits.size(); result.distinct_edges = s.edges.size();
    for (const auto& [key, n] : s.edges) { (void)key; result.edge_traversals = add(result.edge_traversals, n); }
    result.discovered_sources = s.discoveries.size();
    for (const auto& [id, d] : s.discoveries) {
        (void)id;
        if (result.first_discovery.milliseconds < 0 || d.time < result.first_discovery ||
            (d.time == result.first_discovery && d.actor < result.first_discoverer)) {
            result.first_discovery = d.time; result.first_discoverer = d.actor;
        }
    }
    for (const auto& [key, value] : s.trails) {
        const auto amount = trail_at(s,key.cell,value,s.m.now,s.ecological && s.ecological->portable_field);
        if (amount > 0) { ++result.active_trail_cells; result.trail_units += amount; }
    }
    result.evaporated_units = std::max(0.0, result.counters.deposited_units-result.trail_units); return result;
}
} // namespace antworld
