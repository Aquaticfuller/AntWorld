#pragma once

#include "antworld/core/native_worker.hpp"
#include <iosfwd>

namespace antworld::native_study {
inline constexpr std::int64_t max_span_ms=4*86400000;
void evaluate(std::span<const std::uint8_t> compact, AntRef worker, SimTime span, std::ostream& out);
void evaluate_capacity(std::span<const std::uint8_t> compact, AntRef worker, SimTime begin, std::ostream& out);
}
