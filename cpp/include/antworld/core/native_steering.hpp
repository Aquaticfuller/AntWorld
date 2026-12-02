#pragma once

#include "antworld/core/world_runtime.hpp"
#include <functional>

namespace antworld {

enum class SteeringStep : std::uint8_t { Forward, Right, Back, Left };

struct SteeringEdge {
    float food{}, trail{};
    bool visited{}, predecessor{}, remembered{};
};

struct SteeringObservation {
    std::array<SteeringEdge, 4> relative;
    std::uint8_t legal{};
    [[nodiscard]] constexpr bool allows(SteeringStep step) const {
        const auto slot=static_cast<unsigned>(step);
        return slot<relative.size() && (legal & (1U<<slot));
    }
};

struct SteeringReview {
    SteeringObservation local;
    SimTime time;
    ScheduledId source;
    PositionM position;
    PositionM native_destination;
    Direction heading;
    SteeringStep original;
    struct Food { ResourceId resource; std::optional<SteeringStep> toward; };
    std::array<Food, perception_storage_capacity> sensed_food{};
};

// One app-owned controller may review successive outbound surface legs of
// one founding-born worker. The policy model takes only SteeringObservation.
// The host can retain the other fields to audit the actual committed movement.
class NativeSteering {
public:
    using Controller=std::function<std::optional<SteeringStep>(const SteeringReview&)>;
    static void advance(WorldRuntime&, AntRef, SimTime, const Controller&);

private:
    friend class WorldRuntime;
    NativeSteering(const WorldRuntime& world, AntRef worker, const Controller& controller)
        : world_(world), worker_(worker), controller_(controller) {}
    static const NativeSteering* active_for(const WorldRuntime&, EntityId);
    static thread_local const NativeSteering* active_;
    const WorldRuntime& world_;
    AntRef worker_;
    const Controller& controller_;
};

} // namespace antworld
