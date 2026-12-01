#pragma once

#include "worker_task_assay.hpp"

#include <filesystem>
#include <iosfwd>

namespace antworld::worker_task {

struct RecurrentPolicy {
    static constexpr std::size_t units = 20;
    static constexpr std::size_t parameter_count = units*(input_count + units + 1) + (task_count+1)*(units+1);
    using Memory = std::array<double, units>;
    std::array<double, parameter_count> weights{};

    [[nodiscard]] static RecurrentPolicy initialized(std::uint64_t seed);
    [[nodiscard]] static RecurrentPolicy load(const std::filesystem::path&);
    void save(const std::filesystem::path&) const;
    [[nodiscard]] Policy controller(bool reset_memory = false) const;
    [[nodiscard]] Policy sampled_controller(std::uint64_t world_seed) const;
};

void train(const std::filesystem::path&, std::ostream&, bool assisted = false);
void train_renewal(const std::filesystem::path&, std::ostream&, bool old_reward, std::size_t updates, bool varied);

} // namespace antworld::worker_task
