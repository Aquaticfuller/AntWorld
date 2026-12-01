#pragma once

#include "worker_pilot_assay.hpp"
#include <filesystem>
#include <iosfwd>

namespace antworld::neural_worker {

inline constexpr std::size_t input_count=26;
inline constexpr std::size_t navigation_input_count=35;
inline constexpr std::size_t hidden_count=32;
using Features=std::array<double,input_count>;
using NavigationFeatures=std::array<double,navigation_input_count>;

[[nodiscard]] Features features(const WorkerPilotObservation&);
[[nodiscard]] NavigationFeatures navigation_features(const WorkerPilotObservation&);

struct Mlp {
    using Hidden=std::array<double,hidden_count>;
    using Output=std::array<double,worker_intent_count+1>;
    std::array<Hidden,navigation_input_count> input;
    Hidden hidden_bias;
    std::array<Output,hidden_count> output;
    Output out_bias;
    bool navigation{};
    [[nodiscard]] std::size_t inputs() const { return navigation ? navigation_input_count : input_count; }

    void save(const std::filesystem::path&) const;
    static Mlp load(const std::filesystem::path&);
    [[nodiscard]] WorkerIntent choose(const WorkerPilotObservation&, Rng&) const;
};

void train(unsigned initialization, const std::filesystem::path& model, std::ostream& progress, bool navigation=false);

} // namespace antworld::neural_worker
