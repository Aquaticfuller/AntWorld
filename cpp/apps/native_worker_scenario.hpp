#pragma once

#include "founding_habitat.hpp"

namespace antworld::native_worker_scenario {

enum class Layout { East, North };
enum class WaterAccess { Open, Barrier };

// ENGINEERING_FIXTURE. Only environmental source composition and placement
// differ from the prior queen-only native habitat. The dry fraction provides
// classifiable nutrition while its finite water cannot indefinitely hydrate
// the worker. The separately debited pure water source and founding wick
// retain all actual uptake and clearance requirements.
inline wp5::Scene setup(wp6b::Case c,const RuntimeLimits& limits,Layout layout,WaterAccess access) {
    c.arm="plugged";
    c.nearby_surface_feeder=true;
    c.habitat_wick_ug=1'500'000;
    c.habitat_trail_half_life_s=1955;
    c.habitat_compact_bands=layout==Layout::North;
    if (access==WaterAccess::Barrier) {
        // A blocked strip spans the native surface grid. Its opposite side
        // still contains a real water source at the open cell, with equal stock.
        for (std::int32_t across=0;across<31;++across)
            c.habitat_surface_barriers.push_back(layout==Layout::East?Cell{17,across}:Cell{across,16});
    }
    auto scene=founding_habitat::setup(c,limits,250,80,false,true,true,true,true,true,true,true,false,
        TrailExposure{false,false},FoundingNutrition::BlockedDepartureDrink);
    auto& world=scene.world;
    const auto id=world.summary().world;
    constexpr FoodMass nutrient_stock{24'000,6'000,48,0};
    constexpr FoodMass water_stock{0,0,125,0};
    // Center the low-water food in the familiar entrance cell in both layouts.
    const auto food=PositionM{c.seed%2 ? .004 : -.004,0,0};
    const auto water=layout==Layout::East?PositionM{.03,0,0}:PositionM{0,0,.025};
    const auto food_receipt=world.place_food({id,{1,1},food,nutrient_stock});
    const auto water_receipt=world.place_food({id,{1,2},water,water_stock});
    wp6b::require(food_receipt.resource!=water_receipt.resource &&
        world.spatially_clear({0,.001,0},{food.x,.001,food.z},2) &&
        world.spatially_clear({0,.001,0},{water.x,.001,water.z},2)==(access==WaterAccess::Open),
        "Native renewal source position or surface barrier is inconsistent");
    wp6b::check_ledgers(world);
    return scene;
}

} // namespace antworld::native_worker_scenario
