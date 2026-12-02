#include "native_worker_study.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <iomanip>
#include <map>
#include <ostream>
#include <sstream>

namespace antworld::native_study {
namespace {
using wp6b::require;
constexpr std::int64_t one_day_ms=86400000;
constexpr std::int64_t advance_slice_ms=600000;
constexpr std::int64_t intervention_span_ms=900000;
constexpr std::int64_t capacity_span_ms=3600000;
constexpr std::size_t retained_facts=2048;
constexpr std::size_t decision_sample_limit=20;
constexpr std::size_t event_sample_per_kind=3;

WorldRuntime restore(std::span<const std::uint8_t> compact, AntRef worker) {
    RuntimeLimits limits;
    limits.committed_events=1000000;
    WorldRuntime world(worker.world,0,{},limits);
    world.restore_snapshot(compact);
    require(world.summary().world==worker.world,"study snapshot belongs to a different world");
    return world;
}

struct Decision {
    NativeWorkerRequest request;
    NativeWorkerIntent selected;
};

struct BranchCut {
    NativeWorkerRequest request;
    std::vector<std::uint8_t> compact;
};

struct Witness {
    EventId debit, intake, uptake, supply;
    ResourceId water_source;
    EntityId recipient;
    SimTime took, absorbed, supplied;
    FoodMass dose;
    std::uint64_t body_water_ug{}, ration_lipid_ug{};
    bool wick{};
};

struct WaterSequence {
    WorldEvent intake;
    EventId debit;
    std::optional<WorldEvent> uptake;
};

using Position = std::array<double,3>;
Position point(PositionM position) { return {position.x,position.y,position.z}; }

struct PathTrace {
    struct Reversal { WorldEvent move; WorldEvent decision; Position from; };
    Position last, previous;
    bool moved{};
    std::uint64_t reversals{}, surface_entries{}, nest_entries{}, untracked_edges{};
    std::map<std::pair<Position,Position>,std::uint64_t> edges;
    std::array<WorldEvent,8> recent_wakes{};
    std::size_t wake_count{};
    std::vector<Reversal> reversal_samples;
    std::vector<double> excursion_minima;
    double lowest_y{};

    explicit PathTrace(PositionM initial) : last(point(initial)), previous(last) {}

    void step(const WorldEvent& fact, double surface_y) {
        const auto next=point(fact.position);
        if (last==next) return;
        if (next==previous && moved) {
            ++reversals;
            if (wake_count && reversal_samples.size()<12)
                reversal_samples.push_back({fact,recent_wakes[(wake_count-1)%recent_wakes.size()],last});
        }
        if (last[1]<surface_y && next[1]>=surface_y) {
            ++surface_entries;
            if (excursion_minima.size()<24) excursion_minima.push_back(lowest_y);
        }
        if (last[1]>=surface_y && next[1]<surface_y) {
            ++nest_entries;
            lowest_y=surface_y;
        }
        lowest_y=std::min(lowest_y,next[1]);
        const auto key=std::pair{std::min(last,next),std::max(last,next)};
        if (edges.size()>=4096 && !edges.contains(key)) ++untracked_edges;
        else ++edges[key];
        previous=last;
        last=next;
        moved=true;
    }
};

// Event order is known. Provenance of molecules in an already mixed crop is unavailable.
struct MicroTrace {
    AntRef worker;
    EventId cursor;
    SimTime from;
    double surface_y_m{};
    std::uint64_t direct_water_ug{}, absorbed_water_ug{}, liquid_carried_water_ug{}, positive_gifts{}, paid_brood{}, deaths{};
    std::uint64_t world_food_transactions{};
    std::uint64_t moves{}, underground_moves{};
    EventId first_underground_move;
    std::optional<WorldEvent> collected;
    std::uint64_t collected_water_remaining{};
    std::array<std::optional<WaterSequence>,2> sequences;
    std::array<std::uint64_t,2> completed_counts{};
    std::vector<Witness> completed;
    std::array<std::array<std::uint64_t,5>,4> care{};
    std::array<std::uint64_t,static_cast<std::size_t>(Outcome::InsufficientEnergy)+1> rejection{};
    std::array<std::uint64_t,9> sample_counts{};
    std::vector<WorldEvent> samples;
    std::optional<PathTrace> path;

    MicroTrace(AntRef subject, EventId after, SimTime begin={}, double surface_y=0)
        : worker(subject), cursor(after), from(begin), surface_y_m(surface_y) {}

    void collect(const WorldRuntime& world) {
        const auto tip=world.summary().committed_events;
        while (cursor.value<tip) {
            const auto page=world.events_after(cursor,512);
            require(!page.empty(),"microscopy window exceeds retained native history");
            for (const auto& fact:page) {
                require(fact.id.value==cursor.value+1,"missing committed microscopy fact");
                cursor=fact.id;
                if (fact.time<from) continue;
                if ((fact.kind==FactKind::FoodCollected || fact.kind==FactKind::FoodDelivered) && fact.transferred.total_ug())
                    ++world_food_transactions;
                if (fact.actor==worker.id) record(fact);
            }
        }
    }

    void sample(const WorldEvent& fact, std::size_t category) {
        if (sample_counts[category]++<event_sample_per_kind) samples.push_back(fact);
    }

    void acquired(const WorldEvent& fact, EventId debit, bool wick) {
        auto& sequence=sequences[wick ? 0U : 1U];
        if (!sequence || fact.time.milliseconds-sequence->intake.time.milliseconds>one_day_ms)
            sequence=WaterSequence{fact,debit,{}};
    }

    void record(const WorldEvent& fact) {
        switch (fact.kind) {
        case FactKind::WorkerWaterIngested:
            direct_water_ug+=fact.transferred.water_ug;
            acquired(fact,fact.id,true);
            sample(fact,0);
            break;
        case FactKind::PhysiologyUpdated: case FactKind::FoundingBoundaryUptake:
            absorbed_water_ug+=fact.transferred.water_ug;
            if (fact.transferred.water_ug) {
                for (auto& sequence:sequences) {
                    if (sequence && fact.time.milliseconds-sequence->intake.time.milliseconds<=one_day_ms && !sequence->uptake)
                        sequence->uptake=fact;
                }
                sample(fact,1);
            }
            break;
        case FactKind::FoodCollected:
            collected=fact;
            collected_water_remaining=fact.transferred.water_ug;
            break;
        case FactKind::FoodDelivered:
            collected.reset();
            break;
        case FactKind::CargoIngested:
            liquid_carried_water_ug+=fact.transferred.water_ug;
            if (fact.transferred.water_ug) {
                if (fact.resource.value && collected && collected->resource==fact.resource &&
                    fact.transferred.water_ug<=collected_water_remaining) {
                    acquired(fact,collected->id,false);
                    collected_water_remaining-=fact.transferred.water_ug;
                }
                sample(fact,2);
            }
            break;
        case FactKind::NutritionTransferred: case FactKind::FoundingRation: {
            const bool brood=fact.kind==FactKind::FoundingRation;
            const auto lipid=brood ? fact.random_value : 0;
            if (fact.transferred.carbs_ug || fact.transferred.protein_ug || lipid) {
                ++positive_gifts;
                if (brood) ++paid_brood;
                sample(fact,brood ? 4U : 3U);
                for (std::size_t i=0;i<sequences.size();++i) {
                    auto& sequence=sequences[i];
                    if (!sequence || !sequence->uptake || fact.time.milliseconds-sequence->intake.time.milliseconds>one_day_ms)
                        continue;
                    const auto& intake=sequence->intake;
                    const auto& uptake=*sequence->uptake;
                    if (++completed_counts[i]<=event_sample_per_kind)
                        completed.push_back({sequence->debit,intake.id,uptake.id,fact.id,intake.resource,related_individual(fact),
                            intake.time,uptake.time,fact.time,fact.transferred,uptake.transferred.water_ug,lipid,i==0});
                    sequence.reset();
                }
            }
            break;
        }
        case FactKind::AntDied:
            ++deaths;
            sample(fact,5);
            break;
        case FactKind::Moved:
            ++moves;
            if (fact.position.y<surface_y_m) {
                ++underground_moves;
                if (!first_underground_move.value) first_underground_move=fact.id;
            }
            sample(fact,8);
            if (path) path->step(fact,surface_y_m);
            break;
        case FactKind::ForagingDecision:
            if (path) path->recent_wakes[path->wake_count++%path->recent_wakes.size()]=fact;
            break;
        case FactKind::ActionRejected:
            ++rejection.at(static_cast<std::size_t>(fact.outcome));
            sample(fact,6);
            break;
        case FactKind::BiologicalObservation: {
            constexpr std::array acts{CareAct::DepotApproach,CareAct::ApproachNestmate,CareAct::TransferNutrition,CareAct::FeedBrood};
            const auto& observation=fact.observation;
            const auto found=std::find(acts.begin(),acts.end(),observation.act);
            if (found!=acts.end()) {
                ++care.at(static_cast<std::size_t>(found-acts.begin())).at(static_cast<std::size_t>(observation.phase));
                sample(fact,7);
            }
            break;
        }
        default: break;
        }
    }
};

struct Coverage {
    std::array<std::uint64_t,native_worker_site_count> sites{};
    std::array<std::uint64_t,native_worker_intent_count> offered{}, selected{};
    std::uint64_t offer_count{}, drink_share{}, drink_brood{};
    std::vector<Decision> decisions;

    void record(const NativeWorkerRequest& request, NativeWorkerIntent intent) {
        const auto& local=request.local;
        for (std::size_t i=0;i<offered.size();++i) {
            if (local.allows(static_cast<NativeWorkerIntent>(i))) ++offered[i];
        }
        if (local.allows(NativeWorkerIntent::Drink)) {
            drink_share+=local.allows(NativeWorkerIntent::Exchange);
            drink_brood+=local.allows(NativeWorkerIntent::BroodCare);
        }
        ++offer_count;
        ++sites.at(static_cast<std::size_t>(request.site));
        ++selected.at(static_cast<std::size_t>(intent));
        if (decisions.size()<decision_sample_limit) decisions.push_back({request,intent});
    }
};

NativeWorkerIntent local_rule(const NativeWorkerObservation& local) {
    // ENGINEERING_FIXTURE comparator. Inputs are exclusively the controller interface.
    using Intent=NativeWorkerIntent;
    if (local.allows(Intent::Drink) && local.local_water_deficit>0) return Intent::Drink;
    if (local.allows(Intent::Eat) && local.own_hunger) return Intent::Eat;
    constexpr std::array priority{Intent::Exchange,Intent::BroodCare,Intent::Forage,Intent::Drink,
        Intent::Eat,Intent::Excavate,Intent::Rest};
    for (const auto intent:priority) if (local.allows(intent)) return intent;
    throw std::logic_error("rule received an empty candidate mask");
}

void ordinary(WorldRuntime& world, SimTime end, MicroTrace& trace) {
    auto now=world.summary().now;
    while (now<end) {
        now.milliseconds+=std::min(advance_slice_ms,end.milliseconds-now.milliseconds);
        world.advance_to(now);
        trace.collect(world);
    }
}

Coverage controlled(NativeWorkerSession& session, SimTime end, MicroTrace& trace, bool echo,
                    std::optional<BranchCut>* branch=nullptr, Coverage coverage={}) {
    while (const auto request=session.next(end)) {
        if (branch && !*branch && request->site==NativeWorkerSite::LocalNeeds)
            *branch=BranchCut{*request,session.world().resume_snapshot(retained_facts)};
        const auto choice=echo ? request->native_rule : local_rule(request->local);
        session.respond(choice);
        trace.collect(session.world());
        coverage.record(*request,choice);
    }
    trace.collect(session.world());
    return coverage;
}

template<typename T>
void write_array(std::ostream& out, const T& values) {
    const char* separator="";
    out << '[';
    for (const auto& value:values) {
        out << separator << value;
        separator=",";
    }
    out << ']';
}

void report(std::ostream& out, const WorldRuntime& world, const MicroTrace& trace, const Coverage& coverage) {
    const auto tip=world.snapshot();
    const auto body=world.query_physiology(trace.worker).value();
    const auto ant=world.query_ant(trace.worker).value();
    out << "{\"state\":\"" << hex64(tip.state_hash) << "\",\"trace\":\"" << hex64(tip.trace_hash)
        << "\",\"end_fact\":" << tip.committed_events << ",\"alive\":" << ant.alive()
        << ",\"energy_nj\":" << body.body_energy_nj << ",\"hydration_ug\":" << body.hydration_ug
        << ",\"direct_water_ug\":" << trace.direct_water_ug << ",\"absorbed_water_ug\":" << trace.absorbed_water_ug
        << ",\"cargo_water_ug\":" << trace.liquid_carried_water_ug << ",\"positive_gifts\":" << trace.positive_gifts
        << ",\"paid_brood\":" << trace.paid_brood << ",\"deaths\":" << trace.deaths
        << ",\"moves\":" << trace.moves << ",\"underground_moves\":" << trace.underground_moves
        << ",\"first_underground_move\":" << trace.first_underground_move.value
        << ",\"world_food_collection_delivery_facts\":" << trace.world_food_transactions
        << ",\"candidate_reviews\":" << coverage.offer_count << ",\"sites\":";
    write_array(out,coverage.sites);
    out << ",\"offered\":";
    write_array(out,coverage.offered);
    out << ",\"selected\":";
    write_array(out,coverage.selected);
    out << ",\"drink_share\":" << coverage.drink_share << ",\"drink_brood\":" << coverage.drink_brood
        << ",\"rejections\":";
    write_array(out,trace.rejection);
    out << ",\"care\":[";
    for (std::size_t i=0;i<trace.care.size();++i) {
        if (i) out << ',';
        write_array(out,trace.care[i]);
    }
    out << "],\"cycles_by_water_path\":";
    write_array(out,trace.completed_counts);
    out << ",\"cycle_examples\":[";
    const char* separator="";
    for (const auto& witness:trace.completed) {
        out << separator << "{\"debit_fact\":" << witness.debit.value << ",\"wick\":" << witness.wick
            << ",\"facts\":[" << witness.intake.value << ',' << witness.uptake.value << ',' << witness.supply.value
            << "],\"times_ms\":[" << witness.took.milliseconds << ',' << witness.absorbed.milliseconds << ',' << witness.supplied.milliseconds
            << "],\"water_source\":" << witness.water_source.value << ",\"recipient\":" << witness.recipient.value
            << ",\"water_uptake_ug\":" << witness.body_water_ug << ",\"ration_lipid_ug\":" << witness.ration_lipid_ug << ",\"gift_ug\":";
        write_array(out,witness.dose.components());
        out << '}';
        separator=",";
    }
    out << "],\"decisions\":[";
    separator="";
    for (const auto& decision:coverage.decisions) {
        const auto& request=decision.request;
        out << separator << "{\"ms\":" << request.time.milliseconds << ",\"source\":" << request.source.value
            << ",\"site\":" << static_cast<unsigned>(request.site) << ",\"legal\":" << static_cast<unsigned>(request.local.legal)
            << ",\"contact_ready\":" << static_cast<unsigned>(request.local.contact_ready)
            << ",\"native\":" << static_cast<unsigned>(request.native_rule) << ",\"selected\":" << static_cast<unsigned>(decision.selected)
            << ",\"own_fractions\":";
        write_array(out,std::array{request.local.energy,request.local.water,request.local.crop_carbs,request.local.crop_protein,
            request.local.crop_water,request.local.local_water_deficit});
        out << ",\"own_hunger\":" << request.local.own_hunger;
        out << '}';
        separator=",";
    }
    out << "],\"event_samples\":[";
    separator="";
    for (const auto& fact:trace.samples) {
        out << separator << "{\"fact\":" << fact.id.value << ",\"ms\":" << fact.time.milliseconds << ",\"source\":" << fact.source.value
            << ",\"kind\":" << static_cast<unsigned>(fact.kind) << ",\"outcome\":" << static_cast<unsigned>(fact.outcome)
            << ",\"recipient\":" << related_individual(fact).value << ",\"resource\":" << fact.resource.value << ",\"position_m\":";
        write_array(out,std::array{fact.position.x,fact.position.y,fact.position.z});
        out << ",\"mass_ug\":";
        write_array(out,fact.transferred.components());
        if (fact.kind==FactKind::BiologicalObservation)
            out << ",\"act\":" << static_cast<unsigned>(fact.observation.act) << ",\"phase\":" << static_cast<unsigned>(fact.observation.phase);
        out << '}';
        separator=",";
    }
    out << ']';
    if (trace.path) {
        const auto& path=*trace.path;
        const auto peak=std::max_element(path.edges.begin(),path.edges.end(),[](const auto& a,const auto& b) {
            return a.second<b.second;
        });
        out << ",\"path\":{\"immediate_reversals\":" << path.reversals << ",\"surface_entries\":" << path.surface_entries
            << ",\"nest_entries\":" << path.nest_entries << ",\"unique_edges\":" << path.edges.size()
            << ",\"untracked_edges\":" << path.untracked_edges << ",\"end_position_m\":";
        write_array(out,point(ant.position));
        out << ",\"end_crop_ug\":";
        write_array(out,body.crop.components());
        if (peak!=path.edges.end()) {
            out << ",\"most_visited_edge\":{\"traversals\":" << peak->second << ",\"a_m\":";
            write_array(out,peak->first.first);
            out << ",\"b_m\":";
            write_array(out,peak->first.second);
            out << '}';
        }
        if (const auto oral=world.query_oral_access(trace.worker)) {
            out << ",\"offered_carbs_ug\":" << oral->offered_carbs_ug << ",\"requested_carbs_ug\":" << oral->requested_carbs_ug
                << ",\"queen_visible\":" << oral->visible << ",\"at_mouth\":" << oral->at_mouth
                << ",\"worker_can_approach\":" << oral->worker_can_approach;
        }
        out << ",\"last_foraging_requests\":[";
        separator="";
        for (auto i=path.wake_count-std::min(path.wake_count,path.recent_wakes.size());i<path.wake_count;++i) {
            const auto& fact=path.recent_wakes[i%path.recent_wakes.size()];
            out << separator << '[' << fact.id.value << ',' << fact.time.milliseconds << ','
                << static_cast<unsigned>(fact.mode) << ',' << static_cast<unsigned>(fact.reason) << ',' << fact.payload << ']';
            separator=",";
        }
        out << "],\"excursion_min_y_m\":";
        write_array(out,path.excursion_minima);
        out << ",\"reversal_samples\":[";
        separator="";
        for (const auto& reversal:path.reversal_samples) {
            out << separator << "{\"fact\":" << reversal.move.id.value << ",\"ms\":" << reversal.move.time.milliseconds
                << ",\"previous_foraging_fact\":" << reversal.decision.id.value << ",\"mode\":" << static_cast<unsigned>(reversal.decision.mode)
                << ",\"reason\":" << static_cast<unsigned>(reversal.decision.reason) << ",\"from_m\":";
            write_array(out,reversal.from);
            out << ",\"to_m\":";
            write_array(out,point(reversal.move.position));
            out << '}';
            separator=",";
        }
        out << "]}";
    }
    out << '}';
}

void paired_branch(std::ostream& out, const BranchCut& cut, AntRef worker, SimTime end) {
    const auto& request=cut.request;
    const auto final=SimTime{request.time.milliseconds+std::min(intervention_span_ms,end.milliseconds-request.time.milliseconds)};
    using Intent=NativeWorkerIntent;
    constexpr std::array priority{Intent::Drink,Intent::Exchange,Intent::BroodCare,Intent::Forage,
        Intent::Eat,Intent::Excavate,Intent::Rest};
    const auto alternate=std::find_if(priority.begin(),priority.end(),[&](Intent candidate) {
        return candidate!=request.native_rule && request.local.allows(candidate);
    });
    require(alternate!=priority.end(),"rewind cut offered no alternative");
    const auto run=[&](Intent response) {
        NativeWorkerSession session(restore(cut.compact,worker),worker,NativeWorkerMode::LocalNeeds);
        const auto base=session.world().summary();
        require(session.next(request.time)==request,"compact rewind changed the original local choice");
        session.respond(response);
        MicroTrace trace(worker,{base.committed_events},request.time);
        Coverage coverage;
        coverage.record(request,response);
        coverage=controlled(session,final,trace,true,nullptr,std::move(coverage));
        wp6b::check_ledgers(session.world());
        report(out,session.world(),trace,coverage);
        return session.world().snapshot().state_hash;
    };
    out << "{\"request_ms\":" << request.time.milliseconds << ",\"scheduled_id\":" << request.source.value
        << ",\"native_intent\":" << static_cast<unsigned>(request.native_rule)
        << ",\"alternate_intent\":" << static_cast<unsigned>(*alternate)
        << ",\"end_ms\":" << final.milliseconds << ",\"full_window\":" << (final.milliseconds-request.time.milliseconds==intervention_span_ms)
        << ",\"native\":";
    const auto baseline=run(request.native_rule);
    out << ",\"alternate\":";
    const auto intervention=run(*alternate);
    out << ",\"state_changed\":" << (baseline!=intervention) << '}';
}
}

void evaluate(std::span<const std::uint8_t> compact, AntRef worker, SimTime span, std::ostream& sink) {
    require(span.milliseconds>0 && span.milliseconds<=max_span_ms,"invalid coupled study horizon");
    auto native=restore(compact,worker);
    const auto start=native.summary();
    const auto ant=native.query_ant(worker);
    require(ant && ant->alive() && ant->stage==LifeStage::Adult,"coupled study requires living focal adult");
    require(start.now.milliseconds<=INT64_MAX-span.milliseconds,"invalid absolute horizon");
    const SimTime end{start.now.milliseconds+span.milliseconds};
    const EventId cursor{start.committed_events};
    MicroTrace ordinary_trace(worker,cursor), echo_trace(worker,cursor), rule_trace(worker,cursor);
    wp6b::check_ledgers(native);
    ordinary(native,end,ordinary_trace);
    wp6b::check_ledgers(native);
    const auto end_state=native.snapshot();
    std::optional<BranchCut> branch;
    std::ostringstream out;
    {
        NativeWorkerSession echo(restore(compact,worker),worker,NativeWorkerMode::LocalNeeds);
        const auto coverage=controlled(echo,end,echo_trace,true,&branch);
        const auto& world=echo.world();
        require(world.snapshot()==end_state && world.resume_snapshot(retained_facts)==native.resume_snapshot(retained_facts),
            "expanded echo changed authoritative state or continuation");
        auto checked=cursor;
        while (checked.value<end_state.committed_events) {
            const auto facts=native.events_after(checked,512);
            require(!facts.empty() && facts==world.events_after(checked,512),"expanded echo changed canonical facts");
            checked=facts.back().id;
        }
        wp6b::check_ledgers(world);
        out << std::boolalpha << std::setprecision(12) << "{\"contract\":" << NativeWorkerSession::expanded_contract_version
            << ",\"world\":\"" << worker.world.str() << "\",\"worker\":" << worker.id.value
            << ",\"start_ms\":" << start.now.milliseconds << ",\"start_fact\":" << cursor.value
            << ",\"end_ms\":" << end.milliseconds << ",\"echo_exact\":true,\"echo\":";
        report(out,world,echo_trace,coverage);
    }
    out << ",\"native\":";
    report(out,native,ordinary_trace,{});
    out << ",\"rule\":";
    {
        NativeWorkerSession comparator(restore(compact,worker),worker,NativeWorkerMode::LocalNeeds);
        const auto coverage=controlled(comparator,end,rule_trace,false);
        wp6b::check_ledgers(comparator.world());
        report(out,comparator.world(),rule_trace,coverage);
    }
    out << ",\"paired_rewind\":";
    if (branch) paired_branch(out,*branch,worker,end);
    else out << "null";
    out << ",\"ledgers_checked\":true}\n";
    sink << out.str();
}

void evaluate_capacity(std::span<const std::uint8_t> compact, AntRef worker, SimTime begin, std::ostream& sink) {
    std::vector<std::uint8_t> cut;
    std::uint64_t cursor{};
    PositionM position;
    FoodMass crop;
    double surface_y{};
    {
        auto world=restore(compact,worker);
        const auto start=world.summary().now;
        require(begin>=start && begin.milliseconds-start.milliseconds<=max_span_ms &&
            begin.milliseconds<=INT64_MAX-capacity_span_ms,"invalid capacity assay time");
        world.advance_to(begin);
        const auto ant=world.query_ant(worker).value();
        const auto physiology=world.query_physiology(worker).value();
        surface_y=world.surface_snapshot().surface.origin_m.y;
        require(ant.alive() && ant.position.y>=surface_y && !ant.carried_food.total_ug() &&
                physiology.crop.total_ug()==physiology.config.crop_capacity_ug,
                "capacity assay did not reach the declared surface, full-crop boundary");
        wp6b::check_ledgers(world);
        cursor=world.summary().committed_events;
        position=ant.position;
        crop=physiology.crop;
        cut=world.resume_snapshot(retained_facts);
    }
    const auto end=SimTime{begin.milliseconds+capacity_span_ms};
    const auto open=[&] { return restore(cut,worker); };
    std::ostringstream out;
    out << std::boolalpha << std::setprecision(12) << "{\"contract\":\"capacity-guard-v1\",\"worker\":" << worker.id.value
        << ",\"world\":\"" << worker.world.str() << "\",\"start_ms\":" << begin.milliseconds
        << ",\"end_ms\":" << end.milliseconds << ",\"start_fact\":" << cursor << ",\"start_position_m\":";
    write_array(out,std::array{position.x,position.y,position.z});
    out << ",\"start_crop_ug\":";
    write_array(out,crop.components());
    constexpr auto capacity=static_cast<std::size_t>(Outcome::Capacity);
    MicroTrace reference(worker,{cursor},begin,surface_y), candidate(worker,{cursor},begin,surface_y);
    reference.path.emplace(position);
    candidate.path.emplace(position);
    {
        auto world=open();
        ordinary(world,end,reference);
        wp6b::check_ledgers(world);
        out << ",\"native\":";
        report(out,world,reference,{});
    }
    {
        NativeWorkerSession guard(open(),worker,NativeWorkerMode::CapacityGuard);
        const auto coverage=controlled(guard,end,candidate,true);
        wp6b::check_ledgers(guard.world());
        out << ",\"guarded\":";
        report(out,guard.world(),candidate,coverage);
    }
    out << ",\"ledgers_checked\":true,\"returned_with_fewer_rejections\":"
        << (reference.rejection[capacity]>=2 && candidate.rejection[capacity]<reference.rejection[capacity] && candidate.underground_moves>0)
        << ",\"resumed_provision\":" << (candidate.positive_gifts>0) << "}\n";
    sink << out.str();
}
}
