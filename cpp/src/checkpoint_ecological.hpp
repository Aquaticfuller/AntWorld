#pragma once

#include "checkpoint_codec.hpp"
#include "ecological_internal.hpp"

namespace antworld::detail {
inline constexpr auto ecological_magic = UINT64_C(0x4d54504b435741); // AWCKPTM
inline constexpr unsigned ecological_schema = 22, ecological_physics = 24;
inline constexpr unsigned portable_ecological_physics = 25;
inline constexpr unsigned suppressed_hatch_physics = 26;
inline constexpr unsigned micro_world_schema = 23, micro_world_physics = 27;
inline constexpr unsigned micro_world_no_hatch_physics = 28;
inline constexpr unsigned portable_micro_world_physics = 29;
inline constexpr unsigned portable_micro_world_no_hatch_physics = 30;
inline constexpr unsigned worker_timing_schema = 24, worker_timing_physics = 31;
inline constexpr unsigned nest_activity_schema = 25, nest_activity_physics = 32;
inline constexpr unsigned nest_dynamics_schema = 26, nest_dynamics_physics = 33;
inline constexpr unsigned local_traffic_schema = 27, local_traffic_physics = 34;
inline constexpr unsigned carrier_yield_schema = 28, carrier_yield_physics = 35;
inline constexpr unsigned founding_habitat_schema = 29, founding_habitat_physics = 36;
inline constexpr unsigned reachable_berth_schema = 30, reachable_berth_physics = 37;
inline constexpr unsigned sealed_chamber_schema = 31, sealed_chamber_physics = 38;
inline constexpr unsigned anatomical_schema = 32, anatomical_physics = 39;
inline constexpr unsigned mouth_access_schema = 33, mouth_access_physics = 40;
inline constexpr unsigned adult_offer_schema = 34, adult_offer_physics = 41;
inline constexpr unsigned wall_handoff_schema = 35, wall_handoff_physics = 42;
inline constexpr unsigned anatomical_handoff_schema = 36, anatomical_handoff_physics = 43;
inline constexpr unsigned familiar_return_schema = 37, familiar_return_physics = 44;
inline constexpr unsigned variable_nest_schema = 38, variable_nest_physics = 45;
inline constexpr unsigned provisioned_nest_schema = 39, provisioned_nest_physics = 46;
inline constexpr unsigned sustained_nest_schema = 40, sustained_nest_physics = 47;

inline constexpr unsigned protected_nest_schema = 41, protected_nest_physics = 48;
inline constexpr unsigned local_excavation_schema = 42, local_excavation_physics = 49;
inline constexpr unsigned callow_hydration_schema = 43, callow_hydration_physics = 50;
inline constexpr unsigned departure_schema = 50, departure_physics = 57;
inline constexpr unsigned rendezvous_schema = 51, rendezvous_physics = 58;
inline constexpr unsigned stimulus_schema = 75, stimulus_physics = 82;
inline constexpr unsigned stimulus_priority_schema = 76, stimulus_priority_physics = 83;
inline constexpr unsigned stimulus_intent_schema = 77, stimulus_intent_physics = 84;
inline constexpr unsigned stimulus_mouth_schema = 78, stimulus_mouth_physics = 85;
inline constexpr unsigned stimulus_final_leg_schema = 79, stimulus_final_leg_physics = 86;
inline constexpr unsigned meal_route_schema = 80, meal_route_physics = 87;
inline constexpr unsigned local_needs_schema = 81, local_needs_physics = 88;
inline constexpr unsigned joint_meal_schema = 82, joint_meal_physics = 89;
inline constexpr unsigned continuous_meal_schema = 83, continuous_meal_physics = 90;
inline constexpr unsigned mouth_detour_schema = 85, mouth_detour_physics = 92;
inline constexpr unsigned detour_fallback_schema = 86, detour_fallback_physics = 93;
inline constexpr unsigned wick_detour_schema = 87, wick_detour_physics = 94;
inline constexpr unsigned wick_clearance_schema = 88, wick_clearance_physics = 95;
inline constexpr unsigned berth_yield_schema = 89, berth_yield_physics = 96;
inline constexpr unsigned founder_sugar_schema = 90, founder_sugar_physics = 97;
inline constexpr unsigned mouth_clearance_schema = 91, mouth_clearance_physics = 98;
inline constexpr unsigned remembered_refill_schema = 92, remembered_refill_physics = 99;
inline constexpr unsigned blocked_feeder_schema = 93, blocked_feeder_physics = 100;
inline constexpr unsigned demand_refill_schema = 94, demand_refill_physics = 101;
inline constexpr unsigned chamber_contact_schema = 95, chamber_contact_physics = 102;
inline constexpr unsigned responsive_foraging_schema = 96, responsive_foraging_physics = 103;
inline constexpr unsigned rate_limited_uptake_schema = 97, rate_limited_uptake_physics = 104;
inline constexpr unsigned reachable_refill_schema = 98, reachable_refill_physics = 105;
inline constexpr unsigned foraging_supply_schema = 99, foraging_supply_physics = 106;
inline constexpr unsigned foraging_access_schema = 100, foraging_access_physics = 107;
inline constexpr unsigned foraging_flank_schema = 101, foraging_flank_physics = 108;
inline constexpr unsigned chamber_floor_schema = 102, chamber_floor_physics = 109;
inline constexpr unsigned refill_handoff_schema = 103, refill_handoff_physics = 110;
inline constexpr unsigned surface_traffic_schema = 104, surface_traffic_physics = 111;
inline constexpr unsigned chamber_arrival_schema = 105, chamber_arrival_physics = 112;
inline constexpr unsigned blocked_departure_drink_schema = 150, blocked_departure_drink_physics = 157;
inline constexpr unsigned paid_return_yield_schema = 149, paid_return_yield_physics = 156;
inline constexpr unsigned wick_approach_prefix_schema = 148, wick_approach_prefix_physics = 155;
inline constexpr unsigned surface_food_return_schema = 147, surface_food_return_physics = 154;
inline constexpr unsigned contact_pickup_stance_schema = 146, contact_pickup_stance_physics = 153;
inline constexpr unsigned loaded_pickup_stance_schema = 145, loaded_pickup_stance_physics = 152;
inline constexpr unsigned cross_level_sugar_schema = 144, cross_level_sugar_physics = 151;
inline constexpr unsigned entrance_queue_clearance_schema = 143, entrance_queue_clearance_physics = 150;
inline constexpr unsigned loaded_entrance_yield_schema = 142, loaded_entrance_yield_physics = 149;
inline constexpr unsigned horizontal_lip_yield_schema = 141, horizontal_lip_yield_physics = 148;
inline constexpr unsigned inbound_backtrack_schema = 140, inbound_backtrack_physics = 147;
inline constexpr unsigned checked_surface_food_schema = 139, checked_surface_food_physics = 146;
inline constexpr unsigned payable_blocked_return_schema = 138, payable_blocked_return_physics = 145;
inline constexpr unsigned checked_refill_climb_schema = 137, checked_refill_climb_physics = 144;
inline constexpr unsigned chamber_return_clearance_schema = 136, chamber_return_clearance_physics = 143;
inline constexpr unsigned checked_adult_offers_schema = 135, checked_adult_offers_physics = 142;
inline constexpr unsigned supported_return_yield_schema = 134, supported_return_yield_physics = 141;
inline constexpr unsigned surface_conflict_yield_schema = 133, surface_conflict_yield_physics = 140;
inline constexpr unsigned connector_lip_yield_schema = 132, connector_lip_yield_physics = 139;
inline constexpr unsigned cross_level_oral_schema = 131, cross_level_oral_physics = 138;
inline constexpr unsigned checked_refill_launch_schema = 130, checked_refill_launch_physics = 137;
inline constexpr unsigned multi_leg_refill_schema = 129, multi_leg_refill_physics = 136;
inline constexpr unsigned checked_worker_wick_schema = 128, checked_worker_wick_physics = 135;
inline constexpr unsigned depot_alignment_schema = 127, depot_alignment_physics = 134;
inline constexpr unsigned opposed_connector_yield_schema = 126, opposed_connector_yield_physics = 133;
inline constexpr unsigned idle_excavation_yield_schema = 125, idle_excavation_yield_physics = 132;
inline constexpr unsigned refill_continuation_schema = 124, refill_continuation_physics = 131;
inline constexpr unsigned mouth_passage_schema = 123, mouth_passage_physics = 130;
inline constexpr unsigned chamber_traffic_schema = 122, chamber_traffic_physics = 129;
inline constexpr unsigned wick_passage_schema = 121, wick_passage_physics = 128;
inline constexpr unsigned return_approach_schema = 120, return_approach_physics = 127;
inline constexpr unsigned cross_level_yield_schema = 119, cross_level_yield_physics = 126;
inline constexpr unsigned connector_backoff_schema = 118, connector_backoff_physics = 125;
inline constexpr unsigned connector_yield_schema = 117, connector_yield_physics = 124;
inline constexpr unsigned wick_facing_schema = 116, wick_facing_physics = 123;
inline constexpr unsigned wick_lane_schema = 115, wick_lane_physics = 122;
inline constexpr unsigned return_lane_schema = 114, return_lane_physics = 121;
inline constexpr unsigned blocked_retreat_schema = 113, blocked_retreat_physics = 120;
inline constexpr unsigned sensed_wick_schema = 112, sensed_wick_physics = 119;
inline constexpr unsigned oral_offer_schema = 111, oral_offer_physics = 118;
inline constexpr unsigned stable_floor_schema = 110, stable_floor_physics = 117;
inline constexpr unsigned floor_berth_schema = 109, floor_berth_physics = 116;
inline constexpr unsigned wick_intake_schema = 108, wick_intake_physics = 115;
inline constexpr unsigned refill_wall_schema = 107, refill_wall_physics = 114;
inline constexpr unsigned liquid_berth_schema = 106, liquid_berth_physics = 113;
inline constexpr unsigned nursery_arrival_schema = 74, nursery_arrival_physics = 81;
inline constexpr unsigned familiar_site_detour_schema = 73, familiar_site_detour_physics = 80;
inline constexpr unsigned work_face_detour_schema = 72, work_face_detour_physics = 79;
inline constexpr unsigned repeat_collection_schema = 71, repeat_collection_physics = 78;
inline constexpr unsigned founder_wick_schema = 70, founder_wick_physics = 77;
inline constexpr unsigned feeding_stance_schema = 69, feeding_stance_physics = 76;
inline constexpr unsigned stationary_body_schema = 68, stationary_body_physics = 75;
inline constexpr unsigned confirmed_meal_route_schema = 67, confirmed_meal_route_physics = 74;
inline constexpr unsigned exit_attachment_schema = 66, exit_attachment_physics = 73;
inline constexpr unsigned founder_route_schema = 65, founder_route_physics = 72;
inline constexpr unsigned trip_load_schema = 64, trip_load_physics = 71;
inline constexpr unsigned appetite_schema = 63, appetite_physics = 70;
inline constexpr unsigned source_refill_schema = 62, source_refill_physics = 69;
inline constexpr unsigned solicitation_schema = 61, solicitation_physics = 68;
inline constexpr unsigned body_orientation_schema = 60, body_orientation_physics = 67;
inline constexpr unsigned chamber_handoff_schema = 59, chamber_handoff_physics = 66;
inline constexpr unsigned yielding_return_schema = 58, yielding_return_physics = 65;
inline constexpr unsigned sustained_contact_schema = 57, sustained_contact_physics = 64;
inline constexpr unsigned worked_exit_schema = 56, worked_exit_physics = 63;
inline constexpr unsigned local_crop_schema = 55, local_crop_physics = 62;
inline constexpr unsigned work_face_schema = 54, work_face_physics = 61;
inline constexpr unsigned responsive_meal_schema = 53, responsive_meal_physics = 60;
inline constexpr unsigned first_meal_schema = 52, first_meal_physics = 59;
inline constexpr unsigned checked_offer_schema = 49, checked_offer_physics = 56;
inline constexpr unsigned mouth_range_schema = 48, mouth_range_physics = 55;
inline constexpr unsigned chamber_return_schema = 47, chamber_return_physics = 54;
inline constexpr unsigned crop_exchange_schema = 46, crop_exchange_physics = 53;
inline constexpr unsigned social_crop_schema = 45, social_crop_physics = 52;
inline constexpr unsigned meal_search_schema = 44, meal_search_physics = 51;

inline bool micro_world_version(unsigned version) {
    return version==micro_world_physics || version==micro_world_no_hatch_physics ||
           version==portable_micro_world_physics || version==portable_micro_world_no_hatch_physics;
}

inline unsigned ecological_version(const EcologicalClosureConfig& c) {
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::BlockedDepartureDrink) return blocked_departure_drink_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::PaidReturnYield) return paid_return_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickApproachPrefix) return wick_approach_prefix_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceFoodReturn) return surface_food_return_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ContactPickupStance) return contact_pickup_stance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LoadedPickupStance) return loaded_pickup_stance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelSugar) return cross_level_sugar_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::EntranceQueueClearance) return entrance_queue_clearance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LoadedEntranceYield) return loaded_entrance_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::HorizontalLipYield) return horizontal_lip_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::InboundBacktrack) return inbound_backtrack_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedSurfaceFood) return checked_surface_food_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::PayableBlockedReturn) return payable_blocked_return_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedRefillClimb) return checked_refill_climb_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberReturnClearance) return chamber_return_clearance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedAdultOffers) return checked_adult_offers_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SupportedReturnYield) return supported_return_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceConflictYield) return surface_conflict_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorLipYield) return connector_lip_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelOralContact) return cross_level_oral_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedRefillLaunch) return checked_refill_launch_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::MultiLegRefill) return multi_leg_refill_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedWorkerWickRoute) return checked_worker_wick_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::DepotAlignment) return depot_alignment_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::OpposedConnectorYield) return opposed_connector_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::IdleExcavationYield) return idle_excavation_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillContinuation) return refill_continuation_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::MouthPassage) return mouth_passage_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberTraffic) return chamber_traffic_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickPassage) return wick_passage_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ReturnApproach) return return_approach_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelYield) return cross_level_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorBackoff) return connector_backoff_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorYield) return connector_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickFacingRecovery) return wick_facing_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickLaneYield) return wick_lane_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ReturnLaneYield) return return_lane_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::BlockedSurfaceRetreat) return blocked_retreat_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SensedWickDemand) return sensed_wick_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CompleteOralOffer) return oral_offer_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::StableChamberFloor) return stable_floor_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::FloorBerthDelivery) return floor_berth_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickIntakePriority) return wick_intake_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillWallDeparture) return refill_wall_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LiquidBerthYield) return liquid_berth_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberArrival) return chamber_arrival_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceTraffic) return surface_traffic_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillHandoff) return refill_handoff_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberFloorReturn) return chamber_floor_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingFlank) return foraging_flank_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingAccess) return foraging_access_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingSupply) return foraging_supply_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ReachableRefill) return reachable_refill_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RateLimitedUptake) return rate_limited_uptake_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ResponsiveForaging) return responsive_foraging_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberContactReturn) return chamber_contact_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::DemandRefill) return demand_refill_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BlockedFeederReturn) return blocked_feeder_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RememberedRefill) return remembered_refill_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthClearance) return mouth_clearance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderSugarDemand) return founder_sugar_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BerthYield) return berth_yield_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WickClearance) return wick_clearance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WickDetour) return wick_detour_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthDetourFallback) return detour_fallback_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthDetour) return mouth_detour_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ContinuousMeal) return continuous_meal_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::JointMealRoute) return joint_meal_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalNeeds) return local_needs_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BoundedMealRoute) return meal_route_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusFinalLeg) return stimulus_final_leg_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusMouthVisibility) return stimulus_mouth_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusRefillIntent) return stimulus_intent_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusMealPriority) return stimulus_priority_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalStimulus) return stimulus_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalDeparture) return departure_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MealRendezvous) return rendezvous_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::NurseryArrival) return nursery_arrival_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FamiliarSiteDetour) return familiar_site_detour_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkFaceDetour) return work_face_detour_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RepeatCollection) return repeat_collection_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderWickRoute) return founder_wick_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FeedingStance) return feeding_stance_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StationaryBodyClearance) return stationary_body_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ConfirmedMealRoute) return confirmed_meal_route_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ExitAttachment) return exit_attachment_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderRoute) return founder_route_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::TripLoad) return trip_load_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderAppetite) return appetite_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SourceRefill) return source_refill_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalSolicitation) return solicitation_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BodyOrientation) return body_orientation_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberHandoff) return chamber_handoff_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::YieldingReturn) return yielding_return_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SustainedContact) return sustained_contact_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkedExit) return worked_exit_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalCropReturn) return local_crop_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkFaceSearch) return work_face_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ResponsiveMeal) return responsive_meal_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FirstMeal) return first_meal_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CheckedLarvalOffer) return checked_offer_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthRange) return mouth_range_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberReturn) return chamber_return_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CropExchange) return crop_exchange_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SocialCrop) return social_crop_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MealSearch) return meal_search_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CallowHydration) return callow_hydration_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalExcavation) return local_excavation_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ProtectedFounding) return protected_nest_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SustainedSupply) return sustained_nest_physics;
    if (c.founding_habitat && c.founding_habitat->nutrition != FoundingNutrition::Original) return provisioned_nest_physics;
    if (c.founding_habitat && c.founding_habitat->variable_conditions) return variable_nest_physics;
    if (c.founding_habitat && c.founding_habitat->familiar_return) return familiar_return_physics;
    if (c.founding_habitat && c.founding_habitat->anatomical_handoff) return anatomical_handoff_physics;
    if (c.founding_habitat && c.founding_habitat->wall_handoff) return wall_handoff_physics;
    if (c.founding_habitat && c.founding_habitat->adult_offers) return adult_offer_physics;
    if (c.founding_habitat && c.founding_habitat->mouth_access) return mouth_access_physics;
    if (c.founding_habitat && c.founding_habitat->anatomical) return anatomical_physics;
    if (c.founding_habitat && c.founding_habitat->sealed_chamber) return sealed_chamber_physics;
    if (c.founding_habitat)
        return c.founding_habitat->alternate_berth ? reachable_berth_physics : founding_habitat_physics;
    if (c.yield_to_loaded || c.local_pantry_checks) return carrier_yield_physics;
    if (c.local_traffic) return local_traffic_physics;
    if (c.nest_dynamics) return nest_dynamics_physics;
    if (c.local_nest_activity) return nest_activity_physics;
    if (c.worker_activity_timing) return worker_timing_physics;
    if (c.portable_care_motion)
        return c.suppress_foundress_hatch_cue?portable_micro_world_no_hatch_physics:portable_micro_world_physics;
    if (c.brood_space) return c.suppress_foundress_hatch_cue?micro_world_no_hatch_physics:micro_world_physics;
    if (c.suppress_foundress_hatch_cue) return suppressed_hatch_physics;
    return c.portable_field?portable_ecological_physics:ecological_physics;
}
inline unsigned ecological_schema_version(const EcologicalClosureConfig& c) {
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::BlockedDepartureDrink) return blocked_departure_drink_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::PaidReturnYield) return paid_return_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickApproachPrefix) return wick_approach_prefix_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceFoodReturn) return surface_food_return_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ContactPickupStance) return contact_pickup_stance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LoadedPickupStance) return loaded_pickup_stance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelSugar) return cross_level_sugar_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::EntranceQueueClearance) return entrance_queue_clearance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LoadedEntranceYield) return loaded_entrance_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::HorizontalLipYield) return horizontal_lip_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::InboundBacktrack) return inbound_backtrack_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedSurfaceFood) return checked_surface_food_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::PayableBlockedReturn) return payable_blocked_return_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedRefillClimb) return checked_refill_climb_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberReturnClearance) return chamber_return_clearance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedAdultOffers) return checked_adult_offers_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SupportedReturnYield) return supported_return_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceConflictYield) return surface_conflict_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorLipYield) return connector_lip_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelOralContact) return cross_level_oral_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedRefillLaunch) return checked_refill_launch_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::MultiLegRefill) return multi_leg_refill_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CheckedWorkerWickRoute) return checked_worker_wick_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::DepotAlignment) return depot_alignment_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::OpposedConnectorYield) return opposed_connector_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::IdleExcavationYield) return idle_excavation_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillContinuation) return refill_continuation_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::MouthPassage) return mouth_passage_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberTraffic) return chamber_traffic_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickPassage) return wick_passage_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ReturnApproach) return return_approach_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CrossLevelYield) return cross_level_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorBackoff) return connector_backoff_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ConnectorYield) return connector_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickFacingRecovery) return wick_facing_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickLaneYield) return wick_lane_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ReturnLaneYield) return return_lane_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::BlockedSurfaceRetreat) return blocked_retreat_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SensedWickDemand) return sensed_wick_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::CompleteOralOffer) return oral_offer_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::StableChamberFloor) return stable_floor_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::FloorBerthDelivery) return floor_berth_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::WickIntakePriority) return wick_intake_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillWallDeparture) return refill_wall_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::LiquidBerthYield) return liquid_berth_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberArrival) return chamber_arrival_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::SurfaceTraffic) return surface_traffic_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::RefillHandoff) return refill_handoff_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ChamberFloorReturn) return chamber_floor_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingFlank) return foraging_flank_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingAccess) return foraging_access_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition==FoundingNutrition::ForagingSupply) return foraging_supply_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ReachableRefill) return reachable_refill_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RateLimitedUptake) return rate_limited_uptake_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ResponsiveForaging) return responsive_foraging_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberContactReturn) return chamber_contact_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::DemandRefill) return demand_refill_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BlockedFeederReturn) return blocked_feeder_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RememberedRefill) return remembered_refill_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthClearance) return mouth_clearance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderSugarDemand) return founder_sugar_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BerthYield) return berth_yield_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WickClearance) return wick_clearance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WickDetour) return wick_detour_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthDetourFallback) return detour_fallback_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthDetour) return mouth_detour_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ContinuousMeal) return continuous_meal_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::JointMealRoute) return joint_meal_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalNeeds) return local_needs_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BoundedMealRoute) return meal_route_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusFinalLeg) return stimulus_final_leg_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusMouthVisibility) return stimulus_mouth_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusRefillIntent) return stimulus_intent_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StimulusMealPriority) return stimulus_priority_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalStimulus) return stimulus_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalDeparture) return departure_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MealRendezvous) return rendezvous_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::NurseryArrival) return nursery_arrival_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FamiliarSiteDetour) return familiar_site_detour_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkFaceDetour) return work_face_detour_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::RepeatCollection) return repeat_collection_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderWickRoute) return founder_wick_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FeedingStance) return feeding_stance_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::StationaryBodyClearance) return stationary_body_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ConfirmedMealRoute) return confirmed_meal_route_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ExitAttachment) return exit_attachment_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderRoute) return founder_route_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::TripLoad) return trip_load_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FounderAppetite) return appetite_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SourceRefill) return source_refill_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalSolicitation) return solicitation_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::BodyOrientation) return body_orientation_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberHandoff) return chamber_handoff_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::YieldingReturn) return yielding_return_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SustainedContact) return sustained_contact_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkedExit) return worked_exit_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalCropReturn) return local_crop_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::WorkFaceSearch) return work_face_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ResponsiveMeal) return responsive_meal_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::FirstMeal) return first_meal_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CheckedLarvalOffer) return checked_offer_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MouthRange) return mouth_range_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ChamberReturn) return chamber_return_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CropExchange) return crop_exchange_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SocialCrop) return social_crop_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::MealSearch) return meal_search_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::CallowHydration) return callow_hydration_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::LocalExcavation) return local_excavation_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::ProtectedFounding) return protected_nest_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition == FoundingNutrition::SustainedSupply) return sustained_nest_schema;
    if (c.founding_habitat && c.founding_habitat->nutrition != FoundingNutrition::Original) return provisioned_nest_schema;
    if (c.founding_habitat && c.founding_habitat->variable_conditions) return variable_nest_schema;
    if (c.founding_habitat && c.founding_habitat->familiar_return) return familiar_return_schema;
    if (c.founding_habitat && c.founding_habitat->anatomical_handoff) return anatomical_handoff_schema;
    if (c.founding_habitat && c.founding_habitat->wall_handoff) return wall_handoff_schema;
    if (c.founding_habitat && c.founding_habitat->adult_offers) return adult_offer_schema;
    if (c.founding_habitat && c.founding_habitat->mouth_access) return mouth_access_schema;
    if (c.founding_habitat && c.founding_habitat->anatomical) return anatomical_schema;
    if (c.founding_habitat && c.founding_habitat->sealed_chamber) return sealed_chamber_schema;
    if (c.founding_habitat)
        return c.founding_habitat->alternate_berth ? reachable_berth_schema : founding_habitat_schema;
    if (c.yield_to_loaded || c.local_pantry_checks) return carrier_yield_schema;
    if (c.local_traffic) return local_traffic_schema;
    if (c.nest_dynamics) return nest_dynamics_schema;
    if (c.local_nest_activity) return nest_activity_schema;
    if (c.worker_activity_timing) return worker_timing_schema;
    return c.brood_space ? micro_world_schema : ecological_schema;
}

inline void write_ecological(Writer& w, const EcologicalClosureConfig& c) {
    w.put(c.distance_clock, 1); w.put(c.floor_space, 1);
    w.put(c.recruitment, 1); w.put(c.activity_cost, 1);
    w.real(c.unloaded_m_per_s); w.real(c.loaded_m_per_s);
    w.time(c.soil_handling); w.time(c.cue_lifetime);
    w.put(c.cue_minimum_carbs_ug); w.put(c.water_sip_ug);
    w.put(c.cue_response_ppm, 4); w.put(c.first_ration_ppm, 4);
    if (c.local_nest_activity) w.put(c.worker_activity_timing.has_value(),1);
    if (c.worker_activity_timing) {
        w.time(c.worker_activity_timing->check_interval);
        w.time(c.worker_activity_timing->minimum_program_time);
    }
    if (c.nest_dynamics) {
        w.put(c.nest_dynamics->worker_motor,1);
        w.put(static_cast<unsigned>(c.nest_dynamics->excavation),1);
    }
    if (c.yield_to_loaded || c.local_pantry_checks) {
        w.put(c.yield_to_loaded,1);
        w.put(c.local_pantry_checks,1);
    }
    if (c.founding_habitat) {
        w.position(c.founding_habitat->brood_site);
        w.put(c.founding_habitat->pantry_buffer_ug);
        if (const auto& exposure = c.founding_habitat->variable_conditions; exposure) {
            w.put(exposure->ventilated, 1);
            w.put(exposure->porous, 1);
        }
        if (c.founding_habitat->nutrition != FoundingNutrition::Original)
            w.put(static_cast<std::uint8_t>(c.founding_habitat->nutrition), 1);
    }
}
inline EcologicalClosureConfig read_ecological(Reader& r, const WorldConfig& world, unsigned version) {
    EcologicalClosureConfig c;
    c.distance_clock = r.flag(); c.floor_space = r.flag();
    c.recruitment = r.flag(); c.activity_cost = r.flag();
    c.unloaded_m_per_s = r.real(); c.loaded_m_per_s = r.real();
    c.soil_handling = r.time(); c.cue_lifetime = r.time();
    c.cue_minimum_carbs_ug = r.get(); c.water_sip_ug = r.get();
    c.cue_response_ppm = static_cast<std::uint32_t>(r.get(4));
    c.first_ration_ppm = static_cast<std::uint32_t>(r.get(4));
    c.portable_field = version >= portable_ecological_physics;
    c.suppress_foundress_hatch_cue = version == suppressed_hatch_physics ||
        version == micro_world_no_hatch_physics || version == portable_micro_world_no_hatch_physics;
    const bool habitat = version >= founding_habitat_physics;
    c.local_traffic = version == local_traffic_physics || version == carrier_yield_physics || habitat;
    c.local_nest_activity = version == nest_activity_physics || version == nest_dynamics_physics || c.local_traffic;
    c.brood_space = micro_world_version(version) || version == worker_timing_physics || c.local_nest_activity;
    c.portable_care_motion = version == portable_micro_world_physics ||
        version == portable_micro_world_no_hatch_physics || version == worker_timing_physics || c.local_nest_activity;
    if (version == worker_timing_physics || (c.local_nest_activity && r.flag()))
        c.worker_activity_timing = WorkerActivityTiming{r.time(), r.time()};
    if (version == nest_dynamics_physics || c.local_traffic)
        c.nest_dynamics = NestDynamics{r.flag(),static_cast<NestScoring>(r.get(1))};
    if (version == carrier_yield_physics || habitat) {
        c.yield_to_loaded = r.flag();
        c.local_pantry_checks = r.flag();
        ensure(c.yield_to_loaded || c.local_pantry_checks,"missing nursery work or traffic policy");
    }
    if (habitat) c.founding_habitat=FoundingHabitat{r.position(), r.get(), version >= reachable_berth_physics,
                                                  version >= sealed_chamber_physics,version >= anatomical_physics,
                                                  version >= mouth_access_physics,version >= adult_offer_physics,
                                                  version >= wall_handoff_physics,version >= anatomical_handoff_physics,
                                                  version == familiar_return_physics};
    if (version >= variable_nest_physics)
        c.founding_habitat->variable_conditions = TrailExposure{r.flag(), r.flag()};
    if (version >= provisioned_nest_physics) {
        c.founding_habitat->nutrition = static_cast<FoundingNutrition>(r.get(1));
        ensure(c.founding_habitat->nutrition != FoundingNutrition::Original &&
               ecological_version(c)==version, "invalid founding nutrition treatment");
    }
    validate_ecological_closure(c, world);
    return c;
}
} // namespace antworld::detail
