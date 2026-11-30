#pragma once

#include "antworld/core/world_runtime.hpp"

namespace antworld {

enum class WorkerIntent : std::uint8_t { Wait, Depart, Forward, Right, Back, Left, Collect, Deliver };
inline constexpr std::size_t worker_intent_count = 8;

struct WorkerPilotDirection {
    bool clear{};
    float food{}; // Reciprocal distance to the strongest reachable, locally sensed cue.
    bool home_trace{}, learned_route{}, visited{};
    bool operator==(const WorkerPilotDirection&) const = default;
};

// No identities, absolute coordinates, clock, stock counts or world seed cross this boundary.
struct WorkerPilotObservation {
    bool at_review{}, at_depot{}, at_food{};
    float cargo_fraction{}, energy_fraction{}, water_fraction{};
    std::array<WorkerPilotDirection, 4> relative;
    std::uint8_t legal{};
    [[nodiscard]] constexpr bool allows(WorkerIntent intent) const {
        const auto index=static_cast<unsigned>(intent);
        return index<worker_intent_count && (legal & (1U<<index));
    }
    bool operator==(const WorkerPilotObservation&) const = default;
};

struct WorkerPilotRequest {
    SimTime time;
    ScheduledId source;
    PositionM position; // Host trace only.
    WorkerPilotObservation local;
    bool operator==(const WorkerPilotRequest&) const = default;
};

// Explicit in-process continuation envelope. The private Core payload is not a
// standalone pilot save and cannot bind a different controller by itself.
class WorkerPilotSnapshot {
    friend class WorkerPilot;
    std::uint32_t contract_{1};
    AntRef worker_;
    SimTime deadline_;
    bool learned_route_{};
    std::vector<std::uint8_t> core_;
};

class WorkerPilot {
public:
    static constexpr std::uint32_t contract_version=1;

    WorkerPilot(WorldRuntime&&, AntRef, SimTime deadline, bool learned_route=true);
    explicit WorkerPilot(const WorkerPilotSnapshot&);
    WorkerPilot(WorkerPilot&&) = delete;
    WorkerPilot& operator=(WorkerPilot&&) = delete;

    [[nodiscard]] const WorldRuntime& world() const { return world_; }
    [[nodiscard]] AntRef worker() const { return worker_; }
    [[nodiscard]] std::optional<WorkerPilotRequest> next(std::uint64_t stop_after_deliveries=0);
    [[nodiscard]] std::optional<WorkerPilotRequest> step(WorkerIntent, std::uint64_t stop_after_deliveries=0);
    [[nodiscard]] WorkerPilotSnapshot snapshot() const;

private:
    friend class WorldRuntime;
    static WorldRuntime restore(const WorkerPilotSnapshot&);
    WorkerIntent choose(WorkerPilotRequest);
    void advance(SimTime);
    void validate() const;

    WorldRuntime world_;
    AntRef worker_;
    SimTime deadline_;
    bool learned_route_;
    std::optional<WorkerPilotRequest> pending_;
    std::optional<WorkerIntent> response_;
    bool consumed_{};
};

} // namespace antworld
