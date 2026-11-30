#pragma once

#include "motion_numeric.hpp"
#include "antworld/core/ecological_closure.hpp"
#include "antworld/core/entities.hpp"
#include <algorithm>
#include <stdexcept>

namespace antworld::detail {
inline void validate_ecological_closure(const EcologicalClosureConfig& c, const WorldConfig& world) {
    if (!world.continuous_spatial_motion || !std::isfinite(c.unloaded_m_per_s) ||
        !std::isfinite(c.loaded_m_per_s) || c.loaded_m_per_s < 0.0001 ||
        c.loaded_m_per_s > c.unloaded_m_per_s || c.unloaded_m_per_s > world.max_speed_m_per_s ||
        c.soil_handling.milliseconds < 1 || c.soil_handling.milliseconds > 86400000 ||
        c.cue_lifetime.milliseconds < 1 || c.cue_lifetime.milliseconds > 86400000 ||
        !c.cue_minimum_carbs_ug || c.cue_minimum_carbs_ug > 1000000000 || c.water_sip_ug > 1000000000 ||
        c.cue_response_ppm > 1000000 || c.first_ration_ppm > 1000000 ||
        (c.suppress_foundress_hatch_cue && !c.portable_field) ||
        (c.brood_space && !c.portable_field) || (c.portable_care_motion && !c.brood_space))
        throw std::invalid_argument("invalid ecological closure ENGINEERING_FIXTURE");
    if (c.local_nest_activity && (!c.portable_care_motion || c.suppress_foundress_hatch_cue || !c.activity_cost || !c.floor_space))
        throw std::invalid_argument("local nest activity requires the portable active MicroWorld profile");
    if (c.nest_dynamics && (!c.local_nest_activity || !c.distance_clock ||
        c.nest_dynamics->excavation > NestScoring::SpatialDemand ||
        (!c.nest_dynamics->worker_motor && c.nest_dynamics->excavation == NestScoring::Original)))
        throw std::invalid_argument("nest dynamics requires the physical R0 treatment and an explicit mechanism");
    if (c.local_traffic && (!c.nest_dynamics || !c.nest_dynamics->worker_motor))
        throw std::invalid_argument("local traffic requires the worker motor");
    if ((c.yield_to_loaded || c.local_pantry_checks) && !c.local_traffic)
        throw std::invalid_argument("nursery work and traffic policy requires local traffic");
    if (const auto& habitat=c.founding_habitat; habitat) {
        const auto& p=habitat->brood_site;
        if (!c.local_pantry_checks || !c.recruitment || !c.worker_activity_timing ||
            (habitat->sealed_chamber && !habitat->alternate_berth) ||
            (habitat->anatomical && !habitat->sealed_chamber) ||
            (habitat->mouth_access && !habitat->anatomical) || (habitat->adult_offers && !habitat->mouth_access) ||
            (habitat->wall_handoff && !habitat->adult_offers) ||
            (habitat->anatomical_handoff && !habitat->wall_handoff) ||
            (habitat->familiar_return && !habitat->anatomical_handoff) ||
            (habitat->variable_conditions && (!habitat->anatomical_handoff || habitat->familiar_return)) ||
            (habitat->nutrition > FoundingNutrition::ContinuousMeal &&
             (habitat->nutrition < FoundingNutrition::MouthDetour || habitat->nutrition > FoundingNutrition::BlockedDepartureDrink)) ||
            (habitat->nutrition != FoundingNutrition::Original && !habitat->variable_conditions) ||
            !habitat->pantry_buffer_ug || habitat->pantry_buffer_ug>1'000'000'000 ||
            !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
            p.x<world.min_m.x || p.y<world.min_m.y || p.z<world.min_m.z ||
            p.x>world.max_m.x || p.y>world.max_m.y || p.z>world.max_m.z)
            throw std::invalid_argument("invalid founding habitat or local buffer");
    }
    if (const auto& timing = c.worker_activity_timing;
        timing && (!c.portable_care_motion || c.suppress_foundress_hatch_cue ||
                   timing->check_interval.milliseconds < 60000 ||
                   timing->minimum_program_time < timing->check_interval ||
                   timing->minimum_program_time.milliseconds > 6 * 3600000))
        throw std::invalid_argument("invalid MicroWorld worker review timing ENGINEERING_FIXTURE");
}
inline PositionM familiar_brood_site(const auto& s, const Colony& colony) {
    return s.ecological && s.ecological->founding_habitat ? s.ecological->founding_habitat->brood_site : colony.nest_position;
}
inline bool local_nest_activity(const auto& s) {
    return s.ecological && s.ecological->local_nest_activity;
}
inline bool worker_motor(const auto& s) {
    return s.ecological && s.ecological->nest_dynamics && s.ecological->nest_dynamics->worker_motor;
}
inline bool local_traffic(const auto& s) {
    return s.ecological && s.ecological->local_traffic;
}
inline bool yield_to_loaded(const auto& s) {
    return s.ecological && s.ecological->yield_to_loaded;
}
inline NestScoring nest_scoring(const auto& s) {
    return s.ecological && s.ecological->nest_dynamics ? s.ecological->nest_dynamics->excavation : NestScoring::Original;
}
inline const WorkerActivityTiming* worker_timing(const auto& s, Caste caste) {
    return caste == Caste::Worker && s.ecological && s.ecological->worker_activity_timing
        ? &*s.ecological->worker_activity_timing : nullptr;
}
inline SimTime segment_duration(const EcologicalClosureConfig& c, PositionM from, PositionM to, bool loaded) {
    const auto speed = loaded ? c.loaded_m_per_s : c.unloaded_m_per_s;
    const auto milliseconds = std::ceil(distance(from, to) * 1000 / speed);
    if (!std::isfinite(milliseconds) || milliseconds >= static_cast<double>(INT64_MAX))
        throw std::overflow_error("physical travel exceeds the simulation clock");
    return {std::max<std::int64_t>(1, static_cast<std::int64_t>(milliseconds))};
}
inline bool timed_activity(const auto& s) { return s.ecological && s.ecological->activity_cost; }
inline bool bounded_brood_space(const auto& s) { return s.ecological && s.ecological->brood_space; }
inline bool sealed_chamber(const auto& s) {
    return s.ecological && s.ecological->founding_habitat && s.ecological->founding_habitat->sealed_chamber;
}
inline bool anatomical_nest(const auto& s) {
    return sealed_chamber(s) && s.ecological->founding_habitat->anatomical;
}
inline bool mouth_access(const auto& s) {
    return anatomical_nest(s) && s.ecological->founding_habitat->mouth_access;
}
inline bool adult_offers(const auto& s) {
    return mouth_access(s) && s.ecological->founding_habitat->adult_offers;
}
inline bool wall_handoff(const auto& s) {
    return adult_offers(s) && s.ecological->founding_habitat->wall_handoff;
}
inline bool anatomical_handoff(const auto& s) {
    return wall_handoff(s) && s.ecological->founding_habitat->anatomical_handoff;
}
inline bool familiar_return(const auto& s) {
    return anatomical_handoff(s) && s.ecological->founding_habitat->familiar_return;
}
inline bool variable_conditions(const auto& s) {
    return s.ecological && s.ecological->founding_habitat &&
           s.ecological->founding_habitat->variable_conditions.has_value();
}
inline FoundingNutrition founding_nutrition(const auto& s) {
    return s.ecological && s.ecological->founding_habitat ? s.ecological->founding_habitat->nutrition : FoundingNutrition::Original;
}
inline bool local_founding_feeding(const auto& s) { return founding_nutrition(s) != FoundingNutrition::Original; }
inline bool protected_founding(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ProtectedFounding; }
inline bool local_excavation(const auto& s) { return founding_nutrition(s)==FoundingNutrition::LocalExcavation; }
inline bool provision_callow_water(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CallowHydration; }
inline bool sustained_supply(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SustainedSupply; }
inline bool social_crop(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SocialCrop; }
inline bool crop_exchange(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CropExchange; }
inline bool chamber_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberReturn; }
inline bool departure_review(const auto& s) {
    const auto mode=founding_nutrition(s);
    return mode==FoundingNutrition::LocalDeparture || mode>=FoundingNutrition::FirstMeal;
}
inline bool local_entrance_work(const auto& s) { return local_excavation(s) || departure_review(s); }
inline bool local_crop_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LocalCropReturn; }
inline bool worked_exit(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WorkedExit; }
inline bool sustained_contact(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SustainedContact; }
inline bool yielding_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::YieldingReturn; }
inline bool chamber_handoff(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberHandoff; }
inline bool body_orientation_enabled(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BodyOrientation; }
inline bool local_solicitation(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LocalSolicitation; }
inline bool source_refill(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SourceRefill; }
inline bool founder_appetite(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::FounderAppetite; }
inline bool tracks_trip_load(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::TripLoad; }
inline bool confirmed_meal_routes(const auto& s) {
    return founding_nutrition(s)>=FoundingNutrition::ConfirmedMealRoute && founding_nutrition(s)<=FoundingNutrition::FeedingStance;
}
inline bool founder_wick_route(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::FounderWickRoute; }
inline bool floor_work_detour(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WorkFaceDetour; }
inline bool familiar_site_detour(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::FamiliarSiteDetour; }
inline bool local_stimulus(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LocalStimulus; }
inline bool stimulus_meal_priority(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::StimulusMealPriority; }
inline bool stimulus_refill_intent(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::StimulusRefillIntent; }
inline bool stimulus_mouth_visibility(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::StimulusMouthVisibility; }
inline bool stimulus_final_leg(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::StimulusFinalLeg; }
inline bool bounded_meal_route(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BoundedMealRoute; }
inline bool local_needs(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LocalNeeds; }
inline bool joint_meal_route(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::JointMealRoute; }
inline bool continue_contact_meal(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ContinuousMeal; }
inline bool mouth_detour(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MouthDetour; }
inline bool wick_detour(const auto& s) { return founding_nutrition(s)==FoundingNutrition::WickDetour; }
inline bool wick_clearance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickClearance; }
inline bool berth_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BerthYield; }
inline bool founder_sugar_demand(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::FounderSugarDemand; }
inline bool mouth_clearance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MouthClearance; }
inline bool remembered_refill(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RememberedRefill; }
inline bool blocked_feeder_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BlockedFeederReturn; }
inline bool demand_refill(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::DemandRefill; }
inline bool chamber_contact_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberContactReturn; }
inline bool responsive_foraging(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ResponsiveForaging; }
inline bool rate_limited_uptake(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RateLimitedUptake; }
inline bool reachable_refill(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ReachableRefill; }
inline bool foraging_supply(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ForagingSupply; }
inline bool foraging_access(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ForagingAccess; }
inline bool founder_flank(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ForagingFlank; }
inline bool chamber_floor_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberFloorReturn; }
inline bool refill_handoff(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RefillHandoff; }
inline bool surface_traffic(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SurfaceTraffic; }
inline bool chamber_arrival(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberArrival; }
inline bool liquid_berth_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LiquidBerthYield; }
inline bool refill_wall_departure(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RefillWallDeparture; }
inline bool wick_intake_priority(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickIntakePriority; }
inline bool floor_berth_delivery(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::FloorBerthDelivery; }
inline bool stable_chamber_floor(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::StableChamberFloor; }
inline bool complete_oral_offer(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CompleteOralOffer; }
inline bool sensed_wick_demand(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SensedWickDemand; }
inline bool blocked_surface_retreat(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BlockedSurfaceRetreat; }
inline bool return_lane_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ReturnLaneYield; }
inline bool wick_lane_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickLaneYield; }
inline bool wick_facing_recovery(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickFacingRecovery; }
inline bool connector_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ConnectorYield; }
inline bool connector_backoff(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ConnectorBackoff; }
inline bool cross_level_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CrossLevelYield; }
inline bool return_approach(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ReturnApproach; }
inline bool wick_passage(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickPassage; }
inline bool chamber_traffic(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberTraffic; }
inline bool mouth_passage(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MouthPassage; }
inline bool refill_continuation(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RefillContinuation; }
inline bool idle_excavation_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::IdleExcavationYield; }
inline bool opposed_connector_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::OpposedConnectorYield; }
inline bool depot_alignment(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::DepotAlignment; }
inline bool checked_worker_wick_route(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CheckedWorkerWickRoute; }
inline bool multi_leg_refill(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MultiLegRefill; }
inline bool checked_refill_launch(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CheckedRefillLaunch; }
inline bool cross_level_oral_contact(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CrossLevelOralContact; }
inline bool connector_lip_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ConnectorLipYield; }
inline bool surface_conflict_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SurfaceConflictYield; }
inline bool supported_return_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SupportedReturnYield; }
inline bool checked_surface_food(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CheckedSurfaceFood; }
inline bool inbound_backtrack(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::InboundBacktrack; }
inline bool horizontal_lip_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::HorizontalLipYield; }
inline bool loaded_entrance_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LoadedEntranceYield; }
inline bool entrance_queue_clearance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::EntranceQueueClearance; }
inline bool wick_approach_prefix(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WickApproachPrefix; }
inline bool paid_return_yield(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::PaidReturnYield; }
inline bool blocked_departure_drink(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::BlockedDepartureDrink; }
inline bool surface_food_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::SurfaceFoodReturn; }
inline bool contact_pickup_stance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ContactPickupStance; }
inline bool loaded_pickup_stance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::LoadedPickupStance; }
inline bool cross_level_sugar(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CrossLevelSugar; }
inline bool payable_blocked_return(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::PayableBlockedReturn; }
inline bool checked_refill_climb(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CheckedRefillClimb; }
inline bool chamber_return_clearance(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ChamberReturnClearance; }
inline bool checked_adult_offers(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::CheckedAdultOffers; }
inline constexpr std::uint8_t max_meal_route_legs=64, joint_meal_legs=8, mouth_detour_legs=16;
inline bool refill_crop_room(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::RepeatCollection; }
inline bool work_face_search(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::WorkFaceSearch; }
inline bool responsive_meal(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::ResponsiveMeal; }
inline bool meal_rendezvous(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MealRendezvous; }
inline bool mouth_range(const auto& s) { return founding_nutrition(s)>=FoundingNutrition::MouthRange; }

inline constexpr std::uint64_t completed_return_wake=1, carbohydrate_delivery_wake=2, solicited_meal_wake=3;
inline constexpr std::uint64_t local_stimulus_wake=4;
inline constexpr std::uint64_t hunger_wake=5, thirst_wake=6, brood_need_wake=7, mouth_contact_wake=8, meal_request_wake=9;
inline constexpr std::uint64_t recruitment_wake=10;
inline constexpr std::uint64_t refill_arrival_wake=11;
inline bool recruits_from_delivery(const auto& s, FoodMass load,bool shared_crop=false) {
    if (shared_crop) return foraging_supply(s) && (load.carbs_ug || load.water_ug);
    const auto reward=responsive_foraging(s) ? std::max(load.carbs_ug,load.protein_ug) : load.carbs_ug;
    return reward>=s.ecological->cue_minimum_carbs_ug;
}
inline bool within_recruitment_range(const auto& s,PositionM listener,PositionM site) {
    return foraging_supply(s) ? within_distance(listener,site,s.care_profile->perception_radius_m,true) :
        within_contact(listener,site,s.config);
}
inline constexpr std::uint64_t hunger_input=1, thirst_input=2, brood_input=4;
inline bool local_brood_budget(const auto& s) {
    return founding_nutrition(s)==FoundingNutrition::BroodBudget || sustained_supply(s);
}
inline bool sealed_seed_shape(const auto& geometry, bool bands) {
    const auto& rooms=geometry.voids;
    if (rooms.empty() || rooms.size()>(bands?64u:1u)) return false;
    const auto& bed=geometry.config.initial_solid;
    for (std::size_t i=0;i<rooms.size();++i) {
        const auto& room=rooms[i];
        if (room.min.x<=bed.min.x || room.max.x>=bed.max.x ||
            room.min.y<=bed.min.y || room.max.y>=bed.max.y ||
            room.min.z<=bed.min.z || room.max.z>=bed.max.z) return false;
        if (i) {
            const auto& prior=rooms[i-1];
            if (room.min.z!=prior.max.z || room.min.y!=prior.min.y || room.max.y!=prior.max.y ||
                std::max(room.min.x,prior.min.x)>=std::min(room.max.x,prior.max.x)) return false;
        }
    }
    return true;
}
inline double brood_handling_reach(const auto& s) {
    // ENGINEERING_FIXTURE. The legacy contact radius remains available for
    // social encounters and familiar nursery membership.
    return sealed_chamber(s) ? std::min(s.config.contact_distance_m,.00125) : s.config.contact_distance_m;
}
inline bool hatch_cue_enabled(const auto& s) {
    return s.founding && s.founding->profile.early_access && s.founding->profile.early_access->local_hatch_cue &&
           (!s.ecological || !s.ecological->suppress_foundress_hatch_cue);
}
inline bool sip_source(const auto& s, PositionM position, FoodMass mass) {
    return s.ecological && s.ecological->water_sip_ug && s.surface &&
           position.y < s.surface->config.origin_m.y && mass.water_ug &&
           mass.total_ug() == mass.water_ug;
}
} // namespace antworld::detail
