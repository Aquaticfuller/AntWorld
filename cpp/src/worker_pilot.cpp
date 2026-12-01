#include "antworld/core/worker_pilot.hpp"
#include "state.hpp"
#include <numeric>

namespace antworld {
using namespace detail;
namespace {
struct DecisionBoundary {
    WorkerPilotRequest request;
};

constexpr std::uint8_t bit(WorkerIntent intent) {
    return static_cast<std::uint8_t>(1U<<static_cast<unsigned>(intent));
}

float fraction(std::uint64_t amount, std::uint64_t capacity) {
    if (!capacity) return 0;
    return static_cast<float>(std::min(amount,capacity))/static_cast<float>(capacity);
}

WorkerPilotObservation body(const AntState& ant, const PhysiologyState& p) {
    WorkerPilotObservation local;
    local.cargo_fraction=fraction(ant.carried_food.total_ug(),ant.carrying_capacity_ug);
    local.energy_fraction=fraction(p.body_energy_nj,p.config.energy_capacity_nj);
    local.water_fraction=fraction(p.hydration_ug,p.config.hydration_capacity_ug);
    local.legal=bit(WorkerIntent::Wait);
    return local;
}
} // namespace

WorkerPilot::WorkerPilot(WorldRuntime&& world, AntRef worker, SimTime deadline, bool learned_route,
                         std::optional<WorkerPilotNavigation> navigation)
    : world_(std::move(world)), worker_(worker), deadline_(deadline), learned_route_(learned_route), navigation_(navigation) {
    validate();
    const auto& s=*world_.state_;
    if (s.m.now!=SimTime{} || s.foragers.contains(worker.id) || !world_.at_foraging_home(*world_.query_ant(worker)))
        throw std::invalid_argument("pilot reset requires a fresh worker at its depot");
    if (navigation_) world_.worker_pilot_=this;
}

WorkerPilot::WorkerPilot(const WorkerPilotSnapshot& snapshot)
    : world_(restore(snapshot)), worker_(snapshot.worker_), deadline_(snapshot.deadline_),
      learned_route_(snapshot.learned_route_), navigation_(snapshot.navigation_) {
    validate();
    if (navigation_) world_.worker_pilot_=this;
}

WorldRuntime WorkerPilot::restore(const WorkerPilotSnapshot& snapshot) {
    if (snapshot.contract_!=(snapshot.navigation_ ? navigation_contract_version : contract_version))
        throw std::invalid_argument("unsupported worker pilot contract");
    WorldRuntime world(snapshot.worker_.world,0);
    world.state_=WorldRuntime::decode(snapshot.core_,world.limits_,{},false,snapshot.worker_.id);
    return world;
}

void WorkerPilot::validate() const {
    const auto& s=*world_.state_;
    const auto ant=world_.query_ant(worker_);
    const auto physiology=world_.query_physiology(worker_);
    const auto autonomy=world_.query_autonomy(worker_);
    if (!s.surface || !s.social || !s.ecological || !s.ecological->distance_clock ||
        !s.ecological->activity_cost || s.ecological->recruitment || s.ecological->founding_habitat ||
        !s.config.continuous_spatial_motion || s.geometry || s.care_profile || s.long_term || s.founding ||
        s.ants.size()!=1 || s.colonies.rows.size()!=1 || s.foods.rows.size()>1 ||
        (!navigation_ && s.surface->behavior.trails_enabled) || !ant || ant->caste!=Caste::Worker || !ant->carrying_capacity_ug ||
        !physiology || !autonomy || (ant->alive() && (!autonomy->enabled || ant->stage!=LifeStage::Adult)) ||
        (physiology->behavior!=IndividualBehavior::Paused && physiology->behavior!=IndividualBehavior::Forage) ||
        s.m.resolution_commands || deadline_<s.m.now)
        throw std::invalid_argument("worker pilot requires a single-worker physical surface assay");
    if (navigation_ && navigation_->close_after_delivery) {
        const auto gate=*navigation_->close_after_delivery;
        if (!s.surface->open(gate) || s.food_cells.contains(gate) ||
            s.surface->tile(s.colonies.rows[s.colonies.index.at(ant->colony)].nest_position)==gate ||
            (s.m.foraging.deliveries && s.surface->tile(ant->position)==gate))
            throw std::invalid_argument("pilot gate must be an open access cell outside the depot and source");
    }
}

WorkerPilotSnapshot WorkerPilot::snapshot() const {
    WorkerPilotSnapshot result;
    result.contract_=navigation_ ? navigation_contract_version : contract_version;
    result.worker_=worker_;
    result.deadline_=deadline_;
    result.learned_route_=learned_route_;
    result.navigation_=navigation_;
    result.core_=world_.checkpoint();
    return result;
}

void WorkerPilot::advance(SimTime time) {
    const auto previous=world_.worker_pilot_;
    world_.worker_pilot_=this;
    try {
        world_.advance_to(time);
    } catch (...) {
        world_.worker_pilot_=previous;
        throw;
    }
    world_.worker_pilot_=previous;
}

std::optional<WorkerPilotRequest> WorkerPilot::next(std::uint64_t stop_after_deliveries) {
    if (pending_) return pending_;
    while (world_.query_ant(worker_)->alive()) {
        if (stop_after_deliveries && world_.state_->m.foraging.deliveries>=stop_after_deliveries) return {};
        const auto due=world_.next_scheduled_time();
        if (!due || *due>deadline_) {
            advance(deadline_);
            return {};
        }
        try {
            advance(*due);
        } catch (const DecisionBoundary& boundary) {
            pending_=boundary.request;
            return pending_;
        }
    }
    return {};
}

std::optional<WorkerPilotRequest> WorkerPilot::step(WorkerIntent intent, std::uint64_t stop_after_deliveries) {
    if (!pending_ || !pending_->local.allows(intent))
        throw std::invalid_argument("worker pilot intent is not admitted at this boundary");
    response_=intent;
    consumed_=false;
    try {
        advance(pending_->time);
    } catch (...) {
        response_.reset();
        throw;
    }
    response_.reset();
    if (!consumed_) throw std::logic_error("worker pilot decision was not consumed");
    pending_.reset();
    return next(stop_after_deliveries);
}

WorkerIntent WorkerPilot::choose(WorkerPilotRequest request) {
    if (!response_) throw DecisionBoundary{request};
    if (consumed_ || !pending_ || *pending_!=request)
        throw std::logic_error("worker pilot decision boundary changed on replay");
    consumed_=true;
    return *response_;
}

bool WorldRuntime::pilot_controls(EntityId id) const {
    return worker_pilot_ && worker_pilot_->worker_.id==id;
}

bool WorldRuntime::pilot_navigation(EntityId id) const {
    return pilot_controls(id) && worker_pilot_->navigation_.has_value();
}

std::optional<Cell> WorldRuntime::pilot_closed_passage() const {
    if (worker_pilot_ && worker_pilot_->navigation_ && state_->m.foraging.deliveries)
        return worker_pilot_->navigation_->close_after_delivery;
    return {};
}

bool WorldRuntime::pilot_depart(const ScheduledEvent& wake, const AntState& ant) {
    const auto& s=*state_;
    auto local=body(ant,*query_physiology({s.world,ant.id}));
    local.at_review=true;
    local.at_depot=at_foraging_home(ant);
    if (local.at_depot && !ant.carried_food.total_ug() && can_forage(ant))
        local.legal|=bit(WorkerIntent::Depart);
    return worker_pilot_->choose({s.m.now,wake.id,ant.position,local})==WorkerIntent::Depart;
}

void WorldRuntime::finish_pilot_trip(Transaction& tx, const ScheduledEvent& delivery) {
    auto& s=*state_;
    change_behavior(tx,{s.world,delivery.actor},IndividualBehavior::Paused,delivery.id);
    // Commit the paid delivery before exposing a new departure decision.
    // A review already scheduled for later retains its native time.
    auto autonomy=s.autonomy.at(delivery.actor);
    const auto queued=s.queue_index.find(autonomy.wake);
    if (queued!=s.queue_index.end() && queued->second.time==s.m.now) {
        tx.remove(queued->second);
        autonomy.wake={};
        tx.autonomy.set(delivery.actor,autonomy);
        schedule_autonomy(tx,delivery.actor,{1});
    }
}

BehaviorDecision WorldRuntime::pilot_foraging(const ScheduledEvent& wake, const AntState& ant,
                                                const LocalObservation& cues) {
    const auto& s=*state_;
    const auto& f=s.foragers.at(ant.id);
    const auto& config=s.surface->behavior;
    auto local=body(ant,*query_physiology({s.world,ant.id}));
    const bool navigation=pilot_navigation(ant.id);
    local.inspected=navigation && f.mode==BehaviorMode::Rest;
    const bool loaded=ant.carried_food.total_ug()!=0;
    local.at_depot=cues.current==f.path[0] && at_foraging_home(ant);
    const auto path_end=f.path.begin()+f.path_size;
    const auto memory_end=f.memory.begin()+f.memory_size;
    const auto remembered=std::find(f.memory.begin(),memory_end,cues.current);
    const bool remembered_next=worker_pilot_->learned_route_ && config.memory_enabled && remembered!=memory_end &&
        remembered+1!=memory_end && s.m.now.milliseconds-f.learned_at.milliseconds<=config.memory_lifetime.milliseconds;
    std::array<const LocalStep*,4> relative{};
    const auto heading=static_cast<unsigned>(f.heading)%4;
    for (std::uint32_t i=0;i<cues.step_count;++i) {
        const auto& step=cues.steps[i];
        const auto slot=(static_cast<unsigned>(step.direction)+4-heading)%4;
        auto& side=local.relative[slot];
        if (navigation && (slot==0 || local.inspected))
            side.trail=static_cast<float>(step.trail_units/config.trail_cap_units);
        side.visited=std::find(f.path.begin(),path_end,step.cell)!=path_end;
        side.clear=side.visited || f.path_size<config.route_capacity;
        side.home_trace=f.path_size>1 && step.cell==f.path[f.path_size-2];
        side.learned_route=remembered_next && step.cell==*(remembered+1);
        if (side.clear) {
            relative[slot]=&step;
            local.legal|=bit(static_cast<WorkerIntent>(static_cast<unsigned>(WorkerIntent::Forward)+slot));
        }
    }
    if (navigation && remembered_next) {
        const auto edge=direction(cues.current,*(remembered+1));
        if (edge!=Direction::None) local.relative[(static_cast<unsigned>(edge)+4-heading)%4].learned_route=true;
    }
    if (local.inspected) {
        for (unsigned slot=0;slot<local.relative.size();++slot) {
            const auto next=neighbor(cues.current,static_cast<Direction>((slot+heading)%4));
            const auto center=s.surface->center(next);
            // A paid sweep reaches the neighboring cell face. This is a
            // flat fixture contact proxy with no articulated antenna anatomy.
            const PositionM reach{std::midpoint(ant.position.x,center.x), ant.position.y,
                                  std::midpoint(ant.position.z,center.z)};
            local.relative[slot].touched_barrier=!spatially_clear(ant.position,reach,body_half(ant.id));
        }
    }
    const FoodCue* contact=nullptr;
    for (std::uint32_t i=0;i<cues.food_count;++i) {
        const auto& food=cues.food[i];
        if (food.distance_cells) {
            const auto slot=(static_cast<unsigned>(food.first_step)+4-heading)%4;
            auto& signal=local.relative[slot].food;
            signal=std::max(signal,1.0F/static_cast<float>(food.distance_cells));
        } else {
            const auto& source=s.foods.rows[s.foods.index.at(food.resource)];
            if (within_contact(ant.position,source.position,s.config) && spatially_clear(ant.position,source.position))
                contact=&food;
        }
    }
    local.at_food=contact!=nullptr;
    if (!loaded && contact) local.legal|=bit(WorkerIntent::Collect);
    if (loaded && local.at_depot) local.legal|=bit(WorkerIntent::Deliver);
    if (local.inspected && local.legal!=bit(WorkerIntent::Wait))
        local.legal=static_cast<std::uint8_t>(local.legal & ~bit(WorkerIntent::Wait));

    const auto intent=worker_pilot_->choose({s.m.now,wake.id,ant.position,local,navigation ? f.heading : Direction::None});
    BehaviorDecision result;
    if (intent==WorkerIntent::Collect) {
        result.action=ActionKind::CollectFood;
        result.mode=BehaviorMode::Collect;
        result.reason=DecisionReason::LocalFood;
        result.resource=contact->resource;
    } else if (intent==WorkerIntent::Deliver) {
        result.action=ActionKind::DeliverFood;
        result.mode=BehaviorMode::Deliver;
        result.reason=DecisionReason::NestContact;
    } else if (intent!=WorkerIntent::Wait) {
        const auto slot=static_cast<unsigned>(intent)-static_cast<unsigned>(WorkerIntent::Forward);
        result.action=ActionKind::Move;
        result.destination=relative[slot]->cell;
        const auto& side=local.relative[slot];
        result.mode=loaded ? BehaviorMode::Return :
            side.learned_route ? BehaviorMode::FollowMemory : BehaviorMode::Explore;
        result.reason=loaded && side.home_trace ? DecisionReason::HomeTrace :
            !loaded && side.food>0 ? DecisionReason::LocalFood :
            side.learned_route ? DecisionReason::Memory : DecisionReason::Search;
    }
    return result;
}

} // namespace antworld
