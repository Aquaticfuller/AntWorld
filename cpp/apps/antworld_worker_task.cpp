#include "worker_task_learning.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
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
        if ((selection != "rnn" && selection != "reset" && selection != "sampled") || !weights)
            throw std::invalid_argument("invalid task policy arm");
        model = RecurrentPolicy::load(weights);
    }
    [[nodiscard]] Policy start(std::uint64_t seed) const {
        if (!model) return rule;
        return name == "sampled" ? model->sampled_controller(seed) : model->controller(name == "reset");
    }
};

std::string_view probe_action(const Renewal& r) { return r.probe_task ? name(*r.probe_task) : "none"; }

void eval(Split split, const Arm& arm, AssayMode mode, LayoutSet layouts, bool legacy_search) {
    std::cout << "condition,seed,arm,water_collected_ug,water_ingested_ug,water_absorbed_ug,carbs_ingested_ug,"
                 "queen_carbs_ug,brood_protein_ug,peer_carbs_ug,first_water_ms,first_social_ms,"
                 "water_before_social,energy_paid_nj,end_ms,decisions,rest_interrupts,rejections,death,death_ms,survived,joint,state_hash,trace_hash";
    if (mode != AssayMode::Original) {
        std::cout << ",first_recovery_ms,renewed_demand_ms,offer_ms,seek_ms,pickup_ms,renewed_ingestion_ms,recovery_ms,"
                     "probe_ms,probe_task,probe_hash,residual_water_ug,renewed_absorbed_ug,post_queen_carbs_ug,post_brood_protein_ug,"
                     "water_pickups,water_choices,remembered_choices,carbs_absorbed_ug,full_chain";
    }
    std::cout << '\n';
    for (auto fixture : cases(split, mode, layouts)) {
        if (mode == AssayMode::RouteWithheld && fixture.condition != Condition::Mixed) break;
        if (legacy_search) fixture.interior_search = false;
        const auto s = run(fixture, arm.start(fixture.seed), {}, true, mode).score;
        std::cout << name(fixture.condition) << ',' << fixture.seed << ',' << arm.name << ',' << s.water_collected << ','
            << s.water_ingested << ',' << s.water_absorbed << ',' << s.carbs_ingested << ',' << s.queen_carbs << ','
            << s.brood_protein << ',' << s.peer_carbs << ',' << time_ms(s.first_water) << ',' << time_ms(s.first_social) << ','
            << s.water_before_social() << ',' << s.energy_paid << ',' << s.end.milliseconds << ',' << s.decisions << ','
            << s.rest_interrupts << ',' << s.rejections << ',' << static_cast<unsigned>(s.death) << ',' << time_ms(s.death_at) << ','
            << s.survived() << ',' << s.joint() << ',' << s.state_hash << ',' << s.trace_hash;
        if (mode != AssayMode::Original) {
            const auto& r = s.renewal;
            std::cout << ',' << time_ms(r.first_recovery) << ',' << time_ms(r.demand) << ',' << time_ms(r.offer) << ','
                << time_ms(r.seek) << ',' << time_ms(r.pickup) << ',' << time_ms(r.ingestion) << ',' << time_ms(r.recovery) << ','
                << time_ms(r.probe) << ',' << probe_action(r) << ',' << r.probe_hash << ',' << r.residual_ug << ',' << r.absorbed_ug
                << ',' << r.queen_carbs << ',' << r.brood_protein << ',' << r.water_pickups << ',' << r.water_choices << ','
                << r.remembered_choices << ',' << s.carbs_absorbed << ',' << s.renewal_success();
        }
        std::cout << '\n';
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

void trace(const Fixture& input, const Arm& arm, AssayMode mode = AssayMode::Original) {
    std::vector<Step> steps;
    const auto episode = run(input, arm.start(input.seed), [&](const auto& step, const auto&) { steps.push_back(step); }, true, mode);
    const auto& score = episode.score;
    const auto contract = mode == AssayMode::Original ? "local-worker-task-v1" : "local-worker-hydration-v1";
    std::cout << std::setprecision(17) << "{\"contract\":\"" << contract << "\",\"condition\":\"" << name(input.condition)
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
        << "\",\"state_hash\":\"" << score.state_hash << "\"}";
    if (mode != AssayMode::Original) {
        const auto& r = score.renewal;
        std::cout << ",\"horizon_ms\":" << score.deadline.milliseconds
            << ",\"route\":\"" << (mode == AssayMode::RouteWithheld ? "withheld" : "available")
            << "\",\"renewal\":{\"first_recovery_ms\":" << time_ms(r.first_recovery) << ",\"renewed_demand_ms\":" << time_ms(r.demand)
            << ",\"offer_ms\":" << time_ms(r.offer) << ",\"seek_ms\":" << time_ms(r.seek) << ",\"pickup_ms\":" << time_ms(r.pickup)
            << ",\"renewed_ingestion_ms\":" << time_ms(r.ingestion) << ",\"recovery_ms\":" << time_ms(r.recovery)
            << ",\"probe_ms\":" << time_ms(r.probe) << ",\"probe_task\":\"" << probe_action(r) << "\",\"probe_hash\":\"" << r.probe_hash
            << "\",\"residual_water_ug\":" << r.residual_ug << ",\"renewed_absorbed_ug\":" << r.absorbed_ug
            << ",\"post_queen_carbs_ug\":" << r.queen_carbs << ",\"post_brood_protein_ug\":" << r.brood_protein
            << ",\"water_pickups\":" << r.water_pickups << ",\"water_choices\":" << r.water_choices
            << ",\"remembered_choices\":" << r.remembered_choices << ",\"carbs_absorbed_ug\":" << score.carbs_absorbed
            << ",\"full_chain\":" << score.renewal_success() << '}';
    }
    if (input.interior_search) std::cout << ",\"explore_motor\":\"interior\"";
    std::cout << ",\"steps\":[\n";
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
        if (mode != AssayMode::Original) std::cout << ",\"water_cue\":\"" << name(step.water_cue) << '"';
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
        const std::string_view requested = argc >= 2 ? argv[1] : "";
        const bool food_search = requested.starts_with("search-");
        const auto command = food_search ? requested.substr(7) : requested;
        const auto layouts = food_search ? LayoutSet::FoodSearch : LayoutSet::Archived;
        if (command == "gate" && (argc == 2 || argc == 3)) {
            const auto probe = argc == 3 ? RecurrentPolicy::load(argv[2]) : RecurrentPolicy::initialized(114925);
            validate_arena(probe.controller());
            std::cout << "Local worker task authority and memory continuation: PASS\n";
        } else if (command == "train" && (argc == 3 || (argc == 4 && std::string_view(argv[3]) == "assisted"))) {
            validate_arena();
            train(argv[2], std::cout, argc == 4);
        } else if (command == "renewal-gate" && argc == 2) {
            validate_renewal();
            std::cout << "Repeated hydration, legal route, intervention and native continuation: PASS\n";
        } else if (command == "renewal-train" && argc >= 4 && argc <= 6) {
            const std::string_view reward = argv[3];
            const auto rounds = argc >= 5 ? parse_seed(argv[4]) : 6000;
            const std::string_view suite = argc == 6 ? argv[5] : "archived";
            if (suite != "archived" && suite != "varied" && suite != "search") throw std::invalid_argument("invalid training layout set");
            if ((reward != "old" && reward != "new") || rounds < 1 || rounds > 15000)
                throw std::invalid_argument("invalid renewal reward or training budget");
            const auto set = suite == "search" ? LayoutSet::FoodSearch : suite == "varied" ? LayoutSet::Varied : LayoutSet::Archived;
            train_renewal(argv[2], std::cout, reward == "old", static_cast<std::size_t>(rounds), set);
        } else if ((command == "eval" || command == "renewal-eval" || command == "renewal-probe" ||
                    (food_search && command == "renewal-old-motor")) && (argc == 4 || argc == 5)) {
            const std::string_view split = argv[2];
            if (split != "development" && split != "blind") throw std::invalid_argument("invalid assessment split");
            const auto mode = command == "eval" ? AssayMode::Original : command == "renewal-probe" ?
                AssayMode::RouteWithheld : AssayMode::Renewal;
            const bool legacy_search = command == "renewal-old-motor";
            if (legacy_search && split != "development") throw std::invalid_argument("motor ablation uses the development split");
            eval(split == "development" ? Split::Development : Split::Blind, Arm{argv[3], argc == 5 ? argv[4] : nullptr},
                 mode, layouts, legacy_search);
        } else if ((command == "trace" || command == "renewal-trace" || command == "renewal-trace-withheld") &&
                   (argc == 5 || argc == 6)) {
            const auto seed = parse_seed(argv[3]);
            const auto mode = command == "trace" ? AssayMode::Original : command == "renewal-trace-withheld" ?
                AssayMode::RouteWithheld : AssayMode::Renewal;
            const auto set = cases(Split::Blind, mode, layouts);
            const auto found = std::find_if(set.begin(), set.end(), [&](const Fixture& entry) {
                return entry.seed == seed && name(entry.condition) == argv[2];
            });
            if (found == set.end()) throw std::invalid_argument("unknown held-out task scene");
            trace(*found, Arm{argv[4], argc == 6 ? argv[5] : nullptr}, mode);
        } else {
            throw std::invalid_argument("usage: antworld_worker_task gate [weights] | train <weights> [assisted] | "
                "[renewal-]eval <development|blind> <rule|rnn|reset> [weights] | [renewal-]trace <condition> <seed> <rule|rnn|reset> [weights] | "
                "renewal-gate | renewal-train <new-directory> <old|new> [rounds [varied|search]] | "
                "[search-]renewal-probe <development|blind> <rule|rnn> [weights] | search-renewal-old-motor development <rule|rnn> [weights]");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
