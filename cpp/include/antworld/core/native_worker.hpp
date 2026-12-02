#pragma once

#include "antworld/core/world_runtime.hpp"

namespace antworld {

enum class NativeWorkerIntent : std::uint8_t { Rest, Forage, Exchange, Excavate, BroodCare, Drink, Eat };
enum class NativeWorkerSite : std::uint8_t { GeneralWork, RefillOrShare, LocalNeeds };
enum class NativeWorkerMode : std::uint8_t { LegacyBridge, LocalNeeds, CapacityGuard };
inline constexpr std::size_t native_worker_intent_count = 7;
inline constexpr std::size_t native_worker_site_count = 3;

struct NativeWorkerObservation {
    float energy{}, water{}, crop_carbs{}, crop_protein{}, crop_water{};
    float local_water_deficit{};
    std::size_t local_contacts{};
    bool depot_contact{}, low_local_pantry{}, local_exchange{}, local_shortfall{}, own_hunger{};
    std::uint8_t legal{};
    std::uint8_t contact_ready{}; // Subset of payable intake and exchange candidates at current mouth reach.
    [[nodiscard]] constexpr bool allows(NativeWorkerIntent intent) const {
        const auto index=static_cast<unsigned>(intent);
        return index<native_worker_intent_count && (legal & (1U<<index));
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

// Experimental owner for one naturally emerged worker in a founding world.
// Only multi-choice native work boundaries are exposed. Core retains all
// other decisions, arbitration and execution. World snapshots keep their
// original format. Reattach the same experimental policy after restoration.
class NativeWorkerSession {
public:
    static constexpr std::uint32_t contract_version=2;
    static constexpr std::uint32_t expanded_contract_version=3;
    NativeWorkerSession(WorldRuntime&&, AntRef, NativeWorkerMode mode=NativeWorkerMode::LegacyBridge);
    NativeWorkerSession(const NativeWorkerSession&) = delete;
    NativeWorkerSession& operator=(const NativeWorkerSession&) = delete;

    [[nodiscard]] const WorldRuntime& world() const { return world_; }
    [[nodiscard]] std::optional<NativeWorkerRequest> next(SimTime deadline);
    void respond(NativeWorkerIntent);

private:
    friend class WorldRuntime;
    struct AdvanceScope;
    static NativeWorkerSession* active_for(const WorldRuntime&, EntityId);
    static void verify_response(const WorldRuntime&);
    NativeWorkerIntent choose(NativeWorkerRequest);

    static thread_local NativeWorkerSession* active_;
    WorldRuntime world_;
    AntRef worker_;
    bool expanded_{};
    bool capacity_guard_{};
    std::optional<NativeWorkerRequest> pending_;
    std::optional<NativeWorkerIntent> response_;
    bool consumed_{};
};

} // namespace antworld
