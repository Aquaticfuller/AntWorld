#pragma once

#include "antworld/core/world_runtime.hpp"

namespace antworld {

enum class NativeWorkerIntent : std::uint8_t { Rest, Forage, Exchange, Excavate, BroodCare, Drink, Eat, SearchWater };
enum class NativeWorkerSite : std::uint8_t { GeneralWork, RefillOrShare, LocalNeeds };
enum class NativeWorkerMode : std::uint8_t { LegacyBridge, LocalNeeds, CapacityGuard, Renewal, WaterSearch, DirectionalWaterSearch };
// Published policy weights retain the original seven outputs. The additional
// response is available only in the experimental WaterSearch session.
inline constexpr std::size_t native_worker_intent_count = 7;
inline constexpr std::size_t native_worker_search_intent_count = native_worker_intent_count+1;
inline constexpr std::size_t native_worker_site_count = 3;

enum class NativeWorkerReviewBlock : std::uint8_t {
    Transit=1, SwitchOwnership=2, ImmediateUpkeep=4, Traffic=8, CommittedPlan=16
};

// Diagnostics from the actual local review. These values are not serialized
// or included in the controller's feature vector.
struct NativeWorkerProvisionReview {
    FoodMass crop;
    std::uint64_t body_water_ug{}, own_deficit_ug{};
    std::uint32_t visible_unlocked_brood{};
    std::uint8_t blocked{}, before_filter{};
    bool wick_contact{}, wick_approach{}, brood_examined{};
    bool operator==(const NativeWorkerProvisionReview&) const = default;
};

struct NativeWorkerObservation {
    float energy{}, water{}, crop_carbs{}, crop_protein{}, crop_water{};
    float local_water_deficit{};
    std::size_t local_contacts{};
    std::uint32_t payable_brood{}, reachable_brood{}, contact_brood{};
    bool depot_contact{}, low_local_pantry{}, local_exchange{}, local_shortfall{}, own_hunger{};
    std::uint8_t legal{};
    std::uint8_t contact_ready{}; // Subset of payable intake and exchange candidates at current mouth reach.
    std::optional<NativeWorkerProvisionReview> provision_review;
    [[nodiscard]] constexpr bool allows(NativeWorkerIntent intent) const {
        const auto index=static_cast<unsigned>(intent);
        return index<native_worker_search_intent_count && (legal & (1U<<index));
    }
    bool operator==(const NativeWorkerObservation&) const = default;
};

struct NativeWorkerRequest {
    SimTime time;
    ScheduledId source;
    NativeWorkerSite site;
    NativeWorkerObservation local;
    NativeWorkerIntent native_rule; // Evidence and equivalence control only.
    bool operator==(const NativeWorkerRequest&) const = default;
};

struct NativeWorkerWaterReading {
    SimTime time;
    std::uint64_t body_water_ug{}, crop_water_ug{}, own_deficit_ug{};
};

struct NativeWorkerWaterPayment {
    NativeWorkerWaterReading before;
    ScheduledId source;
    ResourceId resource;
    std::uint64_t dose_ug{};
    bool wick{};
};

// Experimental owner for one naturally emerged worker in a founding world.
// The host can choose among admitted alternatives and observe a single
// native payable plan. Core still owns arbitration and execution. Reattach
// the same experimental policy after restoring an ordinary world snapshot.
class NativeWorkerSession {
public:
    static constexpr std::uint32_t contract_version=2;
    static constexpr std::uint32_t expanded_contract_version=3;
    NativeWorkerSession(WorldRuntime&&, AntRef, NativeWorkerMode mode=NativeWorkerMode::LegacyBridge);
    NativeWorkerSession(const NativeWorkerSession&) = delete;
    NativeWorkerSession& operator=(const NativeWorkerSession&) = delete;

    [[nodiscard]] const WorldRuntime& world() const { return world_; }
    [[nodiscard]] std::optional<NativeWorkerRequest> next(SimTime deadline);
    [[nodiscard]] NativeWorkerWaterReading water_reading() const;
    [[nodiscard]] std::vector<NativeWorkerWaterPayment> take_water_payments();
    void trim_history(std::size_t retained_facts);
    void respond(NativeWorkerIntent);

private:
    friend class WorldRuntime;
    struct AdvanceScope;
    static NativeWorkerSession* active_for(const WorldRuntime&, EntityId);
    static void verify_response(const WorldRuntime&);
    static void observe_water_payment(const WorldRuntime&, const ScheduledEvent&, ResourceId,
                                      const PhysiologyState&, std::uint64_t crop_water_before,
                                      std::uint64_t dose_ug, bool wick);
    void advance(SimTime);
    NativeWorkerIntent choose(NativeWorkerRequest);

    static thread_local NativeWorkerSession* active_;
    WorldRuntime world_;
    AntRef worker_;
    bool expanded_{};
    bool capacity_guard_{};
    bool renewal_{};
    bool water_search_{};
    bool directional_probe_{};
    std::vector<NativeWorkerWaterPayment> water_payments_;
    std::optional<NativeWorkerRequest> pending_;
    std::optional<NativeWorkerIntent> response_;
    bool consumed_{};
};

} // namespace antworld
