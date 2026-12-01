#include "worker_task_learning.hpp"

#include <algorithm>
#include <charconv>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace antworld;
using namespace antworld::worker_task;

std::uint64_t parse_seed(std::string_view text) {
    std::uint64_t seed{};
    const auto converted = std::from_chars(text.data(), text.data()+text.size(), seed);
    if (converted.ec != std::errc{} || converted.ptr != text.data()+text.size()) throw std::invalid_argument("invalid task seed");
    return seed;
}

std::int64_t time_ms(std::optional<SimTime> time) { return time ? time->milliseconds : -1; }

struct Arm {
    std::string_view name;
    std::optional<RecurrentPolicy> model;
    Arm(std::string_view selection, const char* weights) : name(selection) {
        if (selection == "rule" && !weights) return;
        if ((selection != "rnn" && selection != "reset") || !weights) throw std::invalid_argument("invalid task policy arm");
        model = RecurrentPolicy::load(weights);
    }
    [[nodiscard]] Policy start() const { return model ? model->controller(name == "reset") : Policy{rule}; }
};

void eval(Split split, const Arm& arm) {
    std::cout << "condition,seed,arm,water_collected_ug,water_ingested_ug,water_absorbed_ug,carbs_ingested_ug,"
                 "queen_carbs_ug,brood_protein_ug,peer_carbs_ug,first_water_ms,first_social_ms,"
                 "water_before_social,energy_paid_nj,end_ms,decisions,rest_interrupts,rejections,death,death_ms,survived,joint,state_hash,trace_hash\n";
    for (const auto& fixture : cases(split)) {
        const auto s = run(fixture, arm.start(), {}, true).score;
        std::cout << name(fixture.condition) << ',' << fixture.seed << ',' << arm.name << ',' << s.water_collected << ','
            << s.water_ingested << ',' << s.water_absorbed << ',' << s.carbs_ingested << ',' << s.queen_carbs << ','
            << s.brood_protein << ',' << s.peer_carbs << ',' << time_ms(s.first_water) << ',' << time_ms(s.first_social) << ','
            << s.water_before_social() << ',' << s.energy_paid << ',' << s.end.milliseconds << ',' << s.decisions << ','
            << s.rest_interrupts << ',' << s.rejections << ',' << static_cast<unsigned>(s.death) << ',' << time_ms(s.death_at) << ','
            << s.survived() << ',' << s.joint() << ',' << s.state_hash << ',' << s.trace_hash << '\n';
    }
}

const char* fact_name(FactKind kind) {
    switch (kind) {
    case FactKind::Moved: return "moved";
    case FactKind::FoodCollected: return "collected";
    case FactKind::CargoIngested: return "ingested";
    case FactKind::NutritionTransferred: return "transferred";
    case FactKind::PhysiologyUpdated: return "physiology";
    case FactKind::AntDied: return "died";
    case FactKind::ActionRejected: return "rejected";
    case FactKind::Rested: return "rested";
    default: return "native";
    }
}

void cell_json(Cell position) { std::cout << '[' << position.x << ',' << position.z << ']'; }
void position_json(PositionM position) { std::cout << '[' << position.x << ',' << position.z << ']'; }
void mass_json(FoodMass m) { std::cout << '[' << m.carbs_ug << ',' << m.protein_ug << ',' << m.water_ug << ',' << m.other_ug << ']'; }

template <class T> void numbers(const T& values) {
    std::cout << '[';
    bool first = true;
    for (const auto value : values) {
        std::cout << (first ? "" : ",") << value;
        first = false;
    }
    std::cout << ']';
}

void trace(const Fixture& input, const Arm& arm) {
    std::vector<Step> steps;
    const auto episode = run(input, arm.start(), [&](const auto& step, const auto&) { steps.push_back(step); }, true);
    const auto& score = episode.score;
    std::cout << std::setprecision(17) << "{\"contract\":\"local-worker-task-v1\",\"condition\":\"" << name(input.condition)
        << "\",\"seed\":" << input.seed << ",\"arm\":\"" << arm.name << "\",\"world\":\"" << episode.facts.front().world.str()
        << "\",\"cell_m\":0.005,\"width\":9,\"height\":9,\"water\":";
    cell_json(input.water);
    std::cout << ",\"food\":";
    cell_json(input.food);
    std::cout << ",\"walls\":[";
    for (std::size_t i=0; i<input.walls.size(); ++i) { std::cout << (i ? "," : ""); cell_json(input.walls[i]); }
    std::cout << "],\"ants\":[";
    constexpr std::array roles{"worker", "queen", "larva", "nestmate"};
    for (std::size_t i=0; i<input.ants.size(); ++i) {
        if (!episode.ants[i].value) continue;
        std::cout << (i ? "," : "") << "{\"id\":" << episode.ants[i].value << ",\"role\":\"" << roles[i] << "\",\"cell\":";
        cell_json(input.ants[i]);
        std::cout << '}';
    }
    std::cout << "],\"score\":{\"water_collected_ug\":" << score.water_collected << ",\"water_ingested_ug\":" << score.water_ingested
        << ",\"water_absorbed_ug\":" << score.water_absorbed << ",\"carbs_ingested_ug\":" << score.carbs_ingested
        << ",\"queen_carbs_ug\":" << score.queen_carbs << ",\"brood_protein_ug\":" << score.brood_protein
        << ",\"peer_carbs_ug\":" << score.peer_carbs << ",\"first_water_ms\":" << time_ms(score.first_water)
        << ",\"first_social_ms\":" << time_ms(score.first_social) << ",\"end_ms\":" << score.end.milliseconds
        << ",\"death\":" << static_cast<unsigned>(score.death) << ",\"death_ms\":" << time_ms(score.death_at)
        << ",\"survived\":" << score.survived() << ",\"joint\":" << score.joint() << ",\"trace_hash\":\"" << score.trace_hash
        << "\",\"state_hash\":\"" << score.state_hash << "\"},\"steps\":[\n";
    for (std::size_t i=0; i<steps.size(); ++i) {
        const auto& step = steps[i];
        std::cout << (i ? "," : "") << "{\"at_ms\":" << step.at.milliseconds << ",\"end_ms\":" << step.end.milliseconds
            << ",\"task\":\"" << name(step.task) << "\",\"feedback\":\"" << name(step.feedback) << "\",\"fact\":" << step.fact.value
            << ",\"legal\":" << static_cast<unsigned>(step.observation.legal) << ",\"before\":";
        position_json(step.from);
        std::cout << ",\"after\":";
        position_json(step.to);
        std::cout << ",\"energy_nj\":" << step.energy_nj << ",\"hydration_ug\":" << step.hydration_ug << ",\"crop_ug\":";
        mass_json(step.crop);
        std::cout << ",\"input\":";
        numbers(features(step.observation));
        std::cout << "}\n";
    }
    std::cout << "],\"events\":[\n";
    for (std::size_t i=0; i<episode.facts.size(); ++i) {
        const auto& fact = episode.facts[i];
        std::cout << (i ? "," : "") << "{\"id\":" << fact.id.value << ",\"time_ms\":" << fact.time.milliseconds
            << ",\"kind\":\"" << fact_name(fact.kind) << "\",\"native_kind\":" << static_cast<unsigned>(fact.kind)
            << ",\"actor\":" << fact.actor.value << ",\"source\":" << fact.source.value << ",\"resource\":" << fact.resource.value
            << ",\"recipient\":" << related_individual(fact).value << ",\"outcome\":" << static_cast<unsigned>(fact.outcome)
            << ",\"payload\":" << fact.payload << ",\"position\":";
        position_json(fact.position);
        std::cout << ",\"mass_ug\":";
        mass_json(fact.transferred);
        std::cout << "}\n";
    }
    std::cout << "]}\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        const std::string_view command = argc >= 2 ? argv[1] : "";
        if (command == "gate" && (argc == 2 || argc == 3)) {
            const auto probe = argc == 3 ? RecurrentPolicy::load(argv[2]) : RecurrentPolicy::initialized(114925);
            validate_arena(probe.controller());
            std::cout << "Local worker task authority and memory continuation: PASS\n";
        } else if (command == "train" && (argc == 3 || (argc == 4 && std::string_view(argv[3]) == "assisted"))) {
            validate_arena();
            train(argv[2], std::cout, argc == 4);
        } else if (command == "eval" && (argc == 4 || argc == 5)) {
            const std::string_view split = argv[2];
            if (split != "development" && split != "blind") throw std::invalid_argument("invalid assessment split");
            eval(split == "development" ? Split::Development : Split::Blind, Arm{argv[3], argc == 5 ? argv[4] : nullptr});
        } else if (command == "trace" && (argc == 5 || argc == 6)) {
            const auto seed = parse_seed(argv[3]);
            const auto set = cases(Split::Blind);
            const auto found = std::find_if(set.begin(), set.end(), [&](const Fixture& entry) {
                return entry.seed == seed && name(entry.condition) == argv[2];
            });
            if (found == set.end()) throw std::invalid_argument("unknown held-out task scene");
            trace(*found, Arm{argv[4], argc == 6 ? argv[5] : nullptr});
        } else {
            throw std::invalid_argument("usage: antworld_worker_task gate [weights] | train <weights> [assisted] | "
                "eval <development|blind> <rule|rnn|reset> [weights] | trace <condition> <seed> <rule|rnn|reset> [weights]");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
