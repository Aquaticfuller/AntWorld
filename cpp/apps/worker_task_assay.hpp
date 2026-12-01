#pragma once

#include "antworld/core/world_runtime.hpp"

#include <functional>

namespace antworld::worker_task {

enum class Task : std::uint8_t { Rest, Explore, Water, Food, Ingest, Queen, Brood, Peer, Count };
enum class Feedback : std::uint8_t { Start, Rested, Moved, Collected, Ingested, Transferred, Rejected, Stimulus, Count };
enum class Condition : std::uint8_t { Mixed, WaterClosed, BroodAbsent, Hydrated };
enum class Split : std::uint8_t { Train, Development, Blind };

constexpr auto task_count = static_cast<std::size_t>(Task::Count);
constexpr std::array targets{Task::Water, Task::Food, Task::Queen, Task::Brood, Task::Peer};
constexpr SimTime horizon{24000};
constexpr std::size_t decision_limit = 96;
constexpr std::size_t input_count = 10 + 8 + targets.size()*3 + task_count + static_cast<std::size_t>(Feedback::Count);

[[nodiscard]] std::string_view name(Task);
[[nodiscard]] std::string_view name(Condition);
[[nodiscard]] std::string_view name(Feedback);

struct Cue {
    double proximity{};
    bool contact{};
    double demand{};
    bool operator==(const Cue&) const = default;
};

// The policy has no world-qualified references or absolute coordinates.
struct Observation {
    double energy{}, hydration{}, crop_room{}, cargo_room{};
    std::array<double, 3> crop{}, cargo{};
    std::array<double, 4> exits{}, trail{};
    std::array<Cue, task_count> cues{};
    Task previous{Task::Rest};
    Feedback feedback{Feedback::Start};
    std::uint8_t legal{};

    [[nodiscard]] constexpr bool allows(Task task) const {
        return task < Task::Count && (legal & (1U << static_cast<unsigned>(task)));
    }
    bool operator==(const Observation&) const = default;
};

using Features = std::array<double, input_count>;
[[nodiscard]] Features features(const Observation&);

struct Fixture {
    Split split;
    Condition condition;
    std::uint64_t seed;
    std::array<Cell, 4> ants;
    Cell water, food;
    std::vector<Cell> walls;
    [[nodiscard]] bool has_brood() const { return condition != Condition::BroodAbsent; }
};

[[nodiscard]] std::vector<Fixture> cases(Split);

struct Step {
    SimTime at, end;
    Observation observation;
    Task task{};
    Feedback feedback{};
    EventId fact;
    PositionM from, to;
    std::uint64_t energy_nj{}, hydration_ug{};
    FoodMass crop;
    bool operator==(const Step&) const = default;
};

struct Score {
    std::uint64_t water_collected{}, water_ingested{}, water_absorbed{}, carbs_ingested{};
    std::uint64_t queen_carbs{}, brood_protein{}, peer_carbs{}, energy_paid{};
    std::optional<SimTime> first_water, first_social, death_at;
    SimTime end;
    std::size_t decisions{}, rest_interrupts{}, rejections{};
    DeathCause death{};
    std::uint64_t state_hash{}, trace_hash{};

    [[nodiscard]] bool survived() const { return death == DeathCause::None && end == horizon; }
    [[nodiscard]] bool joint() const;
    [[nodiscard]] bool water_before_social() const;
    bool operator==(const Score&) const = default;
};

struct Episode {
    Score score;
    std::array<EntityId, 4> ants{};
    std::vector<WorldEvent> facts;
};

using Policy = std::function<Task(const Observation&)>;
using Transition = std::function<void(const Step&, const Score&)>;
[[nodiscard]] Task rule(const Observation&);
[[nodiscard]] Episode run(const Fixture&, const Policy&, const Transition& = {}, bool retain_facts = false);
void validate_arena(Policy continuation = rule);

} // namespace antworld::worker_task
