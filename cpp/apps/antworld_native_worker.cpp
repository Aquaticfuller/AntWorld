#include "antworld/core/native_worker.hpp"
#include "native_worker_study.hpp"
#include "native_worker_renewal.hpp"
#include "native_worker_visual.hpp"
#include "native_renewal_policy.hpp"
#include "native_worker_steering.hpp"
#include "native_shared_steering.hpp"
#include "wp6b_fixture.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace antworld;
using antworld::wp6b::require;

constexpr std::size_t retained_facts=2048;
constexpr std::int64_t max_qualification_horizon=172800000;
constexpr std::int64_t reference_slice=600000;
constexpr std::size_t max_trial_facts=1000000;
constexpr std::array kinds{FactKind::AutonomyDecision,FactKind::ForagingStarted,FactKind::FoodCollected,
    FactKind::FoodDelivered,FactKind::WorkerWaterIngested,FactKind::CargoIngested,FactKind::NutritionTransferred,
    FactKind::FoundingRation,FactKind::PhysiologyUpdated,FactKind::FoundingBoundaryUptake,FactKind::Moved,
    FactKind::SoilExcavated,FactKind::SoilDropped,FactKind::AntDied};
constexpr std::array names{"autonomy", "started", "collected", "delivered", "direct_water", "cargo_ingested",
    "transferred", "founding_ration", "physiology", "boundary_uptake", "moved", "dug", "dropped", "died"};

std::uint64_t number(std::string_view text) {
    std::uint64_t result{};
    const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),result);
    require(error==std::errc{} && end==text.data()+text.size(),"expected an unsigned integer");
    return result;
}

struct Input {
    AntRef worker;
    std::vector<std::uint8_t> bytes;

    [[nodiscard]] WorldRuntime open() const {
        RuntimeLimits limits;
        limits.committed_events=max_trial_facts;
        WorldRuntime world(worker.world,0,{},limits);
        world.restore_snapshot(bytes);
        require(world.summary().world==worker.world,"world id differs from compact snapshot");
        return world;
    }
};

Input read(const std::filesystem::path& path, AntRef worker) {
    const auto size=std::filesystem::file_size(path);
    require(size && size<=RuntimeLimits{}.checkpoint_bytes,"invalid compact snapshot size");
    Input input{worker,std::vector<std::uint8_t>(static_cast<std::size_t>(size))};
    std::ifstream file(path,std::ios::binary);
    file.read(reinterpret_cast<char*>(input.bytes.data()),static_cast<std::streamsize>(input.bytes.size()));
    require(file && file.peek()==std::char_traits<char>::eof(),"could not read compact snapshot");
    return input;
}

void advance(WorldRuntime& world, SimTime end) {
    auto now=world.summary().now;
    while (now<end) {
        now.milliseconds+=std::min(reference_slice,end.milliseconds-now.milliseconds);
        world.advance_to(now);
    }
}

struct Stats {
    static constexpr auto original_intents=static_cast<std::size_t>(NativeWorkerIntent::Drink);
    std::uint64_t offers{}, alternatives{};
    std::array<std::uint64_t,1U<<original_intents> masks{};
    std::array<std::uint64_t,original_intents> chosen{};
    std::array<std::uint64_t,2> sites{};
    bool invalid_atomic{};
    std::optional<NativeWorkerRequest> first;
};

Stats run(NativeWorkerSession& session, SimTime end, bool intervene) {
    Stats stats;
    while (const auto request=session.next(end)) {
        auto choice=request->native_rule;
        if (!stats.first) {
            stats.first=request;
            const auto before=session.world().resume_snapshot(retained_facts);
            const auto rejects=[&](NativeWorkerIntent candidate) {
                try { session.respond(candidate); }
                catch (const std::invalid_argument&) {
                    return session.world().resume_snapshot(retained_facts)==before && session.next(end)==request;
                }
                return false;
            };
            stats.invalid_atomic=rejects(static_cast<NativeWorkerIntent>(native_worker_intent_count));
            for (std::size_t index=0;index<native_worker_intent_count;++index) {
                const auto candidate=static_cast<NativeWorkerIntent>(index);
                if (!request->local.allows(candidate)) {
                    stats.invalid_atomic=stats.invalid_atomic && rejects(candidate);
                    break;
                }
            }
            require(stats.invalid_atomic,"an invalid response changed the decision boundary");
            if (intervene) {
                for (std::size_t index=0;index<native_worker_intent_count;++index) {
                    const auto other=static_cast<NativeWorkerIntent>(index);
                    if (other!=choice && request->local.allows(other)) {
                        choice=other;
                        ++stats.alternatives;
                        break;
                    }
                }
                require(stats.alternatives==1,"worker request did not offer an alternate intent");
            }
        }
        session.respond(choice);
        ++stats.offers;
        ++stats.masks[request->local.legal];
        ++stats.chosen[static_cast<std::size_t>(choice)];
        ++stats.sites[static_cast<std::size_t>(request->site)];
    }
    return stats;
}

template<typename Values>
void array(std::ostream& out, const Values& values) {
    out << '[';
    bool separator=false;
    for (const auto value:values) {
        if (separator) out << ',';
        out << value;
        separator=true;
    }
    out << ']';
}

void report(std::ostream& out, const WorldRuntime& world, AntRef worker, EventId begin, const Stats& stats) {
    const auto tip=world.snapshot();
    const auto adult=world.query_ant(worker).value();
    const auto body=world.query_physiology(worker).value();
    const auto founder=world.query_ant({worker.world,body.mother}).value();
    const auto founder_body=world.query_physiology({worker.world,body.mother}).value();
    std::array<std::uint64_t,kinds.size()> counts{};
    std::array<std::uint64_t,kinds.size()> related_counts{};
    std::array<FoodMass,kinds.size()> masses{};
    std::uint64_t trips=0, positive_food_transactions=0;
    bool trip=false, collected=false;
    std::vector<WorldEvent> witnesses;
    std::array<bool,kinds.size()> witnessed{};
    auto cursor=begin;
    while (cursor.value<tip.committed_events) {
        const auto page=world.events_after(cursor,512);
        require(!page.empty() && page.front().id.value==cursor.value+1,"committed window is incomplete");
        for (const auto& fact:page) {
            require(fact.id.value==cursor.value+1,"committed window skipped a fact");
            cursor=fact.id;
            const auto which=std::find(kinds.begin(),kinds.end(),fact.kind);
            if (which==kinds.end()) continue;
            const auto index=static_cast<std::size_t>(which-kinds.begin());
            if ((fact.kind==FactKind::FoodCollected || fact.kind==FactKind::FoodDelivered) && fact.transferred.total_ug())
                ++positive_food_transactions;
            if (related_individual(fact)==worker.id) ++related_counts[index];
            if (fact.actor!=worker.id) continue;
            ++counts[index];
            const auto amount=fact.transferred;
            auto& mass=masses[index];
            mass.carbs_ug+=amount.carbs_ug;
            mass.protein_ug+=amount.protein_ug;
            mass.water_ug+=amount.water_ug;
            mass.other_ug+=amount.other_ug;
            if (!witnessed[index]) {
                witnesses.push_back(fact);
                witnessed[index]=true;
            }
            if (fact.kind==FactKind::ForagingStarted) { trip=true; collected=false; }
            if (fact.kind==FactKind::FoodCollected && amount.total_ug()) collected=true;
            if (fact.kind==FactKind::FoodDelivered && amount.total_ug() && trip && collected) {
                ++trips;
                trip=false;
            }
        }
    }
    out << "{\"state_hash\":\"" << hex64(tip.state_hash) << "\",\"trace_hash\":\"" << hex64(tip.trace_hash)
        << "\",\"facts\":" << tip.committed_events-begin.value << ",\"worker_alive\":" << adult.alive()
        << ",\"worker_energy_nj\":" << body.body_energy_nj << ",\"worker_water_ug\":" << body.hydration_ug
        << ",\"founder_alive\":" << founder.alive() << ",\"founder_energy_nj\":" << founder_body.body_energy_nj
        << ",\"founder_water_ug\":" << founder_body.hydration_ug << ",\"worker_started_collected_delivered_sequences\":" << trips
        << ",\"world_food_collection_delivery_facts\":" << positive_food_transactions
        << ",\"offers\":" << stats.offers << ",\"alternate_responses\":" << stats.alternatives
        << ",\"invalid_rejection_atomic\":" << stats.invalid_atomic << ",\"masks\":";
    array(out,stats.masks);
    out << ",\"responses\":";
    array(out,stats.chosen);
    out << ",\"offers_by_site\":";
    array(out,stats.sites);
    if (stats.first) {
        out << ",\"first_request\":{\"time_ms\":" << stats.first->time.milliseconds
            << ",\"scheduled_id\":" << stats.first->source.value << ",\"site\":" << static_cast<unsigned>(stats.first->site)
            << ",\"mask\":" << static_cast<unsigned>(stats.first->local.legal)
            << ",\"native_response\":" << static_cast<unsigned>(stats.first->native_rule) << '}';
    }
    out << ",\"actor_facts\":{";
    for (std::size_t i=0;i<kinds.size();++i) {
        if (i) out << ',';
        out << '"' << names[i] << "\":{\"count\":" << counts[i] << ",\"mass_ug\":";
        array(out,masses[i].components());
        out << ",\"subject_is_recipient_or_target\":" << related_counts[i] << '}';
    }
    out << "},\"first_actor_facts\":[";
    bool separator=false;
    for (const auto& fact:witnesses) {
        if (separator) out << ',';
        const auto index=static_cast<std::size_t>(std::find(kinds.begin(),kinds.end(),fact.kind)-kinds.begin());
        out << "{\"kind\":\"" << names[index] << "\",\"fact_id\":" << fact.id.value
            << ",\"time_ms\":" << fact.time.milliseconds << ",\"scheduled_id\":" << fact.source.value
            << ",\"related_ant\":" << related_individual(fact).value << ",\"resource\":" << fact.resource.value
            << ",\"position_m\":";
        array(out,std::array{fact.position.x,fact.position.y,fact.position.z});
        out << ",\"mass_ug\":";
        array(out,fact.transferred.components());
        out << '}';
        separator=true;
    }
    out << "]}";
}

int qualify(const Input& input, std::int64_t span) {
    const auto initial=input.open().snapshot();
    require(initial.now.milliseconds<=INT64_MAX-span,"invalid continuation time");
    const auto end=SimTime{initial.now.milliseconds+span};
    const auto cursor=EventId{initial.committed_events};
    std::vector<std::uint8_t> expected;
    WorldSnapshot reference;
    Stats echo;
    std::ostringstream arms;
    arms << std::boolalpha << std::setprecision(17);
    {
        auto baseline=input.open();
        const auto ant=baseline.query_ant(input.worker);
        require(ant && ant->stage==LifeStage::Adult,"qualification starts with a living adult worker");
        wp6b::check_ledgers(baseline);
        advance(baseline,end);
        NativeWorkerSession same(input.open(),input.worker);
        echo=run(same,end,false);
        wp6b::check_ledgers(baseline);
        wp6b::check_ledgers(same.world());
        expected=baseline.resume_snapshot(retained_facts);
        reference=baseline.snapshot();
        require(same.world().resume_snapshot(retained_facts)==expected,"interface echo changed compact continuation bytes");
        require(same.world().checkpoint_frame()==baseline.checkpoint_frame(),"interface echo changed frame bytes");
        require(same.world().snapshot()==reference,"interface echo changed native hashes");
        auto checked=cursor;
        while (checked.value<reference.committed_events) {
            const auto facts=baseline.events_after(checked,512);
            require(!facts.empty() && facts==same.world().events_after(checked,512),"interface echo changed committed facts");
            checked=facts.back().id;
        }
        arms << ",\"native\":";
        report(arms,baseline,input.worker,cursor,{});
        arms << ",\"echo\":";
        report(arms,same.world(),input.worker,cursor,echo);
    }
    {
        const auto split=SimTime{initial.now.milliseconds+span/2};
        auto restored=input.open();
        std::uint64_t earlier_offers{};
        {
            NativeWorkerSession first(input.open(),input.worker);
            earlier_offers=run(first,split,false).offers;
            restored.restore_snapshot(first.world().resume_snapshot(retained_facts));
        }
        NativeWorkerSession continued(std::move(restored),input.worker);
        const auto late=run(continued,end,false);
        const auto recovered=continued.world().snapshot();
        require(earlier_offers+late.offers==echo.offers && continued.world().resume_snapshot(retained_facts)==expected &&
            recovered.trace_hash==reference.trace_hash,"compact restore or another advance boundary changed continuation");
        wp6b::check_ledgers(continued.world());
    }

    NativeWorkerSession alternate(input.open(),input.worker);
    const auto intervention=run(alternate,end,true);
    wp6b::check_ledgers(alternate.world());
    std::cout << std::boolalpha << std::setprecision(17) << "{\"contract\":" << NativeWorkerSession::contract_version
        << ",\"world\":\"" << input.worker.world.str() << "\",\"worker\":" << input.worker.id.value
        << ",\"start_ms\":" << initial.now.milliseconds << ",\"end_ms\":" << end.milliseconds
        << ",\"start_fact\":" << cursor.value << ",\"cut_state_hash\":\"" << hex64(initial.state_hash)
        << "\",\"cut_trace_hash\":\"" << hex64(initial.trace_hash)
        << "\",\"echo_matches\":true,\"restore_matches\":true,\"ledgers_checked\":true"
        << ",\"interface_exercised\":" << (echo.offers!=0)
        << ",\"alternate_changed_state\":" << (alternate.world().snapshot().state_hash!=reference.state_hash)
        << arms.str() << ",\"one_alternate\":";
    report(std::cout,alternate.world(),input.worker,cursor,intervention);
    std::cout << "}\n";
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc==2 && std::string_view(argv[1])=="shared-steering-check") {
            native_steering::verify_shared_policy();
            std::cout << "Shared native steering reflection and legality checks passed\n";
            return 0;
        }
        if (argc==3 && std::string_view(argv[1])=="steering-policy-init") {
            std::cout << "antworld-native-steering-weights-v1\n";
            native_renewal::Policy(number(argv[2])).write(std::cout);
            return 0;
        }
        if ((argc==3 || argc==4) && std::string_view(argv[1])=="steering-policy-update") {
            std::ifstream weights(argv[2]);
            std::string header;
            std::getline(weights,header);
            require(header=="antworld-native-steering-weights-v1","invalid steering training model envelope");
            std::cout << "antworld-native-steering-weights-v1\n";
            native_renewal::update_policy(weights,std::cin,std::cout,argc==4 ? number(argv[3]) : 1);
            return 0;
        }
        if (argc==2 && std::string_view(argv[1])=="renewal-policy-check") {
            native_renewal::verify_policy();
            std::cout << "Native renewal masked policy checks passed\n";
            return 0;
        }
        if (argc==3 && std::string_view(argv[1])=="renewal-policy-init") {
            native_renewal::Policy(number(argv[2])).write(std::cout);
            return 0;
        }
        if (argc==3 && std::string_view(argv[1])=="renewal-policy-update") {
            std::ifstream weights(argv[2],std::ios::binary);
            require(static_cast<bool>(weights),"weights file is unavailable");
            native_renewal::update_policy(weights,std::cin,std::cout);
            return 0;
        }
        const bool model=argc==8 && std::string_view(argv[5])=="renewal-policy";
        const bool coupled=argc==6 && std::string_view(argv[5])=="coupled";
        const bool capacity=argc==6 && std::string_view(argv[5])=="capacity";
        const bool renewal=argc==6 && std::string_view(argv[5])=="renewal";
        const bool switching=argc==7 && std::string_view(argv[5])=="renewal-switch";
        const bool relay=switching || (argc==7 && std::string_view(argv[5])=="renewal-relay");
        const bool visual=argc==6 && std::string_view(argv[5])=="renewal-view";
        const bool relay_visual=argc==6 && std::string_view(argv[5])=="renewal-relay-view";
        const bool choice_visual=argc==9 && std::string_view(argv[5])=="renewal-choice-view";
        const bool directional=argc==7 && std::string_view(argv[6])=="directional";
        const bool water_visual=(argc==6 || directional) && std::string_view(argv[5])=="water-search-view";
        const bool water_echo=(argc==6 || directional) && std::string_view(argv[5])=="water-search-echo-view";
        const bool water_restore=(argc==6 || directional) && std::string_view(argv[5])=="water-search-restore-check";
        const bool relay_cut=argc==8 && std::string_view(argv[5])=="renewal-cut-at";
        const bool steering_plan=argc==7 && std::string_view(argv[5])=="steering-plan";
        const bool steering_release=argc==7 && std::string_view(argv[5])=="steering-release";
        const bool steering=argc>=8 && argc<=10 && std::string_view(argv[5])=="steering";
        require(steering_plan || steering_release || steering || model || relay || relay_cut || choice_visual ||
            water_visual || water_echo || water_restore || argc==5 ||
            (argc==6 && (std::string_view(argv[5])=="qualify" || coupled || capacity || renewal || visual || relay_visual)),
            "usage: antworld_native_worker COMPACT_SNAPSHOT WORLD_ID WORKER_ID HORIZON_MS [qualify|coupled|renewal|renewal-view|renewal-policy WEIGHTS SEED]; "
            "or use water-search-view, water-search-echo-view, steering-plan OUT or steering PLACEMENT CONTROLLER [WEIGHTS SEED]; "
            "use ABSOLUTE_CUT_MS capacity for the one-hour capacity assay");
        const auto horizon=number(argv[4]);
        const auto limit=capacity ? INT64_MAX : (model || renewal || relay || relay_cut || visual || relay_visual || choice_visual ||
                                                water_visual || water_echo)
            ? native_renewal::horizon_limit_ms :
            coupled ? native_study::max_span_ms : max_qualification_horizon;
        require(horizon && horizon<=static_cast<std::uint64_t>((steering || steering_release) ? 600000 : limit),
            "invalid qualification horizon");
        const auto input=read(argv[1],{WorldId::parse(argv[2]),{number(argv[3])}});
        if (steering_plan) {
            require(!std::filesystem::exists(argv[6]),"steering plan output already exists");
            std::ofstream cut(argv[6],std::ios::binary);
            require(static_cast<bool>(cut),"steering plan output is unavailable");
            auto world=input.open();
            native_steering::prepare(world,input.worker,{static_cast<std::int64_t>(horizon)},cut,std::cout);
            return 0;
        }
        if (steering_release) {
            require(!std::filesystem::exists(argv[6]),"released cut output already exists");
            std::ofstream released(argv[6],std::ios::binary);
            require(static_cast<bool>(released),"released cut output is unavailable");
            auto world=input.open();
            native_steering::rollout(world,input.worker,{static_cast<std::int64_t>(horizon)},"competition","native",
                                     nullptr,0,std::cout,&released);
            return 0;
        }
        if (steering) {
            const std::string_view placement=argv[6], arm=argv[7];
            const auto shared=placement=="paired-cue" || placement=="paired-mirror" ||
                placement=="paired-steady" || placement=="competition";
            require(shared || placement=="cue" || placement=="sham" || placement=="mirror","invalid steering source placement");
            require(shared ? (argc==10 ? arm=="shared-mlp" : argc==9 ? arm=="probe" && number(argv[8])<4 :
                arm=="native" || arm=="cue-rule") :
                argc==10 ? arm=="mlp" || arm=="sample" || arm=="cue-mlp" || arm=="reflect-mlp" :
                argc==9 ? arm=="probe" && number(argv[8])<4 : arm=="native" || arm=="rule" || arm=="cue-rule",
                "invalid steering controller");
            std::ifstream weights;
            if (argc==10) {
                weights.open(argv[8]);
                require(static_cast<bool>(weights),"steering weights file is unavailable");
            }
            if (shared && argc==10) require(number(argv[9])==0,"shared steering uses a fixed runtime policy");
            auto world=input.open();
            native_steering::rollout(world,input.worker,{static_cast<std::int64_t>(horizon)},placement,arm,
                argc==10 ? &weights : nullptr,argc>=9 ? number(argv[argc-1]) : 0,std::cout);
            return 0;
        }
        if (model) {
            std::ifstream weights(argv[6],std::ios::binary);
            require(static_cast<bool>(weights),"weights file is unavailable");
            const auto seed=std::string_view(argv[7])=="greedy" ? std::nullopt : std::optional{number(argv[7])};
            native_renewal::evaluate_policy(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},weights,seed,std::cout);
            return 0;
        }
        if (capacity) {
            native_study::evaluate_capacity(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},std::cout);
            return 0;
        }
        if (renewal) {
            native_renewal::evaluate(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},std::cout,&std::cerr);
            return 0;
        }
        if (relay) {
            native_renewal::evaluate_relay(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},argv[6],
                                          std::cout,&std::cerr,switching);
            return 0;
        }
        if (relay_cut) {
            require(!std::filesystem::exists(argv[7]),"relay boundary output already exists");
            std::ofstream cut(argv[7],std::ios::binary);
            require(static_cast<bool>(cut),"relay boundary output is unavailable");
            native_renewal::capture_relay_cut(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},{number(argv[6])},cut);
            return 0;
        }
        if (visual) {
            native_renewal::export_visual(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},std::cout);
            return 0;
        }
        if (water_visual || water_echo) {
            native_renewal::export_water_search_visual(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},
                                                      std::cout,water_echo,directional);
            return 0;
        }
        if (water_restore) {
            native_renewal::check_water_search_restore(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},
                                                       std::cout,directional);
            return 0;
        }
        if (relay_visual || choice_visual) {
            std::optional<native_renewal::VisualChoice> choice;
            if (choice_visual) {
                const auto source=number(argv[6]), first=number(argv[7]), second=number(argv[8]);
                require(source && first!=second && first<native_worker_intent_count && second<native_worker_intent_count,
                        "invalid paired nutrition visual request");
                choice=native_renewal::VisualChoice{{source},{static_cast<NativeWorkerIntent>(first),static_cast<NativeWorkerIntent>(second)}};
            }
            native_renewal::export_relay_visual(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},std::cout,choice);
            return 0;
        }
        if (!coupled) return qualify(input,static_cast<std::int64_t>(horizon));
        native_study::evaluate(input.bytes,input.worker,{static_cast<std::int64_t>(horizon)},std::cout);
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
