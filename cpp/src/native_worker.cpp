#include "antworld/core/native_worker.hpp"
#include "antworld/core/native_steering.hpp"
#include "founding_internal.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace antworld {
namespace {
struct DecisionBoundary { NativeWorkerRequest request; };
// Mesh work and native phases stay unchanged. Bound the amount of replay
// when the next policy request interrupts an advance transaction.
constexpr std::int64_t maximum_probe_ms=300000;
constexpr std::size_t maximum_queued_water_payments=8192;
constexpr bool searches_water(NativeWorkerMode mode) {
    return mode==NativeWorkerMode::WaterSearch || mode==NativeWorkerMode::DirectionalWaterSearch;
}
}

thread_local NativeWorkerSession* NativeWorkerSession::active_{};

struct NativeWorkerSession::AdvanceScope {
    explicit AdvanceScope(NativeWorkerSession& owner) {
        if (active_) throw std::logic_error("nested native worker advance");
        active_=&owner;
    }
    ~AdvanceScope() { active_=nullptr; }
    AdvanceScope(const AdvanceScope&)=delete;
    AdvanceScope& operator=(const AdvanceScope&)=delete;
};

NativeWorkerSession::NativeWorkerSession(WorldRuntime&& world, AntRef worker, NativeWorkerMode mode)
    : world_(std::move(world)), worker_(worker),
      expanded_(mode==NativeWorkerMode::LocalNeeds || mode==NativeWorkerMode::Renewal || searches_water(mode)),
      capacity_guard_(mode==NativeWorkerMode::CapacityGuard),
      renewal_(mode==NativeWorkerMode::Renewal || searches_water(mode)), water_search_(searches_water(mode)),
      directional_probe_(mode==NativeWorkerMode::DirectionalWaterSearch) {
    const auto ant=world_.query_ant(worker_);
    const auto body=world_.query_physiology(worker_);
    const auto autonomy=world_.query_autonomy(worker_);
    const auto mother=body ? world_.query_ant({worker_.world,body->mother}) : std::nullopt;
    if (!ant || ant->caste!=Caste::Worker || !body || !mother ||
        mother->caste!=Caste::Queen || mother->colony!=ant->colony ||
        (ant->stage!=LifeStage::Adult && ant->stage!=LifeStage::Dead) ||
        (ant->alive() && (!autonomy || !autonomy->enabled)) || !world_.founding_profile() || !world_.query_founding(worker_) ||
        !world_.geometry_snapshot().configured)
        throw std::invalid_argument("native worker requires a founding-born worker in a 3D nest");
}

NativeWorkerWaterReading NativeWorkerSession::water_reading() const {
    const auto p=world_.query_physiology(worker_).value();
    return {world_.summary().now,p.hydration_ug,p.crop.water_ug,detail::wick_shortfall(world_.founding_profile().value(),p,false)};
}

std::vector<NativeWorkerWaterPayment> NativeWorkerSession::take_water_payments() {
    return std::exchange(water_payments_,{});
}

void NativeWorkerSession::trim_history(std::size_t retained_facts) {
    if (pending_ || !water_payments_.empty())
        throw std::logic_error("drain the committed observations before trimming experiment history");
    world_.restore_snapshot(world_.resume_snapshot(retained_facts));
}

void NativeWorkerSession::observe_water_payment(const WorldRuntime& world, const ScheduledEvent& source, ResourceId resource,
                                                const PhysiologyState& settled, std::uint64_t crop_water_before,
                                                std::uint64_t dose, bool wick) {
    auto* session=active_for(world,source.actor);
    if (!session || !session->renewal_ || !resource.value) return;
    if (session->water_payments_.size()>=maximum_queued_water_payments)
        throw std::length_error("native worker study water observation budget exceeded");
    auto before=settled;
    before.crop.water_ug=crop_water_before;
    session->water_payments_.push_back({{world.summary().now,before.hydration_ug,before.crop.water_ug,
        detail::wick_shortfall(world.founding_profile().value(),before,false)},source.id,resource,dose,wick});
}

void NativeWorkerSession::advance(SimTime target) {
    const auto mark=water_payments_.size();
    try {
        world_.advance_to(target);
    } catch (...) {
        water_payments_.resize(mark);
        throw;
    }
}

NativeWorkerSession* NativeWorkerSession::active_for(const WorldRuntime& world, EntityId actor) {
    return active_ && &active_->world_==&world && active_->worker_.id==actor ? active_ : nullptr;
}

void NativeWorkerSession::verify_response(const WorldRuntime& world) {
    if (active_ && &active_->world_==&world && active_->response_ && !active_->consumed_)
        throw std::logic_error("native worker request was not reproduced");
}

std::optional<NativeWorkerRequest> NativeWorkerSession::next(SimTime deadline) {
    if (deadline<world_.summary().now || (pending_ && deadline<pending_->time))
        throw std::invalid_argument("native worker deadline precedes the current boundary");
    if (pending_) return pending_;
    const AdvanceScope scope(*this);
    while (true) {
        const auto now=world_.summary().now;
        const auto target=SimTime{now.milliseconds + std::min(maximum_probe_ms,deadline.milliseconds-now.milliseconds)};
        try {
            advance(target);
        } catch (const DecisionBoundary& boundary) {
            pending_=boundary.request;
            return pending_;
        }
        if (target==deadline) return {};
    }
}

void NativeWorkerSession::respond(NativeWorkerIntent intent) {
    if (!pending_ || !pending_->local.allows(intent))
        throw std::invalid_argument("native worker intent is not eligible");
    const AdvanceScope scope(*this);
    response_=intent;
    consumed_=false;
    try {
        advance(pending_->time);
    } catch (...) {
        response_.reset();
        throw;
    }
    response_.reset();
    pending_.reset();
}

NativeWorkerIntent NativeWorkerSession::choose(NativeWorkerRequest request) {
    if (!response_) throw DecisionBoundary{request};
    if (consumed_ || !pending_ || *pending_!=request)
        throw std::logic_error("native worker boundary changed during replay");
    consumed_=true;
    return *response_;
}

thread_local const NativeSteering* NativeSteering::active_{};

const NativeSteering* NativeSteering::active_for(const WorldRuntime& world, EntityId actor) {
    return active_ && &active_->world_==&world && active_->worker_.id==actor ? active_ : nullptr;
}

void NativeSteering::advance(WorldRuntime& world, AntRef worker, SimTime target, const Controller& controller) {
    if (active_) throw std::logic_error("nested native steering advance");
    const auto ant=world.query_ant(worker);
    const auto body=world.query_physiology(worker);
    const auto mother=body ? world.query_ant({worker.world,body->mother}) : std::nullopt;
    if (!controller || !ant || ant->caste!=Caste::Worker || !mother || mother->caste!=Caste::Queen ||
        mother->colony!=ant->colony || !world.founding_profile() || !world.query_founding(worker) ||
        (ant->stage!=LifeStage::Adult && ant->stage!=LifeStage::Dead) || !world.geometry_snapshot().configured)
        throw std::invalid_argument("native steering requires a naturally emerged founding worker");
    const NativeSteering scope{world,worker,controller};
    active_=&scope;
    try {
        world.advance_to(target);
    } catch (...) {
        active_=nullptr;
        throw;
    }
    active_=nullptr;
}

} // namespace antworld
