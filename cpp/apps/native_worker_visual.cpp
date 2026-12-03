#include "native_worker_visual.hpp"
#include "native_worker_renewal.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <ostream>
#include <sstream>

namespace antworld::native_renewal {
namespace {
using wp6b::require;
constexpr std::int64_t frame_ms=900000;
constexpr std::size_t max_motions=18000, max_events=1800;
constexpr std::size_t max_relay_observations=512;
constexpr std::uint64_t fact_batch=100000;
constexpr std::array stage_names{"Egg","Larva","Pupa","Adult","Dead"};

void position(std::ostream& out, PositionM p) { out << '[' << p.x << ',' << p.y << ',' << p.z << ']'; }
void mass(std::ostream& out, FoodMass m) {
    out << '[' << m.carbs_ug << ',' << m.protein_ug << ',' << m.water_ug << ',' << m.other_ug << ']';
}

void frame(std::ostream& out,const WorldRuntime& world,AntRef worker,bool relay) {
    constexpr std::array castes{"Worker","Queen","Male"};
    const auto p=world.query_physiology(worker).value();
    out << "{\"time_ms\":" << world.summary().now.milliseconds << ",\"worker_water_ug\":" << p.hydration_ug
        << ",\"worker_crop_water_ug\":" << p.crop.water_ug << ",\"ants\":[";
    const char* comma="";
    for (const auto& ant:world.ant_states()) {
        if (!ant.alive() && ant.id!=worker.id) continue;
        const AntRef ref{worker.world,ant.id};
        out << comma << "{\"id\":" << ant.id.value << ",\"stage\":\"" << stage_names.at(static_cast<std::size_t>(ant.stage))
            << "\",\"caste\":\"" << castes.at(static_cast<std::size_t>(ant.caste)) << "\",\"position_m\":";
        position(out,ant.position);
        if (const auto body=world.query_physiology(ref)) {
            out << ",\"body_energy_nj\":" << body->body_energy_nj << ",\"hydration_ug\":" << body->hydration_ug
                << ",\"crop_ug\":";
            mass(out,body->crop);
        }
        if (relay) { out << ",\"carried_ug\":"; mass(out,ant.carried_food); }
        if (ant.stage==LifeStage::Adult) if (const auto body=world.query_body(ref)) {
            out << ",\"forward\":";
            position(out,body->forward);
        }
        out << '}';
        comma=",";
    }
    out << "]}";
}

void environment(std::ostream& out,const WorldRuntime& world,AntRef worker) {
    const auto ant=world.query_ant(worker).value();
    const auto nest=world.query_colony({worker.world,ant.colony}).value().nest_position;
    const auto g=world.geometry_snapshot().config;
    const auto step=g.quantum_m;
    const auto grid=[step](double value,double origin) {
        return origin+static_cast<double>(std::llround((value-origin)/step))*step;
    };
    const auto center=PositionM{grid(nest.x,g.origin_m.x),grid(nest.y,g.origin_m.y),grid(nest.z,g.origin_m.z)};
    const auto height=center.y;
    const auto extent=static_cast<int>(std::clamp(std::ceil(.012/step),8.,80.));
    out << "\"geometry\":{\"quantum_m\":" << step << ",\"slice_y_m\":" << height << ",\"voids\":[";
    const char* comma="";
    // Merge adjacent void cells across each row of the exact, local plan slice.
    for (int z=-extent;z<extent;++z) {
        const auto edge=center.z+z*step;
        for (int x=-extent;x<extent;) {
            const auto open=[&](int column) {
                return world.query_material({center.x+column*step,height,edge})==Material::Void;
            };
            if (!open(x)) { ++x; continue; }
            const auto start=x++;
            while (x<extent && open(x)) ++x;
            out << comma << "{\"min_m\":";
            position(out,{center.x+start*step,height,edge});
            out << ",\"max_m\":";
            position(out,{center.x+x*step,height+step,edge+step});
            out << '}'; comma=",";
        }
    }
    out << "]},\"resources\":[";
    comma="";
    for (const auto& source:world.food_sources()) {
        const bool water=source.initial.water_ug==source.initial.total_ug();
        const auto kind=water ? (source.position.y<0 ? "wick" : "water") : "food";
        out << comma << "{\"id\":" << source.id.value << ",\"kind\":\"" << kind << "\",\"position_m\":";
        position(out,source.position);
        out << ",\"initial_water_ug\":" << source.initial.water_ug << '}'; comma=",";
    }
    out << ']';
}

const char* event_kind(const WorldEvent& f,bool larva) {
    switch (f.kind) {
    case FactKind::WorkerWaterIngested: return "WorkerWaterIngested";
    case FactKind::CargoIngested: return "CargoIngested";
    case FactKind::FoodCollected: return "FoodCollected";
    case FactKind::FoodDelivered: return "FoodDelivered";
    case FactKind::PhysiologyUpdated: case FactKind::FoundingBoundaryUptake:
        return f.transferred.water_ug ? "WaterAbsorbed" : nullptr;
    case FactKind::NutritionTransferred: case FactKind::FoundingRation:
        return larva ? "BroodFed" : "NutritionTransferred";
    case FactKind::AntDied: return "AntDied";
    case FactKind::ActionRejected: return "ActionRejected";
    default: return nullptr;
    }
}

const char* relay_kind(const WorldEvent& fact) {
    switch (fact.kind) {
    case FactKind::AntBorn: return "AntBorn";
    case FactKind::StageChanged: return "StageChanged";
    case FactKind::BehaviorChanged: return "BehaviorChanged";
    case FactKind::NestIngested: return "NestIngested";
    case FactKind::ProteinRecycled: return "ProteinRecycled";
    case FactKind::PhysiologyUpdated: case FactKind::FoundingBoundaryUptake:
        return fact.transferred.total_ug() && !fact.transferred.water_ug ? "NutrientsAbsorbed" : nullptr;
    case FactKind::BiologicalObservation:
        switch (fact.observation.act) {
        case CareAct::ApproachBrood: case CareAct::FeedBrood: case CareAct::CloseWorkerContact:
        case CareAct::ApproachNestmate: case CareAct::TransferNutrition:
            return "CareObservation";
        default: return nullptr;
        }
    default: return nullptr;
    }
}

void relay_choice(std::ostream& out,const NativeWorkerSession& session,AntRef worker,
                  const NativeWorkerRequest& request,NativeWorkerIntent selected) {
    const auto read=session.water_reading();
    const auto p=session.world().query_physiology(worker).value();
    const auto& local=request.local;
    out << "{\"time_ms\":" << request.time.milliseconds << ",\"sample_ms\":" << read.time.milliseconds
        << ",\"scheduled\":" << request.source.value << ",\"body_water_ug\":" << read.body_water_ug
        << ",\"sampled_deficit_ug\":" << read.own_deficit_ug << ",\"crop_ug\":";
    mass(out,p.crop);
    out << ",\"own_water_deficit_fraction\":" << local.local_water_deficit
        << ",\"legal\":" << static_cast<unsigned>(local.legal) << ",\"contact_ready\":" << static_cast<unsigned>(local.contact_ready)
        << ",\"local_contacts\":" << local.local_contacts << ",\"payable_brood\":" << local.payable_brood
        << ",\"reachable_brood\":" << local.reachable_brood << ",\"selected\":" << static_cast<unsigned>(selected)
        << ",\"native\":" << static_cast<unsigned>(request.native_rule) << '}';
}

struct VisualArm {
    bool rule{}, relay{};
    ScheduledId forced_source;
    std::optional<NativeWorkerIntent> forced_intent;
};

void arm(std::ostream& out,WorldRuntime&& world,AntRef worker,SimTime end,VisualArm options,std::int64_t sample_ms) {
    NativeWorkerSession session(std::move(world),worker,NativeWorkerMode::Renewal);
    std::ostringstream events,motions,decisions;
    events << std::setprecision(17); motions << std::setprecision(17);
    decisions << std::setprecision(17);
    const auto begin=session.world().summary();
    auto cursor=EventId{begin.committed_events};
    auto trim=cursor;
    std::map<EntityId,LifeStage> stages;
    auto from=session.world().query_ant(worker).value().position;
    for (const auto& ant:session.world().ant_states()) stages.emplace(ant.id,ant.stage);
    std::size_t event_count=0,motion_count=0,omitted_events=0,omitted_motions=0;
    std::size_t care_count=0,omitted_care=0,decision_count=0,omitted_decisions=0;
    bool forced=false;
    out << "{\"label\":\"" << (options.rule ? "Rule" : "Native") << '\"';
    if (options.forced_intent) out << ",\"first_intent\":" << static_cast<unsigned>(*options.forced_intent);
    out << ",\"frames\":[";
    frame(out,session.world(),worker,options.relay);
    auto now=begin.now;
    while (now<end) {
        const auto next=SimTime{now.milliseconds+std::min(frame_ms,end.milliseconds-now.milliseconds)};
        while (auto request=session.next(next)) {
            const bool intervene=options.forced_intent && options.forced_source==request->source;
            if (options.forced_intent)
                require(intervene==!forced,"visual fork did not start at its registered choice");
            auto selected=options.rule ? rule_action(*request) : request->native_rule;
            if (intervene) {
                selected=*options.forced_intent;
                const auto before=session.world().resume_snapshot(2048);
                bool rejected=false;
                try { session.respond(static_cast<NativeWorkerIntent>(255)); }
                catch (const std::invalid_argument&) { rejected=true; }
                require(rejected && session.world().resume_snapshot(2048)==before && session.next(next)==request,
                        "ineligible visual fork action changed the shared cut");
                forced=true;
            }
            if (options.relay) {
                if (decision_count<max_relay_observations) {
                    if (decision_count++) decisions << ',';
                    relay_choice(decisions,session,worker,*request,selected);
                } else ++omitted_decisions;
            }
            session.respond(selected);
        }
        const auto payments=session.take_water_payments();
        std::size_t next_payment=0;
        const auto tip=session.world().summary();
        while (cursor.value<tip.committed_events) {
            const auto facts=session.world().events_after(cursor,512);
            require(!facts.empty(),"missing visual facts");
            for (const auto& fact:facts) {
                require(fact.id.value==cursor.value+1,"visual fact cursor gap");
                cursor=fact.id;
                if (fact.kind==FactKind::StageChanged || fact.kind==FactKind::AntBorn || fact.kind==FactKind::AntDied)
                    stages[fact.actor]=fact.kind==FactKind::AntDied ? LifeStage::Dead : fact.stage;
                if (fact.actor==worker.id && fact.kind==FactKind::Moved) {
                    const auto duration=static_cast<std::int64_t>(fact.random_value>>32);
                    const auto turn=static_cast<std::int64_t>(fact.random_value&UINT64_C(0xffff));
                    if (motion_count<max_motions) {
                        if (motion_count++) motions << ',';
                        motions << "{\"actor\":" << worker.id.value << ",\"start_ms\":"
                            << std::max(begin.now.milliseconds,fact.time.milliseconds-duration+turn)
                            << ",\"end_ms\":" << fact.time.milliseconds << ",\"from_m\":";
                        // A segment crossing the input cut or lacking a clock is an exact endpoint only.
                        position(motions,duration>turn && fact.time.milliseconds-duration>=begin.now.milliseconds ? from : fact.position);
                        motions << ",\"to_m\":"; position(motions,fact.position);
                        motions << ",\"fact_id\":" << fact.id.value << '}';
                    } else ++omitted_motions;
                    from=fact.position;
                }
                const auto related=related_individual(fact);
                const auto life=fact.kind==FactKind::StageChanged || fact.kind==FactKind::AntBorn || fact.kind==FactKind::AntDied;
                if (fact.actor!=worker.id && related!=worker.id && !(options.relay && life)) continue;
                const NativeWorkerWaterReading* prepayment=nullptr;
                if (fact.actor==worker.id && fact.resource.value && fact.transferred.water_ug &&
                    (fact.kind==FactKind::WorkerWaterIngested || fact.kind==FactKind::CargoIngested)) {
                    require(next_payment<payments.size(),"visual intake is missing its prepayment reading");
                    const auto& pay=payments[next_payment++];
                    require(pay.source==fact.source && pay.resource==fact.resource &&
                        pay.dose_ug==fact.transferred.water_ug && pay.before.time==fact.time,
                        "visual intake differs from its prepayment reading");
                    prepayment=&pay.before;
                }
                const auto target=stages.find(related);
                auto type=event_kind(fact,target!=stages.end() && target->second==LifeStage::Larva);
                if (!type && options.relay) type=relay_kind(fact);
                if (!type) continue;
                const bool care=fact.kind==FactKind::BiologicalObservation;
                const bool observation=care || fact.kind==FactKind::BehaviorChanged;
                if (observation ? care_count>=max_relay_observations : event_count>=max_events) {
                    if (observation) ++omitted_care;
                    else ++omitted_events;
                    continue;
                }
                if (care_count+event_count) events << ',';
                if (observation) ++care_count;
                else ++event_count;
                events << "{\"time_ms\":" << fact.time.milliseconds << ",\"id\":" << fact.id.value
                    << ",\"kind\":\"" << type << "\",\"actor\":" << fact.actor.value << ",\"related\":" << related.value
                    << ",\"source\":" << fact.source.value << ",\"resource\":" << fact.resource.value
                    << ",\"dose_ug\":" << fact.transferred.total_ug() << ",\"mass_ug\":";
                mass(events,fact.transferred);
                events << ",\"position_m\":"; position(events,fact.position);
                if (fact.kind==FactKind::AntDied) events << ",\"death_cause\":" << fact.payload;
                if (prepayment) events << ",\"own_deficit_ug\":" << prepayment->own_deficit_ug
                    << ",\"prepayment_body_water_ug\":" << prepayment->body_water_ug;
                if (options.relay) {
                    if (target!=stages.end()) events << ",\"related_stage\":\"" << stage_names.at(static_cast<std::size_t>(target->second)) << '\"';
                    if (life) events << ",\"stage\":\"" << stage_names.at(static_cast<std::size_t>(fact.stage)) << '\"';
                    if (fact.kind==FactKind::FoundingRation) events << ",\"lipid_ug\":" << fact.random_value;
                    if (fact.kind==FactKind::BehaviorChanged) events << ",\"behavior\":" << fact.payload;
                    if (fact.kind==FactKind::ActionRejected) events << ",\"outcome\":" << static_cast<unsigned>(fact.outcome);
                    if (care) events << ",\"phase\":" << static_cast<unsigned>(fact.observation.phase)
                        << ",\"act\":" << static_cast<unsigned>(fact.observation.act) << ",\"bout\":" << fact.observation.bout.value;
                }
                events << '}';
            }
        }
        require(next_payment==payments.size(),"visual replay has unmatched prepayment readings");
        if (next==end || (next.milliseconds-begin.now.milliseconds)%sample_ms==0) {
            out << ',';
            frame(out,session.world(),worker,options.relay);
        }
        if (cursor.value-trim.value>=fact_batch) { session.trim_history(2048); trim=cursor; }
        now=tip.now;
    }
    require(!options.forced_intent || forced,"visual fork missed the registered request");
    wp6b::check_ledgers(session.world());
    const auto tip=session.world().snapshot();
    out << "],\"events\":[" << events.str() << "],\"motions\":[" << motions.str()
        << "],\"omitted_events\":" << omitted_events << ",\"omitted_motions\":" << omitted_motions
        << ",\"ledgers_checked\":true,\"state\":\"" << hex64(tip.state_hash)
        << "\",\"trace\":\"" << hex64(tip.trace_hash) << '\"';
    if (options.relay) out << ",\"decisions\":[" << decisions.str() << "],\"omitted_decisions\":" << omitted_decisions
        << ",\"omitted_care\":" << omitted_care << ",\"forced_exact\":" << forced;
    out << '}';
}
}

static void export_study(std::span<const std::uint8_t> bytes,AntRef worker,SimTime span,std::ostream& out,
                         bool relay,std::optional<VisualChoice> pair) {
    const auto open=[&] {
        RuntimeLimits limits; limits.committed_events=1000000;
        WorldRuntime world(worker.world,0,{},limits); world.restore_snapshot(bytes);
        require(world.summary().world==worker.world,"visual input world differs");
        return world;
    };
    auto world=open();
    const auto begin=world.summary().now;
    require(span.milliseconds>0 && span.milliseconds<=6*86400000 &&
        begin.milliseconds<=INT64_MAX-span.milliseconds,"visual duration exceeds capture budget");
    const auto end=SimTime{begin.milliseconds+span.milliseconds};
    const auto sample_ms=span.milliseconds>4*86400000 ? 2*frame_ms : frame_ms;
    out << std::setprecision(17) << "{\"schema\":\"antworld.native-renewal.replay.v1\",\"world\":\"" << worker.world.str()
        << "\",\"physics\":157,\"worker\":" << worker.id.value << ",\"begin_ms\":" << begin.milliseconds
        << ",\"end_ms\":" << end.milliseconds << ",\"frame_interval_ms\":" << sample_ms << ',';
    environment(out,world,worker);
    if (relay) out << ",\"relay\":true";
    if (pair) out << ",\"paired_decision\":" << pair->source.value;
    out << ",\"arms\":{\"native\":";
    arm(out,std::move(world),worker,end,{false,relay,pair ? pair->source : ScheduledId{},
        pair ? std::optional{pair->intents[0]} : std::nullopt},sample_ms);
    out << ",\"rule\":";
    arm(out,open(),worker,end,{!pair,relay,pair ? pair->source : ScheduledId{},
        pair ? std::optional{pair->intents[1]} : std::nullopt},sample_ms);
    out << "}}\n";
}

void export_visual(std::span<const std::uint8_t> bytes,AntRef worker,SimTime span,std::ostream& out) {
    export_study(bytes,worker,span,out,false,{});
}

void export_relay_visual(std::span<const std::uint8_t> bytes,AntRef worker,SimTime span,std::ostream& out,
                         std::optional<VisualChoice> pair) {
    export_study(bytes,worker,span,out,true,pair);
}
}
