#pragma once

#include "antworld/core/world_runtime.hpp"

namespace antworld {

enum class WorkerIntent : std::uint8_t { Wait, Depart, Forward, Right, Back, Left, Collect, Deliver };
inline constexpr std::size_t worker_intent_count = 8;
// ENGINEERING_FIXTURE. Navigation bouts use the existing native action clock.
inline constexpr SimTime worker_probe_duration{180};
constexpr SimTime worker_turn_duration(WorkerIntent direction) {
    if (direction==WorkerIntent::Back) return {160};
    if (direction==WorkerIntent::Right || direction==WorkerIntent::Left) return {80};
    return {};
}

struct WorkerPilotNavigation {
    // A fixture gate closes atomically with the first positive nest credit.
    // The pilot envelope retains the gate location across continuation.
    std::optional<Cell> close_after_delivery;
};

struct WorkerPilotDirection {
    bool clear{};
    float food{}; // Reciprocal distance to the strongest reachable, locally sensed cue.
    bool home_trace{}, learned_route{}, visited{};
    float trail{}; // Native deposited signal divided by surface cap.
    bool touched_barrier{}; // Cell-face probe proxy, available after a paid scan.
    bool operator==(const WorkerPilotDirection&) const = default;
};

// No identities, absolute coordinates, clock, stock counts or world seed cross this boundary.
struct WorkerPilotObservation {
    bool at_review{}, at_depot{}, at_food{};
    float cargo_fraction{}, energy_fraction{}, water_fraction{};
    std::array<WorkerPilotDirection, 4> relative;
    std::uint8_t legal{};
    bool inspected{};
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
    Direction heading{Direction::None}; // Host trace only.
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
    std::optional<WorkerPilotNavigation> navigation_;
    std::vector<std::uint8_t> core_;
};

class WorkerPilot {
public:
    static constexpr std::uint32_t contract_version=1;
    static constexpr std::uint32_t navigation_contract_version=2;

    WorkerPilot(WorldRuntime&&, AntRef, SimTime deadline, bool learned_route=true,
                std::optional<WorkerPilotNavigation> navigation={});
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
    std::optional<WorkerPilotNavigation> navigation_;
    std::optional<WorkerPilotRequest> pending_;
    std::optional<WorkerIntent> response_;
    bool consumed_{};
};

} // namespace antworld
