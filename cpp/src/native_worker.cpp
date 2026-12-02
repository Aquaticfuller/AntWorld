#include "antworld/core/native_worker.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace antworld {
namespace {
struct DecisionBoundary { NativeWorkerRequest request; };
// Mesh work and native phases stay unchanged. Bound the amount of replay
// when the next policy request interrupts an advance transaction.
constexpr std::int64_t maximum_probe_ms=300000;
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
    : world_(std::move(world)), worker_(worker), expanded_(mode==NativeWorkerMode::LocalNeeds),
      capacity_guard_(mode==NativeWorkerMode::CapacityGuard) {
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
            world_.advance_to(target);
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
        world_.advance_to(pending_->time);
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

} // namespace antworld
