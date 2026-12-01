#include "worker_task_learning.hpp"

#include "antworld/core/rng.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <stdexcept>

namespace antworld::worker_task {
namespace {
using Model = RecurrentPolicy;
constexpr auto units = Model::units;
constexpr auto signature = "antworld-worker-task-rnn-v1";
constexpr auto heads = task_count+1;
constexpr auto hidden_stride = input_count+units+1;
constexpr auto first_head = units*hidden_stride;
constexpr auto head_stride = units+1;
constexpr std::size_t updates = 120, episodes_per_update = 24;
constexpr std::size_t example_updates = 320;
constexpr std::uint64_t training_seed = 614297;
constexpr double gamma_per_second = .96, lambda = .90;

double uniform(Rng& rng) { return static_cast<double>(rng.next() >> 11) * 0x1.0p-53; }

std::size_t hidden_start(std::size_t i) { return i*hidden_stride; }
std::size_t head_start(std::size_t i) { return first_head+i*head_stride; }

struct Prediction {
    Model::Memory memory{};
    std::array<double, task_count> probability{};
    double value{};
};

Prediction predict(const Model& model, const Features& x, const Model::Memory& previous, std::uint8_t legal) {
    Prediction p;
    for (std::size_t i=0; i<units; ++i) {
        const auto base = hidden_start(i);
        auto activation = model.weights[base+input_count+units];
        for (std::size_t j=0; j<input_count; ++j) activation += model.weights[base+j] * x[j];
        for (std::size_t j=0; j<units; ++j) activation += model.weights[base+input_count+j] * previous[j];
        p.memory[i] = std::tanh(activation);
    }
    std::array<double, heads> logits{};
    for (std::size_t i=0; i<heads; ++i) {
        const auto base = head_start(i);
        logits[i] = model.weights[base+units];
        for (std::size_t j=0; j<units; ++j) logits[i] += model.weights[base+j] * p.memory[j];
    }
    p.value = logits.back();
    auto top = -std::numeric_limits<double>::infinity();
    for (std::size_t i=0; i<task_count; ++i) if (legal & (1U << i)) top = std::max(top, logits[i]);
    double mass=0.;
    for (std::size_t i=0; i<task_count; ++i) if (legal & (1U << i)) {
        p.probability[i] = std::exp(logits[i]-top);
        mass += p.probability[i];
    }
    for (auto& probability : p.probability) probability /= mass;
    return p;
}

Task sample(const Prediction& p, Rng& rng) {
    auto draw = uniform(rng);
    auto fallback = Task::Rest;
    for (std::size_t i=0; i<task_count; ++i) {
        if (p.probability[i] <= 0.) continue;
        fallback = static_cast<Task>(i);
        draw -= p.probability[i];
        if (draw < 0.) return fallback;
    }
    return fallback;
}

double gain(std::uint64_t before, std::uint64_t after, std::uint64_t target) {
    return static_cast<double>(std::min(after, target)-std::min(before, target))/static_cast<double>(target);
}

double reward(const Score& before, const Score& after, Feedback outcome, double seconds) {
    auto result = 1.35*gain(before.water_absorbed, after.water_absorbed, 25) +
                   .35*gain(before.water_ingested, after.water_ingested, 25) +
                   .18*gain(before.water_collected, after.water_collected, 25) +
                   .95*gain(before.carbs_ingested, after.carbs_ingested, 30) +
                   1.20*gain(before.queen_carbs, after.queen_carbs, 18) +
                   1.10*gain(before.brood_protein, after.brood_protein, 12) +
                   .28*gain(before.peer_carbs, after.peer_carbs, 12) - .025*seconds;
    if (outcome == Feedback::Rejected) result -= .15;
    if (after.death != DeathCause::None) result -= 3.0;
    if (after.survived()) result += .85;
    if (after.joint()) result += 1.1;
    return result;
}

struct Sample {
    Features features;
    Model::Memory previous;
    Prediction prediction;
    Task action, example;
    double reward{}, seconds{}, advantage{};
};

struct Optimizer {
    Model mean, variance;
    double mean_factor{1.0}, variance_factor{1.0};

    void update(Model& model, const Model& gradient, std::size_t observations) {
        mean_factor *= .9;
        variance_factor *= .999;
        double norm=0.;
        for (const auto g : gradient.weights) norm += g*g;
        const auto scale = 1.0/std::max(static_cast<double>(observations), std::sqrt(norm));
        for (std::size_t i=0; i<model.weights.size(); ++i) {
            const auto g = gradient.weights[i]*scale;
            auto& m = mean.weights[i];
            auto& v = variance.weights[i];
            m = .9*m+.1*g;
            v = .999*v+.001*g*g;
            model.weights[i] -= .0016*(m/(1.-mean_factor))/(std::sqrt(v/(1.-variance_factor))+1.e-8);
        }
    }
};

void assign_advantages(std::vector<Sample>& sample_path) {
    double next_value=0.0, advantage=0.0;
    for (auto it=sample_path.rbegin(); it!=sample_path.rend(); ++it) {
        const auto gamma = std::pow(gamma_per_second, it->seconds);
        advantage = it->reward + gamma*next_value - it->prediction.value + gamma*lambda*advantage;
        it->advantage = advantage;
        next_value = it->prediction.value;
    }
}

void backward(Model& gradient, const Model& model, const std::vector<Sample>& path,
              double center, double spread, bool use_return, double guidance) {
    Model::Memory carried_delta{};
    for (auto it=path.rbegin(); it!=path.rend(); ++it) {
        const auto& p = it->prediction;
        auto hidden_delta = carried_delta;
        carried_delta = {};
        std::array<double, heads> delta{};
        const auto normalized = (it->advantage-center)/spread;
        double mean_log=0.0;
        for (const auto probability : p.probability) if (probability > 0.) mean_log += probability*std::log(probability);
        for (std::size_t i=0; i<task_count; ++i) {
            const auto probability = p.probability[i];
            if (probability <= 0.0) continue;
            if (use_return) {
                delta[i] = normalized*(probability-static_cast<double>(i == static_cast<std::size_t>(it->action))) +
                    .014*probability*(std::log(probability)-mean_log);
            }
            if (guidance > 0.0) delta[i] += guidance*(probability-static_cast<double>(i == static_cast<std::size_t>(it->example)));
        }
        delta.back() = -.50*it->advantage;
        for (std::size_t i=0; i<heads; ++i) {
            const auto base = head_start(i);
            gradient.weights[base+units] += delta[i];
            for (std::size_t j=0; j<units; ++j) {
                gradient.weights[base+j] += delta[i]*p.memory[j];
                hidden_delta[j] += model.weights[base+j]*delta[i];
            }
        }
        for (std::size_t i=0; i<units; ++i) {
            const auto base = hidden_start(i);
            const auto d = hidden_delta[i]*(1.0-p.memory[i]*p.memory[i]);
            gradient.weights[base+input_count+units] += d;
            for (std::size_t j=0; j<input_count; ++j) gradient.weights[base+j] += d*it->features[j];
            for (std::size_t j=0; j<units; ++j) {
                gradient.weights[base+input_count+j] += d*it->previous[j];
                carried_delta[j] += model.weights[base+input_count+j]*d;
            }
        }
    }
}
} // namespace

RecurrentPolicy RecurrentPolicy::initialized(std::uint64_t seed) {
    Model model;
    Rng rng(seed);
    for (auto& weight : model.weights) weight = .22*(2.0*uniform(rng)-1.0);
    for (std::size_t i=0; i<units; ++i) model.weights[hidden_start(i)+input_count+i] += .42;
    return model;
}

RecurrentPolicy RecurrentPolicy::load(const std::filesystem::path& path) {
    std::ifstream file(path);
    std::string format;
    std::size_t inputs{}, memory{}, actions{};
    if (!(file >> format >> inputs >> memory >> actions) || format != signature ||
        inputs != input_count || memory != units || actions != task_count) throw std::invalid_argument("worker task model contract mismatch");
    Model result;
    for (auto& weight : result.weights) if (!(file >> weight) || !std::isfinite(weight)) throw std::invalid_argument("invalid worker task weights");
    if (file >> format) throw std::invalid_argument("unexpected worker task weight data");
    return result;
}

void RecurrentPolicy::save(const std::filesystem::path& path) const {
    std::ofstream file(path, std::ios::binary);
    file << signature << ' ' << input_count << ' ' << units << ' ' << task_count << '\n'
         << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (const auto weight : weights) file << weight << '\n';
    if (!file) throw std::runtime_error("could not save worker task model");
}

Policy RecurrentPolicy::controller(bool reset_memory) const {
    return [this, reset_memory, memory=Memory{}](const Observation& observation) mutable {
        const auto step = predict(*this, features(observation), reset_memory ? Memory{} : memory, observation.legal);
        memory = step.memory;
        const auto selected = std::max_element(step.probability.begin(), step.probability.end());
        return static_cast<Task>(selected-step.probability.begin());
    };
}

void train(const std::filesystem::path& path, std::ostream& log, bool assisted) {
    auto model = Model::initialized(training_seed);
    Rng choices(training_seed ^ 0x192e561ff3952b68ULL), layouts(training_seed ^ 0x28f424ec85c3213aULL);
    Optimizer optimizer;
    const auto layouts_by_condition = cases(Split::Train);
    const auto group = layouts_by_condition.size()/4;
    const auto warmed = assisted ? example_updates : 0;
    log << "update,scenes,decisions,joint,survived,mean_return\n";
    for (std::size_t i=0; i<updates+warmed; ++i) {
        const bool using_examples = i < warmed;
        const double guidance = using_examples ? 1.0 : assisted ? .80 : 0.0;
        std::array<std::vector<Sample>, episodes_per_update> paths;
        std::size_t count=0, joint=0, survived=0;
        double returns=0.0, sum=0.0, squares=0.0;
        for (std::size_t j=0; j<paths.size(); ++j) {
            auto& samples = paths[j];
            samples.reserve(decision_limit);
            auto memory = Model::Memory{};
            Score prev;
            const auto& fixture = layouts_by_condition[(j%4)*group+layouts.next()%group];
            const auto result = run(fixture, [&](const auto& sensed) {
                const auto x = features(sensed);
                const auto measured = predict(model, x, memory, sensed.legal);
                const auto example = assisted ? rule(sensed) : Task::Rest;
                const auto task = using_examples && uniform(choices) < .88 ? example : sample(measured, choices);
                samples.push_back({x, memory, measured, task, example});
                memory = measured.memory;
                return task;
            }, [&](const Step& step, const Score& score) {
                auto& current = samples.back();
                current.seconds = static_cast<double>(step.end.milliseconds-step.at.milliseconds)/1000.0;
                current.reward = reward(prev, score, step.feedback, current.seconds);
                returns += current.reward;
                prev = score;
            });
            joint += result.score.joint();
            survived += result.score.survived();
            assign_advantages(samples);
            count += samples.size();
            for (const auto& step : samples) { sum += step.advantage; squares += step.advantage*step.advantage; }
        }
        const auto center = sum/static_cast<double>(count);
        const auto spread = std::sqrt(std::max(.02, squares/static_cast<double>(count) - center*center));
        Model gradient;
        for (const auto& samples : paths) backward(gradient, model, samples, center, spread, !using_examples, guidance);
        optimizer.update(model, gradient, count);
        log << i+1 << ',' << paths.size() << ',' << count << ',' << joint << ',' << survived << ',' <<
            returns/static_cast<double>(paths.size()) << '\n';
    }
    model.save(path);
}

} // namespace antworld::worker_task
