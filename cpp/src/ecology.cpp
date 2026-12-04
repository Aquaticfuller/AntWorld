#include "anatomy.hpp"
#include "behavior_rng.hpp"
#include "care_internal.hpp"
#include "ecological_internal.hpp"
#include "social_internal.hpp"
#include "founding_internal.hpp"
#include "worker_motion.hpp"
#include "antworld/core/native_worker.hpp"

#include <bit>

namespace antworld {
using namespace detail;
namespace {
bool closer_to_refill_berth(PositionM from,PositionM to,PositionM berth) {
  const auto gap=[&](PositionM site) { return std::llround(portable_care_distance(site,berth)*1e6); };
  return gap(to)<gap(from);
}
NativeWorkerObservation native_worker_body(const PhysiologyState& body,const FoundingProfile& profile,
                                           const FoundingReserve& reserve) {
  const auto fraction=[](std::uint64_t value,std::uint64_t capacity) {
    return capacity ? static_cast<float>(std::min(value,capacity))/static_cast<float>(capacity) : 0.0F;
  };
  NativeWorkerObservation local;
  local.energy=fraction(body.body_energy_nj,body.config.energy_capacity_nj);
  local.water=fraction(body.hydration_ug,body.config.hydration_capacity_ug);
  local.crop_carbs=fraction(body.crop.carbs_ug,body.config.crop_capacity_ug);
  local.crop_protein=fraction(body.crop.protein_ug,body.config.crop_capacity_ug);
  local.crop_water=fraction(body.crop.water_ug,body.config.crop_capacity_ug);
  local.local_water_deficit=fraction(wick_shortfall(profile,body,false),body.config.hydration_capacity_ug);
  local.own_hunger=founding_resupply_shortfall(profile,body,reserve,false,body.config.absorption_period).carbs_ug!=0;
  return local;
}
}
void WorldRuntime::set_autonomy(AntRef ref, bool enabled) {
  Transaction tx(*state_, limits_);
  change_autonomy(tx, ref, enabled);
  tx.commit();
}
void WorldRuntime::change_autonomy(Transaction &tx, AntRef ref, bool enabled) {
  auto &s = *state_;
  const bool integrated=integrated_care(s);
  if (enabled && !integrated && care_owned(s,ref.id))
    throw std::invalid_argument("pause dedicated care before worker autonomy");
  profiling::Scope profile(profiling::Category::Policy);
  const auto ant = query_ant(ref);
  if (!s.social || !ant || !ant->alive() ||
      (ant->caste != Caste::Worker && !(integrated && ant->caste==Caste::Queen && ant->stage==LifeStage::Adult)) ||
      !s.physiology.contains(ref.id))
    throw std::invalid_argument(
        "autonomy requires a living physiological caste admitted by the social policy");
  if (enabled && s.long_term && s.external_resolution(ref.id))
    throw std::invalid_argument("resolve external actions before enrolling autonomy");
  if (enabled && !s.long_term && s.m.resolution_commands)
    for (const auto &[key, e] : s.queue) {
      if (e.actor == ref.id && key.phase == Phase::Resolution &&
          e.id != s.physiology.at(ref.id).behavior_event &&
          (!s.foragers.contains(ref.id) ||
           e.id != s.foragers.at(ref.id).action) &&
          (!s.excavators.contains(ref.id) ||
           e.id != s.excavators.at(ref.id).action))
        throw std::invalid_argument(
            "resolve external actions before enrolling autonomy");
    }
  if (!enabled && integrated && care_owned(s,ref.id))
    interrupt_care(tx,ref.id,Outcome::InvalidTransition,true);
  auto a = s.autonomy.contains(ref.id)
               ? s.autonomy.at(ref.id)
               : AutonomyState{false, 0, s.m.now, s.m.now, {}};
  if (chamber_return(s) && !s.autonomy.contains(ref.id)) a.enrollment_site=ant->position;
  if (a.wake.value && s.queue_index.contains(a.wake))
    tx.remove(s.queue_index.at(a.wake));
  a.enabled = enabled;
  a.wake = {};
  tx.autonomy.set(ref.id, a);
  schedule_autonomy(tx, ref.id);
  WorldEvent f;
  f.kind = FactKind::AutonomyChanged;
  f.actor = ref.id;
  f.colony = ant->colony;
  f.stage = ant->stage;
  f.position = ant->position;
  f.payload = enabled ? 1 : 0;
  tx.fact(f);
}
std::optional<AutonomyState> WorldRuntime::query_autonomy(AntRef ref) const {
  const auto &s = *state_;
  if (!query_ant(ref) || !s.autonomy.contains(ref.id))
    return {};
  return s.autonomy.at(ref.id);
}
void WorldRuntime::schedule_autonomy(Transaction &tx, EntityId id, SimTime delay) {
  auto &s = *state_;
  if (!s.autonomy.contains(id))
    return;
  auto a = s.autonomy.at(id);
  const auto ant = s.ants.get(s.ants.index.at(id));
  if (!a.enabled || ant.stage != LifeStage::Adult || a.wake.value)
    return;
  ScheduledEvent e;
  e.actor = id;
  e.kind = ScheduledEvent::Kind::AutonomyWake;
  e.issued_at = s.m.now;
  const auto wait = delay.milliseconds ? delay.milliseconds : autonomy_delay(s, id, ant.caste, a.decisions);
  e.key = {after(s.m.now, wait),
           Phase::Reschedule, 0, 0, 0};
  a.wake = tx.insert(e);
  tx.autonomy.set(id, a);
}
void WorldRuntime::stop_autonomy(Transaction &tx, EntityId id) {
  auto &s = *state_;
  if (!s.autonomy.contains(id))
    return;
  auto a = s.autonomy.at(id);
  if (a.wake.value && s.queue_index.contains(a.wake))
    tx.remove(s.queue_index.at(a.wake));
  a.enabled = false;
  a.wake = {};
  tx.autonomy.set(id, a);
}
std::optional<MealAccess> WorldRuntime::query_meal_access(AntRef ref,bool extended,bool wick_probe) const {
  const auto& s=*state_;
  const auto ant=query_ant(ref);
  if (!ant || ant->stage!=LifeStage::Adult || !mouth_range(s) || !s.founding_reserves.contains(ref.id)) return {};
  const auto& a=*ant;
  const auto p=*query_physiology(ref);
  const auto& colony=s.colonies.rows[s.colonies.index.at(a.colony)];
  const auto mouth=query_body(ref)->mouth_m;
  const auto depot=depot_mouth_target(a,colony.nest_position);
  const auto radius=s.care_profile->perception_radius_m;
  MealAccess d;
  d.depot_visible=within_distance(mouth,depot,radius,true) && spatially_clear(mouth,depot);
  d.at_berth=at_foraging_home(a);
  d.route=a.caste==Caste::Worker && can_forage(a);
  d.care_busy=care_owned(s,a.id);
  d.active=active_expenditure(p);
  const auto horizon=a.caste==Caste::Queen?p.config.absorption_period:worker_timing(s,a.caste)->check_interval;
  const auto need=founding_resupply_shortfall(s.founding->profile,p,s.founding_reserves.at(a.id),
                                             a.caste==Caste::Queen,horizon);
  d.needs_carbs=need.carbs_ug!=0;
  d.needs_water=need.water_ug!=0;
  if (const auto wick=local_wick_contact(a,p)) {
      d.wick=true;
      d.at_wick=mouth_at_supply(a,depot_mouth_target(a,*wick));
      if (wick_probe && !d.at_wick) {
          const auto step=wick_approach(a,*wick);
          if (step!=a.position) d.wick_first_step=step;
          else d.wick_first_step=wick_turn_step(a,*wick);
      }
  }
  d.payable_sugar_ug=founding_gift_supply(s.founding->profile,p).carbs_ug;
  d.depot_step=worker_depot_step(a).has_value();
  const auto& g=s.geometry->config;
  if (const auto origin=nearest_grid_point(a.position,g,true)) {
      const auto extent=extended ? std::min(32,static_cast<int>(radius/g.quantum_m)) : 4;
      for (int dx=-extent;dx<=extent;++dx) for (int dz=-extent;dz<=extent;++dz)
        for (int dy=0;dy<=(extended?2:0);++dy) {
          const auto site=physical({origin->x+dx,origin->y+dy,origin->z+dz},g);
          if (!within_distance(a.position,site,radius,true)) continue;
          const bool clear=site==a.position || clear_worker_site(a,site,true);
          if (clear && site!=a.position) ++d.clear_steps;
          if (shallow_soil_cap(site)) {
              ++d.sensed_cap_stances;
              if (clear) ++d.direct_cap_stances;
          }
      }
  }
  return d;
}
std::optional<RefillAccess> WorldRuntime::query_refill_access(AntRef ref) const {
  const auto ant=query_ant(ref);
  if (!ant || ant->stage!=LifeStage::Adult || ant->caste!=Caste::Worker) return {};
  const auto& s=*state_;
  const auto berth=remembered_liquid_berth(s,*ant);
  if (!berth) return {};
  const auto p=*query_physiology(ref);
  return RefillAccess{*berth,worker_depot_step(*ant,*berth),p.config.crop_capacity_ug-p.crop.total_ug(),
                      familiar_liquid_exit(s,*ant),spatially_clear(ant->position,*berth)};
}
void WorldRuntime::request_food_review(Transaction& tx,const AntState& founder,EntityId worker,bool wake_founder) {
  auto& s=*state_;
  const auto donor=query_ant({s.world,worker});
  const auto actor=wake_founder ? founder.id : worker;
  if (!responsive_meal(s) || !donor || donor->stage!=LifeStage::Adult || donor->caste!=Caste::Worker ||
      founder.colony!=donor->colony ||
      !s.autonomy.contains(actor) || care_owned(s,actor)) return;
  if (!oral_contact(founder,*donor)) {
    if (!local_solicitation(s)) return;
    const auto a=query_body({s.world,founder.id})->mouth_m, b=query_body({s.world,worker})->mouth_m;
    if (!within_distance(a,b,s.care_profile->perception_radius_m,true) || !spatially_clear(a,b)) return;
  }
  const auto p=*query_physiology({s.world,worker});
  const auto available=founding_gift_supply(s.founding->profile,p);
  if (active_expenditure(p) || p.behavior==IndividualBehavior::Forage || p.behavior==IndividualBehavior::Excavate ||
      (!available.carbs_ug && !(founder_appetite(s) && available.water_ug))) return;
  request_autonomy_review(tx,actor,solicited_meal_wake);
}
void WorldRuntime::request_autonomy_review(Transaction& tx,EntityId actor,std::uint64_t stimulus) {
  auto& s=*state_;
  const auto found=s.autonomy.find(actor);
  if (found==s.autonomy.end()) return;
  auto a=found->second;
  if (!a.enabled) return;
  const auto pending=s.queue_index.find(a.wake);
  if (pending==s.queue_index.end() && (!local_needs(s) || s.ants.get(s.ants.index.at(actor)).stage!=LifeStage::Adult)) return;
  const auto at=after(s.m.now,1);
  if (pending!=s.queue_index.end()) {
    if (pending->second.time<=at) return;
    tx.remove(pending->second);
  }
  ScheduledEvent review;
  review.kind=ScheduledEvent::Kind::AutonomyWake;
  review.actor=actor;
  review.issued_at=s.m.now;
  review.payload=stimulus;
  review.key={at,Phase::Reschedule,0,0,0};
  a.wake=tx.insert(review);
  tx.autonomy.set(actor,a);
}
bool WorldRuntime::payable_local_meal(const AntState& donor,const AntState& recipient) const {
  const auto& s=*state_;
  if (donor.id==recipient.id || donor.colony!=recipient.colony || donor.stage!=LifeStage::Adult ||
      (recipient.stage!=LifeStage::Adult && recipient.stage!=LifeStage::Larva) ||
      !s.social->exchange_enabled || !s.founding_reserves.contains(donor.id) ||
      !s.founding_reserves.contains(recipient.id)) return false;
  const auto d=query_physiology({s.world,donor.id});
  const auto r=query_physiology({s.world,recipient.id});
  if (!d || !r || active_expenditure(*d) || d->behavior==IndividualBehavior::Forage ||
      d->behavior==IndividualBehavior::Excavate || r->crop.total_ug()>=r->config.crop_capacity_ug) return false;
  const auto& f=s.founding->profile;
  if (recipient.stage==LifeStage::Larva && founding_foundress(donor.id)) {
    const auto amount=founding_ration(f,*d,*query_founding({s.world,donor.id}),*r,*query_founding({s.world,recipient.id}),
                                     true,provision_callow_water(s));
    return amount.lipid_ug || amount.crop.total_ug();
  }
  if (donor.caste!=Caste::Worker) return false;
  const auto offer=contact_offer(s,founding_gift_supply(f,*d),*d,*r,recipient.id,recipient.stage);
  if (recipient.stage==LifeStage::Adult) return meal_signal(recipient,*r,offer).total_ug()!=0;
  return ingredient_min(offer,founding_larval_demand(f,*r,*query_founding({s.world,recipient.id}),
                                                   provision_callow_water(s))).total_ug()!=0;
}
void WorldRuntime::notify_nutritional_need(Transaction& tx,const AntState& recipient,std::uint64_t inputs) {
  const auto& s=*state_;
  if (!inputs) return;
  const bool adult=recipient.stage==LifeStage::Adult;
  const auto cue=adult ? (inputs&thirst_input ? thirst_wake : hunger_wake) : brood_need_wake;
  if (adult) request_autonomy_review(tx,recipient.id,cue);
  const auto reach=s.care_profile->perception_radius_m;
  const auto tip=adult ? query_body({s.world,recipient.id})->mouth_m : recipient.position;
  for (const auto ref : query_neighborhood({s.world,recipient.id},reach+.009).ants) {
    const auto peer=*query_ant(ref);
    if (!payable_local_meal(peer,recipient)) continue;
    const auto mouth=query_body(ref)->mouth_m;
    if (within_distance(mouth,tip,reach,true) && spatially_clear(mouth,tip))
      request_autonomy_review(tx,peer.id,adult ? meal_request_wake : brood_need_wake);
  }
}
void WorldRuntime::notify_meal_contact(Transaction& tx,const AntState& moved) {
  const auto& s=*state_;
  if (moved.stage!=LifeStage::Adult || !s.surface || moved.position.y>=s.surface->config.origin_m.y) return;
  for (const auto ref : query_neighborhood({s.world,moved.id},s.config.contact_distance_m+.009).ants) {
    const auto peer=*query_ant(ref);
    if (payable_local_meal(moved,peer) && meal_in_reach(moved,peer))
      request_autonomy_review(tx,moved.id,peer.stage==LifeStage::Larva ? brood_need_wake : mouth_contact_wake);
    if (payable_local_meal(peer,moved) && meal_in_reach(peer,moved))
      request_autonomy_review(tx,peer.id,mouth_contact_wake);
  }
}
void WorldRuntime::notify_intake_clearance(Transaction& tx,const AntState& worker) {
  const auto& s=*state_;
  const auto reach=s.care_profile->perception_radius_m;
  const auto mouth=query_body({s.world,worker.id})->mouth_m;
  for (const auto ref:query_neighborhood({s.world,worker.id},reach+.007).ants) {
    if (!founding_foundress(ref.id) || care_owned(s,ref.id)) continue;
    const auto queen=*query_ant(ref);
    if (queen.stage!=LifeStage::Adult || queen.colony!=worker.colony) continue;
    const auto tip=query_body(ref)->mouth_m;
    if (!within_distance(mouth,tip,reach,true) || !spatially_clear(mouth,tip)) continue;
    if (const auto wick=local_wick_contact(queen,*query_physiology(ref))) {
      if (mouth_at_supply(queen,depot_mouth_target(queen,*wick)) || wick_approach(queen,*wick)!=queen.position ||
          wick_turn_step(queen,*wick))
        request_autonomy_review(tx,queen.id,thirst_wake);
    }
    if (mouth_clearance(s)) {
      if (const auto donor=local_donor(queen)) {
        request_autonomy_review(tx,queen.id,hunger_wake);
        request_food_review(tx,queen,donor->second);
      }
    }
  }
}
void WorldRuntime::notify_local_food_delivery(Transaction& tx,const WorldEvent& delivery) {
  const auto& s=*state_;
  if (!s.founding || !s.care_profile) return;
  const auto founder=query_ant({s.world,s.founding->founder});
  if (!founder || founder->stage!=LifeStage::Adult || founder->colony!=delivery.colony || care_owned(s,founder->id)) return;
  const auto p=*query_physiology({s.world,founder->id});
  if (active_expenditure(p)) return;
  const auto& colony=s.colonies.rows[s.colonies.index.at(delivery.colony)];
  const auto mouth=query_body({s.world,founder->id})->mouth_m;
  const auto site=depot_mouth_target(*founder,colony.nest_position);
  if (!within_distance(mouth,site,s.care_profile->perception_radius_m,true) || !spatially_clear(mouth,site)) return;
  const auto meal=foundress_nest_meal(s.founding->profile,p,s.founding_reserves.at(founder->id),
                                     colony.nest_food,true);
  if (ingredient_min(meal,delivery.transferred).total_ug()) request_autonomy_review(tx,founder->id,local_stimulus_wake);
}
bool WorldRuntime::notify_refill_progress(Transaction& tx,const AntState& before) {
  const auto& s=*state_;
  if (!local_stimulus(s) || before.caste!=Caste::Worker) return false;
  const auto worker=*query_ant({s.world,before.id});
  if (worker.position==before.position || (!familiar_liquid_exit(s,worker) &&
      !(remembered_refill(s) && remembered_liquid_berth(s,worker)))) return false;
  const auto p=*query_physiology({s.world,worker.id});
  if (p.config.crop_capacity_ug-p.crop.total_ug()<p.config.transfer_limit_ug) return false;
  const auto berth=s.connectors.at(worker.id).points[0];
  if (!closer_to_refill_berth(before.position,worker.position,berth) &&
      !(checked_refill_launch(s) && can_forage(worker))) return false;
  request_autonomy_review(tx,worker.id,refill_continuation(s) ? refill_arrival_wake : local_stimulus_wake);
  return true;
}
void WorldRuntime::resolve_autonomy_wakes(
    Transaction &tx, const std::vector<ScheduledEvent> &wakes) {
  profiling::Scope profile(profiling::Category::Policy);
  auto &s = *state_;
  const auto &config = *s.social;
  // Keep the frozen decision record scalar: only work counters survive local
  // perception. Moving a nested debug-STL vector inside a noexcept aggregate
  // move can terminate under allocation-failure injection on MSVC.
  struct Choice {
    ScheduledEvent event;
    IndividualBehavior behavior;
    ContactWork sample;
    bool care{};
    EntityId scout;
    EventId cue;
    bool recruited{};
    std::optional<PositionM> resting_site;
    EntityId contact_target;
    CareAct transit{CareAct::NestReposition};
    std::uint8_t meal_steps{};
    bool queen_meal{}, drink{}, worker_meal{};
    bool water_search{};
    EntityId solicitation;
    EntityId provision_target;
  };
  std::vector<Choice> choices(0);
  choices.reserve(wakes.size());
  for (const auto &wake : wakes) {
    const auto ant = s.ants.get(s.ants.index.at(wake.actor));
    const auto a = s.autonomy.at(ant.id);
    const auto p = *query_physiology({s.world, ant.id});
    if (!a.enabled || a.wake != wake.id || ant.stage != LifeStage::Adult)
      throw std::logic_error("invalid autonomy ownership");
    Choice choice{};
    choice.event = wake;
    choice.behavior = p.behavior;
    auto* native_policy=NativeWorkerSession::active_for(*this,ant.id);
    const bool expanded_policy=native_policy && native_policy->expanded_;
    const bool renewal_policy=native_policy && native_policy->renewal_;
    bool offered_policy=false;
    std::optional<NativeWorkerIntent> native_local_plan;
    if (pilot_controls(ant.id)) {
      if (p.behavior!=IndividualBehavior::Forage && pilot_depart(wake,ant))
        choice.behavior=IndividualBehavior::Forage;
      choices.push_back(std::move(choice));
      continue;
    }
    if (complete_oral_offer(s) && p.active_work && p.behavior_event.value && *p.active_work==p.behavior_event) {
      const auto pending=s.queue_index.find(p.behavior_event);
      if (pending!=s.queue_index.end()) {
        const auto& action=s.queue.at(pending->second);
        if (action.kind==ScheduledEvent::Kind::Trophallaxis) {
          const auto recipient=query_ant({s.world,EntityId{action.payload}});
          // A local review can arrive just after the approach has reserved
          // a meal. Let the finite bout pay or fail at its existing boundary.
          if (recipient && recipient->stage==LifeStage::Adult && meal_in_reach(ant,*recipient)) {
            inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
            choices.push_back(std::move(choice));
            continue;
          }
        }
      }
    }
    const auto &colony = s.colonies.rows[s.colonies.index.at(ant.colony)];
    const auto buffer = s.ecological && s.ecological->founding_habitat ?
        s.ecological->founding_habitat->pantry_buffer_ug : 0;
    // Ongoing journeys and carried resources remain owned by that worker.
    // Stationary workers may nurse locally away from the depot; only a real
    // depot return permits switching out of foraging/excavation.
    const bool at_depot = ant.position == colony.nest_position;
    const bool foraging_home = !buffer ? at_depot : at_foraging_home(ant);
    const bool stationary = p.behavior != IndividualBehavior::Forage &&
                            p.behavior != IndividualBehavior::Excavate;
    const auto excavation=s.excavators.find(ant.id);
    const bool at_dig_origin=local_entrance_work(s) && excavation!=s.excavators.end() && excavation->second.path_size==1 &&
        ant.position==physical(excavation->second.path[0],s.geometry->config);
    const bool can_switch = (at_depot || at_dig_origin || (p.behavior==IndividualBehavior::Forage && foraging_home) || stationary) &&
                            !ant.carried_food.total_ug() &&
                            !s.carriers.contains(ant.id);
    const auto timing = worker_timing(s, ant.caste);
    const auto program_time = timing ? timing->minimum_program_time : config.minimum_program_time;
    const bool ready =
        p.behavior == IndividualBehavior::Paused ||
        s.m.now.milliseconds - a.last_program_change.milliseconds >=
            program_time.milliseconds;
    bool urgent = p.body_energy_nj < p.config.energy_capacity_nj / 4 ||
                        p.hydration_ug < p.config.hydration_capacity_ug / 4;
    if (local_founding_feeding(s) && founding_foundress(ant.id) && has_founding_diet(p))
      urgent=founding_resupply_shortfall(s.founding->profile,p,*query_founding({s.world,ant.id}),true,p.config.absorption_period).total_ug()!=0;
    if (buffer && timing && ant.caste==Caste::Worker) {
      // Newly eclosed workers can have healthy short-term reserves well below
      // the maximum crop and body capacities. Use the actual metabolic budget
      // before ruling out work, including a response to a returning scout.
      if (const auto reserve=query_founding({s.world,ant.id}))
        urgent=founding_resupply_shortfall(s.founding->profile,p,*reserve,false,timing->check_interval).total_ug()!=0;
    }
    const bool needs_immediate_upkeep=urgent;
    const auto* stopped_connector=[&]() -> const SurfaceConnector* {
      if (!connector_yield(s) || ant.caste!=Caste::Worker || p.behavior!=IndividualBehavior::Forage ||
          ant.carried_food.total_ug() || s.carriers.contains(ant.id)) return nullptr;
      const auto route=s.connectors.find(ant.id);
      if (route==s.connectors.end()) return nullptr;
      const auto& link=route->second;
      const auto& forage=s.foragers.at(ant.id);
      // ENGINEERING_FIXTURE. An outbound worker that has yet to reach the
      // surface can give up the blocked departure. Keep its crop and prior
      // route memory. The existing yield action checks the nearby carrier
      // and pays for the sidestep before releasing the space.
      return forage.enabled && forage.mode==BehaviorMode::Rest && forage.path_size==1 &&
          (!link.returning || wick_passage(s)) && link.cursor && link.cursor+1<link.size &&
          ant.position==link.points[link.cursor] ? &link : nullptr;
    }();
    const auto* stopped_departure=stopped_connector && !stopped_connector->returning ? stopped_connector : nullptr;
    const auto* stopped_return=stopped_connector && stopped_connector->returning ? stopped_connector : nullptr;
    // An inbound worker near its own berth can have stopped against an
    // occupied leg while blocking a second return. It can yield without
    // losing the liquid in its crop or moving the other worker.
    const auto return_yield=chamber_traffic(s) && stopped_return &&
        within_distance(ant.position,stopped_return->points[0],2*s.config.contact_distance_m,true);
    const bool free_for_traffic=!care_owned(s,ant.id) && !active_expenditure(p);
    const bool idle_excavator=[&] {
      if (!idle_excavation_yield(s) || p.behavior!=IndividualBehavior::Excavate || !free_for_traffic ||
          ant.carried_food.total_ug() || s.carriers.contains(ant.id) ||
          excavation==s.excavators.end() || !excavation->second.enabled) return false;
      const auto action=excavation->second.action;
      // A task label does not reserve space indefinitely. Keep actual soil
      // work, displacement and cargo outside this waiting-worker case.
      return !action.value || s.queue.at(s.queue_index.at(action)).kind==ScheduledEvent::Kind::Rest;
    }();
    const bool floor_escape=opposed_connector_yield(s) && stopped_departure &&
        stopped_departure->points[stopped_departure->cursor+1].y>ant.position.y;
    const auto giving_way = yield_to_loaded(s) &&
        (ant.caste==Caste::Worker || (sustained_supply(s) && founding_foundress(ant.id))) &&
        ((stationary && can_switch) || stopped_departure || return_yield || idle_excavator) && free_for_traffic ?
        carrier_yield_step(ant,floor_escape) : std::nullopt;
    const auto retreat=connector_backoff(s) && stopped_departure && free_for_traffic && !giving_way ?
        blocked_departure_step(ant,*stopped_departure) : std::nullopt;
    bool at_wick=false;
    bool turn_to_wick=false;
    std::optional<PositionM> wick_step;
    const bool own_wick_priority=wick_intake_priority(s) && founding_foundress(ant.id);
    // An idle worker below ground can leave a blocked departure to use a
    // sensed wick. Active motion and externally carried loads stay owned.
    const bool blocked_wick_departure=blocked_departure_drink(s) && stopped_departure && !active_expenditure(p) &&
        ant.position.y<s.surface->config.origin_m.y &&
        !clear_worker_traffic(ant,stopped_departure->points[stopped_departure->cursor+1],body_half(ant.id));
    if (sustained_supply(s) && ((stationary && can_switch) || blocked_wick_departure) &&
        !care_owned(s,ant.id) && (!giving_way || own_wick_priority)) {
      // A queen can take an already legal route to a payable wick when
      // she has a water shortfall. Traffic still owns all occupied sweeps.
      if (const auto wick=local_wick_contact(ant,p)) {
        at_wick=mouth_at_supply(ant,depot_mouth_target(ant,*wick));
        if (!at_wick) {
          const auto step=wick_approach(ant,*wick);
          if (step!=ant.position) wick_step=step;
          else {
            wick_step=wick_turn_step(ant,*wick);
            turn_to_wick=wick_step.has_value();
          }
        }
      }
    }
    const bool return_review=wake.payload==completed_return_wake || wake.payload==carbohydrate_delivery_wake;
    const bool stimulated=wake.payload>=local_stimulus_wake;
    const bool need_search=wake.payload==hunger_wake || wake.payload==thirst_wake;
    const bool cue_review=responsive_foraging(s) && wake.payload==recruitment_wake;
    const bool focused=stimulated && stimulus_meal_priority(s) && !need_search && !cue_review;
    const bool regular_work=!wake.payload || (stimulated && !focused);
    const bool returned=social_crop(s) && return_review && p.behavior==IndividualBehavior::Forage && foraging_home;
    const bool can_provision=!at_wick && !wick_step && local_founding_feeding(s) && local_founding_provisioning(s,ant.id) &&
        ant.caste==Caste::Worker && p.crop.total_ug() &&
        (stationary || returned) && can_switch && !urgent && !care_owned(s,ant.id) && !active_expenditure(p) && !giving_way;
    auto food_offer=can_provision ? local_food_offer(ant,true) : std::nullopt;
    const bool can_feed_brood=can_provision && !food_offer &&
        ingredient_min(founding_gift_supply(s.founding->profile,p),local_provisioning_shortfall(ant)).total_ug();
    const bool checked_local_offers=social_crop(s) && can_provision && !food_offer && !can_feed_brood;
    if (checked_local_offers)
      food_offer=local_food_offer(ant);
    // A tentative offer can point at a recipient on a different support
    // plane. The ordinary mouth approach cannot execute that crossing.
    const bool already_at_meal=food_offer && food_offer->first==ant.position;
    const auto floor_return=chamber_floor_return(s) && (stationary || (chamber_arrival(s) && returned)) &&
        can_provision && !already_at_meal && !can_feed_brood &&
        experienced_liquid_collector(s,ant.id) ? query_chamber_floor_step({s.world,ant.id}) : std::nullopt;
    // A stalled return next to its own chamber berth may yield for
    // drinking. No cargo is dropped and active motion keeps its lease.
    const bool may_clear_wick=stationary ? can_switch : stopped_return && ant.position.y==colony.nest_position.y &&
        within_contact(ant.position,stopped_return->points[0],s.config);
    std::optional<PositionM> intake_yield;
    const bool auxiliary_sip=wick_lane_yield(s) && at_wick && ant.caste==Caste::Worker &&
        !wick_shortfall(s.founding->profile,p,false);
    if (wick_clearance(s) && ant.caste==Caste::Worker && may_clear_wick &&
        !urgent && (!at_wick || auxiliary_sip) && !wick_step && !giving_way && !can_feed_brood &&
        !care_owned(s,ant.id) && !active_expenditure(p)) {
      if (!food_offer) intake_yield=wick_yield_step(ant);
      const bool meal_lane=mouth_passage(s) && return_yield;
      if (!intake_yield && !at_wick && mouth_clearance(s) && (stationary || meal_lane))
        intake_yield=mouth_yield_step(ant,meal_lane);
      // A worker at the wick can make room instead of loading a sip for a
      // founder who can only reach that same source once the berth clears.
      if (intake_yield && auxiliary_sip) at_wick=false;
    }
    std::optional<PositionM> chamber_step;
    const auto nursery_arrival_m=founding_nutrition(s)==FoundingNutrition::NurseryArrival ?
        2*s.geometry->config.quantum_m : .002;
    if (chamber_return(s) && can_provision && !food_offer && !can_feed_brood &&
        (a.knows_depot || private_sampling_trip(s,ant) || (familiar_site_detour(s) && familiar_liquid_exit(s,ant))) &&
        (returned || a.decisions%4!=0) && founding_gift_supply(s.founding->profile,p).carbs_ug &&
        portable_care_distance(ant.position,a.enrollment_site)>nursery_arrival_m) {
      if (private_sampling_trip(s,ant) || familiar_site_detour(s)) chamber_step=worker_depot_step(ant,a.enrollment_site);
      else {
        const auto next=mouth_approach(ant,a.enrollment_site,{});
        if (next!=ant.position && clear_resting_site(ant,next)) chamber_step=next;
      }
    }
    // An experienced forager at the actual handoff can refill the extra
    // load of carbohydrate that a locally recruited worker could collect.
    const bool repeat_delivery=sustained_supply(s) && wake.payload==carbohydrate_delivery_wake &&
        p.behavior==IndividualBehavior::Forage && foraging_home && can_switch && !urgent &&
        (!social_crop(s) || (!food_offer && !can_feed_brood)) &&
        colony.nest_food.carbs_ug<std::uint64_t(buffer)+ant.carrying_capacity_ug;
    bool at_meal=false;
    std::optional<PositionM> meal_step;
    if (!at_wick && !wick_step && !food_offer && !can_feed_brood &&
        !repeat_delivery && !(sustained_supply(s) && giving_way) &&
        can_switch && !care_owned(s,ant.id) && seeks_nest_meal(ant,p)) {
      at_meal=mouth_at_supply(ant,depot_mouth_target(ant,colony.nest_position));
      if (!at_meal) {
        const auto next=nest_meal_step(ant,colony.nest_position);
        if (next!=ant.position) meal_step=next;
      }
    }
    std::optional<PositionM> food_search_step;
    if (founding_nutrition(s)==FoundingNutrition::MealSearch && ant.caste==Caste::Worker &&
        stationary && can_switch && !care_owned(s,ant.id) && !active_expenditure(p) && !giving_way &&
        !at_wick && !wick_step && !at_meal && !meal_step && !food_offer && !can_feed_brood &&
        a.decisions%2==0 && s.founding_reserves.contains(ant.id) &&
        founding_resupply_shortfall(s.founding->profile,p,s.founding_reserves.at(ant.id),false,
                                   p.config.absorption_period).carbs_ug) {
      // ENGINEERING_FIXTURE. A short, paid local search for a meal before
      // discretionary brood work. The bearing has no access to food positions.
      auto rng=individual_rng(s.seed ^ UINT64_C(0x5345454b4d45414c),ant.id,a.decisions);
      const auto pose=*query_body({s.world,ant.id});
      const auto length=std::min(s.care_profile->perception_radius_m,portable_care_distance(pose.mouth_m,pose.abdomen_tip_m));
      const auto first=bounded_draw(rng,8);
      for (unsigned offset=0;offset<8;++offset) {
        const auto bearing=static_cast<std::uint8_t>(1+(first+offset)%8);
        const auto next=snap_micro(translated(ant.position,scale(body_heading(bearing),length)));
        if (clear_worker_site(ant,next,true)) {
          food_search_step=next;
          break;
        }
      }
    }
    const auto body_orientation=body_orientation_enabled(s) && stationary && can_provision && !food_offer &&
        !can_feed_brood && founding_gift_supply(s.founding->profile,p).carbs_ug ?
        approach_visible_body(ant) : std::nullopt;
    const auto solicitation=meal_rendezvous(s) && stationary && can_switch && (urgent || responsive_meal(s)) &&
        !care_owned(s,ant.id) && !active_expenditure(p) ? local_donor(ant) : std::nullopt;
    // ENGINEERING_FIXTURE: a bounded share of idle local work reviews samples
    // an understocked handoff even when other brood work is simultaneously available.
    // A local recovery step resets the generic program clock. A worker
    // without an exterior route can still inspect the work face between
    // owned actions, even if several recovery steps followed one another.
    const bool finding_first_exit=foraging_access(s) && ant.caste==Caste::Worker && stationary && can_switch &&
        !care_owned(s,ant.id) && !active_expenditure(p) && !s.foragers.contains(ant.id);
    const bool review_exit=departure_review(s) && regular_work && (ready || finding_first_exit) &&
        ((a.decisions+ant.id.value)%4==0 ||
         (work_face_search(s) && ant.caste==Caste::Worker && s.geometry_edits.empty() &&
          shallow_soil_cap(ant.position)));
    bool resupply=repeat_delivery;
    std::optional<PositionM> resupply_step;
    std::optional<PositionM> roof_stance;
    bool revisiting_exit=false;
    bool refill_trip=false;
    std::optional<PositionM> refill_approach;
    if (sustained_supply(s) && ant.caste==Caste::Worker && local_founding_provisioning(s,ant.id) &&
        can_switch && !care_owned(s,ant.id) && !active_expenditure(p) && !giving_way &&
        stationary && (regular_work || focused) && config.forage_weight) {
      // A worker can approach the handoff it can perceive. A departure
      // still requires actual clearance and a usable return berth.
      const auto depot=colony.nest_position;
      const auto mouth=query_body({s.world,ant.id})->mouth_m;
      const auto patch=depot_mouth_target(ant,depot);
      const bool visible=within_distance(mouth,patch,s.care_profile->perception_radius_m,true) &&
          spatially_clear(mouth,patch);
      const auto opened=!s.geometry_edits.empty();
      const auto free_crop=p.config.crop_capacity_ug-p.crop.total_ug();
      // ENGINEERING_FIXTURE. A collector can leave room for a partial liquid
      // load and refill a low sugar crop before its body exhausts that fuel.
      const auto refill_room=responsive_foraging(s) ? std::max<std::uint64_t>(1,p.config.transfer_limit_ug/4) :
          p.config.transfer_limit_ug;
      const bool refill_fits=refill_crop_room(s) ? free_crop>=refill_room :
                                             p.crop.carbs_ug<p.config.transfer_limit_ug;
      const bool refill_known=familiar_liquid_exit(s,ant) ||
          (remembered_refill(s) && remembered_liquid_berth(s,ant));
      const bool sugar_empty=remembered_refill(s) && !p.crop.carbs_ug;
      // Reserve a refill for a depleted sugar crop or a current shortfall.
      const bool refill_wanted=!demand_refill(s) || sugar_empty ||
          (responsive_foraging(s) && p.crop.carbs_ug<p.config.transfer_limit_ug && !can_feed_brood && !food_offer) ||
          founding_resupply_shortfall(s.founding->profile,p,s.founding_reserves.at(ant.id),false,
                                      p.config.absorption_period).total_ug()!=0;
      if (refill_wanted && refill_known && refill_fits &&
          (!focused || ((!food_offer || sugar_empty) && !can_feed_brood)) &&
          !at_wick && !wick_step && !at_meal &&
          (!food_offer || food_offer->first!=ant.position || sugar_empty)) {
        // An experienced collector can refill at a familiar berth. The
        // scheduled trip still pays the source and fills real crop space.
        const auto origin=s.connectors.at(ant.id).points[0];
        if (remembered_refill(s) || spatially_clear(ant.position,origin)) {
          refill_trip=foraging_home && can_forage(ant);
          if (!refill_trip && ant.position!=origin) {
            refill_approach=worker_depot_step(ant,origin);
          }
        }
      }
      // ENGINEERING_FIXTURE. A partial crop refill can conflict with a
      // return to the floor. Check the departure before climbing. A blocked
      // climb leaves the worker free to reconsider other local work.
      if (checked_refill_climb(s) && p.crop.carbs_ug && refill_approach &&
          refill_approach->y>ant.position.y) {
        auto stance=ant;
        stance.position=*refill_approach;
        if (!can_forage(stance)) {
          refill_approach.reset();
          for (const double rise:{.0005,.001,.0015,.002}) {
            stance.position=snap_micro({ant.position.x,ant.position.y+rise,ant.position.z});
            if (stance.position.y>=s.surface->config.origin_m.y ||
                !clear_resting_site(ant,stance.position) || !can_forage(stance)) continue;
            refill_approach=stance.position;
            break;
          }
        }
      }
      const bool depleted_handoff=visible && colony.nest_food.carbs_ug<buffer;
      const bool inspect_local_soil=local_crop_return(s) && !visible && review_exit && !p.crop.carbs_ug;
      const bool known_source=private_sampling_trip(s,ant) && s.foragers.at(ant.id).last_collected.value;
      const bool refill_crop=!p.crop.carbs_ug || (known_source && p.crop.carbs_ug<p.config.transfer_limit_ug);
      const bool sample_exit=worked_exit(s) && review_exit && refill_crop && foraging_home &&
          at_worked_site(s,ant.id,ant.position);
      if (review_exit && known_source && refill_crop && !foraging_home && !food_offer && !at_wick && !wick_step) {
        resupply_step=worker_depot_step(ant,s.connectors.at(ant.id).points[0]);
        revisiting_exit=resupply_step.has_value();
      }
      if (sample_exit) resupply=can_forage(ant);
      if (!resupply && !revisiting_exit && (depleted_handoff || inspect_local_soil) && !urgent) {
        resupply=depleted_handoff && foraging_home && can_forage(ant);
        if (local_entrance_work(s) && !resupply && !at_depot && !at_meal && !at_wick &&
            !meal_step && !wick_step && (review_exit || (!food_offer && !can_feed_brood)) && excavation==s.excavators.end()) {
          const auto& terrain=s.geometry->config;
          const auto nearby=nearest_grid_point(ant.position,terrain,true);
          if (nearby) {
            // Touch a nearby work surface before enrolling. Positions are
            // candidate local stances, never a known path to exterior food.
            for (const auto dx : {0,-2,2,-4,4}) {
              for (const auto dz : {0,-2,2,-4,4}) {
                const auto site=physical({nearby->x+dx,nearby->y,nearby->z+dz},terrain);
                if ((site==ant.position || clear_worker_site(ant,site,true)) && shallow_soil_cap(site)) {
                  roof_stance=site;
                  break;
                }
              }
              if (roof_stance) break;
            }
          }
        }
        if (responsive_meal(s) && review_exit && !opened && !roof_stance && !resupply &&
            !at_wick && !food_offer && excavation==s.excavators.end()) {
          const auto& g=s.geometry->config;
          const auto origin=nearest_grid_point(ant.position,g,true);
          const auto radius=s.care_profile->perception_radius_m;
          // Sample reachable bands of the local wall. A berth needs both a
          // visible roof and clearance for the existing loaded excavation path.
          // This search reveals neither a surface food location nor a safe exit.
          if (origin) {
            std::optional<PositionM> nearest;
            std::vector<PositionM> indirect;
            auto gap=std::numeric_limits<std::int64_t>::max();
            constexpr std::array<std::pair<int,int>,8> rays{{{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}}};
            const auto extent=std::min(32,static_cast<int>(radius/g.quantum_m));
            if (work_face_search(s)) {
              // Interleave every lattice column across eight local reviews.
              // Thin corner berths can lie between compass rays. Include all
              // three body heights from the present floor to loaded clearance.
              const auto strip=static_cast<int>((a.decisions/4+ant.id.value)%8);
              for (int dx=-extent+strip;dx<=extent;dx+=8) for (int dz=-extent;dz<=extent;++dz) {
                for (int dy=0;dy<=2;++dy) {
                  const auto site=physical({origin->x+dx,origin->y+dy,origin->z+dz},g);
                  const auto distance=std::llround(portable_care_distance(ant.position,site)*1'000'000);
                  if (distance>=gap || !within_distance(ant.position,site,radius,true) ||
                      !spatially_clear(mouth,site) || !shallow_soil_cap(site)) continue;
                  if (site!=ant.position && !clear_worker_site(ant,site,true)) {
                    if (floor_work_detour(s) && site.y==ant.position.y) indirect.push_back(site);
                    continue;
                  }
                  gap=distance;
                  roof_stance=site;
                }
              }
            }
            for (int ring=0;ring<=extent && !roof_stance;ring+=2) {
              for (const auto& [x,z]:rays) {
                for (int dy=0;dy<=2;dy+=2) {
                  const auto site=physical({origin->x+x*ring,origin->y+dy,origin->z+z*ring},g);
                  if (!within_distance(ant.position,site,radius,true) || !spatially_clear(mouth,site) ||
                      !shallow_soil_cap(site)) continue;
                  if (site==ant.position || clear_worker_site(ant,site,true)) { roof_stance=site; break; }
                  const auto distance=std::llround(portable_care_distance(ant.position,site)*1'000'000);
                  if (distance<gap) { nearest=site; gap=distance; }
                }
                if (roof_stance || !ring) break;
              }
            }
            if (!roof_stance && !indirect.empty()) {
              const auto next=local_floor_route(ant,{},nullptr,indirect);
              if (next!=ant.position) roof_stance=next;
            }
            if (!roof_stance && nearest) {
              const auto goal=*nearest;
              for (std::uint8_t dir=1;dir<=8;++dir) {
                const auto next=snap_micro(translated(ant.position,scale(body_heading(dir),.001)));
                const auto remaining=std::llround(portable_care_distance(next,goal)*1'000'000);
                if (remaining<gap && clear_worker_site(ant,next,true)) {
                  gap=remaining;
                  roof_stance=next;
                }
              }
            }
          }
        }
        // A worker already in its familiar departure area does not abandon
        // that refill for an empty generic handoff. Otherwise the two reviews
        // can send it back and forth between those stances after every step.
        const bool stay_at_refill=refill_handoff(s) && refill_known && refill_wanted && foraging_home;
        if (depleted_handoff && !resupply && !at_depot && !roof_stance) {
          if (!stay_at_refill) resupply_step=worker_depot_step(ant);
          else if (surface_traffic(s) && !refill_trip && !refill_approach && !can_forage(ant)) {
            // Perceiving a familiar berth is not the same as being able to leave.
            // Accept a paid repositioning only if it opens a local connector.
            if (const auto next=worker_depot_step(ant)) {
              auto stance=ant;
              stance.position=*next;
              if (can_forage(stance)) resupply_step=next;
            }
          }
        }
      }
      if (finding_first_exit && review_exit && !urgent && !food_offer && !can_feed_brood &&
          !at_meal && !meal_step && !resupply && !roof_stance && excavation!=s.excavators.end() &&
          excavation->second.path_size==1 && excavation->second.digs) {
        const auto face=physical(excavation->second.path[0],s.geometry->config);
        // Soil removal can leave a partial shaft. Revisit the worker's own
        // work face while it remains perceptible and still contains soil.
        if (within_distance(ant.position,face,s.care_profile->perception_radius_m,true) &&
            spatially_clear(ant.position,face) && shallow_soil_cap(face)) {
          if (ant.position==face) roof_stance=face;
          else roof_stance=worker_depot_step(ant,face);
        }
      }
      if (!resupply && !resupply_step && !roof_stance && (urgent || ready) && (opened || a.knows_depot) &&
          (visible || a.knows_depot) && !foraging_home) {
        // Previously visited stores can cue a search even out of sight.
        // The worker only tastes their inventory after returning to it.
        resupply_step=worker_depot_step(ant);
      }
    }
    bool leaving_from_wall=false;
    if (refill_wall_departure(s) && floor_return && !returned && !at_meal && !meal_step) {
      leaving_from_wall=refill_trip;
      if (!leaving_from_wall && refill_approach) {
        // A checked departure has priority over sending this worker back
        // down. A remembered position alone can cause a wall/floor cycle.
        auto next=ant;
        next.position=*refill_approach;
        leaving_from_wall=can_forage(next);
        // ENGINEERING_FIXTURE. A completed refill leg can lead to a
        // different starting height on the same reachable wall. Look for a
        // usable connector before descending or revisiting an old berth.
        if (!leaving_from_wall && checked_refill_launch(s) && wake.payload==refill_arrival_wake &&
            !p.crop.carbs_ug && !food_offer) {
          for (const double rise:{.0005,.001,.0015,.002}) {
            next.position=snap_micro({ant.position.x,ant.position.y+rise,ant.position.z});
            if (next.position.y>=s.surface->config.origin_m.y ||
                !clear_resting_site(ant,next.position) || !can_forage(next)) continue;
            refill_approach=next.position;
            leaving_from_wall=true;
            break;
          }
        }
        // Keep making confirmed progress when the ordinary refill route
        // takes several legal steps to reach a usable departure stance.
        if (!leaving_from_wall && multi_leg_refill(s) && wake.payload==refill_arrival_wake &&
            !p.crop.carbs_ug && !food_offer) {
          const auto berth=s.connectors.at(ant.id).points[0];
          leaving_from_wall=closer_to_refill_berth(ant.position,*refill_approach,berth);
        }
      }
    }
    const auto plan_food_offer=[&](Choice& plan,const std::pair<PositionM,EntityId>& offer) {
      plan.contact_target=offer.second;
      if (offer.first==ant.position) plan.behavior=IndividualBehavior::Nurse;
      else {
        plan.resting_site=offer.first;
        plan.transit=CareAct::ApproachNestmate;
        if (crop_exchange(s)) plan.meal_steps=s.care_profile->motion->search_steps;
      }
    };
    const auto plan_refill=[&](Choice& plan) {
      if (refill_trip) plan.behavior=IndividualBehavior::Forage;
      else {
        plan.resting_site=refill_approach;
        // A depot approach may enter its feeding stance. Ordinary roaming cannot.
        plan.transit=familiar_site_detour(s) && *refill_approach==colony.nest_position ?
            CareAct::DepotApproach : CareAct::NestReposition;
        if (stimulus_refill_intent(s) && plan.transit==CareAct::NestReposition)
          plan.meal_steps=1;
      }
    };
    if (integrated_care(s) && care_owned(s,ant.id)) {
      // The ordinary wake stays alive while the finite care lease owns motion.
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (at_wick || wick_step) {
      if (ant.caste==Caste::Worker) choice.behavior=IndividualBehavior::Rest;
      choice.drink=at_wick;
      choice.resting_site=wick_step;
      choice.transit=CareAct::DepotApproach;
      if (!turn_to_wick) choice.meal_steps=s.care_profile->motion->search_steps;
      native_local_plan=NativeWorkerIntent::Drink;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (solicitation) {
      if (solicitation->first==ant.position) choice.solicitation=solicitation->second;
      else {
        choice.resting_site=solicitation->first;
        choice.contact_target=solicitation->second;
        choice.transit=CareAct::ApproachNestmate;
        choice.meal_steps=s.care_profile->motion->search_steps;
      }
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (intake_yield) {
      choice.resting_site=intake_yield;
      choice.transit=CareAct::NestReposition;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (floor_return && !leaving_from_wall) {
      if (returned) choice.behavior=IndividualBehavior::Rest;
      choice.resting_site=floor_return;
      choice.transit=CareAct::DepotApproach;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if ((refill_trip || refill_approach) && !(rate_limited_uptake(s) && (at_meal || meal_step))) {
      auto selected=NativeWorkerIntent::Forage;
      if (food_offer && !urgent && native_policy && !renewal_policy) {
        auto local=native_worker_body(p,s.founding->profile,s.founding_reserves.at(ant.id));
        local.local_exchange=true;
        local.legal=(1U<<static_cast<unsigned>(NativeWorkerIntent::Forage)) |
                    (1U<<static_cast<unsigned>(NativeWorkerIntent::Exchange));
        selected=native_policy->choose({s.m.now,wake.id,NativeWorkerSite::RefillOrShare,local,selected});
        offered_policy=true;
      }
      native_local_plan=selected;
      if (selected==NativeWorkerIntent::Exchange) plan_food_offer(choice,*food_offer);
      else plan_refill(choice);
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (body_orientation) {
      choice.resting_site=body_orientation;
      choice.transit=CareAct::NestReposition;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (review_exit && (resupply || roof_stance || resupply_step) && !food_offer && !urgent) {
      if (resupply) {
        choice.behavior=IndividualBehavior::Forage;
        native_local_plan=NativeWorkerIntent::Forage;
      }
      else if (roof_stance && *roof_stance==ant.position) choice.behavior=IndividualBehavior::Excavate;
      else {
        choice.resting_site=roof_stance ? roof_stance : resupply_step;
        choice.transit=revisiting_exit || (work_face_search(s) && roof_stance && *roof_stance!=colony.nest_position) ?
                       CareAct::NestReposition : CareAct::DepotApproach;
      }
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (food_offer) {
      plan_food_offer(choice,*food_offer);
      native_local_plan=NativeWorkerIntent::Exchange;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (can_feed_brood) {
      choice.care=true;
      choice.behavior=IndividualBehavior::Nurse;
      native_local_plan=NativeWorkerIntent::BroodCare;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (chamber_step) {
      choice.resting_site=chamber_step;
      choice.transit=familiar_site_detour(s) && *chamber_step==colony.nest_position ?
          CareAct::DepotApproach : CareAct::NestReposition;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (at_meal || meal_step) {
      native_local_plan=NativeWorkerIntent::Eat;
      if (at_meal) {
        if (ant.caste==Caste::Worker) {
          choice.behavior=IndividualBehavior::Rest;
          choice.worker_meal=local_needs(s);
        }
        else choice.queen_meal=local_founding_feeding(s) && founding_foundress(ant.id);
        urgent=true;
      } else {
        choice.resting_site=meal_step;
        choice.transit=CareAct::DepotApproach;
        choice.meal_steps=s.care_profile->motion->search_steps;
      }
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (giving_way) {
      if (ant.caste==Caste::Worker) choice.behavior=IndividualBehavior::Rest;
      choice.resting_site=giving_way->first;
      choice.contact_target=giving_way->second;
      choice.transit=CareAct::YieldToCarrier;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (retreat) {
      choice.behavior=IndividualBehavior::Rest;
      choice.resting_site=retreat;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (food_search_step) {
      choice.resting_site=food_search_step;
      choice.transit=CareAct::NestReposition;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (ant.caste==Caste::Queen) {
      if (!mouth_access(s) && anatomical_nest(s) && can_switch && founding_foundress(ant.id) &&
          !within_contact(ant.position,colony.nest_position,s.config) &&
          within_distance(ant.position,colony.nest_position,s.care_profile->perception_radius_m,true) &&
          spatially_clear(ant.position,colony.nest_position) &&
          foundress_nest_meal(s.founding->profile,p,s.founding_reserves.at(ant.id),colony.nest_food).total_ug()) {
        // The already familiar, locally reachable handoff site can cue a
        // paid approach. Physiology still debits actual stock at intake.
        choice.resting_site=worker_depot_step(ant);
        choice.transit=CareAct::DepotApproach;
      }
      choice.care=!choice.resting_site && can_switch && !urgent && s.m.now>a.last_program_change &&
                  local_care_available({s.world,ant.id});
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (roof_stance && *roof_stance!=ant.position) {
      choice.resting_site=roof_stance;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (resupply || resupply_step) {
      if (resupply) choice.behavior=IndividualBehavior::Forage;
      native_local_plan=NativeWorkerIntent::Forage;
      choice.resting_site=resupply_step;
      choice.transit=revisiting_exit && !(familiar_site_detour(s) && resupply_step==colony.nest_position) ?
          CareAct::NestReposition : CareAct::DepotApproach;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (worker_motor(s) && (!a.decisions ||
               (buffer && !s.foragers.contains(ant.id) && s.care.contains(ant.id) &&
                s.care.at(ant.id).act==CareAct::DepotApproach)) && p.mother.value &&
               p.behavior==IndividualBehavior::Paused && !foraging_home && !roof_stance &&
               (choice.resting_site=worker_depot_step(ant))) {
      // Emergence schedules a direct review, before any return notification.
      choice.transit=CareAct::DepotApproach;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (!worker_motor(s) && bounded_brood_space(s) && can_switch && !at_depot && stationary && p.mother.value &&
               (!local_nest_activity(s) || ready || urgent) &&
               within_contact(ant.position,colony.nest_position,s.config) &&
               clear_care_segment(ant.position,colony.nest_position,body_half(ant.id))) {
      // A worker emerging among the brood can see the nearby depot. Use the
      // existing paid return action before assigning a depot-owned program.
      choice.care=true;
      inspect_decision(wake,{},1,static_cast<std::uint64_t>(choice.behavior));
    } else if (can_switch && return_review && s.long_term) {
      choice.behavior=IndividualBehavior::Rest;
      ContactSample local;
      if (foraging_home && !urgent && config.exchange_enabled && local_founding_provisioning(s,ant.id)) {
        const auto stock=private_sampling_trip(s,ant) && !within_contact(ant.position,colony.nest_position,s.config)
            ? FoodMass{} : colony.nest_food;
        const auto available = sum(stock,founding_gift_supply(s.founding->profile,p));
        if (available.total_ug()) {
          local = sample_contacts({s.world,ant.id},a.decisions ^ UINT64_C(0x45434f4c4f4759));
          choice.sample = {0,local.candidates_examined,local.bucket_queries,local.tree_visits,0};
          for (const auto other : local.ants) {
            const auto receiver = query_physiology(other);
            const auto stage = query_ant(other)->stage;
            if (receiver && receiver->crop.total_ug()<receiver->config.crop_capacity_ug &&
                ingredient_min(available,signaled_need(*receiver,stage,true)).total_ug()) {
              choice.behavior=IndividualBehavior::Nurse;
              break;
            }
          }
        }
      }
      if (worker_motor(s) && at_depot && !urgent && choice.behavior==IndividualBehavior::Rest)
        choice.resting_site=local_resting_site(ant);
      inspect_decision(wake,local,1,static_cast<std::uint64_t>(choice.behavior));
    } else if (can_switch && (ready || cue_review) && !focused) {
      const auto sample = sample_contacts(
          {s.world, ant.id}, a.decisions ^ UINT64_C(0x45434f4c4f4759));
      choice.sample = {0, sample.candidates_examined, sample.bucket_queries,
                       sample.tree_visits, 0};
      bool need = false, crop_work = false, unmet = false;
      const bool nest_contact =
          within_contact(ant.position,colony.nest_position,s.config) &&
          (!s.surface || s.geometry || s.config.continuous_spatial_motion ||
           s.surface->locate(ant.position) ==
               s.surface->locate(colony.nest_position)) &&
          spatially_clear(ant.position, colony.nest_position);
      const auto stock = nest_contact ? colony.nest_food : FoodMass{};
      // ENGINEERING_FIXTURE. A worker already in contact with the depot can
      // assess this supply. No estimate from a different part of the nest.
      const bool low_pantry = s.ecological && s.ecological->local_pantry_checks && s.surface && nest_contact &&
          (buffer ? (stock.carbs_ug < buffer || stock.water_ug < buffer) : stock.carbs_ug < p.config.transfer_limit_ug);
      const auto available = sum(p.crop, stock);
      for (const auto other : sample.ants) {
        const auto q = query_physiology(other);
        if (!q)
          continue;
        const auto stage = s.ants.get(s.ants.index.at(other.id)).stage;
        const auto signal=signaled_need(*q,stage,s.long_term!=nullptr);
        if (signal.total_ug() && ingredient_min(available,signal)!=signal) unmet=true;
        if (q->crop.total_ug() < q->config.crop_capacity_ug &&
            ingredient_min(available, signaled_need(*q, stage,s.long_term!=nullptr)).total_ug())
          need = true;
        if (q->crop.total_ug() < q->config.crop_capacity_ug &&
            ingredient_min(p.crop, signaled_need(*q, stage,s.long_term!=nullptr)).total_ug())
          crop_work = true;
      }
      bool forage = foraging_home && can_forage(ant);
      const bool forage_possible = forage;
      bool refill = false;
      if (forage && local_founding_provisioning(s,ant.id) && s.founding->profile.dietary &&
          s.founding->profile.dietary->local_resupply && s.foragers.contains(ant.id) && s.foragers.at(ant.id).collections) {
        const auto& founding=s.founding->profile;
        const auto understocked=[&](EntityId id,const PhysiologyState& local) {
          const auto deficit=founding_resupply_shortfall(founding,local,s.founding_reserves.at(id),
                               s.founding->founder==id,config.decision_interval);
          return ingredient_min(deficit,stock)!=deficit;
        };
        refill=understocked(ant.id,p);
        for (const auto other : sample.ants) {
          if (refill) break;
          if (s.founding_reserves.contains(other.id) && query_ant(other)->stage==LifeStage::Adult)
            refill=understocked(other.id,*query_physiology(other));
        }
      }
      bool soil = false;
      if (at_depot && s.geometry && (sample.ants.size()>=2 || local_nest_activity(s)) &&
          quantized(ant.position,s.geometry->config)) {
        const auto &g = s.geometry->config;
        const auto origin = *quantized(ant.position, g);
        constexpr std::array<PointQ, 6> directions{{{1, 0, 0},
                                                    {-1, 0, 0},
                                                    {0, 1, 0},
                                                    {0, -1, 0},
                                                    {0, 0, 1},
                                                    {0, 0, -1}}};
        for (const auto d : directions)
          for (std::int32_t step = 1; step <= g.reach_q; ++step) {
            const auto material = query_material(
                physical({origin.x + d.x * step, origin.y + d.y * step,
                          origin.z + d.z * step},
                         g));
            if (material == Material::Soil)
              soil = true;
            if (material != Material::Void)
              break; // Rock occludes soil behind it.
          }
      }
      if (!soil && at_depot && nest_scoring(s)!=NestScoring::Original && s.excavators.contains(ant.id))
        soil=s.excavators.at(ant.id).digs!=0;
      if (s.long_term && s.long_term->demand_feedback) {
        const auto self=signaled_need(p,ant.stage);
        const bool spare_collection=responsive_foraging(s) &&
            p.config.crop_capacity_ug-p.crop.total_ug()>=p.config.transfer_limit_ug &&
            ((a.decisions+ant.id.value)%4==0 || local_provisioning_shortfall(ant,available).protein_ug);
        forage=forage && (spare_collection || low_pantry || unmet || (self.total_ug() && ingredient_min(stock,self)!=self));
        const bool exit_work=buffer && !forage_possible &&
            ((at_depot && low_pantry && shallow_soil_cap(ant.position)) ||
             (roof_stance && *roof_stance==ant.position) || (at_dig_origin && low_pantry && shallow_soil_cap(ant.position)));
        soil=!urgent && (exit_work || (soil && local_space_demand({s.world,ant.id},sample.ants.size())));
      }
      if (urgent &&
          ingredient_min(stock, nutrient_demand(p, ant.stage)).total_ug())
        choice.behavior = IndividualBehavior::Rest;
      else if (refill)
        choice.behavior = IndividualBehavior::Forage;
      else if (config.local_work_continuation && !urgent &&
               config.exchange_enabled && crop_work &&
               p.behavior == IndividualBehavior::Nurse)
        // Continue work witnessed in this local encounter. No stored request,
        // global deficit or promised transfer survives a later failed contact.
        choice.behavior = IndividualBehavior::Nurse;
      else {
        const bool care=integrated_care(s) && !urgent && local_care_available({s.world,ant.id});
        const std::array<std::pair<IndividualBehavior, std::uint64_t>, 5>
            options{
                {{IndividualBehavior::Rest, config.rest_weight},
                 {IndividualBehavior::Forage,
                  forage ? config.forage_weight : 0U},
                 {IndividualBehavior::Nurse,
                  need && config.exchange_enabled ? config.nurse_weight : 0U},
                 {IndividualBehavior::Excavate,
                  soil ? config.excavate_weight : 0U},
                 {IndividualBehavior::Nurse, care ? config.nurse_weight : 0U}}};
        std::uint64_t total = 0;
        for (const auto &option : options)
          total += option.second;
        auto rng = individual_rng(s.seed ^ UINT64_C(0x533645434f4c4f47), ant.id,
                                  a.decisions);
        auto draw = bounded_draw(rng, total);
        auto native_selection=options.size();
        for (std::size_t i=0;i<options.size();++i) {
          const auto [program,weight]=options[i];
          if (draw < weight) {
            native_selection=i;
            choice.behavior = program;
            choice.care=i==options.size()-1;
            break;
          }
          draw -= weight;
        }
        if (native_policy && !renewal_policy) {
          static_assert(options.size()==static_cast<std::size_t>(NativeWorkerIntent::Drink));
          std::uint8_t legal=0;
          for (std::size_t i=0;i<options.size();++i)
            if (options[i].second) legal=static_cast<std::uint8_t>(legal | (1U<<i));
          if (std::popcount(legal)>1) {
            auto local=native_worker_body(p,s.founding->profile,s.founding_reserves.at(ant.id));
            local.local_contacts=sample.ants.size();
            local.depot_contact=nest_contact;
            local.low_local_pantry=low_pantry;
            local.local_exchange=need;
            local.local_shortfall=unmet;
            local.legal=legal;
            const auto selected=static_cast<std::size_t>(native_policy->choose(
                {s.m.now,wake.id,NativeWorkerSite::GeneralWork,local,static_cast<NativeWorkerIntent>(native_selection)}));
            offered_policy=true;
            choice.behavior=options[selected].first;
            choice.care=selected==options.size()-1;
          }
        }
        // A successful delivery can satisfy the ordinary refill threshold at
        // the instant it leaves a cue. A local responder can still work toward
        // one additional load of carbohydrate above that threshold.
        const bool room_for_recruitment = !buffer || low_pantry || unmet ||
            (responsive_foraging(s) && p.config.crop_capacity_ug-p.crop.total_ug()>=p.config.transfer_limit_ug) ||
            stock.carbs_ug < buffer ||
            stock.carbs_ug-buffer < ant.carrying_capacity_ug;
        if (!foraging_supply(s) && s.ecological && s.ecological->recruitment && forage_possible && !urgent && room_for_recruitment &&
            p.behavior != IndividualBehavior::Forage &&
            (reachable_refill(s) || !s.foragers.contains(ant.id) || !s.foragers.at(ant.id).collections)) {
          const auto consider=[&](EntityId scout,const auto& cue) {
            if (scout==ant.id || cue.fact<=choice.cue ||
                s.m.now.milliseconds-cue.time.milliseconds>=s.ecological->cue_lifetime.milliseconds ||
                !within_contact(ant.position,cue.position,s.config) ||
                !spatially_clear(ant.position,cue.position)) return;
            const auto other=query_ant({s.world,scout});
            if (other && other->stage==LifeStage::Adult && other->colony==ant.colony) {
              choice.scout=scout;
              choice.cue=cue.fact;
            }
          };
          if (buffer) {
            // A cue remains at the handoff point for its declared lifetime.
            // The other worker can detect it on arrival after the scout has
            // cleared the passage. Food coordinates are never transferred.
            for (const auto& [scout,cue]:s.recruitment_signals) consider(scout,cue);
          } else for (const auto other:sample.ants) {
            const auto cue=s.recruitment_signals.find(other.id);
            if (cue!=s.recruitment_signals.end()) consider(other.id,cue->second);
          }
          if (choice.cue.value && choice.behavior != IndividualBehavior::Forage) {
            auto response = individual_rng(s.seed ^ UINT64_C(0x524543525549544d), ant.id, a.decisions);
            if (bounded_draw(response, 1000000) < s.ecological->cue_response_ppm) {
              choice.behavior = IndividualBehavior::Forage;
              choice.care = false;
              choice.recruited = true;
            }
          }
        }
      }
      if (worker_motor(s) && !foraging_home && !choice.care && stationary && !roof_stance &&
          ((urgent && !nest_contact) || (!urgent && (unmet || low_pantry) && config.forage_weight &&
            s.surface && (p.crop.total_ug()<p.config.crop_capacity_ug/2 ||
                          choice.behavior==IndividualBehavior::Rest)))) {
        choice.resting_site=worker_depot_step(ant);
        if (choice.resting_site) choice.transit=CareAct::DepotApproach;
      }
      if (buffer && stationary && !urgent && !choice.care && !choice.resting_site &&
          choice.behavior==IndividualBehavior::Rest) {
        // ENGINEERING_FIXTURE. Adult experience raises a small lottery weight.
        // Competing work remains eligible at the next local review.
        const auto age=s.m.now.milliseconds-a.enrolled_at.milliseconds;
        const auto weight=8+std::min<std::int64_t>(3,age/(2*static_cast<std::int64_t>(founding_day_ms)));
        auto patrol=individual_rng(s.seed ^ UINT64_C(0x454e5452414e4345),ant.id,a.decisions);
        if (bounded_draw(patrol,32)<static_cast<std::uint64_t>(weight)) {
          choice.resting_site=entrance_patrol_step(ant);
          if (choice.resting_site) choice.transit=CareAct::EntrancePatrol;
        }
      }
      if (!choice.resting_site && (at_depot || worker_motor(s)) && !urgent &&
          choice.behavior==IndividualBehavior::Rest)
        choice.resting_site=local_resting_site(ant);
      inspect_decision(wake, sample, 1, static_cast<std::uint64_t>(choice.behavior));
    } else {
      inspect_decision(wake, {}, 1, static_cast<std::uint64_t>(choice.behavior));
    }
    // A provisional oral approach can fail when the other body owns the
    // first leg. Keep the already verified sidestep through this pass.
    const bool yielding_wick=auxiliary_sip && intake_yield.has_value();
    const bool free_to_offer=!choice.resting_site || (local_founding_feeding(s) &&
        !yielding_wick &&
        (choice.transit==CareAct::NestReposition || choice.transit==CareAct::EntrancePatrol));
    if (local_traffic(s) && ant.caste==Caste::Worker && can_switch && !urgent && !choice.care && free_to_offer &&
        !care_owned(s,ant.id) && !active_expenditure(p) && (p.behavior==IndividualBehavior::Rest || p.behavior==IndividualBehavior::Paused) &&
        (choice.behavior==IndividualBehavior::Rest || choice.behavior==IndividualBehavior::Paused)) {
      // This decision still uses the same state as the earlier offer search.
      if (const auto offer=checked_local_offers ? food_offer : local_food_offer(ant)) {
        choice.contact_target=offer->second;
        if (offer->first==ant.position) {
          choice.resting_site.reset();
          choice.behavior=IndividualBehavior::Nurse;
        }
        else {
          choice.resting_site=offer->first;
          choice.transit=CareAct::ApproachNestmate;
          if (crop_exchange(s)) choice.meal_steps=s.care_profile->motion->search_steps;
        }
      } else if (!choice.resting_site) {
        if (const auto contact=local_contact_step(ant)) {
          choice.resting_site=contact->first;
          choice.contact_target=contact->second;
          choice.transit=CareAct::ApproachNestmate;
        }
      }
    }
    if (departure_review(s) && choice.behavior==IndividualBehavior::Excavate &&
        p.behavior!=IndividualBehavior::Excavate && excavation!=s.excavators.end() && excavation->second.path_size) {
      const auto& work=excavation->second;
      const auto end=physical(work.path[work.path_size-1],s.geometry->config);
      if (ant.position!=end) {
        // An off-depot worker cannot restart its old dig from a different berth.
        // Keep the itinerary. Only an actual local return can make it usable again.
        choice.behavior=IndividualBehavior::Rest;
        if (within_distance(ant.position,end,s.care_profile->perception_radius_m,true) &&
            clear_worker_site(ant,end,true)) {
          choice.resting_site=end;
          choice.transit=CareAct::DepotApproach;
        }
      }
    }
    if (responsive_foraging(s) && regular_work && stationary && can_switch &&
        !care_owned(s,ant.id) && !active_expenditure(p) && !choice.care && !choice.resting_site &&
        !choice.drink && !choice.worker_meal && !choice.contact_target.value &&
        (choice.behavior==IndividualBehavior::Paused || choice.behavior==IndividualBehavior::Rest) &&
        (urgent || (a.decisions+ant.id.value)%4==0))
      choice.resting_site=local_scout_step(ant);
    if (rate_limited_uptake(s) && !foraging_supply(s) && cue_review && ant.caste==Caste::Worker && !foraging_home &&
        stationary && can_switch && !urgent && !care_owned(s,ant.id) && !active_expenditure(p) &&
        !choice.care && !choice.resting_site && !choice.drink && !choice.worker_meal &&
        !choice.contact_target.value && (reachable_refill(s) || !s.foragers.contains(ant.id) || !s.foragers.at(ant.id).collections)) {
      // Walk toward a locally sensed handoff. Recruitment is still resolved
      // only at contact, from an accessible departure berth.
      for (const auto& [scout,cue]:s.recruitment_signals) {
        if (scout==ant.id || s.m.now.milliseconds-cue.time.milliseconds>=s.ecological->cue_lifetime.milliseconds ||
            !within_distance(ant.position,cue.position,s.care_profile->perception_radius_m,true) ||
            !spatially_clear(ant.position,cue.position)) continue;
        const auto peer=query_ant({s.world,scout});
        if (!peer || !peer->alive() || peer->colony!=ant.colony) continue;
        if (const auto step=worker_depot_step(ant,cue.position)) {
          choice.resting_site=step;
          choice.transit=CareAct::DepotApproach;
          break;
        }
      }
    }
    // Finish checking the just-selected refill berth before considering a
    // different handoff. A fresh cue can still schedule its own review.
    if (foraging_supply(s) && wake.payload!=refill_arrival_wake && s.ecological->recruitment && ant.caste==Caste::Worker &&
        stationary && can_switch && !urgent && !care_owned(s,ant.id) && !active_expenditure(p) &&
        !choice.drink && !choice.worker_meal && !choice.contact_target.value &&
        !food_offer && !can_feed_brood && !wick_step && !meal_step && !giving_way && !yielding_wick &&
        choice.behavior!=IndividualBehavior::Forage && config.forage_weight &&
        p.config.crop_capacity_ug-p.crop.total_ug()>=p.config.transfer_limit_ug) {
      EntityId scout;
      EventId cue_id;
      for (const auto& [source,cue]:s.recruitment_signals) {
        if (source==ant.id || cue.fact<=cue_id ||
            s.m.now.milliseconds-cue.time.milliseconds>=s.ecological->cue_lifetime.milliseconds ||
            !within_recruitment_range(s,ant.position,cue.position) || !spatially_clear(ant.position,cue.position)) continue;
        const auto peer=query_ant({s.world,source});
        if (peer && peer->alive() && peer->colony==ant.colony) { scout=source; cue_id=cue.fact; }
      }
      if (cue_id.value) {
        if (foraging_home && can_forage(ant)) {
          choice.scout=scout;
          choice.cue=cue_id;
          auto response=individual_rng(s.seed ^ UINT64_C(0x524543525549544d),ant.id,a.decisions);
          if (bounded_draw(response,1000000)<s.ecological->cue_response_ppm) {
            choice.behavior=IndividualBehavior::Forage;
            choice.care=false;
            choice.resting_site.reset();
            choice.recruited=true;
          }
        } else if (const auto step=worker_depot_step(ant)) {
          // Receive a local signal, then find a berth by the usual route
          // checks. The cue carries neither a food coordinate nor a route.
          choice.care=false;
          choice.resting_site=step;
          choice.transit=CareAct::DepotApproach;
        }
      }
    }
    if (renewal_policy && !native_local_plan && !choice.contact_target.value && !choice.recruited) {
      // Classify the ordinary result before offering alternatives. In
      // particular the weighted care choice also owns a legal native plan.
      if (choice.care) native_local_plan=NativeWorkerIntent::BroodCare;
      else if (!choice.resting_site && choice.behavior==IndividualBehavior::Forage)
        native_local_plan=NativeWorkerIntent::Forage;
      else if (!choice.resting_site && choice.behavior==IndividualBehavior::Excavate)
        native_local_plan=NativeWorkerIntent::Excavate;
      else if (choice.behavior==IndividualBehavior::Rest &&
               (!choice.resting_site || choice.transit==CareAct::NestReposition))
        native_local_plan=NativeWorkerIntent::Rest;
    }
    const bool review_in_place=stationary || returned;
    const bool review_upkeep=renewal_policy ? needs_immediate_upkeep : urgent;
    const bool review_clear=free_for_traffic && !giving_way && !retreat && !intake_yield;
    const bool review_committed=choice.recruited || choice.solicitation.value ||
        ((choice.drink || choice.worker_meal) && choice.contact_target.value);
    const bool provision_review=expanded_policy && review_in_place && can_switch && !review_upkeep && review_clear && !review_committed;
    // A native draw can be the only safe plan even when a blocked departure or
    // short-horizon upkeep excludes alternative work. Keep its local receipt.
    const bool native_wick=renewal_policy && native_local_plan==NativeWorkerIntent::Drink &&
        (choice.drink || (wick_step && choice.resting_site==wick_step));
    if (!offered_policy && native_local_plan && (provision_review || native_wick)) {
      // Freeze the chosen native plan and the other locally admissible plans
      // at the same wake. Existing motion, custody and traffic retain priority.
      const auto intent_bit=[](NativeWorkerIntent intent) {
        return static_cast<std::uint8_t>(1U<<static_cast<unsigned>(intent));
      };
      std::array<std::optional<Choice>,native_worker_search_intent_count> plans{};
      const auto native=*native_local_plan;
      auto local=native_worker_body(p,s.founding->profile,s.founding_reserves.at(ant.id));
      local.legal=intent_bit(native);
      if (renewal_policy) {
        using Block=NativeWorkerReviewBlock;
        const auto bit=[](bool held,Block reason) { return held ? static_cast<std::uint8_t>(reason) : std::uint8_t{0}; };
        auto& review=local.provision_review.emplace();
        review.crop=p.crop;
        review.body_water_ug=p.hydration_ug;
        review.own_deficit_ug=wick_shortfall(s.founding->profile,p,false);
        review.blocked=static_cast<std::uint8_t>(bit(!review_in_place,Block::Transit) |
            bit(!can_switch,Block::SwitchOwnership) | bit(review_upkeep,Block::ImmediateUpkeep) |
            bit(!review_clear,Block::Traffic) | bit(review_committed,Block::CommittedPlan));
      }
      if (choice.drink || choice.worker_meal ||
          (native==NativeWorkerIntent::Exchange && food_offer && food_offer->first==ant.position))
        local.contact_ready=intent_bit(native);
      const auto offer=[&](NativeWorkerIntent intent) -> Choice& {
        auto& plan=plans[static_cast<std::size_t>(intent)].emplace();
        plan.event=wake;
        plan.behavior=p.behavior;
        plan.sample=choice.sample;
        plan.scout=choice.scout;
        plan.cue=choice.cue;
        local.legal=static_cast<std::uint8_t>(local.legal | intent_bit(intent));
        return plan;
      };
      auto drink_here=at_wick;
      auto drink_step=wick_step;
      auto drink_turn=turn_to_wick;
      if (renewal_policy && provision_review && returned && !drink_here && !drink_step && local.local_water_deficit>0) {
        // A completed crop-only return can review a sensed wick at its own
        // berth. Do not seize an active shaft leg or an externally loaded trip.
        if (const auto wick=local_wick_contact(ant,p)) {
          drink_here=mouth_at_supply(ant,depot_mouth_target(ant,*wick));
          if (!drink_here) {
            const auto step=wick_approach(ant,*wick);
            if (step!=ant.position) drink_step=step;
            else {
              drink_step=wick_turn_step(ant,*wick);
              drink_turn=drink_step.has_value();
            }
          }
        }
      }
      if (local.provision_review) {
        local.provision_review->wick_contact=drink_here;
        local.provision_review->wick_approach=drink_step.has_value();
      }
      if (provision_review && native!=NativeWorkerIntent::Drink && (drink_here || drink_step)) {
        auto& plan=offer(NativeWorkerIntent::Drink);
        plan.behavior=IndividualBehavior::Rest;
        plan.drink=drink_here;
        plan.resting_site=drink_step;
        plan.transit=CareAct::DepotApproach;
        if (!drink_turn) plan.meal_steps=s.care_profile->motion->search_steps;
        if (drink_here) local.contact_ready=static_cast<std::uint8_t>(local.contact_ready | intent_bit(NativeWorkerIntent::Drink));
      }
      if (provision_review && local_founding_feeding(s) && local_founding_provisioning(s,ant.id) && p.crop.total_ug()) {
        if (native!=NativeWorkerIntent::Exchange) {
          auto exchange=food_offer;
          if (!exchange && !can_provision) exchange=local_food_offer(ant,true);
          if (!exchange && !checked_local_offers) exchange=local_food_offer(ant);
          if (exchange) {
            plan_food_offer(offer(NativeWorkerIntent::Exchange),*exchange);
            if (exchange->first==ant.position)
              local.contact_ready=static_cast<std::uint8_t>(local.contact_ready | intent_bit(NativeWorkerIntent::Exchange));
          }
        }
        if (renewal_policy && integrated_care(s) && anatomical_nest(s) && config.exchange_enabled) {
          auto& review=*local.provision_review;
          review.brood_examined=true;
          const auto ref=AntRef{s.world,ant.id};
          const auto supply=founding_gift_supply(s.founding->profile,p);
          const auto mouth=query_body(ref)->mouth_m;
          const auto range=s.care_profile->perception_radius_m;
          // The neighbor index is centered on the body. The local cue starts
          // at the mouth, so broaden lookup only and keep the exact range below.
          const auto index_range=range+portable_care_distance(ant.position,mouth);
          EntityId contact_target;
          for (const auto target:query_neighborhood(ref,index_range).ants) {
            const auto larva=*query_ant(target);
            if (larva.stage!=LifeStage::Larva || larva.colony!=ant.colony || s.care_locks.contains(larva.id) ||
                !surface_care_clear(s,ant.position,larva.position) || !within_distance(mouth,larva.position,range,true) ||
                !spatially_clear(mouth,larva.position)) continue;
            ++review.visible_unlocked_brood;
            const auto receiver=query_physiology(target);
            const auto reserve=query_founding(target);
            if (!receiver || !reserve || receiver->crop.total_ug()>=receiver->config.crop_capacity_ug) continue;
            // Match the worker Trophallaxis payment, not the founder's own
            // lipid-backed ration. The actual care bout still rechecks demand.
            const auto demand=founding_larval_demand(s.founding->profile,*receiver,*reserve,provision_callow_water(s));
            const auto dose=ingredient_min(contact_offer(s,supply,p,*receiver,larva.id,larva.stage),demand);
            if (!dose.carbs_ug && !dose.protein_ug) continue;
            ++local.payable_brood;
            if (meal_in_reach(ant,larva)) {
              ++local.contact_brood;
              ++local.reachable_brood;
              if (!contact_target.value || larva.id<contact_target) contact_target=larva.id;
            } else if (within_distance(ant.position,larva.position,range,true) &&
                       spatially_clear(ant.position,larva.position) &&
                       mouth_approach(ant,larva.position,larva.stage)!=ant.position) {
              // The native care motor also checks its body-centered range
              // during approach. Mouth visibility alone cannot admit an approach.
              ++local.reachable_brood;
            }
          }
          const bool pays_bout=contact_target.value && !founding_resupply_shortfall(s.founding->profile,p,
              s.founding_reserves.at(ant.id),false,s.care_profile->bout_duration).total_ug();
          if (local.reachable_brood && native!=NativeWorkerIntent::BroodCare &&
              (pays_bout || local_care_available(ref))) {
            auto& plan=offer(NativeWorkerIntent::BroodCare);
            plan.care=true;
            plan.behavior=IndividualBehavior::Nurse;
            if (pays_bout) plan.provision_target=contact_target;
          }
          if (local.contact_brood && local.allows(NativeWorkerIntent::BroodCare))
            local.contact_ready=static_cast<std::uint8_t>(local.contact_ready | intent_bit(NativeWorkerIntent::BroodCare));
        } else if (!renewal_policy && native!=NativeWorkerIntent::BroodCare && integrated_care(s)) {
          const auto ref=AntRef{s.world,ant.id};
          const auto brood_nearby=query_neighborhood(ref,s.care_profile->perception_radius_m).ants;
          const bool payable_larva=std::any_of(brood_nearby.begin(),brood_nearby.end(),[&](AntRef target) {
            const auto larva=*query_ant(target);
            return larva.stage==LifeStage::Larva && larva.colony==ant.colony && !s.care_locks.contains(larva.id) &&
                surface_care_clear(s,ant.position,larva.position) && spatially_clear(ant.position,larva.position) &&
                can_feed_founding(ant.id,larva.id);
          });
          if (payable_larva && local_care_available(ref)) {
            auto& plan=offer(NativeWorkerIntent::BroodCare);
            plan.care=true;
            plan.behavior=IndividualBehavior::Nurse;
          }
        }
      }
      if (provision_review && native!=NativeWorkerIntent::Eat && local_needs(s) && seeks_nest_meal(ant,p)) {
        const auto patch=depot_mouth_target(ant,colony.nest_position);
        const auto mouth=query_body({s.world,ant.id})->mouth_m;
        local.depot_contact=mouth_at_supply(ant,patch);
        if (local.depot_contact || (within_distance(mouth,patch,s.care_profile->perception_radius_m,true) &&
                                    spatially_clear(mouth,patch))) {
          const auto step=local.depot_contact ? ant.position : nest_meal_step(ant,colony.nest_position);
          if (local.depot_contact || step!=ant.position) {
            auto& plan=offer(NativeWorkerIntent::Eat);
            if (local.depot_contact) {
              plan.behavior=IndividualBehavior::Rest;
              plan.worker_meal=true;
              local.contact_ready=static_cast<std::uint8_t>(local.contact_ready | intent_bit(NativeWorkerIntent::Eat));
            } else {
              plan.resting_site=step;
              plan.transit=CareAct::DepotApproach;
              plan.meal_steps=s.care_profile->motion->search_steps;
            }
          }
        }
      }
      if (provision_review && native!=NativeWorkerIntent::Forage && !drink_here && !drink_step && !at_meal && !meal_step &&
          config.forage_weight && (ready || cue_review)) {
        if (refill_trip || refill_approach) plan_refill(offer(NativeWorkerIntent::Forage));
        else if (foraging_home && can_forage(ant)) offer(NativeWorkerIntent::Forage).behavior=IndividualBehavior::Forage;
      }
      if (native_policy->water_search_ && provision_review && local.local_water_deficit>0 &&
          !local.allows(NativeWorkerIntent::Drink) && p.crop.total_ug()<p.config.crop_capacity_ug &&
          sustained_supply(s) && s.ecological->water_sip_ug && local_founding_provisioning(s,ant.id)) {
        if (const auto site=local_scout_step(ant,native_policy->directional_probe_)) {
          auto& plan=offer(NativeWorkerIntent::SearchWater);
          plan.resting_site=*site;
          plan.water_search=true;
        }
      }
      // Keep ordinary work arbitration native unless this review offers
      // actual own-water access, an opted-in local probe or a payable larval ration.
      const bool renewal_choice=(local.allows(NativeWorkerIntent::Drink) && local.local_water_deficit>0) ||
          (local.allows(NativeWorkerIntent::BroodCare) && local.reachable_brood) || local.allows(NativeWorkerIntent::SearchWater);
      // A payable native plan can still be observed when no branch is safe.
      const bool payable_singleton=renewal_policy && (native_wick || (native==NativeWorkerIntent::Exchange && choice.contact_target.value) ||
          (native==NativeWorkerIntent::BroodCare && local.reachable_brood));
      const bool offer_alternatives=std::popcount(local.legal)>1 && (!renewal_policy || renewal_choice);
      if (local.provision_review) local.provision_review->before_filter=local.legal;
      if (offer_alternatives || payable_singleton) {
        if (!offer_alternatives) {
          local.legal=intent_bit(native);
          local.contact_ready=static_cast<std::uint8_t>(local.contact_ready & local.legal);
        }
        local.local_exchange=local.allows(NativeWorkerIntent::Exchange);
        local.local_shortfall=local.allows(NativeWorkerIntent::BroodCare);
        const auto selected=native_policy->choose({s.m.now,wake.id,NativeWorkerSite::LocalNeeds,local,native});
        if (selected!=native) choice=*plans[static_cast<std::size_t>(selected)];
      }
    }
    choices.push_back(std::move(choice));
  }
  // Every choice uses the same committed boundary. Submission/enrollment order
  // does not determine an individual's program or its private random stream.
  std::sort(choices.begin(), choices.end(), [](const auto &a, const auto &b) {
    return a.event.actor < b.event.actor;
  });
  for (const auto &choice : choices) {
    const auto id = choice.event.actor;
    auto a = s.autonomy.at(id);
    a.wake = {};
    bump(a.decisions);
    tx.autonomy.set(id, a);
    if (choice.cue.value) {
      const auto ant = s.ants.get(s.ants.index.at(id));
      WorldEvent signal;
      signal.kind = FactKind::RecruitmentObserved;
      signal.actor = id; signal.colony = ant.colony; signal.stage = ant.stage;
      signal.position = ant.position; signal.source = choice.event.id;
      signal.payload = choice.scout.value; signal.random_value = choice.cue.value;
      tx.fact(signal);
      if (choice.recruited) {
        signal.kind = FactKind::RecruitmentActivated;
        tx.fact(signal);
      }
    }
    if (choice.care)
      start_autonomous_care(tx,{s.world,id},choice.event.id,{},choice.provision_target);
    else if (choice.resting_site) {
      const auto ant=s.ants.get(s.ants.index.at(id));
      if (start_resting_move(tx,ant,*choice.resting_site,choice.event.id,choice.transit,choice.contact_target,choice.meal_steps) &&
          choice.water_search) {
        // CareBegin is one millisecond after this wake. Review after the
        // timed leg using the ordinary persisted autonomy queue, even if
        // the stance becomes blocked between selection and execution.
        const auto duration=care_duration(*s.care_profile,s.config,ant.caste,choice.transit,ant.position,
                                          *choice.resting_site,portable_care(s));
        schedule_autonomy(tx,id,after(with_worker_turn(s,id,ant.position,*choice.resting_site,duration),2));
      }
    }
    else if (choice.behavior != s.physiology.at(id).behavior ||
             (local_founding_feeding(s) && choice.contact_target.value && choice.behavior==IndividualBehavior::Nurse))
      change_behavior(tx, {s.world, id}, choice.behavior, choice.event.id,false,choice.contact_target);
    const auto &sample = choice.sample;
    auto &work = s.m.contact_work;
    bump(work.decisions);
    work.candidates_examined =
        add(work.candidates_examined, sample.candidates_examined);
    work.bucket_queries = add(work.bucket_queries, sample.bucket_queries);
    work.tree_visits = add(work.tree_visits, sample.tree_visits);
    work.maximum_candidates =
        std::max(work.maximum_candidates, sample.candidates_examined);
    const auto ant = s.ants.get(s.ants.index.at(id));
    WorldEvent f;
    f.kind = FactKind::AutonomyDecision;
    f.source = choice.event.id;
    f.actor = id;
    f.colony = ant.colony;
    f.stage = ant.stage;
    f.position = ant.position;
    f.payload = a.decisions;
    f.random_value = sample.candidates_examined;
    tx.fact(f);
    if (choice.queen_meal) draw_foundress_meal(tx,ant,choice.event.id);
    if (choice.worker_meal) request_nest_intake(tx,ant);
    if (choice.drink) draw_founding_water(tx,choice.event,ant);
    schedule_autonomy(tx, id);
  }
  for (const auto& choice:choices) if (choice.solicitation.value) {
    const auto queen=*query_ant({s.world,choice.event.actor});
    request_food_review(tx,queen,choice.solicitation);
  }
}
} // namespace antworld
