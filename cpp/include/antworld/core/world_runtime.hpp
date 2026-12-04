#pragma once
#include "antworld/core/long_term.hpp"

#include "antworld/core/event.hpp"
#include "antworld/core/founding.hpp"
#include "antworld/core/ecological_closure.hpp"
#include "antworld/core/command.hpp"
#include "antworld/core/history.hpp"
#include "antworld/core/social.hpp"
#include "antworld/core/body.hpp"

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace antworld {
namespace detail { struct SurfaceConnector; struct Writer; }
struct WorldSnapshot {
    WorldId world;
    SimTime now;
    std::uint64_t seed{}, revision{}, pending_events{}, committed_events{};
    std::uint64_t next_entity_id{}, next_scheduled_id{}, next_event_id{}, next_sequence{};
    std::uint64_t rng_state{}, state_hash{}, trace_hash{};
    std::uint64_t ant_count{}, colony_count{}, food_source_count{}, living_ants{};
    FoodLedger food_ledger;
    std::optional<EventKey> execution_watermark;
    std::uint64_t events_at_current_time{};
    bool operator==(const WorldSnapshot&) const = default;
};

struct MealAccess {
    bool depot_visible{}, at_berth{}, route{}, care_busy{}, active{}, needs_carbs{}, needs_water{};
    bool depot_step{}, wick{}, at_wick{};
    unsigned clear_steps{}, sensed_cap_stances{}, direct_cap_stances{};
    std::uint64_t payable_sugar_ug{};
    std::optional<PositionM> wick_first_step;
};

struct OralAccess {
    bool visible{}, at_mouth{}, queen_can_approach{}, worker_can_approach{};
    std::uint64_t offered_carbs_ug{}, requested_carbs_ug{};
    std::uint64_t offered_water_ug{}, requested_water_ug{};
    EntityId route_actor{};
    PositionM route_first_step{};
    std::uint8_t route_legs{};
    bool donor_has_candidate{}, recipient_has_candidate{};
};

struct RefillAccess {
    PositionM remembered_berth{};
    std::optional<PositionM> local_step;
    std::uint64_t crop_room_ug{};
    bool within_sensing_range{}, clear_bearing{};
};

// Single-threaded owner. Query results are detached values, never live pointers.
class WorkerPilot;

class WorldRuntime {
public:
    [[nodiscard]] std::optional<MealAccess> query_meal_access(AntRef, bool extended=false, bool wick_probe=false) const;
    [[nodiscard]] std::optional<OralAccess> query_oral_access(AntRef worker,bool alignment_probe=false,bool route_probe=false) const;
    [[nodiscard]] std::optional<RefillAccess> query_refill_access(AntRef) const;
    [[nodiscard]] std::optional<PositionM> query_chamber_floor_step(AntRef) const;
    static constexpr std::uint32_t schema_version = 8;
    static constexpr std::uint32_t physics_version = 9;
    static constexpr std::size_t max_records = 65536;
    static constexpr std::size_t max_same_time_events = 1024;

    WorldRuntime(WorldId world, std::uint64_t seed, WorldConfig config = {}, RuntimeLimits limits = {});
    ~WorldRuntime();
    WorldRuntime(WorldRuntime&&) noexcept;
    WorldRuntime& operator=(WorldRuntime&&) noexcept;
    WorldRuntime(const WorldRuntime&) = delete;
    WorldRuntime& operator=(const WorldRuntime&) = delete;

    EntityId allocate_entity_id();
    ScheduledId schedule(const EventRequest& request);
    bool cancel(ScheduledId id);
    void advance_to(SimTime target);
    ColonyRef seed_colony(PositionM nest = {});
    AntRef seed_ant(ColonyRef colony, const AntSeed& seed);
    FoodRef seed_food(PositionM position, FoodMass mass);
    CommandReceipt place_food(const PlaceFoodCommand&);
    [[nodiscard]] std::optional<CommandReceipt> command_receipt(WorldId, CommandId) const;
    [[nodiscard]] std::vector<CommandReceipt> command_receipts() const;
    [[nodiscard]] std::vector<AntState> ant_states() const;
    [[nodiscard]] std::vector<Colony> colonies() const;
    [[nodiscard]] std::vector<FoodSource> food_sources() const;
    ScheduledId submit(const ActionProposal& proposal);
    ScheduledId schedule_lifecycle(AntRef actor, SimTime at, LifeStage stage);
    void configure_surface(const SurfaceConfig&, std::span<const Cell> blocked, const BehaviorConfig& = {});
    void configure_ecological_closure(const EcologicalClosureConfig&);
    [[nodiscard]] std::optional<EcologicalClosureConfig> ecological_closure() const;
    void start_foraging(AntRef actor);
    void enable_physiology(AntRef, const PhysiologySeed& = {}, const PhysiologyConfig& = {});
    void set_behavior(AntRef, IndividualBehavior);
    void configure_social(const SocialConfig& = {});
    [[nodiscard]] std::optional<SocialConfig> social_config() const;
    // Pure, reproducible local encounters for the supplied individual decision counter.
    [[nodiscard]] ContactSample sample_contacts(AntRef, std::uint64_t decision) const;
    [[nodiscard]] ContactWork contact_work() const;
    void set_autonomy(AntRef, bool enabled = true);
    [[nodiscard]] std::optional<AutonomyState> query_autonomy(AntRef) const;
    [[nodiscard]] std::optional<WorkerMotion> query_worker_motion(AntRef) const;
    ScheduledId submit_nutrition(const NutritionProposal&);
    [[nodiscard]] std::optional<PhysiologyState> query_physiology(AntRef) const;
    [[nodiscard]] NutritionSnapshot nutrition_snapshot() const;
    void enable_founding(AntRef founder, const FoundingProfile&);
    [[nodiscard]] std::optional<FoundingProfile> founding_profile() const;
    [[nodiscard]] std::optional<FoundingReserve> query_founding(AntRef) const;
    [[nodiscard]] FoundingBudget founding_budget() const;
    void configure_geometry(const GeometryConfig&, std::span<const BoxQ> seed_voids, std::span<const BoxQ> rocks = {});
    ScheduledId submit_soil(const SoilProposal&);
    [[nodiscard]] GeometrySnapshot geometry_snapshot() const;
    [[nodiscard]] Material query_material(PositionM) const;
    [[nodiscard]] std::uint64_t query_material_volume(BoxQ, Material) const;
    [[nodiscard]] double query_signed_distance(PositionM) const;
    [[nodiscard]] bool spatially_clear(PositionM, PositionM, std::int32_t half_extent_q = 0) const;
    [[nodiscard]] Neighborhood query_neighborhood(AntRef, double radius_m) const;
    [[nodiscard]] Route3D query_route(AntRef, PositionM destination) const;
    [[nodiscard]] std::vector<Portal3D> query_portals(AntRef) const;
    [[nodiscard]] bool validate_route(AntRef, const Route3D&) const;
    [[nodiscard]] std::vector<GeometryEdit> geometry_edits() const;
    [[nodiscard]] std::vector<SoilParcel> soil_parcels() const;
    [[nodiscard]] std::optional<SoilParcel> query_parcel(SoilParcelRef) const;
    [[nodiscard]] std::vector<PointQ> dirty_geometry_bricks() const;
    void rebuild_geometry_cache(std::span<const PointQ>);
    void discard_geometry_cache();
    [[nodiscard]] std::optional<SdfBrick> query_sdf_brick(PointQ) const;
    [[nodiscard]] std::vector<BoxQ> local_frontiers(AntRef) const;
    [[nodiscard]] std::optional<ExcavatorState> query_excavator(AntRef) const;

    [[nodiscard]] WorldSnapshot snapshot() const;
    // Cheap metadata query; hash fields are zero. snapshot() additionally computes audit hashes.
    [[nodiscard]] WorldSnapshot summary() const;
    [[nodiscard]] std::optional<AntState> query_ant(AntRef ref) const;
    [[nodiscard]] std::optional<BodyPose> query_body(AntRef ref) const;
    [[nodiscard]] std::optional<Colony> query_colony(ColonyRef ref) const;
    [[nodiscard]] std::optional<FoodSource> query_food(FoodRef ref) const;
    [[nodiscard]] WorldConfig config() const;
    [[nodiscard]] std::optional<ForagerState> query_forager(AntRef) const;
    [[nodiscard]] LocalObservation sense(AntRef) const;
    [[nodiscard]] SurfaceSnapshot surface_snapshot() const;
    [[nodiscard]] std::vector<TrailSample> trails() const;
    [[nodiscard]] std::vector<CellVisit> visits() const;
    [[nodiscard]] std::optional<SimTime> next_scheduled_time() const;
    [[nodiscard]] std::vector<ScheduledEvent> pending_events() const;
    [[nodiscard]] std::vector<WorldEvent> committed_events() const;
    [[nodiscard]] std::vector<WorldEvent> events_after(EventId cursor, std::size_t limit) const;
    [[nodiscard]] std::size_t first_history_cursor() const noexcept;
    [[nodiscard]] std::vector<std::uint8_t> checkpoint() const;
    void restore(std::span<const std::uint8_t> bytes);
    // Application persistence boundary. Call on the sole runtime thread.
    // Capture seals buffers without changing ecological state or copying facts.
    [[nodiscard]] HistoryCapture capture_history() const;
    [[nodiscard]] std::vector<std::uint8_t> checkpoint_frame() const;
    // Continuation snapshot with a bounded tail. This format does not claim
    // replay evidence for events before first_history_cursor().
    [[nodiscard]] std::vector<std::uint8_t> resume_snapshot(std::size_t retained_facts = 2048) const;
    void restore_snapshot(std::span<const std::uint8_t>);
    void restore_frame(std::span<const std::uint8_t>,std::shared_ptr<const EventPrefix>);
    void acknowledge_history(const HistoryCapture&,std::shared_ptr<const EventPrefix>);
    void limit_unpublished_history(std::size_t count);
    [[nodiscard]] std::size_t unpublished_history() const noexcept;
    [[nodiscard]] std::size_t resident_history_bytes() const;

private:
    friend class WorkerPilot;
    struct State;
    class Transaction;
    std::unique_ptr<State> state_;
    RuntimeLimits limits_;
    WorkerPilot* worker_pilot_{}; // Scoped to an experimental single-worker envelope.
    [[nodiscard]] bool pilot_navigation(EntityId) const;
    [[nodiscard]] std::optional<Cell> pilot_closed_passage() const;
    [[nodiscard]] bool pilot_controls(EntityId) const;
    [[nodiscard]] bool pilot_depart(const ScheduledEvent&, const AntState&);
    [[nodiscard]] BehaviorDecision pilot_foraging(const ScheduledEvent&, const AntState&, const LocalObservation&);
    void finish_pilot_trip(Transaction&, const ScheduledEvent&);
    void resolve_actions(Transaction&, const std::vector<ScheduledEvent>&);
    void execute(Transaction&, const ScheduledEvent&);
    void resolve_wakes(Transaction&, const std::vector<ScheduledEvent>&);
    [[nodiscard]] detail::SurfaceConnector discover_connector(const AntState&) const;
    [[nodiscard]] detail::SurfaceConnector connector_from_grid(const AntState&,PointQ,std::int32_t level) const;
    [[nodiscard]] bool departure_replan(const AntState&, const detail::SurfaceConnector&) const;
    [[nodiscard]] std::optional<PositionM> blocked_departure_step(const AntState&, const detail::SurfaceConnector&) const;
    [[nodiscard]] bool can_forage(const AntState&) const;
    [[nodiscard]] FoodMass meal_signal(const AntState&,const PhysiologyState&,FoodMass) const;
    [[nodiscard]] bool at_foraging_home(const AntState&) const;
    void prepare_forager(Transaction&,const AntState&,ForagerState&);
    void after_action(Transaction&, const ScheduledEvent&, WorldEvent&, const AntState& before);
    void stop_dead_forager(Transaction&, EntityId);
    void maintain_trails(Transaction&, const ScheduledEvent&);
    void execute_physiology(Transaction&, const ScheduledEvent&);
    void resolve_nutrition_wakes(Transaction&, const std::vector<ScheduledEvent>&);
    void resolve_nutrition_action(Transaction&, const ScheduledEvent&, WorldEvent&);
    void continue_nutrition_behavior(Transaction&, const ScheduledEvent&, const WorldEvent&);
    void continue_paid_meal(Transaction&, const WorldEvent&);
    void schedule_physiology(Transaction&, EntityId);
    void stop_physiology(Transaction&, EntityId, DeathCause);
    void synchronize_physiology(Transaction&, EntityId);
    [[nodiscard]] bool founding_foundress(EntityId) const;
    [[nodiscard]] bool can_feed_founding(EntityId, EntityId, bool require_protein = false) const;
    void resolve_founding_feed(Transaction&, const ScheduledEvent&, WorldEvent&);
    void notify_local_hatch(Transaction&, const AntState&, ScheduledId);
    void validate_nutrition_capacity() const;
    void execute_reproduction(Transaction&, const ScheduledEvent&);
    [[nodiscard]] std::optional<PositionM> local_egg_site(const AntState&) const;
    [[nodiscard]] std::optional<PositionM> local_brood_berth(const AntState& carrier,const AntState& brood,
                                                           PositionM nursery) const;
    [[nodiscard]] std::optional<PositionM> arrange_brood_site(const AntState&, PositionM shelter) const;
    [[nodiscard]] bool clear_brood_space(EntityId, PositionM from, PositionM to) const;
    void execute_resource_release(Transaction&, const ScheduledEvent&);
    void stop_reproduction(Transaction&, EntityId);
    void request_food_review(Transaction&, const AntState& founder, EntityId worker, bool wake_founder=false);
    void request_autonomy_review(Transaction&, EntityId, std::uint64_t);
    void notify_local_food_delivery(Transaction&, const WorldEvent&);
    void notify_nutritional_need(Transaction&, const AntState&, std::uint64_t);
    void notify_meal_contact(Transaction&, const AntState&);
    [[nodiscard]] bool payable_local_meal(const AntState& donor, const AntState& recipient) const;
    void request_nest_intake(Transaction&, const AntState&);
    bool notify_refill_progress(Transaction&, const AntState& before);
    void notify_return(Transaction&, EntityId, bool carbohydrate_delivered);
    [[nodiscard]] bool local_space_demand(AntRef, std::size_t contacts) const;
    [[nodiscard]] bool clear_resting_site(const AntState&, PositionM) const;
    [[nodiscard]] std::optional<PositionM> local_resting_site(const AntState&) const;
    [[nodiscard]] std::optional<PositionM> local_scout_step(const AntState&, bool directional=false) const;
    bool start_resting_move(Transaction&, const AntState&, PositionM, ScheduledId, CareAct = CareAct::NestReposition,
                            EntityId target = {}, std::uint8_t remaining = 0, bool continuation = false);
    [[nodiscard]] bool clear_worker_site(const AntState&, PositionM, bool approach_depot = false) const;
    [[nodiscard]] bool clear_worker_traffic(const AntState&, PositionM, std::int32_t half, bool include_plans = true,bool alignment_probe=false) const;
    [[nodiscard]] bool clear_body_motion(const AntState&, PositionM,bool alignment_probe=false) const;
    [[nodiscard]] std::optional<std::uint8_t> emergence_heading(const AntState&) const;
    [[nodiscard]] bool brood_contact(const AntState&, const AntState&) const;
    [[nodiscard]] PositionM brood_approach(const CareState&, const AntState&, const AntState&) const;
    [[nodiscard]] PositionM mouth_approach(const AntState&, PositionM, std::optional<LifeStage>,
                                           const BodyPose* partner=nullptr, bool patch=false,bool alignment_probe=false) const;
    [[nodiscard]] bool oral_contact(const AntState&,const AntState&) const;
    [[nodiscard]] std::optional<std::pair<EntityId,PositionM>> feeding_encounter(const AntState& donor,const AntState& recipient,
        std::uint8_t* leg_budget = nullptr, const std::pair<EntityId,BodyPose>* shifted_neighbor=nullptr) const;
    [[nodiscard]] std::optional<std::pair<EntityId,PositionM>> search_feeding_route(const AntState& donor,const AntState& recipient,
        std::uint8_t* leg_budget,bool detour,const std::pair<EntityId,BodyPose>* shifted_neighbor,bool change_support=false) const;
    [[nodiscard]] PositionM local_floor_route(const AntState&, PositionM, const BodyPose* partner,
                                              std::span<const PositionM> work_stances = {}, std::uint8_t* leg_budget = nullptr,
                                              bool wide_wick=false,
                                              const std::pair<EntityId,BodyPose>* shifted_neighbor=nullptr) const;
    [[nodiscard]] PositionM wick_approach(const AntState&, PositionM, std::uint8_t remaining=0) const;
    [[nodiscard]] std::optional<PositionM> wick_turn_step(const AntState&, PositionM) const;
    [[nodiscard]] std::optional<PositionM> wick_yield_step(const AntState& worker) const;
    [[nodiscard]] std::optional<PositionM> mouth_yield_step(const AntState& worker,bool blocked_return=false) const;
    void notify_intake_clearance(Transaction&, const AntState& worker);
    [[nodiscard]] bool meal_in_reach(const AntState& donor,const AntState& recipient) const;
    [[nodiscard]] std::optional<PositionM> approach_visible_body(const AntState&) const;
    [[nodiscard]] std::optional<std::pair<PositionM,EntityId>> local_donor(const AntState& queen) const;
    [[nodiscard]] std::optional<std::pair<PositionM,EntityId>> local_food_offer(const AntState&, bool urgent_foundress=false) const;
    [[nodiscard]] bool mouth_at_supply(const AntState&, PositionM) const;
    [[nodiscard]] PositionM depot_mouth_target(const AntState&, PositionM) const;
    [[nodiscard]] PositionM nest_meal_step(const AntState&, PositionM) const;
    [[nodiscard]] FoodMass local_provisioning_shortfall(const AntState&, FoodMass available = {}, bool include_queen=false) const;
    [[nodiscard]] bool seeks_nest_meal(const AntState&, const PhysiologyState&) const;
    void commit_brood_position(Transaction&, EntityId, EntityId, ScheduledId, PositionM);
    void release_brood_on_floor(Transaction&, const CareState&, EntityId, ScheduledId);
    [[nodiscard]] std::optional<std::pair<PositionM,EntityId>> local_contact_step(const AntState&) const;
    [[nodiscard]] std::optional<std::pair<PositionM,EntityId>> carrier_yield_step(const AntState&,bool floor_escape=false) const;
    [[nodiscard]] std::optional<PositionM> surface_berth_yield(const AntState&) const;
    [[nodiscard]] std::optional<PositionM> worker_depot_step(const AntState&,std::optional<PositionM> familiar_site={}) const;
    [[nodiscard]] std::optional<PositionM> entrance_patrol_step(const AntState&) const;
    [[nodiscard]] bool inspecting_entrance(const AntState&) const;
    void observe_entrance_contact(Transaction&, const WorldEvent&);
    [[nodiscard]] std::optional<BoxQ> shallow_soil_cap(PositionM) const;
    void record_worker_move(Transaction&, WorldEvent&, PositionM from, SimTime began, bool autonomous);
    void inspect_decision(const ScheduledEvent&, const ContactSample&, std::uint64_t context,
                          std::uint64_t choice, EntityId recipient = {}) const;
    void resolve_soil_action(Transaction&, const ScheduledEvent&, WorldEvent&);
    void resolve_excavation_wakes(Transaction&, const std::vector<ScheduledEvent>&);
    void after_excavation_action(Transaction&, const ScheduledEvent&, const WorldEvent&, const AntState&);
    void stop_excavator(Transaction&, EntityId);
    void activate_excavator(Transaction&, EntityId);
    void index_position(Transaction&, EntityId, PositionM from, PositionM to);
    void index_contact(Transaction&, EntityId, std::optional<PositionM>);
    void change_behavior(Transaction&, AntRef, IndividualBehavior, ScheduledId source = {}, bool care_motor = false,
                         EntityId contacted_recipient = {});
    void change_autonomy(Transaction&, AntRef, bool);
    void schedule_autonomy(Transaction&, EntityId, SimTime delay = {});
    void stop_autonomy(Transaction&, EntityId);
    void resolve_autonomy_wakes(Transaction&, const std::vector<ScheduledEvent>&);
    void record_recruitment_cue(Transaction&, const WorldEvent&);
    void set_activity_work(Transaction&, EntityId, ScheduledId);
    void draw_founding_water(Transaction&, const ScheduledEvent&, const AntState&);
    [[nodiscard]] std::uint64_t local_water_shortfall(const AntState&, const PhysiologyState&) const;
    [[nodiscard]] std::optional<PositionM> local_wick_contact(const AntState&, const PhysiologyState&) const;
    void draw_foundress_meal(Transaction&, const AntState&, ScheduledId);
    [[nodiscard]] std::uint64_t carried_soil_ug(EntityId) const;
    [[nodiscard]] std::int32_t body_half(EntityId) const;
    static std::vector<std::uint8_t> encode(const State&, std::size_t byte_limit,bool frame = false,
                                            std::optional<std::size_t> retained_facts = {});
    static void write_checkpoint(detail::Writer&,const State&,bool frame,std::optional<std::size_t> retained_facts = {});
    static std::unique_ptr<State> decode(std::span<const std::uint8_t>, const RuntimeLimits&,
                                         std::shared_ptr<const EventPrefix> prefix = {},bool resume = false,
                                         EntityId pilot_worker = {});
public:
    static constexpr std::uint32_t long_term_schema_version = 9, long_term_physics_version = 11;
    static constexpr std::uint32_t allocation_schema_version = 10, allocation_physics_version = 12;
    void configure_long_term(const LongTermConfig& = {});
    [[nodiscard]] std::optional<LongTermConfig> long_term_config() const;
    void enable_reproduction(AntRef, const ReproductionConfig& = {});
    [[nodiscard]] std::optional<ReproductionState> query_reproduction(AntRef) const;
    void configure_resource_cycle(FoodRef, const ResourceCycleConfig&);
    [[nodiscard]] std::optional<ResourceCycleState> query_resource_cycle(FoodRef) const;
    [[nodiscard]] FoodMass resource_reserves() const;
    static constexpr std::uint32_t care_schema_version = 11, care_physics_version = 13;
    static constexpr std::uint32_t retrieval_schema_version = 12, retrieval_physics_version = 14;
    static constexpr std::uint32_t care_motion_schema_version = 13, care_motion_physics_version = 15;
    static constexpr std::uint32_t spatial_schema_version = 14, spatial_physics_version = 16;
    void configure_biology(const SpeciesCareProfile& = {}, const EnvironmentCareProfile& = {});
    void enable_brood_care(AntRef, const IndividualCareProfile& = {});
    void pause_brood_care(AntRef);
    [[nodiscard]] std::optional<CareState> query_care(AntRef) const;
    [[nodiscard]] std::optional<SpeciesCareProfile> care_profile() const;
    [[nodiscard]] std::optional<EnvironmentCareProfile> care_environment() const;
    [[nodiscard]] BehaviorWindow behavior_window(AntRef, SimTime begin, SimTime end) const;
private:
    void resolve_care_wakes(Transaction&, const std::vector<ScheduledEvent>&);
    [[nodiscard]] bool local_care_available(AntRef) const;
    void start_autonomous_care(Transaction&, AntRef, ScheduledId, EntityId hatch_target = {}, EntityId feed_target = {});
    void schedule_care_bout(Transaction&, CareState, const AntState&, ScheduledId);
    void collect_care_neighbors(AntRef, double radius, std::vector<AntRef>&) const;
    [[nodiscard]] bool clear_care_segment(PositionM from, PositionM to, std::int32_t half) const;
    void execute_care_action(Transaction&, const ScheduledEvent&);
    void interrupt_care(Transaction&, EntityId, Outcome, bool disable = false);
    void validate_active_care(Transaction&);
    [[nodiscard]] PositionM care_destination(const CareState&,const AntState&,PositionM goal,
                                             std::optional<PositionM> load={}) const;
    void schedule_care(Transaction&, EntityId, SimTime, EntityId hatch_target = {});
    void observe(Transaction&, EntityId, ScheduledId, const BehaviorObservation&, FoodMass = {}, Outcome = Outcome::Success);
    void observe_legacy_action(Transaction&, const ScheduledEvent&, const WorldEvent&);
};
} // namespace antworld
