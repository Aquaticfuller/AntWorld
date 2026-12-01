#pragma once

#include "antworld/core/rng.hpp"
#include "antworld/core/worker_pilot.hpp"
#include <functional>
#include <string_view>

namespace antworld::neural_worker {

inline constexpr SimTime deadline{120000};
inline constexpr std::size_t max_choices=160;
inline constexpr std::uint64_t load_ug=160;
inline constexpr std::uint64_t initial_energy_nj=120000000;
inline constexpr SimTime navigation_deadline{180000};
inline constexpr std::size_t navigation_choices=240;

enum class Split { Gate, Train, Development, Blind, Control };
enum class Ablation { None, Memory, FoodCue };

struct Case {
    Split split;
    std::string_view family;
    std::uint32_t index{};
    std::uint64_t seed{};
    SurfaceConfig surface;
    std::vector<Cell> blocked;
    Cell depot, food;
    FoodMass stock;
    std::uint64_t energy_nj{initial_energy_nj};
    std::optional<WorkerPilotNavigation> navigation{};
    bool trails{};
    std::vector<Cell> familiar_out{}, familiar_back{};
    [[nodiscard]] PositionM position(Cell cell) const;
};

struct Feasibility {
    int path_cells{-1};
    std::uint64_t load_count{};
};

struct Decision {
    WorkerPilotRequest request;
    WorkerIntent intent;
    std::int64_t elapsed_ms{};
    std::uint64_t collected_ug{}, delivered_ug{};
    EventId result_fact;
    FactKind result_kind{FactKind::Diagnostic};
    SimTime completed_at;
    std::uint64_t energy_before_nj{}, energy_after_nj{};
    bool rejected{}, died{}, familiarizing{};
};

struct Trip {
    ScheduledId departure;
    EventId launch, collection, delivery;
    ResourceId source;
    SimTime collected_at, delivered_at;
    FoodMass amount;
    std::uint64_t outbound_moves{}, loaded_moves{};
};

struct Result {
    std::size_t choices{}, familiarization_choices{};
    std::uint64_t moves{}, collects{}, rejects{}, paid_energy_nj{};
    std::int64_t end_ms{};
    bool stock_exhausted{};
    DeathCause death{};
    std::string_view terminal;
    FoodMass stored;
    std::uint64_t state_hash{}, trace_hash{}, fact_count{};
    std::vector<Trip> trips;
};

using Policy=std::function<WorkerIntent(const WorkerPilotObservation&)>;

[[nodiscard]] std::vector<Case> cases(Split);
[[nodiscard]] std::vector<Case> navigation_cases(bool training);
[[nodiscard]] Feasibility feasibility(const Case&, bool after_closure=false);
[[nodiscard]] WorkerPilot make_world(const Case&, RuntimeLimits={}, SimTime review_interval={1100});
[[nodiscard]] WorkerIntent rule(const WorkerPilotObservation&, Rng&, bool navigation=false);
[[nodiscard]] WorkerIntent random_policy(const WorkerPilotObservation&, Rng&);
[[nodiscard]] Result run(const Case&, const Policy&, Ablation=Ablation::None,
    std::vector<Decision>* choices=nullptr, std::vector<WorldEvent>* facts=nullptr, bool measure_identity=false);
void validate_gate();
void validate_navigation();
[[nodiscard]] std::string_view intent_name(WorkerIntent);
[[nodiscard]] std::string_view split_name(Split);

} // namespace antworld::neural_worker
