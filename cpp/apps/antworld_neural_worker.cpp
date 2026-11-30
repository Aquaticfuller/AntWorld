#include "worker_pilot_learning.hpp"

#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace antworld;
using namespace antworld::neural_worker;

Split parse_split(std::string_view name) {
    for (const auto split:{Split::Gate,Split::Train,Split::Development,Split::Blind,Split::Control})
        if (split_name(split)==name) return split;
    throw std::invalid_argument("unknown worker pilot case split");
}

Ablation parse_ablation(std::string_view name) {
    if (name=="full") return Ablation::None;
    if (name=="no-memory") return Ablation::Memory;
    if (name=="no-food-cue") return Ablation::FoodCue;
    throw std::invalid_argument("unknown worker pilot ablation");
}

unsigned parse_index(std::string_view value) {
    unsigned number{};
    const auto parsed=std::from_chars(value.data(),value.data()+value.size(),number);
    if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())
        throw std::invalid_argument("expected a nonnegative integer");
    return number;
}

void manifest() {
    std::cout << "split,family,index,world_seed,width,height,cell_m,origin_x_m,origin_z_m,depot_x,depot_z,"
                 "source_x,source_z,carbs_ug,water_ug,energy_nj,static_path_cells,trip_bound,blocked_cells\n";
    for (const auto split:{Split::Gate,Split::Train,Split::Development,Split::Blind,Split::Control}) {
        for (const auto& c:cases(split)) {
            const auto oracle=feasibility(c);
            std::cout << split_name(split) << ',' << c.family << ',' << c.index << ',' << c.seed << ','
                      << c.surface.width << ',' << c.surface.height << ',' << c.surface.cell_size_m << ','
                      << c.surface.origin_m.x << ',' << c.surface.origin_m.z << ',' << c.depot.x << ',' << c.depot.z << ','
                      << c.food.x << ',' << c.food.z << ',' << c.stock.carbs_ug << ',' << c.stock.water_ug << ','
                      << c.energy_nj << ',' << oracle.path_cells << ',' << oracle.load_count << ',';
            for (const auto cell:c.blocked) std::cout << cell.x << ':' << cell.z << '|';
            std::cout << '\n';
        }
    }
}

struct FixedPolicy {
    std::string_view kind;
    std::optional<Mlp> model;
    explicit FixedPolicy(std::string_view source)
        : kind(source=="rule" || source=="random" ? source : "mlp") {
        if (kind=="mlp") model=Mlp::load(std::string(source));
    }
    WorkerIntent choose(const WorkerPilotObservation& local, Rng& rng) const {
        if (model) return model->choose(local,rng);
        return kind=="rule" ? rule(local,rng) : random_policy(local,rng);
    }
};

Rng policy_stream(const Case& c) {
    return Rng(c.seed^UINT64_C(0x745fecf7ae215f0b));
}

void evaluate(Split split,const FixedPolicy& policy,Ablation ablation) {
    std::cout << "split,family,index,world_seed,policy,oracle_trips,choices,moves,collections,rejections,deliveries,"
                 "first_ms,second_ms,third_ms,end_ms,stored_carbs_ug,stored_water_ug,energy_paid_nj,stock_exhausted,"
                 "terminal,death_cause,events,state_hash,trace_hash\n";
    for (const auto& c:cases(split)) {
        auto rng=policy_stream(c);
        const auto r=run(c,[&](const auto& obs){return policy.choose(obs,rng);},ablation);
        std::cout << split_name(split) << ',' << c.family << ',' << c.index << ',' << c.seed << ',' << policy.kind << ','
                  << feasibility(c).load_count << ',' << r.choices << ',' << r.moves << ',' << r.collects << ',' << r.rejects
                  << ',' << r.trips.size();
        for (std::size_t i=0;i<3;++i)
            std::cout << ',' << (r.trips.size()>i ? r.trips[i].delivered_at.milliseconds : -1);
        std::cout << ',' << r.end_ms << ',' << r.stored.carbs_ug << ',' << r.stored.water_ug << ',' << r.paid_energy_nj
                  << ',' << r.stock_exhausted << ',' << r.terminal << ',' << static_cast<unsigned>(r.death)
                  << ',' << r.fact_count << ',' << r.state_hash << ',' << r.trace_hash << '\n';
    }
}

const char* name(FactKind kind) {
    switch (kind) {
    case FactKind::Moved: return "moved";
    case FactKind::ForagingDecision: return "foraging-decision";
    case FactKind::AutonomyDecision: return "task-review";
    case FactKind::BehaviorChanged: return "behavior-changed";
    case FactKind::FoodCollected: return "collected";
    case FactKind::FoodDelivered: return "delivered";
    case FactKind::AntDied: return "died";
    case FactKind::ActionRejected: return "rejected";
    case FactKind::Rested: return "rested";
    case FactKind::ActivityChanged: return "activity-changed";
    default: return "native";
    }
}

void trace(const Case& c, const FixedPolicy& policy) {
    auto rng=policy_stream(c);
    std::vector<Decision> decisions;
    std::vector<WorldEvent> facts;
    const auto r=run(c,[&](const auto& obs){return policy.choose(obs,rng);},Ablation::None,&decisions,&facts);
    std::cout << std::setprecision(17)
              << "{\"contract\":1,\"policy\":\"" << policy.kind << "\",\"family\":\"" << c.family << "\",\"seed\":"
              << c.seed << ",\"world\":\"" << facts.front().world.str() << "\",\"width\":" << c.surface.width
              << ",\"height\":" << c.surface.height << ",\"cell_m\":" << c.surface.cell_size_m
              << ",\"origin\":[" << c.surface.origin_m.x << ',' << c.surface.origin_m.z
              << "],\"depot\":[" << c.depot.x << ',' << c.depot.z << "],\"source\":[" << c.food.x << ',' << c.food.z
              << "],\"initial_carbs_ug\":" << c.stock.carbs_ug << ",\"initial_water_ug\":" << c.stock.water_ug
              << ",\"initial_energy_nj\":" << c.energy_nj << ",\"blocked\":[";
    for (std::size_t i=0;i<c.blocked.size();++i) {
        const auto b=c.blocked[i];
        std::cout << (i?",":"") << '[' << b.x << ',' << b.z << ']';
    }
    std::cout << "],\"end_ms\":" << r.end_ms << ",\"terminal\":\"" << r.terminal << "\",\"events\":[\n";
    for (std::size_t i=0;i<facts.size();++i) {
        const auto& f=facts[i];
        std::cout << (i?",":"") << "{\"id\":" << f.id.value << ",\"t\":" << f.time.milliseconds
                  << ",\"kind\":\"" << name(f.kind) << "\",\"native_kind\":" << static_cast<unsigned>(f.kind)
                  << ",\"actor\":" << f.actor.value << ",\"scheduled\":" << f.source.value
                  << ",\"x\":" << f.position.x << ",\"y\":" << f.position.y << ",\"z\":" << f.position.z
                  << ",\"resource\":" << f.resource.value << ",\"carbs_ug\":" << f.transferred.carbs_ug
                  << ",\"water_ug\":" << f.transferred.water_ug << ",\"outcome\":" << static_cast<unsigned>(f.outcome)
                  << ",\"payload\":" << f.payload << "}\n";
    }
    std::cout << "],\"decisions\":[\n";
    for (std::size_t i=0;i<decisions.size();++i) {
        const auto& d=decisions[i];
        std::cout << (i?",":"") << "{\"t\":" << d.request.time.milliseconds << ",\"scheduled\":" << d.request.source.value
                  << ",\"intent\":\"" << intent_name(d.intent) << "\",\"mask\":" << static_cast<unsigned>(d.request.local.legal)
                  << ",\"result\":" << d.result_fact.value << ",\"elapsed_ms\":" << d.elapsed_ms
                  << ",\"energy_paid_nj\":" << d.energy_after_nj-d.energy_before_nj << ",\"input\":[";
        const auto vector=features(d.request.local);
        for (std::size_t j=0;j<vector.size();++j) std::cout << (j?",":"") << vector[j];
        std::cout << "]}\n";
    }
    std::cout << "],\"trips\":[";
    for (std::size_t i=0;i<r.trips.size();++i) {
        const auto& t=r.trips[i];
        std::cout << (i?",":"") << "{\"departure\":" << t.departure.value << ",\"launch\":" << t.launch.value
                  << ",\"collect\":" << t.collection.value << ",\"deliver\":" << t.delivery.value
                  << ",\"outbound_moves\":" << t.outbound_moves << ",\"loaded_moves\":" << t.loaded_moves
                  << ",\"source\":" << t.source.value << ",\"mass_ug\":" << t.amount.total_ug() << '}';
    }
    std::cout << "],\"core_state_hash\":\"" << r.state_hash << "\",\"core_trace_hash\":\"" << r.trace_hash << "\"}\n";
}

void benchmark() {
    const auto fixtures=cases(Split::Train);
    std::size_t choices=0;
    const auto start=std::chrono::steady_clock::now();
    for (const auto& input:fixtures) {
        auto rng=Rng(input.seed);
        choices+=run(input,[&](const auto& local){return rule(local,rng);}).choices;
    }
    const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::cout << "episodes,choices,elapsed_s,choices_per_s\n"
              << fixtures.size() << ',' << choices << ',' << seconds << ','
              << static_cast<double>(choices)/seconds << '\n';
}
}

int main(int argc, char** argv) {
    try {
        const std::string_view command=argc>=2 ? argv[1] : "";
        if (command=="gate" && argc==2) {
            validate_gate();
            std::cout << "NWP-0 physical and continuation gate: PASS\n";
        } else if (command=="benchmark" && argc==2) benchmark();
        else if (command=="manifest" && argc==2) manifest();
        else if (command=="train" && argc==4) train(parse_index(argv[2]),argv[3],std::cout);
        else if (command=="eval" && argc==5) evaluate(parse_split(argv[2]),FixedPolicy(argv[3]),parse_ablation(argv[4]));
        else if (command=="trace" && argc==5) trace(cases(parse_split(argv[2])).at(parse_index(argv[3])),FixedPolicy(argv[4]));
        else throw std::invalid_argument(
            "usage: antworld_neural_worker gate|benchmark|manifest|train <1..3> <model>|"
            "eval <split> <rule|random|model> <full|no-memory|no-food-cue>|trace <split> <index> <rule|random|model>");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
