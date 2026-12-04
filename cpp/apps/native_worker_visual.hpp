#pragma once

#include "antworld/core/native_worker.hpp"

#include <iosfwd>

namespace antworld::native_renewal {
struct VisualChoice {
    ScheduledId source;
    std::array<NativeWorkerIntent,2> intents;
};

void export_visual(std::span<const std::uint8_t>, AntRef, SimTime, std::ostream&);
void export_relay_visual(std::span<const std::uint8_t>, AntRef, SimTime, std::ostream&,
                         std::optional<VisualChoice> paired={});
void export_water_search_visual(std::span<const std::uint8_t>, AntRef, SimTime, std::ostream&, bool echo, bool directional);
void check_water_search_restore(std::span<const std::uint8_t>, AntRef, SimTime, std::ostream&, bool directional);
}
