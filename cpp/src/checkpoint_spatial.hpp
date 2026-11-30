#pragma once
#include "anatomy.hpp"
#include "checkpoint_codec.hpp"
#include "spatial_navigation.hpp"

namespace antworld::detail {
template<class S> void write_connectors(Writer& w,const S& s) {
    if (!s.config.continuous_spatial_motion) return;
    w.put(s.connectors.size());
    for (const auto& [id,path]:s.connectors) {
        w.put(id.value);
        w.put(path.size,4); w.put(path.cursor,4); w.put(path.returning,1);
        for (std::uint32_t i=0;i<path.size;++i) w.position(path.points[i]);
    }
}
template<class S> void read_connectors(Reader& r,S& s,const RuntimeLimits& limits) {
    if (!s.config.continuous_spatial_motion) return;
    const auto count=r.count(limits.entities,41);
    ensure(count==(mixed_navigation(s)?s.foragers.size():0),"missing or unexpected surface connectors");
    for (std::size_t n=0;n<count;++n) {
        const EntityId id{r.get()};
        SurfaceConnector path;
        path.size=static_cast<std::uint32_t>(r.get(4));
        path.cursor=static_cast<std::uint32_t>(r.get(4)); path.returning=r.flag();
        ensure(s.foragers.contains(id) && path.size && path.size<=s.surface->behavior.route_capacity &&
            path.cursor<path.size && (path.size>1 || !path.returning),"invalid connector record");
        const auto& g=s.geometry->config;
        const auto a=s.ants.get(s.ants.index.at(id));
        const auto home=s.colonies.rows[s.colonies.index.at(a.colony)].nest_position;
        for (std::uint32_t i=0;i<path.size;++i) {
            auto& p=path.points[i];
            p=r.position();
            ensure(inside(p,s.config) && (!i || quantized(p,g).has_value()),"invalid connector waypoint");
            if (!i) continue;
            const auto previous=quantized(path.points[i-1],g);
            const auto waypoint=*quantized(p,g);
            const bool adjusted=i==1 && depot_alignment(s) && depot_alignment_leg(p,path.points[0],home,g.quantum_m,s.config);
            if (adjusted) continue;
            if (previous && *previous!=waypoint)
                ensure(std::abs(previous->x-waypoint.x)+std::abs(previous->y-waypoint.y)+std::abs(previous->z-waypoint.z)==1,
                                   "connector skips a geometry waypoint");
            else ensure(i==1 && p!=path.points[0] && within_distance(p,path.points[0],g.quantum_m,true),
                        "invalid local connector attachment");
            for (std::uint32_t j=0;j<i;++j) ensure(path.points[j]!=p,"connector loops");
        }
        const auto& f=s.foragers.at(id);
        const auto in_transit=path.cursor+1<path.size;
        const bool contact_home=s.ecological && s.ecological->founding_habitat &&
            within_contact(path.points[0],home,s.config);
        const bool learned_berth=reachable_refill(s) && experienced_liquid_collector(s,id);
        ensure((path.points[0]==home || contact_home || at_worked_site(s,id,path.points[0]) || learned_berth) &&
            navigation_cell(s,path.entrance())==f.path[0] &&
            (!in_transit || f.path_size==1) && (!f.enabled || !in_transit || a.position==path.points[path.cursor]) &&
            (!path.returning || path.cursor || a.carried_food.total_ug()) &&
            s.connectors.emplace(id,path).second,"connector owner or physical endpoint mismatch");
        if (f.action.value && (in_transit || path.returning)) {
            const auto& event=s.queue.at(s.queue_index.at(f.action));
            if (event.kind==ScheduledEvent::Kind::Move) {
                ensure(!path.returning || path.cursor,"inbound connector move below depot");
                const auto target=path.returning && !in_transit && a.position!=path.entrance()?path.entrance():
                    path.points[path.returning?path.cursor-1:path.cursor+1];
                bool local_step=false;
                if (return_lane_yield(s) && path.returning && !in_transit &&
                    (a.position!=path.entrance() || (entrance_queue_clearance(s) && f.mode==BehaviorMode::Explore)) &&
                    navigation_cell(s,a.position)==f.path[0] &&
                    navigation_cell(s,event.destination)==f.path[0]) {
                    if (f.mode==BehaviorMode::Explore) {
                        // The connector cursor stays at the surface during an in-cell yield.
                        for (const auto stride:surface_yield_strides_m) for (std::uint8_t d=1;d<=8;++d)
                            local_step |= event.destination==snap_micro(translated(a.position,scale(body_heading(d),stride)));
                    } else if (return_approach(s) && f.mode==BehaviorMode::Return && event.destination!=a.position) {
                        const auto remaining=displacement(target,a.position);
                        for (const auto fraction:entrance_approach_fractions)
                            local_step |= event.destination==snap_micro(translated(a.position,scale(remaining,fraction)));
                    }
                }
                ensure(event.destination==target || local_step,"pending connector movement has no local waypoint");
            } else {
                // The autonomous motor can pause a connector traversal to
                // ingest a measured dose from its own collected cargo.
                const bool cargo_meal=sustained_supply(s) && event.kind==ScheduledEvent::Kind::IngestCargo &&
                    f.mode==BehaviorMode::Rest && f.last_collected.value && s.physiology.contains(id) &&
                    event.requested_ug && event.requested_ug<=a.carried_food.total_ug();
                ensure(cargo_meal || event.kind==ScheduledEvent::Kind::Rest ||
                    (event.kind==ScheduledEvent::Kind::DeliverFood && path.returning &&
                     (!path.cursor || (anatomical_handoff(s) && event.payload==wall_delivery_payload && in_transit))),
                    "action incompatible with connector transit");
            }
        }
    }
}
} // namespace antworld::detail
