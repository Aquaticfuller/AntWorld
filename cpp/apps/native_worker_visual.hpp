#pragma once

#include "antworld/core/native_worker.hpp"

#include <iosfwd>

namespace antworld::native_renewal {
void export_visual(std::span<const std::uint8_t>, AntRef, SimTime, std::ostream&);
}
