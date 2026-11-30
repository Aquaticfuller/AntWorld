#pragma once

#include "state.hpp"
#include "ecological_internal.hpp"
#include "worker_motion.hpp"

namespace antworld::detail {

template<class S, class BodyHalf, class Motion>
std::optional<RouteClearance> route_clearance(const S& s, const AntState& actor, bool include_motion,
        bool liquid, bool familiar, BodyHalf half, Motion motion) {
    if (!surface_traffic(s) || s.geometry_edits.size()>32 || s.ants.size()>128)
        return {};
    RouteClearance key{actor.id,encode_position(actor.position),include_motion,liquid,familiar,{},{}};
    for (const auto& [_,edit]:s.geometry_edits) key.edits.push_back(edit);
    for (const auto& row:s.ants.identities) {
        const auto ant=s.ants.get(s.ants.index.at(row.id));
        if (ant.stage!=LifeStage::Adult) continue;
        if (key.adults.size()==16) return {};
        const auto plan=include_motion ? motion(ant.id) : std::nullopt;
        const auto carry=s.care.find(ant.id);
        key.adults.push_back({ant.id,encode_position(ant.position),plan?std::optional{encode_position(plan->to)}:std::nullopt,
                              ant.caste,actor_facing(s,ant.id),half(ant.id),
                              carry!=s.care.end() && carry->second.carrying_brood});
    }
    return key;
}

FloorTerrainMemo* floor_terrain_memo(const auto& s) {
    if (!sensed_wick_demand(s) || s.geometry_edits.size()>32) return nullptr;
    auto& memo=s.floor_terrain;
    if (memo.edits!=s.geometry_edits) {
        memo.legs.clear();
        memo.edits=s.geometry_edits;
    }
    return &memo;
}

template<class Compute>
FloorTerrainMemo::Leg& floor_terrain_leg(FloorTerrainMemo* memo,const AntState& actor,PositionM to,
        std::int32_t half,std::uint8_t heading,bool align,FloorTerrainMemo::Leg& scratch,Compute compute) {
    if (!memo) {
        scratch=compute();
        return scratch;
    }
    const FloorTerrainMemo::Key key{encode_position(actor.position),encode_position(to),actor.caste,
                                    actor.stage,half,heading,align};
    const auto found=memo->legs.find(key);
    if (found!=memo->legs.end()) return found->second;
    if (memo->legs.size()==16'384) memo->legs.erase(memo->legs.begin());
    return memo->legs.emplace(key,compute()).first->second;
}

bool known_route_failure(const auto& s,const std::optional<RouteClearance>& key) {
    return key && std::find(s.failed_routes.cbegin(),s.failed_routes.cend(),key)!=s.failed_routes.cend();
}

void record_route_failure(const auto& s,std::optional<RouteClearance> key) {
    if (!key) return;
    s.failed_routes[s.next_failed_route]=std::move(key);
    s.next_failed_route=(s.next_failed_route+1)%s.failed_routes.size();
}

} // namespace antworld::detail
