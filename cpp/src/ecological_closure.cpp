#include "founding_internal.hpp"
#include "ecological_internal.hpp"
#include "care_internal.hpp"
#include "anatomy.hpp"
#include "antworld/core/native_worker.hpp"

namespace antworld {
using namespace detail;

void WorldRuntime::configure_ecological_closure(const EcologicalClosureConfig& config) {
    auto& s = *state_;
    validate_ecological_closure(config, s.config);
    if (s.ecological || s.m.now != SimTime{} || s.m.watermark || s.ants.size() || !s.foods.rows.empty() ||
        (config.founding_habitat && s.colonies.rows.size()>1) ||
        (config.brood_space && s.geometry && (s.geometry->config.quantum_m<0.00025 || s.geometry->config.quantum_m>0.001)))
        throw std::invalid_argument("ecological closure must precede the first ant or source");
    Transaction tx(s, limits_);
    s.ecological = config;
    bump(s.m.revision);
    tx.commit();
}

std::optional<EcologicalClosureConfig> WorldRuntime::ecological_closure() const {
    return state_->ecological;
}

void WorldRuntime::record_recruitment_cue(Transaction& tx, const WorldEvent& returned) {
    auto& s = *state_;
    const bool shared_crop=foraging_supply(s) && returned.kind==FactKind::NutritionTransferred;
    if (!s.ecological || !s.ecological->recruitment || (!shared_crop && returned.kind!=FactKind::FoodDelivered) ||
        !recruits_from_delivery(s,returned.transferred,shared_crop) || !s.foragers.contains(returned.actor)) return;
    const auto& trip=s.foragers.at(returned.actor);
    if (!trip.collections || (!shared_crop && !trip.enabled)) return;
    if (foraging_supply(s)) {
        if (shared_crop && (!trip.learned_at.milliseconds || returned.position.y>=navigation_height(s))) return;
        const auto previous=s.recruitment_signals.find(returned.actor);
        if (previous!=s.recruitment_signals.end() && previous->second.time>=trip.learned_at) return;
    }
    WorldEvent cue;
    cue.kind = FactKind::RecruitmentCue;
    cue.actor = returned.actor; cue.colony = returned.colony; cue.stage = returned.stage;
    cue.position = returned.position; cue.source = returned.source;
    cue.payload = s.m.next_event - 1;
    tx.set_recruitment_signal(cue.actor, {{s.m.next_event}, s.m.now, cue.position});
    tx.fact(cue);
    if (responsive_foraging(s)) {
        // ENGINEERING_FIXTURE. A funded return can wake an idle worker that
        // can sense the handoff, without telling it where the food is.
        const auto range=rate_limited_uptake(s) ? s.care_profile->perception_radius_m : s.config.contact_distance_m;
        for (const auto ref:query_neighborhood({s.world,cue.actor},range).ants) {
            const auto peer=*query_ant(ref);
            if (peer.id==cue.actor || peer.colony!=cue.colony || peer.caste!=Caste::Worker ||
                peer.stage!=LifeStage::Adult || care_owned(s,peer.id) ||
                !spatially_clear(peer.position,cue.position) ||
                (!reachable_refill(s) && s.foragers.contains(peer.id) && s.foragers.at(peer.id).collections) ||
                !s.physiology.contains(peer.id)) continue;
            const auto& p=s.physiology.at(peer.id);
            if (!active_expenditure(p) && p.behavior!=IndividualBehavior::Forage && p.behavior!=IndividualBehavior::Excavate)
                request_autonomy_review(tx,peer.id,recruitment_wake);
        }
    }
}

void WorldRuntime::set_activity_work(Transaction& tx, EntityId actor, ScheduledId next) {
    auto& s = *state_;
    if (!timed_activity(s) || !s.physiology.contains(actor)) return;
    const auto previous = *s.physiology.at(actor).active_work;
    if (previous == next) return;
    if (previous.value && next.value) throw std::logic_error("overlapping paid work");
    const auto ant = s.ants.get(s.ants.index.at(actor));
    if (ant.stage != LifeStage::Adult) throw std::logic_error("paid work requires a living adult");
    synchronize_physiology(tx, actor);
    auto p = s.physiology.at(actor);
    p.active_work = next;
    tx.physiology.set(actor, p);
    if ((p.config.active_nj_per_ms || local_needs(s)) && p.body_energy_nj && p.hydration_ug) {
        // Keep an existing identical boundary and its insertion order. A
        // phase change only needs to reschedule when the threshold moves.
        const auto& events = s.queue_index;
        const auto current = events.find(p.physiology_event);
        const auto target = s.founding && s.founding_reserves.contains(actor)
            ? founding_deadline(s,p,s.founding_reserves.at(actor),ant.stage,founding_foundress(actor))
            : FoundingDeadline{detail::next_physiology(p,ant.stage)};
        if (current == events.end() || current->second.time != target.time || s.queue.at(current->second).payload!=target.inputs)
            schedule_physiology(tx, actor);
    }
    WorldEvent f;
    f.kind = FactKind::ActivityChanged;
    f.actor = actor; f.colony = ant.colony; f.stage = ant.stage; f.position = ant.position;
    f.source = next.value ? next : previous;
    f.payload = next.value ? 1 : 0;
    tx.fact(f);
}

std::uint64_t WorldRuntime::local_water_shortfall(const AntState& ant,const PhysiologyState& p) const {
    const auto& s=*state_;
    const bool queen=ant.caste==Caste::Queen;
    const auto& profile=s.founding->profile;
    const auto own=wick_shortfall(profile,p,queen);
    if (own || queen || !chamber_arrival(s)) return own;
    // ENGINEERING_FIXTURE. A worker can fetch one payable sip for a
    // thirsty queen it can sense. Cover its own uptake first.
    const auto sip=s.ecological->water_sip_ug;
    const auto payable=founding_gift_supply(profile,p).water_ug;
    if (payable>=sip) return 0;
    const auto head=query_body({s.world,ant.id})->mouth_m;
    const auto reach=s.care_profile->perception_radius_m;
    for (const auto ref:query_neighborhood({s.world,ant.id},2*reach).ants) {
        if (!founding_foundress(ref.id)) continue;
        const auto peer=*query_ant(ref);
        if (!peer.alive() || peer.colony!=ant.colony) continue;
        const auto body=*query_body(ref);
        const auto sensed=[&](PositionM point) {
            return within_distance(head,point,reach,true) && spatially_clear(head,point);
        };
        if (!sensed(body.mouth_m)) {
            // ENGINEERING_FIXTURE. A nearby visible body can cue a worker
            // to fetch water. The later gift still requires oral contact.
            if (!sensed_wick_demand(s) || !std::any_of(body.segments.begin(),
                body.segments.begin()+body.segment_count,[&](const auto& part){return sensed(lobe_center(body,part));}))
                continue;
        }
        return deficit(std::min(sip,wick_shortfall(profile,*query_physiology(ref),true)),payable);
    }
    return 0;
}

std::optional<PositionM> WorldRuntime::local_wick_contact(const AntState& ant,const PhysiologyState& p) const {
    const auto& s=*state_;
    const bool queen=founding_foundress(ant.id);
    if (!sustained_supply(s) || !(queen || local_founding_provisioning(s,ant.id)) || !s.ecological->water_sip_ug ||
        p.crop.total_ug()==p.config.crop_capacity_ug || !local_water_shortfall(ant,p)) return {};
    const auto mouth=query_body({s.world,ant.id})->mouth_m;
    const auto reach=s.care_profile->perception_radius_m;
    // The resource index is centered on the body, while the queen senses
    // the wick at her head. Expand only the index lookup, then check the cue.
    const bool head_sensing=wick_passage(s) && queen;
    const auto padding=head_sensing ? portable_care_distance(ant.position,mouth) : 0.;
    for (const auto ref:query_neighborhood({s.world,ant.id},reach+padding).food) {
        const auto& wick=s.foods.rows[s.foods.index.at(ref.id)];
        if (!sip_source(s,wick.position,wick.initial) || !wick.remaining.water_ug) continue;
        const auto patch=depot_mouth_target(ant,wick.position);
        const bool near_center=within_distance(ant.position,wick.position,reach,true);
        if ((!head_sensing || near_center || within_distance(mouth,patch,reach,true)) && spatially_clear(mouth,patch))
            return wick.position;
        if (queen && (!head_sensing || near_center) && wick_approach(ant,wick.position)!=ant.position) return wick.position;
    }
    return {};
}

void WorldRuntime::draw_founding_water(Transaction& tx, const ScheduledEvent& event, const AntState& ant) {
    auto& s = *state_;
    if (!s.ecological || !s.ecological->water_sip_ug || !s.geometry || !s.surface) return;
    const bool worker=ant.caste==Caste::Worker;
    if (worker && (!sustained_supply(s) || !local_founding_provisioning(s,ant.id))) return;
    const auto local=sustained_supply(s);
    if (local) synchronize_physiology(tx,ant.id);
    auto p = s.physiology.at(ant.id);
    const auto space = p.config.hydration_capacity_ug - p.hydration_ug;
    const auto need = local ? local_water_shortfall(ant,p) : deficit(space,p.crop.water_ug);
    const auto maximum = std::min({s.ecological->water_sip_ug, need,
                                   p.config.crop_capacity_ug - p.crop.total_ug()});
    if (!maximum) return;
    auto radius=local ? s.care_profile->perception_radius_m : s.config.contact_distance_m;
    if (wick_passage(s) && !worker)
        radius+=portable_care_distance(ant.position,query_body({s.world,ant.id})->mouth_m);
    for (const auto ref : query_neighborhood({s.world, ant.id}, radius).food) {
        const auto j = s.foods.index.at(ref.id);
        auto& food = s.foods.rows[j];
        if (!sip_source(s, food.position, food.initial) || !food.remaining.water_ug ||
            (local && !mouth_at_supply(ant,depot_mouth_target(ant,food.position)))) continue;
        const FoodMass dose{0, 0, std::min(maximum, food.remaining.water_ug), 0};
        tx.touch_food(j);
        food.remaining = subtract(food.remaining, dose);
        s.m.ledger.available = subtract(s.m.ledger.available, dose);
        p.crop = sum(p.crop, dose);
        tx.physiology.set(ant.id, p);
        if (local_needs(s)) schedule_physiology(tx,ant.id);
        WorldEvent f;
        f.kind = worker ? FactKind::WorkerWaterIngested : FactKind::FoundressWaterIngested;
        f.actor = ant.id; f.colony = ant.colony; f.stage = ant.stage; f.position = ant.position;
        f.resource = food.id; f.source = event.id; f.transferred = dose;
        tx.fact(f);
        if (worker) NativeWorkerSession::observe_water_payment(*this,event,food.id,p,p.crop.water_ug-dose.water_ug,dose.water_ug,true);
        break;
    }
}
} // namespace antworld
