#include "state.hpp"
#include "checkpoint_codec.hpp"
#include "checkpoint_s2.hpp"
#include "checkpoint_s3.hpp"
#include "checkpoint_s4.hpp"
#include "checkpoint_s5.hpp"
#include "checkpoint_s6.hpp"
#include "checkpoint_s6_3.hpp"
#include "checkpoint_care.hpp"
#include "checkpoint_spatial.hpp"
#include "checkpoint_founding.hpp"
#include "checkpoint_ecological.hpp"
#include <bit>
#include <set>

namespace antworld {
namespace {
using namespace detail;
constexpr std::uint64_t spatial_magic=UINT64_C(0x4554504b435741);
constexpr std::uint64_t frame_magic=UINT64_C(0x3145544154535741); // AWSTATE1
constexpr std::uint64_t resume_magic=UINT64_C(0x314d555345525741); // AWRESUM1
constexpr std::size_t maximum_resume_facts=4096;
void write_fact(Writer& w, const WorldEvent& e) {
    w.put(e.id.value); w.put(e.world.high); w.put(e.world.low); w.time(e.time); w.put(e.source.value);
    w.put(static_cast<std::uint8_t>(e.action), 1); w.put(e.revision); w.put(e.payload); w.put(e.random_value);
    w.put(static_cast<std::uint8_t>(e.kind), 1); w.put(e.actor.value); w.put(e.colony.value); w.put(e.resource.value);
    w.position(e.position); w.mass(e.transferred); w.put(static_cast<std::uint8_t>(e.stage), 1);
    w.put(static_cast<std::uint8_t>(e.outcome), 1);
    w.put(static_cast<std::uint8_t>(e.mode), 1); w.put(static_cast<std::uint8_t>(e.reason), 1);
    w.real(e.deposited_units); w.put(e.forgot_memory, 1);
    if (e.kind==FactKind::BiologicalObservation) {
        const auto& o=e.observation; w.put(static_cast<std::uint8_t>(o.phase),1); w.put(static_cast<std::uint8_t>(o.act),1);
        w.put(o.target.value); w.put(o.bout.value); w.time(o.began_at); w.put(o.duration_known,1); w.position(o.destination);
    }
}
WorldEvent read_fact(Reader& r) {
    WorldEvent e;
    e.id = {r.get()}; e.world = {r.get(), r.get()}; e.time = r.time(); e.source = {r.get()};
    e.action = static_cast<DiagnosticAction>(r.get(1)); e.revision = r.get(); e.payload = r.get(); e.random_value = r.get();
    e.kind = static_cast<FactKind>(r.get(1)); e.actor = {r.get()}; e.colony = {r.get()}; e.resource = {r.get()};
    e.position = r.position(); e.transferred = r.mass(); e.stage = static_cast<LifeStage>(r.get(1));
    e.outcome = static_cast<Outcome>(r.get(1)); e.mode = static_cast<BehaviorMode>(r.get(1));
    e.reason = static_cast<DecisionReason>(r.get(1)); e.deposited_units = r.real(); e.forgot_memory = r.flag();
    if (e.kind==FactKind::BiologicalObservation) {
        auto& o=e.observation; o.phase=static_cast<ObservationPhase>(r.get(1)); o.act=static_cast<CareAct>(r.get(1));
        o.target={r.get()}; o.bout={r.get()}; o.began_at=r.time(); o.duration_known=r.flag(); o.destination=r.position();
    }
    return e;
}
} // namespace
std::vector<std::uint8_t> encode_event(const WorldEvent& event) {
    Writer writer;
    writer.bytes.reserve(event.kind==FactKind::BiologicalObservation?210:159);
    write_fact(writer, event);
    return writer.bytes;
}
WorldEvent decode_event(std::span<const std::uint8_t> bytes) {
    Reader reader{bytes}; auto event = read_fact(reader);
    ensure(event.kind <= FactKind::WorkerWaterIngested && (!founding_fact(event.kind) || valid_founding_payload(event)) &&
           (!ecological_fact(event.kind) || valid_ecological_payload(event)),
           "unsupported or invalid canonical fact");
    ensure(reader.cursor == bytes.size(), "trailing fact payload bytes"); return event;
}
namespace detail {
std::uint64_t founding_profile_hash(EntityId founder, const FoundingProfile& profile) {
    auto digest = fnv_offset;
    Writer w(std::numeric_limits<std::size_t>::max(), &digest);
    write_founding_profile(w, founder, profile);
    return digest;
}
std::uint64_t append_trace_hash(std::uint64_t digest, const WorldEvent& event) {
    Writer w(std::numeric_limits<std::size_t>::max(), &digest);
    write_fact(w, event);
    return digest;
}
std::uint64_t hash_bytes(std::span<const std::uint8_t> bytes) {
    auto result=fnv_offset;
    for (const auto b:bytes) result=hash_byte(result,b);
    return result;
}
std::uint64_t trace_hash(const EventJournal& events) {
    auto result=fnv_offset;
    Writer w(std::numeric_limits<std::size_t>::max(),&result);
    for (const auto& e:events) write_fact(w,e);
    return result;
}
} // namespace detail

std::vector<std::uint8_t> WorldRuntime::encode(const State& s,std::size_t byte_limit,bool frame,
                                               std::optional<std::size_t> retained_facts) {
    Writer w(byte_limit);
    write_checkpoint(w,s,frame,retained_facts);
    w.put(hash_bytes(w.bytes));
    return w.bytes;
}

void WorldRuntime::write_checkpoint(Writer& w,const State& s,bool frame,
                                    std::optional<std::size_t> retained_facts) {
    const auto& m = s.m;
    const bool guarded=s.care_profile || has_maternal_reserve(s);
    const bool retrieval=s.care_profile && s.care_profile->local_retrieval;
    const bool motion=s.care_profile && s.care_profile->motion;
    const auto base=motion ? UINT64_C(0x4454504b435741) : retrieval ? UINT64_C(0x4354504b435741) : s.care_profile ? UINT64_C(0x4254504b435741) : guarded ? UINT64_C(0x4154504b435741) : s.long_term ? UINT64_C(0x3954504b435741) : UINT64_C(0x3854504b435741);
    const bool spatial=s.config.continuous_spatial_motion;
    const bool persistence=s.founding && s.founding->profile.feeding_persistence.has_value();
    const bool early_access=s.founding && s.founding->profile.early_access.has_value();
    const bool provisioning=s.founding && s.founding->profile.provisioning.has_value();
    const bool dietary=s.founding && s.founding->profile.dietary.has_value();
    const bool uptake=dietary && s.founding->profile.dietary->adult_boundary_uptake;
    const bool resupply=uptake && s.founding->profile.dietary->local_resupply;
    auto first=s.journal.first_cursor();
    if (retained_facts) {
        first=std::max(first,s.journal.size()-std::min(*retained_facts,s.journal.size()));
        w.put(resume_magic);
        w.put(first);
        w.put(s.journal.size());
        w.put(s.founding || s.journal.first_cursor() ? m.founding_trace : trace_hash(s.journal));
    } else if (frame) w.put(frame_magic);
    if (s.ecological) {
        w.put(ecological_magic);
        w.put(ecological_schema_version(*s.ecological),4);
        w.put(ecological_version(*s.ecological),4);
    }
    w.put(resupply ? founding_resupply_magic : uptake ? founding_uptake_magic : dietary ? founding_dietary_magic : provisioning ? founding_provisioning_magic : early_access ? founding_access_magic : persistence ? founding_persistence_magic : s.founding ? founding_magic : spatial?spatial_magic:base);
    w.put(resupply ? founding_resupply_schema_version : uptake ? founding_uptake_schema_version : dietary ? founding_dietary_schema_version : provisioning ? founding_provisioning_schema_version : early_access ? founding_access_schema_version : persistence ? founding_persistence_schema_version : s.founding ? founding_schema_version : spatial?spatial_schema_version:motion ? care_motion_schema_version : retrieval ? retrieval_schema_version : s.care_profile ? care_schema_version : guarded ? allocation_schema_version : s.long_term ? long_term_schema_version : schema_version, 4);
    w.put(resupply ? founding_resupply_physics_version : uptake ? founding_uptake_physics_version : dietary ? founding_dietary_physics_version : provisioning ? founding_provisioning_physics_version : early_access ? founding_access_physics_version : persistence ? founding_persistence_physics_version : s.founding ? founding_physics_version : spatial?spatial_physics_version:motion ? care_motion_physics_version : retrieval ? retrieval_physics_version : s.care_profile ? care_physics_version : guarded ? allocation_physics_version : s.long_term ? long_term_physics_version : physics_version, 4); w.put(1, 4);
    if (s.founding) w.put(spatial ? spatial_magic : base);
    if (spatial) w.put(base);
    w.put(s.world.high); w.put(s.world.low); w.put(s.seed); w.time(m.now); w.put(m.revision);
    w.put(m.next_entity); w.put(m.next_scheduled); w.put(m.next_event); w.put(m.next_sequence); w.put(m.rng.state());
    w.put(s.queue.size());
    for (const auto& [key, e] : s.queue) {
        w.put(e.id.value); w.key(key); w.put(static_cast<std::uint8_t>(e.action), 1); w.put(e.payload);
        w.put(static_cast<std::uint8_t>(e.kind), 1); w.put(e.actor.value); w.put(e.resource.value);
        w.position(e.destination); w.put(e.requested_ug); w.time(e.issued_at); w.put(e.observed_position_revision);
        w.put(static_cast<std::uint8_t>(e.stage), 1);
    }
    w.put(s.journal.size());
    if (!frame) {
        profiling::Scope profile(profiling::Category::CheckpointHistory);
        for (EventJournal::Iterator it{&s.journal,first}; it!=s.journal.end();++it) write_fact(w,*it);
        profiling::record_work(profiling::Category::CheckpointHistory,s.journal.size()-first);
    }
    w.position(s.config.min_m); w.position(s.config.max_m); w.real(s.config.max_speed_m_per_s); w.real(s.config.contact_distance_m);
    if (s.ecological) write_ecological(w,*s.ecological);
    w.put(m.watermark.has_value(), 1); if (m.watermark) w.key(*m.watermark);
    w.put(m.executed); w.put(m.living); w.mass(m.ledger.introduced); w.mass(m.ledger.available); w.mass(m.ledger.carried); w.mass(m.ledger.stored);
    w.put(s.colonies.rows.size());
    for (const auto& c : s.colonies.rows) {
        w.put(c.id.value); w.put(static_cast<std::uint8_t>(c.species), 1); w.time(c.founded_at); w.position(c.nest_position); w.mass(c.nest_food);
    }
    w.put(s.ants.size());
    for (std::size_t i = 0; i < s.ants.size(); ++i) {
        const auto a = s.ants.get(i); w.put(a.id.value); w.put(a.colony.value); w.time(a.born_at);
        w.put(static_cast<std::uint8_t>(a.stage), 1); w.put(static_cast<std::uint8_t>(a.caste), 1);
        w.position(a.position); w.put(a.position_revision); w.put(a.carrying_capacity_ug); w.mass(a.carried_food);
    }
    w.put(s.foods.rows.size());
    for (const auto& f : s.foods.rows) { w.put(f.id.value); w.position(f.position); w.mass(f.initial); w.mass(f.remaining); }
    write_surface(w, s);
    write_physiology(w, s);
    write_geometry(w,s);
    write_commands(w,s);
    write_social(w,s);
    write_long_term(w,s,guarded);
    write_care(w,s);
    write_connectors(w,s);
    if (s.founding) write_founding(w,s,frame || retained_facts.has_value());
    if (retained_facts && first) {
        w.put(s.recruitment_signals.size());
        for (const auto& [scout,cue]:s.recruitment_signals) {
            w.put(scout.value); w.put(cue.fact.value); w.time(cue.time); w.position(cue.position);
        }
    }
}
std::unique_ptr<WorldRuntime::State> WorldRuntime::decode(std::span<const std::uint8_t> bytes,const RuntimeLimits& limits,
                                                        std::shared_ptr<const EventPrefix> prefix,bool resume,EntityId pilot_worker) {
    ensure(bytes.size() >= 124 && bytes.size() <= limits.checkpoint_bytes, "invalid checkpoint size or host budget");
    Reader checksum{bytes.last(8)};
    ensure(hash_bytes(bytes.first(bytes.size()-8)) == checksum.get(), "checkpoint checksum mismatch");
    Reader r{bytes.first(bytes.size()-8)};
    auto header=r.get();
    const bool frame=header==frame_magic;
    ensure(frame==static_cast<bool>(prefix) && (!frame || !prefix->first_cursor()),
           "checkpoint frame requires its complete verified history");
    ensure(resume==(header==resume_magic),"continuation snapshot requires its own reader");
    std::uint64_t first=0, resume_tip=0, resume_trace=0;
    if (resume) {
        first=r.get(); resume_tip=r.get(); resume_trace=r.get();
        ensure(first<=resume_tip && resume_tip<std::numeric_limits<std::size_t>::max() &&
               (!resume_tip || first<resume_tip) && resume_tip-first<=maximum_resume_facts &&
               resume_tip-first<=limits.committed_events,"invalid continuation history window");
    }
    if (frame || resume) header=r.get();
    const bool ecological = header==ecological_magic;
    unsigned ecological_version{};
    if (ecological) {
        const auto outer_schema=r.get(4);
        const auto version=static_cast<unsigned>(r.get(4));
        ensure((outer_schema==blocked_departure_drink_schema && version==blocked_departure_drink_physics) ||
               (outer_schema==paid_return_yield_schema && version==paid_return_yield_physics) ||
               (outer_schema==wick_approach_prefix_schema && version==wick_approach_prefix_physics) ||
               (outer_schema==surface_food_return_schema && version==surface_food_return_physics) ||
               (outer_schema==contact_pickup_stance_schema && version==contact_pickup_stance_physics) ||
               (outer_schema==loaded_pickup_stance_schema && version==loaded_pickup_stance_physics) ||
               (outer_schema==cross_level_sugar_schema && version==cross_level_sugar_physics) ||
               (outer_schema==entrance_queue_clearance_schema && version==entrance_queue_clearance_physics) ||
               (outer_schema==loaded_entrance_yield_schema && version==loaded_entrance_yield_physics) ||
               (outer_schema==horizontal_lip_yield_schema && version==horizontal_lip_yield_physics) ||
              (outer_schema==inbound_backtrack_schema && version==inbound_backtrack_physics) ||
              (outer_schema==checked_surface_food_schema && version==checked_surface_food_physics) ||
               (outer_schema==payable_blocked_return_schema && version==payable_blocked_return_physics) ||
               (outer_schema==checked_refill_climb_schema && version==checked_refill_climb_physics) ||
               (outer_schema==chamber_return_clearance_schema && version==chamber_return_clearance_physics) ||
               (outer_schema==checked_adult_offers_schema && version==checked_adult_offers_physics) ||
               (outer_schema==supported_return_yield_schema && version==supported_return_yield_physics) ||
               (outer_schema==surface_conflict_yield_schema && version==surface_conflict_yield_physics) ||
               (outer_schema==connector_lip_yield_schema && version==connector_lip_yield_physics) ||
               (outer_schema==cross_level_oral_schema && version==cross_level_oral_physics) ||
               (outer_schema==checked_refill_launch_schema && version==checked_refill_launch_physics) ||
               (outer_schema==multi_leg_refill_schema && version==multi_leg_refill_physics) ||
               (outer_schema==checked_worker_wick_schema && version==checked_worker_wick_physics) ||
               (outer_schema==depot_alignment_schema && version==depot_alignment_physics) ||
               (outer_schema==opposed_connector_yield_schema && version==opposed_connector_yield_physics) ||
               (outer_schema==idle_excavation_yield_schema && version==idle_excavation_yield_physics) ||
               (outer_schema==refill_continuation_schema && version==refill_continuation_physics) ||
               (outer_schema==mouth_passage_schema && version==mouth_passage_physics) ||
               (outer_schema==chamber_traffic_schema && version==chamber_traffic_physics) ||
               (outer_schema==wick_passage_schema && version==wick_passage_physics) ||
               (outer_schema==return_approach_schema && version==return_approach_physics) ||
               (outer_schema==cross_level_yield_schema && version==cross_level_yield_physics) ||
               (outer_schema==connector_backoff_schema && version==connector_backoff_physics) ||
               (outer_schema==connector_yield_schema && version==connector_yield_physics) ||
               (outer_schema==wick_facing_schema && version==wick_facing_physics) ||
               (outer_schema==wick_lane_schema && version==wick_lane_physics) ||
               (outer_schema==return_lane_schema && version==return_lane_physics) ||
               (outer_schema==blocked_retreat_schema && version==blocked_retreat_physics) ||
               (outer_schema==sensed_wick_schema && version==sensed_wick_physics) ||
               (outer_schema==oral_offer_schema && version==oral_offer_physics) ||
               (outer_schema==stable_floor_schema && version==stable_floor_physics) ||
               (outer_schema==floor_berth_schema && version==floor_berth_physics) ||
               (outer_schema==wick_intake_schema && version==wick_intake_physics) ||
               (outer_schema==refill_wall_schema && version==refill_wall_physics) ||
               (outer_schema==liquid_berth_schema && version==liquid_berth_physics) ||
               (outer_schema==chamber_arrival_schema && version==chamber_arrival_physics) ||
               (outer_schema==surface_traffic_schema && version==surface_traffic_physics) ||
               (outer_schema==refill_handoff_schema && version==refill_handoff_physics) ||
               (outer_schema==chamber_floor_schema && version==chamber_floor_physics) ||
               (outer_schema==foraging_flank_schema && version==foraging_flank_physics) ||
               (outer_schema==foraging_access_schema && version==foraging_access_physics) ||
               (outer_schema==foraging_supply_schema && version==foraging_supply_physics) ||
               (outer_schema==reachable_refill_schema && version==reachable_refill_physics) ||
               (outer_schema==rate_limited_uptake_schema && version==rate_limited_uptake_physics) ||
               (outer_schema==responsive_foraging_schema && version==responsive_foraging_physics) ||
               (outer_schema==chamber_contact_schema && version==chamber_contact_physics) ||
               (outer_schema==demand_refill_schema && version==demand_refill_physics) ||
               (outer_schema==blocked_feeder_schema && version==blocked_feeder_physics) ||
               (outer_schema==remembered_refill_schema && version==remembered_refill_physics) ||
               (outer_schema==mouth_clearance_schema && version==mouth_clearance_physics) ||
               (outer_schema==founder_sugar_schema && version==founder_sugar_physics) ||
               (outer_schema==berth_yield_schema && version==berth_yield_physics) ||
               (outer_schema==wick_clearance_schema && version==wick_clearance_physics) ||
               (outer_schema==wick_detour_schema && version==wick_detour_physics) ||
               (outer_schema==detour_fallback_schema && version==detour_fallback_physics) ||
               (outer_schema==mouth_detour_schema && version==mouth_detour_physics) ||
               (outer_schema==continuous_meal_schema && version==continuous_meal_physics) ||
               (outer_schema==joint_meal_schema && version==joint_meal_physics) ||
               (outer_schema==local_needs_schema && version==local_needs_physics) ||
               (outer_schema==meal_route_schema && version==meal_route_physics) ||
               (outer_schema==stimulus_final_leg_schema && version==stimulus_final_leg_physics) ||
               (outer_schema==stimulus_mouth_schema && version==stimulus_mouth_physics) ||
               (outer_schema==stimulus_intent_schema && version==stimulus_intent_physics) ||
               (outer_schema==stimulus_priority_schema && version==stimulus_priority_physics) ||
               (outer_schema==stimulus_schema && version==stimulus_physics) ||
               (outer_schema==nursery_arrival_schema && version==nursery_arrival_physics) ||
               (outer_schema==familiar_site_detour_schema && version==familiar_site_detour_physics) ||
               (outer_schema==work_face_detour_schema && version==work_face_detour_physics) ||
               (outer_schema==repeat_collection_schema && version==repeat_collection_physics) ||
               (outer_schema==founder_wick_schema && version==founder_wick_physics) ||
               (outer_schema==feeding_stance_schema && version==feeding_stance_physics) ||
               (outer_schema==stationary_body_schema && version==stationary_body_physics) ||
               (outer_schema==confirmed_meal_route_schema && version==confirmed_meal_route_physics) ||
               (outer_schema==exit_attachment_schema && version==exit_attachment_physics) ||
               (outer_schema==founder_route_schema && version==founder_route_physics) ||
               (outer_schema==trip_load_schema && version==trip_load_physics) ||
               (outer_schema==appetite_schema && version==appetite_physics) ||
               (outer_schema==source_refill_schema && version==source_refill_physics) ||
               (outer_schema==solicitation_schema && version==solicitation_physics) ||
               (outer_schema==body_orientation_schema && version==body_orientation_physics) ||
               (outer_schema==chamber_handoff_schema && version==chamber_handoff_physics) ||
               (outer_schema==yielding_return_schema && version==yielding_return_physics) ||
               (outer_schema==sustained_contact_schema && version==sustained_contact_physics) ||
               (outer_schema==worked_exit_schema && version==worked_exit_physics) ||
               (outer_schema==local_crop_schema && version==local_crop_physics) ||
               (outer_schema==work_face_schema && version==work_face_physics) ||
               (outer_schema==responsive_meal_schema && version==responsive_meal_physics) ||
               (outer_schema==first_meal_schema && version==first_meal_physics) ||
               (outer_schema==rendezvous_schema && version==rendezvous_physics) ||
               (outer_schema==departure_schema && version==departure_physics) ||
               (outer_schema==checked_offer_schema && version==checked_offer_physics) ||
               (outer_schema==mouth_range_schema && version==mouth_range_physics) ||
               (outer_schema==chamber_return_schema && version==chamber_return_physics) ||
               (outer_schema==crop_exchange_schema && version==crop_exchange_physics) ||
               (outer_schema==social_crop_schema && version==social_crop_physics) ||
               (outer_schema==meal_search_schema && version==meal_search_physics) ||
               (outer_schema==callow_hydration_schema && version==callow_hydration_physics) ||
               (outer_schema==local_excavation_schema && version==local_excavation_physics) ||
               (outer_schema==protected_nest_schema && version==protected_nest_physics) ||
               (outer_schema==sustained_nest_schema && version==sustained_nest_physics) ||
               (outer_schema==provisioned_nest_schema && version==provisioned_nest_physics) ||
            (outer_schema==variable_nest_schema && version==variable_nest_physics) ||
               (outer_schema==familiar_return_schema && version==familiar_return_physics) ||
               (outer_schema==anatomical_handoff_schema && version==anatomical_handoff_physics) ||
               (outer_schema==wall_handoff_schema && version==wall_handoff_physics) ||
               (outer_schema==adult_offer_schema && version==adult_offer_physics) ||
               (outer_schema==mouth_access_schema && version==mouth_access_physics) ||
               (outer_schema==anatomical_schema && version==anatomical_physics) ||
               (outer_schema==sealed_chamber_schema && version==sealed_chamber_physics) ||
               (outer_schema==reachable_berth_schema && version==reachable_berth_physics) ||
               (outer_schema==founding_habitat_schema && version==founding_habitat_physics) ||
               (outer_schema==carrier_yield_schema && version==carrier_yield_physics) ||
               (outer_schema==local_traffic_schema && version==local_traffic_physics) ||
               (outer_schema==nest_dynamics_schema && version==nest_dynamics_physics) ||
               (outer_schema==nest_activity_schema && version==nest_activity_physics) ||
               (outer_schema==worker_timing_schema && version==worker_timing_physics) ||
               (outer_schema==micro_world_schema && micro_world_version(version)) ||
               (outer_schema==ecological_schema && (version==ecological_physics || version==portable_ecological_physics ||
                                                    version==suppressed_hatch_physics)),
               "unsupported ecological closure physics");
        ecological_version=version;
        header=r.get();
    }
    const bool resupply=header==founding_resupply_magic;
    const bool uptake=resupply || header==founding_uptake_magic;
    const bool dietary=uptake || header==founding_dietary_magic;
    const bool provisioning=dietary || header==founding_provisioning_magic;
    const bool early_access=provisioning || header==founding_access_magic;
    const bool persistence=early_access || header==founding_persistence_magic;
    const bool founding=header==founding_magic || persistence;
    const auto encoded_schema=r.get(4),encoded_physics=r.get(4),rng=r.get(4);
    const auto inner=founding?r.get():header;
    const bool spatial=inner==spatial_magic;
    const auto magic=spatial?r.get():inner;
    const bool motion=magic==UINT64_C(0x4454504b435741);
    const bool retrieval=motion || magic==UINT64_C(0x4354504b435741);
    const bool care_contract=retrieval || magic==UINT64_C(0x4254504b435741);
    const bool guarded=care_contract || magic==UINT64_C(0x4154504b435741);
    const bool extended=guarded || magic==UINT64_C(0x3954504b435741);
    ensure(extended || magic==UINT64_C(0x3854504b435741), "unsupported checkpoint magic");
    const auto schema=motion ? care_motion_schema_version : retrieval ? retrieval_schema_version : care_contract ? care_schema_version : guarded ? allocation_schema_version : extended ? long_term_schema_version : schema_version;
    const auto physics=motion ? care_motion_physics_version : retrieval ? retrieval_physics_version : care_contract ? care_physics_version : guarded ? allocation_physics_version : extended ? long_term_physics_version : physics_version;
    ensure(encoded_schema==(resupply?founding_resupply_schema_version:uptake?founding_uptake_schema_version:dietary?founding_dietary_schema_version:provisioning?founding_provisioning_schema_version:early_access?founding_access_schema_version:persistence?founding_persistence_schema_version:founding?founding_schema_version:spatial?spatial_schema_version:schema) &&
        encoded_physics==(resupply?founding_resupply_physics_version:uptake?founding_uptake_physics_version:dietary?founding_dietary_physics_version:provisioning?founding_provisioning_physics_version:early_access?founding_access_physics_version:persistence?founding_persistence_physics_version:founding?founding_physics_version:spatial?spatial_physics_version:physics) && rng==1 &&
        (!founding || motion),"unsupported schema, physics or RNG version");
    const WorldId world{r.get(), r.get()}; ensure(world != WorldId{}, "nil checkpoint world");
    auto s = std::make_unique<State>(world, r.get()); auto& m = s->m;
    if (extended) s->long_term=std::make_shared<const LongTermConfig>();
    m.now = r.time(); m.revision = r.get(); m.next_entity = r.get(); m.next_scheduled = r.get();
    m.next_event = r.get(); m.next_sequence = r.get(); m.rng = Rng(r.get());
    ensure(m.next_entity && m.next_scheduled && m.next_event && m.next_sequence, "zero ID allocator");
    std::set<std::uint64_t> scheduled_ids, sequences, entity_ids;
    const auto count = r.count(limits.pending_events, 115);
    for (std::size_t i = 0; i < count; ++i) {
        ScheduledEvent e; e.id = {r.get()}; e.key = r.key(); e.action = static_cast<DiagnosticAction>(r.get(1)); e.payload = r.get();
        e.kind = static_cast<ScheduledEvent::Kind>(r.get(1)); e.actor = {r.get()}; e.resource = {r.get()};
        e.destination = r.position(); e.requested_ug = r.get(); e.issued_at = r.time(); e.observed_position_revision = r.get();
        e.stage = static_cast<LifeStage>(r.get(1));
        ensure(e.id.value && e.id.value < m.next_scheduled && e.key.sequence && e.key.sequence < m.next_sequence &&
            e.key.time >= m.now && valid(e.key.phase) && valid(e.action) && valid(e.stage) &&
            e.kind <= (care_contract ? ScheduledEvent::Kind::CareEnd : extended ? ScheduledEvent::Kind::ReturnProtein : ScheduledEvent::Kind::AutonomyWake) && finite(e.destination) && e.issued_at <= m.now &&
            scheduled_ids.insert(e.id.value).second && sequences.insert(e.key.sequence).second &&
            (s->queue.empty() || s->queue.rbegin()->first < e.key) &&
            (e.kind!=ScheduledEvent::Kind::CareWake || !e.payload || early_access), "invalid future event");
        s->queue.emplace(e.key, e); s->queue_index.emplace(e.id, e.key);
    }
    auto facts=std::size_t{};
    if (frame) {
        const auto cursor=r.get();
        ensure(cursor<=limits.committed_events && cursor==prefix->size(),"checkpoint history cursor mismatch");
        facts=prefix->size();
        s->journal.attach(std::move(prefix));
    } else if (resume) {
        ensure(r.get()==resume_tip,"continuation cursor mismatch");
        facts=static_cast<std::size_t>(resume_tip);
        s->journal.start_at(static_cast<std::size_t>(first));
    } else facts=r.count(limits.committed_events,159);
    std::uint64_t previous_revision = 0; SimTime previous_time{};
    std::set<ScheduledId> care_ticks, founding_pulses;
    if (founding) m.founding_trace = fnv_offset;
    for (auto i=static_cast<std::size_t>(first); i<facts; ++i) {
        const auto e=frame?s->journal.at(i):read_fact(r);
        const bool alternate_emergence=ecological_version>=sustained_nest_physics &&
            e.kind==FactKind::StageChanged && e.stage==LifeStage::Adult && e.random_value>=2 && e.random_value<=8;
        ensure(ecological_version>=provisioned_nest_physics || e.kind!=FactKind::FoundingRation || !e.transferred.carbs_ug,
               "maternal carbohydrate ration requires the provisioned physics version");
        ensure(ecological_version>=sustained_nest_physics ||
               (e.kind!=FactKind::WorkerWaterIngested && (e.kind!=FactKind::ForagingStarted || !e.random_value)),
               "fact requires sustained-supply physics");
        ensure(e.kind!=FactKind::StageChanged || !e.random_value || alternate_emergence, "invalid recorded emergence pose");
        const bool integrated_crop=crop_uptake_fact(e);
        ensure(!integrated_crop || (ecological_version>=rate_limited_uptake_physics &&
                                    valid_crop_uptake_fact(e,ecological_version>=foraging_supply_physics)),
               "invalid integrated crop uptake fact");
        if (first) {
            ensure(e.id.value==i+1 && e.world==world && e.time>=previous_time && e.time<=m.now &&
                   e.revision>previous_revision && e.revision<=m.revision && finite(e.position) &&
                   e.kind<=FactKind::WorkerWaterIngested && valid(e.stage) && valid(e.action) &&
                   e.outcome<=Outcome::InsufficientEnergy && e.mode<=BehaviorMode::Rest &&
                   e.reason<=DecisionReason::NoLegalStep && std::isfinite(e.deposited_units) && e.deposited_units>=0 &&
                   e.source.value<m.next_scheduled &&
                   (!founding_fact(e.kind) || (founding && valid_founding_payload(e))) &&
                   (!ecological_fact(e.kind) || (ecological && valid_ecological_payload(e))) &&
                   (e.kind!=FactKind::ReproductionAttempt || !e.random_value ||
                    (ecological_version>=provisioned_nest_physics && e.random_value==1 &&
                     !e.payload && e.outcome==Outcome::Depleted)),
                   "invalid retained fact");
            previous_revision=e.revision; previous_time=e.time;
            s->journal.push_back(e);
            continue;
        }
        const auto seeded = e.kind == FactKind::ColonySeeded || e.kind == FactKind::AntSeeded || e.kind == FactKind::FoodSeeded ||
            e.kind == FactKind::SurfaceConfigured || e.kind == FactKind::ForagingStarted ||
            e.kind == FactKind::PhysiologyEnabled || (e.kind == FactKind::BehaviorChanged && !e.source.value) || e.kind==FactKind::GeometryConfigured ||
            e.kind == FactKind::SocialConfigured || e.kind==FactKind::AutonomyChanged || e.kind==FactKind::LongTermConfigured ||
            e.kind==FactKind::ReproductionEnabled || e.kind==FactKind::ResourceCycleConfigured || e.kind==FactKind::BiologyConfigured || e.kind==FactKind::CareProgramChanged ||
            e.kind == FactKind::FoundingConfigured || e.kind == FactKind::FoundingReserveSeeded ||
            (e.kind == FactKind::FoundingLipidConverted && !e.source.value);
        if (e.kind==FactKind::CareTick) {
            ensure(care_ticks.insert(e.source).second,"duplicate care tick");
            ensure(!e.random_value || (persistence && valid_founding_care_wake(e)), "care annotation outside F1-R1");
        }
        if (founding && e.kind==FactKind::PhysiologyUpdated) founding_pulses.insert(e.source);
        const bool auxiliary=((e.kind==FactKind::BehaviorChanged || e.kind==FactKind::AntBorn) && e.source.value) ||
            e.kind==FactKind::BiologicalObservation || (care_contract && e.kind!=FactKind::CareTick && care_ticks.contains(e.source)) ||
            founding_fact(e.kind) || ecological_fact(e.kind) || (founding && e.kind==FactKind::StageChanged && founding_pulses.contains(e.source));
        ensure(e.id.value == i+1 && e.world == world && e.time >= previous_time && e.time <= m.now &&
            valid(e.action) && e.kind <= (ecological ? FactKind::WorkerWaterIngested : uptake ? FactKind::FoundingBoundaryUptake : dietary ? FactKind::FoundingDietaryEggFunded : early_access ? FactKind::FoundingHatchCue : founding ? FactKind::FoundingRation : care_contract ? FactKind::BroodMoved : extended ? FactKind::ProteinRecycled : FactKind::AutonomyDecision) && valid(e.stage) && e.outcome <= Outcome::InsufficientEnergy &&
            (!ecological_fact(e.kind) || (ecological && valid_ecological_payload(e))) &&
            (!founding_fact(e.kind) || (founding && e.kind <= (uptake ? FactKind::FoundingBoundaryUptake : dietary ?
                FactKind::FoundingDietaryEggFunded : early_access ? FactKind::FoundingHatchCue : FactKind::FoundingRation))) &&
            e.mode <= BehaviorMode::Rest && e.reason <= DecisionReason::NoLegalStep && std::isfinite(e.deposited_units) && e.deposited_units >= 0 &&
            e.revision > previous_revision && e.revision <= m.revision && finite(e.position) &&
            (e.action == DiagnosticAction::DrawRandom || e.kind==FactKind::NutritionDecision || e.kind==FactKind::AutonomyDecision || e.kind==FactKind::AntBorn ||
                (extended && (e.kind==FactKind::NestIngested || e.kind==FactKind::ActionRejected)) || founding_fact(e.kind) ||
                (persistence && e.kind==FactKind::CareTick) || ecological_fact(e.kind) ||
                (ecological && e.kind==FactKind::ForagingDecision && e.random_value<=7) ||
                (ecological_version>=nest_activity_physics &&
                    e.kind==FactKind::ExcavationDecision && e.random_value<=1) ||
                (ecological_version>=nest_dynamics_physics && e.kind==FactKind::Moved) ||
                (ecological_version>=provisioned_nest_physics && e.kind==FactKind::ReproductionAttempt &&
                    e.random_value==1 && !e.payload && e.outcome==Outcome::Depleted) ||
                (ecological_version>=sustained_nest_physics && e.kind==FactKind::ForagingStarted && e.random_value==1) ||
                alternate_emergence || integrated_crop ||
                e.random_value == 0) &&
            (integrated_crop || (seeded ? e.source.value == 0 && (e.time == SimTime{} || e.kind == FactKind::ForagingStarted || e.kind == FactKind::BehaviorChanged || e.kind==FactKind::AutonomyChanged || e.kind==FactKind::CareProgramChanged) : e.source.value && e.source.value < m.next_scheduled &&
                (auxiliary || scheduled_ids.insert(e.source.value).second))), "invalid committed event");
        if (founding) {
            if (founding_fact(e.kind)) ensure(valid_founding_payload(e), "invalid F1 typed payload");
            m.founding_trace = append_trace_hash(m.founding_trace, e);
        }
        previous_revision=e.revision;
        previous_time=e.time;
        if (!frame) s->journal.push_back(e);
    }
    if (resume) {
        if (first) m.founding_trace=resume_trace;
        else ensure(resume_trace==(founding?m.founding_trace:trace_hash(s->journal)),"continuation history digest mismatch");
    }
    s->config = {r.position(),r.position(),r.real(),r.real(),spatial}; validate_config(s->config);
    if (ecological) s->ecological=read_ecological(r,s->config,ecological_version);
    const auto has_watermark = r.get(1); ensure(has_watermark <= 1, "invalid watermark flag");
    if (has_watermark) m.watermark = r.key();
    m.executed = r.get(); m.living = r.get(); m.ledger = {r.mass(), r.mass(), r.mass(), r.mass()};
    ensure(m.executed <= limits.events_per_timestamp && (m.watermark.has_value() == (m.executed != 0)), "invalid execution count");
    if (m.watermark) {
        // A physiological need timer can reschedule without committing a fact.
        const bool quiet_need_boundary=local_needs(*s) && m.watermark->phase==Phase::Environment &&
            m.watermark->sequence && previous_time<m.now;
        ensure(m.watermark->time==m.now && valid(m.watermark->phase) && m.watermark->sequence<m.next_sequence &&
               !s->journal.empty() && (previous_time==m.now || quiet_need_boundary), "invalid execution watermark");
    }
    auto entity = [&](std::uint64_t id) { ensure(id && id < m.next_entity && entity_ids.insert(id).second, "invalid or duplicate entity ID"); };
    const auto colonies = r.count(limits.entities, 73); FoodMass stored;
    ensure(!s->ecological || !s->ecological->founding_habitat || colonies<=1, "founding habitat supports one colony");
    for (std::size_t i = 0; i < colonies; ++i) {
        Colony c{{r.get()}, static_cast<Species>(r.get(1)), r.time(), r.position(), r.mass()}; entity(c.id.value);
        ensure(c.species == Species::LasiusNigerEngineeringFixture && c.founded_at == SimTime{} && inside(c.nest_position, s->config), "invalid colony");
        s->colonies.append(c); stored = sum(stored, c.nest_food);
    }
    const auto ants = r.count(limits.entities - colonies, 98); FoodMass carried; std::uint64_t living = 0;
    for (std::size_t i = 0; i < ants; ++i) {
        AntState a; a.id = {r.get()}; a.colony = {r.get()}; a.born_at = r.time();
        a.stage = static_cast<LifeStage>(r.get(1)); a.caste = static_cast<Caste>(r.get(1));
        a.position = r.position(); a.position_revision = r.get(); a.carrying_capacity_ug = r.get(); a.carried_food = r.mass(); entity(a.id.value);
        ensure(s->colonies.index.contains(a.colony) && (extended ? a.born_at<=m.now : a.born_at == SimTime{}) && valid(a.stage) && a.caste <= Caste::Male &&
            inside(a.position, s->config) && a.carried_food.total_ug() <= a.carrying_capacity_ug, "invalid ant");
        s->ants.append(a); carried = sum(carried, a.carried_food); if (a.alive()) ++living;
    }
    const auto foods = r.count(limits.entities-colonies-ants, 96); FoodMass introduced, available;
    for (std::size_t i = 0; i < foods; ++i) {
        FoodSource f{{r.get()}, r.position(), r.mass(), r.mass()}; entity(f.id.value);
        ensure(inside(f.position, s->config) && f.initial.total_ug() > 0, "invalid food source");
        if (!extended) (void)subtract(f.initial, f.remaining);
        s->foods.append(f);
        introduced = sum(introduced, f.initial); available = sum(available, f.remaining);
    }
    read_surface(r, *s, limits);
    read_physiology(r, *s, limits);
    read_geometry(r,*s,limits,entity_ids);
    if (sealed_chamber(*s) && s->geometry)
        ensure(sealed_seed_shape(*s->geometry,protected_founding(*s)),"Invalid sealed founding chamber");
    if (bounded_brood_space(*s)) {
        ensure(!s->ants.size() || s->geometry,"MicroWorld entities require physical geometry");
        if (s->geometry) ensure(s->geometry->config.quantum_m>=0.00025 && s->geometry->config.quantum_m<=0.001,
                                "MicroWorld geometry quantum outside the supported 0.25–1 mm range");
    }
    read_commands(r,*s,limits);
    read_social(r,*s,motion);
    read_long_term(r,*s,guarded,founding);
    if (care_contract) read_care(r,*s,limits,retrieval,motion);
    read_connectors(r,*s,limits);
    if (founding) read_founding(r, *s, limits, frame || resume, resupply ? FoundingProfile::resupply_version : uptake ? FoundingProfile::uptake_version : dietary ? FoundingProfile::dietary_version : provisioning ? FoundingProfile::provisioning_version : early_access ? FoundingProfile::early_access_version :
                               persistence ? FoundingProfile::persistence_version : FoundingProfile::version);
    // Care precedes founding in the wire format. Validate the cross-reference
    // once the authoritative founder ID is available.
    if (sustained_supply(*s)) for (const auto& [id,care]:s->care) {
        if (care.profile.context==CareContext::FoundingQueen &&
            (care.act==CareAct::ApproachNestmate || care.act==CareAct::YieldToCarrier ||
             (wick_facing_recovery(*s) && care.act==CareAct::DepotApproach && !care.search_remaining)))
            ensure(s->founding && s->founding->founder==id,"founder approach has a different owner");
    }
    ensure(care_contract || has_maternal_reserve(*s)==guarded,"noncanonical maternal allocation schema");
    for (const auto& [id,cycle]:s->resource_cycles) { (void)id; introduced=sum(introduced,cycle.config.reserve); }
    ensure(m.living == living && m.ledger == FoodLedger{introduced, available, carried, stored}, "food ledger or living count mismatch");
    (void)introduced.total_ug();
    for (const auto& [key, e] : s->queue) {
        ensure(!m.watermark || key > *m.watermark, "future queue precedes execution watermark");
        if (e.kind == ScheduledEvent::Kind::Diagnostic) {
            ensure(!e.actor.value && !e.resource.value && !e.requested_ug && !e.observed_position_revision &&
                e.destination == PositionM{} && e.stage == LifeStage::Egg && e.issued_at == SimTime{}, "invalid diagnostic fields");
        } else if (e.kind == ScheduledEvent::Kind::TrailMaintenance) {
            ensure(s->surface && s->surface->behavior.trails_enabled && e.id == m.maintenance && key.phase == Phase::Environment &&
                key.priority == 1 && !key.tie && !e.actor.value && !e.resource.value && !e.requested_ug && !e.observed_position_revision &&
                e.destination == PositionM{} && e.action == DiagnosticAction::Record && !e.payload && e.stage == LifeStage::Egg, "invalid field event");
        } else if (e.kind==ScheduledEvent::Kind::Reproduction || e.kind==ScheduledEvent::Kind::ResourceRelease) {
            const bool queen=e.kind==ScheduledEvent::Kind::Reproduction;
            ensure(extended && key.phase==Phase::Environment && key.priority==(queen?2U:1U) && !key.tie && !e.payload &&
                !e.requested_ug && !e.observed_position_revision && e.destination==PositionM{} && e.stage==LifeStage::Egg &&
                e.action==DiagnosticAction::Record && (queen ? (!e.resource.value && s->reproduction.contains(e.actor) && s->reproduction.at(e.actor).wake==e.id) :
                (!e.actor.value && s->resource_cycles.contains(e.resource) && s->resource_cycles.at(e.resource).wake==e.id)),"invalid long-term scheduled event");
        } else if (e.kind>=ScheduledEvent::Kind::CareWake) {
            const bool hatch=e.payload && e.kind==ScheduledEvent::Kind::CareWake && hatch_cue_enabled(*s) &&
                e.actor==s->founding->founder &&
                s->founding_reserves.contains(EntityId{e.payload}) && e.issued_at==m.last_founding_hatch_cue &&
                key.time.milliseconds-e.issued_at.milliseconds==1;
            ensure(care_contract && s->care.contains(e.actor) && s->care.at(e.actor).pending==e.id &&
                key.phase==(e.kind==ScheduledEvent::Kind::CareWake?Phase::Perception:Phase::Resolution) &&
                !key.priority && !key.tie && (!e.payload || hatch) && !e.resource.value && !e.requested_ug && !e.observed_position_revision &&
                e.destination==PositionM{} && e.stage==LifeStage::Egg && e.action==DiagnosticAction::Record,"invalid care schedule fields");
        } else if (e.kind==ScheduledEvent::Kind::ReturnProtein) {
            ensure(extended && s->long_term->protein_recycling && s->physiology.contains(e.actor) && key.phase==Phase::Resolution &&
                !key.priority && !key.tie && !e.payload && !e.resource.value && e.requested_ug && e.destination==PositionM{} &&
                e.stage==LifeStage::Egg && e.action==DiagnosticAction::Record && e.observed_position_revision<=s->ants.get(s->ants.index.at(e.actor)).position_revision,"invalid protein-return action");
        } else if (e.kind==ScheduledEvent::Kind::AutonomyWake) {
            const auto newest_wake=refill_continuation(*s) ? refill_arrival_wake :
                responsive_foraging(*s) ? recruitment_wake : local_needs(*s) ? meal_request_wake : local_stimulus(*s) ? local_stimulus_wake : responsive_meal(*s) ? solicited_meal_wake :
                sustained_supply(*s) ? carbohydrate_delivery_wake : completed_return_wake;
            ensure(s->social && s->autonomy.contains(e.actor) && s->autonomy.at(e.actor).wake==e.id &&
                key.phase==Phase::Reschedule && !key.priority && !key.tie &&
                (extended ? e.payload<=newest_wake : !e.payload) &&
                !e.resource.value && !e.requested_ug &&
                !e.observed_position_revision && e.destination==PositionM{} && e.stage==LifeStage::Egg && e.action==DiagnosticAction::Record,
                "invalid automatic program wake");
        } else if (e.kind >= ScheduledEvent::Kind::SoilAction) {
            ensure(s->geometry && s->ants.index.contains(e.actor) && e.action==DiagnosticAction::Record && !e.payload && !e.resource.value &&
                !e.requested_ug && !key.priority && !key.tie && e.destination==PositionM{} && e.stage==LifeStage::Egg,"invalid geometry event fields");
            if (e.kind==ScheduledEvent::Kind::SoilAction) {
                ensure(key.phase==Phase::Resolution && s->soil_requests.contains(e.id) && s->soil_requests.at(e.id).actor==e.actor &&
                    !s->soil_requests.at(e.id).actual_q3 && e.observed_position_revision<=s->ants.get(s->ants.index.at(e.actor)).position_revision,"invalid pending soil request");
            } else ensure(key.phase==Phase::Perception && s->excavators.contains(e.actor) && s->excavators.at(e.actor).wake==e.id &&
                !e.observed_position_revision,"invalid excavation wake");
        } else if (e.kind >= ScheduledEvent::Kind::Physiology) {
            ensure(s->physiology.contains(e.actor) && e.action == DiagnosticAction::Record && !e.resource.value &&
                e.key.priority == 0 && e.key.tie == 0 && e.destination == PositionM{} && e.stage == LifeStage::Egg,
                "invalid physiological event actor/fields");
            const auto& p = s->physiology.at(e.actor);
            if (e.kind == ScheduledEvent::Kind::Physiology || e.kind == ScheduledEvent::Kind::NutritionWake) {
                const bool physiological = e.kind == ScheduledEvent::Kind::Physiology;
                ensure(e.id == (physiological ? p.physiology_event : p.behavior_event) &&
                    e.key.phase == (physiological ? Phase::Environment : Phase::Perception) &&
                    (!e.payload || (physiological && local_needs(*s) && e.payload<=(hunger_input|thirst_input|brood_input))) &&
                    !e.requested_ug && !e.observed_position_revision, "invalid physiology wake ownership");
            } else {
                ensure(e.key.phase == Phase::Resolution && e.requested_ug &&
                    e.observed_position_revision <= s->ants.get(s->ants.index.at(e.actor)).position_revision,
                    "invalid nutrition action phase");
                ensure(e.kind == ScheduledEvent::Kind::Trophallaxis ?
                    (e.payload != e.actor.value && s->physiology.contains(EntityId{e.payload})) : e.payload == 0,
                    "invalid nutrition recipient");
            }
        } else {
            const bool wall_delivery=e.kind==ScheduledEvent::Kind::DeliverFood && wall_handoff(*s) &&
                e.payload==wall_delivery_payload && s->connectors.contains(e.actor) &&
                s->connectors.at(e.actor).returning &&
                (anatomical_handoff(*s) ? s->connectors.at(e.actor).cursor>0 : s->connectors.at(e.actor).cursor==0) &&
                s->foragers.contains(e.actor) && s->foragers.at(e.actor).action==e.id;
            ensure(s->ants.index.contains(e.actor) && e.action == DiagnosticAction::Record && (!e.payload || wall_delivery) &&
                e.key.priority == 0 && e.key.tie == 0, "invalid scheduled actor");
            const auto a = s->ants.get(s->ants.index.at(e.actor));
            ensure(e.observed_position_revision <= a.position_revision, "invalid observed position version");
            if (e.kind == ScheduledEvent::Kind::Lifecycle)
                ensure(key.phase == Phase::Environment && !e.resource.value && !e.requested_ug && e.destination == PositionM{}, "invalid lifecycle event");
            else if (e.kind == ScheduledEvent::Kind::Wake) {
                ensure(s->surface && s->foragers.contains(e.actor) && s->foragers.at(e.actor).wake == e.id &&
                    key.phase == Phase::Perception && !e.resource.value && !e.requested_ug && e.destination == PositionM{} &&
                    !e.observed_position_revision && e.stage == LifeStage::Egg, "invalid autonomous wake");
            } else {
                ensure(key.phase == Phase::Resolution && e.stage == LifeStage::Egg, "invalid action phase");
                if (e.kind == ScheduledEvent::Kind::CollectFood)
                    ensure(s->foods.index.contains(e.resource) && e.requested_ug && e.destination == PositionM{}, "invalid food proposal");
                else ensure(!e.resource.value && !e.requested_ug, "invalid movement proposal");
            }
        }
    }
    if (first) {
        // Earlier facts are deliberately absent. State readers and the
        // pending queue still validate the continuation cut.
        const auto cues=r.count(ants,48);
        for (std::size_t i=0;i<cues;++i) {
            const EntityId scout{r.get()};
            const State::RecruitmentSignal cue{{r.get()},r.time(),r.position()};
            ensure(s->ecological && s->ecological->recruitment && s->ants.index.contains(scout) &&
                   s->ants.get(s->ants.index.at(scout)).caste==Caste::Worker && cue.fact.value &&
                   cue.fact.value<=facts && cue.time<=m.now && inside(cue.position,s->config) &&
                   s->recruitment_signals.emplace(scout,cue).second,"invalid continuation recruitment cue");
        }
        rebuild_nutrition_budget(*s);
        ensure(m.next_event==facts+1 && r.cursor==r.bytes.size(),"invalid continuation allocator or trailing bytes");
        return s;
    }
    // Check recorded facts against retained rows; no invented births, transfers or deaths.
    std::set<ColonyId> seeded_colonies; std::set<EntityId> seeded_ants; std::set<ResourceId> seeded_food;
    std::map<EntityId, LifeStage> stages; std::map<EntityId, PositionM> positions;
    std::map<EntityId, std::uint64_t> moves; std::map<EntityId, FoodMass> cargo;
    std::map<ResourceId, FoodMass> transferred;
    std::map<ColonyId, FoodMass> delivered;
    std::map<EntityId, WorldEvent> scout_deliveries;
    std::map<EntityId, SimTime> scout_collections;
    std::map<EntityId, WorldEvent> cue_observations;
    std::set<EntityId> collected_workers;
    std::map<EntityId, IndividualBehavior> programs;
    std::map<EntityId, ScheduledId> cue_activations;
    std::uint64_t executed_now = 0;
    for (const auto& e : s->journal) {
        if (e.source.value && e.time == m.now && e.kind!=FactKind::BehaviorChanged && e.kind!=FactKind::AntBorn &&
            e.kind!=FactKind::BiologicalObservation && !founding_fact(e.kind) && !ecological_fact(e.kind) &&
            !(founding && e.kind==FactKind::StageChanged && founding_pulses.contains(e.source)) &&
            (!care_ticks.contains(e.source) || e.kind==FactKind::CareTick)) ++executed_now;
        ensure((!e.actor.value || s->ants.index.contains(e.actor)) && (!e.colony.value || s->colonies.index.contains(e.colony)) &&
            (!e.resource.value || s->foods.index.contains(e.resource)), "fact has missing entity");
        if (e.actor.value) ensure(e.colony == s->ants.get(s->ants.index.at(e.actor)).colony, "fact colony mismatch");
        switch (e.kind) {
        case FactKind::Diagnostic:
            ensure(!e.actor.value && !e.colony.value && !e.resource.value && e.transferred == FoodMass{}, "invalid diagnostic fact"); break;
        case FactKind::ColonySeeded:
            ensure(e.colony.value && !e.actor.value && !e.resource.value && seeded_colonies.insert(e.colony).second &&
                e.position == s->colonies.rows[s->colonies.index.at(e.colony)].nest_position, "duplicate or invalid colony seed"); break;
        case FactKind::AntSeeded:
        case FactKind::AntBorn:
            ensure(e.actor.value && seeded_colonies.contains(e.colony) && seeded_ants.insert(e.actor).second &&
                e.stage != LifeStage::Dead && inside(e.position, s->config), "invalid ant seed fact");
            ensure(s->ants.get(s->ants.index.at(e.actor)).born_at==e.time &&
                (e.kind==FactKind::AntBorn ? e.stage==LifeStage::Egg && s->ants.get(s->ants.index.at(e.actor)).caste==Caste::Worker : e.time==SimTime{}),"invalid lifetime origin");
            stages[e.actor] = e.stage; positions[e.actor] = e.position; break;
        case FactKind::FoodPlaced:
        case FactKind::FoodSeeded: {
            ensure(e.resource.value && !e.actor.value && seeded_food.insert(e.resource).second, "invalid food seed fact");
            const auto& f = s->foods.rows[s->foods.index.at(e.resource)];
            ensure(e.transferred == f.initial && e.position == f.position, "food seed fact mismatch"); break;
        }
        case FactKind::Moved:
            ensure(seeded_ants.contains(e.actor) && stages[e.actor] == LifeStage::Adult && e.stage == LifeStage::Adult &&
                inside(e.position, s->config) && !e.resource.value, "invalid movement fact");
            positions[e.actor] = e.position; ++moves[e.actor]; break;
        case FactKind::BroodMoved:
            ensure(care_contract && seeded_ants.contains(e.actor) && brood(stages[e.actor]) && e.stage==stages[e.actor] &&
                s->care.contains(EntityId{e.payload}) && inside(e.position,s->config) && care_ticks.contains(e.source),"invalid handled brood movement");
            positions[e.actor]=e.position; ++moves[e.actor]; break;
        case FactKind::BiologyConfigured:
        case FactKind::CareProgramChanged:
        case FactKind::CareTick:
        case FactKind::BiologicalObservation: ensure(care_contract,"care fact without contract"); break;
        case FactKind::FoundingConfigured: case FactKind::FoundingReserveSeeded: case FactKind::FoundingEggFunded:
        case FactKind::FoundingLipidConverted: case FactKind::FoundingRation:
        case FactKind::FoundingLipidMobilized: case FactKind::FoundingHatchCue: case FactKind::FoundingDietaryEggFunded:
        case FactKind::FoundingBoundaryUptake:
            ensure(s->founding && (!e.actor.value || (seeded_ants.contains(e.actor) && e.stage==stages.at(e.actor) &&
                   e.position==positions.at(e.actor))), "F1 fact lacks live spatial identity");
            if (const auto related=related_individual(e); related.value)
                ensure(seeded_ants.contains(related) && s->ants.get(s->ants.index.at(related)).colony==e.colony,
                       "F1 fact lacks same-colony recipient");
            break;
        case FactKind::RecruitmentCue: {
            ensure(s->ecological->recruitment && scout_deliveries.contains(e.actor), "signal without scout delivery");
            const auto& delivery = scout_deliveries.at(e.actor);
            const bool shared_crop=delivery.kind==FactKind::NutritionTransferred;
            ensure(e.payload == delivery.id.value && e.source == delivery.source && e.time == delivery.time &&
                   e.position == delivery.position && recruits_from_delivery(*s,delivery.transferred,shared_crop),
                   "invalid signal provenance");
            if (foraging_supply(*s)) {
                const auto previous=s->recruitment_signals.find(e.actor);
                ensure(scout_collections.contains(e.actor) &&
                       (previous==s->recruitment_signals.end() || previous->second.time<scout_collections.at(e.actor)) &&
                       (!shared_crop || e.position.y<navigation_height(*s)), "signal lacks a new paid collection");
            }
            s->recruitment_signals[e.actor] = {e.id, e.time, e.position};
            break;
        }
        case FactKind::RecruitmentObserved: case FactKind::RecruitmentActivated: {
            const EntityId scout{e.payload};
            const auto cue=s->recruitment_signals.find(scout);
            ensure(s->ecological->recruitment && cue!=s->recruitment_signals.end() &&
                   cue->second.fact.value==e.random_value && stages[e.actor]==LifeStage::Adult &&
                   s->ants.get(s->ants.index.at(e.actor)).caste==Caste::Worker &&
                   stages[scout]==LifeStage::Adult && s->ants.get(s->ants.index.at(scout)).colony==e.colony &&
                   e.time.milliseconds-cue->second.time.milliseconds<s->ecological->cue_lifetime.milliseconds &&
                   e.position==positions[e.actor] && within_recruitment_range(*s,e.position,cue->second.position) &&
                   (s->ecological->founding_habitat || within_contact(e.position,positions[scout],s->config)) &&
                   scout!=e.actor && (reachable_refill(*s) || !collected_workers.contains(e.actor)) &&
                   programs[e.actor]!=IndividualBehavior::Forage, "invalid local recruitment observation");
            if (e.kind==FactKind::RecruitmentObserved) cue_observations[e.actor]=e;
            else {
                const auto prior=cue_observations.find(e.actor);
                ensure(prior!=cue_observations.end() && prior->second.id.value+1==e.id.value &&
                       prior->second.source==e.source && prior->second.random_value==e.random_value &&
                       s->ecological->cue_response_ppm && cue_activations.emplace(e.actor,e.source).second,
                       "activation lacks its observed local cue");
            }
            break;
        }
        case FactKind::ActivityChanged:
            ensure(timed_activity(*s) && s->physiology.contains(e.actor) &&
                   stages[e.actor]==LifeStage::Adult && positions[e.actor]==e.position, "invalid activity boundary");
            break;
        case FactKind::FoundressWaterIngested:
        case FactKind::WorkerWaterIngested:
            ensure(seeded_food.contains(e.resource) && s->founding && stages[e.actor]==LifeStage::Adult &&
                   (e.kind==FactKind::WorkerWaterIngested ? sustained_supply(*s) && local_founding_provisioning(*s,e.actor) :
                    s->founding->founder==e.actor),"water draw has no world source or eligible drinker");
            transferred[e.resource]=sum(transferred[e.resource],e.transferred);
            break;
        case FactKind::FoodCollected:
            ensure(seeded_ants.contains(e.actor) && seeded_food.contains(e.resource) && stages[e.actor] == LifeStage::Adult &&
                e.transferred.total_ug() > 0 && (e.outcome == Outcome::Success || e.outcome == Outcome::Partial), "invalid collection fact");
            cargo[e.actor] = sum(cargo[e.actor], e.transferred); transferred[e.resource] = sum(transferred[e.resource], e.transferred);
            if (s->ecological && s->ecological->recruitment) collected_workers.insert(e.actor);
            if (foraging_supply(*s)) scout_collections[e.actor]=e.time;
            break;
        case FactKind::StageChanged:
            ensure(seeded_ants.contains(e.actor) && e.stage != LifeStage::Dead &&
                static_cast<unsigned>(e.stage) == static_cast<unsigned>(stages[e.actor])+1, "invalid stage fact");
            stages[e.actor] = e.stage; break;
        case FactKind::AntDied:
            ensure(seeded_ants.contains(e.actor) && stages[e.actor] != LifeStage::Dead && e.stage == LifeStage::Dead, "duplicate or invalid death");
            stages[e.actor] = LifeStage::Dead; break;
        case FactKind::ActionRejected:
            ensure(seeded_ants.contains(e.actor) && e.outcome > Outcome::Partial && e.transferred == FoodMass{}, "invalid rejected action fact"); break;
        case FactKind::FoodDelivered:
            ensure(seeded_ants.contains(e.actor) && stages[e.actor] == LifeStage::Adult && e.transferred.total_ug() &&
                (!wall_handoff(*s) || !e.payload || e.payload==wall_delivery_payload) &&
                ((anatomical_handoff(*s) && e.payload==wall_delivery_payload) ||
                 within_contact(e.position,s->colonies.rows[s->colonies.index.at(e.colony)].nest_position,s->config)),
                "invalid physical delivery fact");
            cargo[e.actor] = subtract(cargo[e.actor], e.transferred); delivered[e.colony] = sum(delivered[e.colony], e.transferred);
            if (s->ecological && s->ecological->recruitment) scout_deliveries[e.actor]=e;
            break;
        case FactKind::Rested:
            ensure(seeded_ants.contains(e.actor) && stages[e.actor] == LifeStage::Adult, "invalid rest fact"); break;
        case FactKind::CargoIngested:
            cargo[e.actor] = subtract(cargo[e.actor], e.transferred); break;
        case FactKind::NestIngested: case FactKind::FoundressNestMeal:
            ensure(mouth_access(*s) ? e.position==positions.at(e.actor) :
                   within_contact(e.position,s->colonies.rows[s->colonies.index.at(e.colony)].nest_position,s->config),
                "nest ingestion has no physical contact");
            delivered[e.colony] = subtract(delivered[e.colony], e.transferred); break;
        case FactKind::ProteinRecycled:
            ensure(within_contact(e.position,s->colonies.rows[s->colonies.index.at(e.colony)].nest_position,s->config) &&
                e.transferred.protein_ug && e.transferred.total_ug()==e.transferred.protein_ug && e.outcome<=Outcome::Partial,"invalid physical recycling");
            delivered[e.colony]=sum(delivered[e.colony],e.transferred); break;
        case FactKind::LongTermConfigured:
        case FactKind::ReproductionEnabled:
        case FactKind::ReproductionAttempt:
        case FactKind::ResourceCycleConfigured:
        case FactKind::ResourceReleased: ensure(s->long_term!=nullptr,"long-term fact without authority"); break;
        case FactKind::BehaviorChanged:
            if (s->ecological && s->ecological->recruitment) {
                programs[e.actor]=static_cast<IndividualBehavior>(e.payload);
                if (const auto pending=cue_activations.find(e.actor); pending!=cue_activations.end()) {
                    ensure(e.source==pending->second && programs[e.actor]==IndividualBehavior::Forage,
                           "activated worker did not choose its forage program");
                    cue_activations.erase(pending);
                }
            }
            break;
        case FactKind::PhysiologyEnabled:
        case FactKind::PhysiologyUpdated:
        case FactKind::NutritionDecision: break;
        case FactKind::NutritionTransferred:
            if (foraging_supply(*s) && scout_collections.contains(e.actor)) scout_deliveries[e.actor]=e;
            break;
        case FactKind::SocialConfigured: ensure(s->social != nullptr,"social fact without policy"); break;
        case FactKind::AutonomyChanged:
        case FactKind::AutonomyDecision: ensure(s->social && s->autonomy.contains(e.actor),"autonomy fact without enrollment"); break;
        case FactKind::GeometryConfigured:
        case FactKind::SoilExcavated:
        case FactKind::SoilDropped:
        case FactKind::SoilPickedUp:
        case FactKind::SoilFilled:
        case FactKind::ExcavationDecision: ensure(s->geometry != nullptr,"geometry fact without geometry"); break;
        case FactKind::SurfaceConfigured:
        case FactKind::ForagingStarted:
        case FactKind::ForagingDecision:
        case FactKind::TrailMaintenance: ensure(s->surface != nullptr, "surface fact without surface"); break;
        }
        if (nutrition_fact(e.kind)) ensure(e.transferred.total_ug() && e.outcome <= Outcome::Partial, "invalid nutrition transfer fact");
        if (e.kind != FactKind::FoodCollected && e.kind != FactKind::FoodSeeded && e.kind != FactKind::FoodPlaced && e.kind != FactKind::FoodDelivered &&
            !nutrition_fact(e.kind) && e.kind != FactKind::PhysiologyEnabled && e.kind != FactKind::PhysiologyUpdated &&
            e.kind!=FactKind::AntBorn && e.kind!=FactKind::ResourceCycleConfigured && e.kind!=FactKind::ResourceReleased && e.kind!=FactKind::ProteinRecycled && e.kind!=FactKind::BiologicalObservation && !founding_fact(e.kind) && e.kind!=FactKind::FoundressWaterIngested && e.kind!=FactKind::WorkerWaterIngested)
            ensure(e.transferred == FoodMass{}, "unexpected transfer in fact");
        if (e.kind != FactKind::ActionRejected && e.kind != FactKind::FoodCollected && !nutrition_fact(e.kind) && e.kind!=FactKind::ProteinRecycled && e.kind!=FactKind::BiologicalObservation)
            ensure(e.outcome == Outcome::Success || (bounded_brood_space(*s) && e.kind==FactKind::ReproductionAttempt &&
                   !e.payload && (e.outcome==Outcome::Capacity || e.outcome==Outcome::Depleted)), "unexpected fact outcome");
    }
    ensure(seeded_colonies.size() == colonies && seeded_ants.size() == ants && seeded_food.size() == foods &&
        executed_now == m.executed && cue_activations.empty(), "missing seed, activation or execution evidence");
    for (std::size_t i = 0; i < ants; ++i) {
        const auto a = s->ants.get(i);
        ensure(stages[a.id] == a.stage && positions[a.id] == a.position && moves[a.id] == a.position_revision &&
            cargo[a.id] == a.carried_food, "ant row disagrees with committed facts");
    }
    for (const auto& f : s->foods.rows) ensure(sum(f.remaining, transferred[f.id]) == sum(f.initial,s->resource_cycles.contains(f.id)?s->resource_cycles.at(f.id).released:FoodMass{}), "source disagrees with transfer facts");
    for (const auto& c : s->colonies.rows) ensure(delivered[c.id] == c.nest_food, "nest inventory disagrees with delivery facts");
    validate_surface_evidence(*s);
    std::set<EventId> spatial_waits;
    validate_geometry_evidence(*s,limits,spatial_waits);
    validate_physiology_evidence(*s,limits,spatial_waits);
    validate_autonomy_evidence(*s,pilot_worker);
    validate_long_term_evidence(*s);
    validate_care_evidence(*s);
    rebuild_nutrition_budget(*s);
    ensure(m.next_event == facts+1 && r.cursor == r.bytes.size(), "invalid event allocator or trailing checkpoint bytes");
    return s;
}
std::vector<std::uint8_t> WorldRuntime::checkpoint() const {
    if (first_history_cursor()) throw std::logic_error("Full history is unavailable after loading a compact snapshot");
    return encode(*state_,limits_.checkpoint_bytes);
}
std::vector<std::uint8_t> WorldRuntime::checkpoint_frame() const { return encode(*state_,limits_.checkpoint_bytes,true); }
std::vector<std::uint8_t> WorldRuntime::resume_snapshot(std::size_t retained_facts) const {
    if (!retained_facts || retained_facts>maximum_resume_facts)
        throw std::invalid_argument("invalid continuation fact limit");
    return encode(*state_,limits_.checkpoint_bytes,false,retained_facts);
}
std::size_t WorldRuntime::first_history_cursor() const noexcept { return state_->journal.first_cursor(); }

WorldSnapshot WorldRuntime::snapshot() const {
    auto result=summary();
    result.state_hash=fnv_offset;
    const auto cold=state_->journal.has_prefix();
    if (!cold && limits_.checkpoint_bytes<8) throw std::length_error("checkpoint byte host budget exceeded");
    Writer w(cold?std::numeric_limits<std::size_t>::max():limits_.checkpoint_bytes-8,&result.state_hash);
    const bool pruned=first_history_cursor()!=0;
    write_checkpoint(w,*state_,pruned);
    result.trace_hash=state_->founding || pruned ? state_->m.founding_trace : trace_hash(state_->journal);
    return result;
}
std::size_t WorldRuntime::resident_history_bytes() const {
    return state_->journal.resident_bytes();
}
void WorldRuntime::restore(std::span<const std::uint8_t> bytes) {
    auto restored = decode(bytes, limits_); state_.swap(restored);
}
void WorldRuntime::restore_snapshot(std::span<const std::uint8_t> bytes) {
    auto restored=decode(bytes,limits_,{},true);
    state_.swap(restored);
}
void WorldRuntime::restore_frame(std::span<const std::uint8_t> bytes,std::shared_ptr<const EventPrefix> prefix) {
    auto restored=decode(bytes,limits_,std::move(prefix));
    state_.swap(restored);
}
} // namespace antworld
