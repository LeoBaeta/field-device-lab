#pragma once

#include "field_device/measurement.hpp"
#include "field_device/voltage_sag.hpp"

#include <cstdint>
#include <string>

namespace grid_monitor {

struct Summary {
    std::uint64_t frames{0};
    std::uint64_t events_started{0};
    std::uint64_t events_ended{0};
    std::uint64_t active_events{0};
};

// Each function returns one compact JSON object followed by LF (JSON Lines).
// This is diagnostic output, not an inter-device protocol (ADR 0005).
[[nodiscard]] std::string to_json_line(const field_device::MeasurementFrame& frame);
[[nodiscard]] std::string to_json_line(const field_device::VoltageSagTransition& transition);
[[nodiscard]] std::string to_json_line(const Summary& summary);

}  // namespace grid_monitor
