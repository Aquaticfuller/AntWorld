#pragma once

#include "antworld/core/native_steering.hpp"
#include <iosfwd>

namespace antworld::native_steering {

void prepare(WorldRuntime&, AntRef, SimTime, std::ostream& snapshot, std::ostream& report);
void rollout(WorldRuntime&, AntRef, SimTime, std::string_view placement, std::string_view arm,
             std::istream* weights, std::uint64_t sample_seed, std::ostream&, std::ostream* released_cut=nullptr);

} // namespace antworld::native_steering
