#pragma once

#include "antworld/core/native_worker.hpp"
#include <filesystem>
#include <iosfwd>

namespace antworld::native_renewal {
inline constexpr std::int64_t horizon_limit_ms=60LL*86400000;
[[nodiscard]] NativeWorkerIntent rule_action(const NativeWorkerRequest&);
void evaluate(std::span<const std::uint8_t>, AntRef, SimTime span, std::ostream&, std::ostream* progress=nullptr);
void evaluate_relay(std::span<const std::uint8_t>, AntRef, SimTime span, const std::filesystem::path& cut_folder,
                    std::ostream&, std::ostream* progress=nullptr, bool switching=false);
void capture_relay_cut(std::span<const std::uint8_t>, AntRef, SimTime span, ScheduledId, std::ostream& snapshot);
void evaluate_policy(std::span<const std::uint8_t>, AntRef, SimTime span, std::istream& weights,
                     std::optional<std::uint64_t> sampling_seed, std::ostream&);
void update_policy(std::istream& weights, std::istream& experiences, std::ostream&, std::size_t updates=1);
}
