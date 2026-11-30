#pragma once

#include "worker_pilot_assay.hpp"
#include <filesystem>
#include <iosfwd>

namespace antworld::neural_worker {

inline constexpr std::size_t input_count=26;
inline constexpr std::size_t hidden_count=32;
using Features=std::array<double,input_count>;

[[nodiscard]] Features features(const WorkerPilotObservation&);

struct Mlp {
    using Hidden=std::array<double,hidden_count>;
    using Output=std::array<double,worker_intent_count+1>;
    std::array<Hidden,input_count> input;
    Hidden hidden_bias;
    std::array<Output,hidden_count> output;
    Output out_bias;

    void save(const std::filesystem::path&) const;
    static Mlp load(const std::filesystem::path&);
    [[nodiscard]] WorkerIntent choose(const WorkerPilotObservation&, Rng&) const;
};

void train(unsigned initialization, const std::filesystem::path& model, std::ostream& progress);

} // namespace antworld::neural_worker
