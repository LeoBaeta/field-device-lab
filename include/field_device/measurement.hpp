#pragma once

#include "field_device/quality.hpp"

#include <array>
#include <chrono>
#include <cstddef>

namespace field_device {

struct VoltsRms {
    double value;
};

struct AmperesRms {
    double value;
};

struct Hertz {
    double value;
};

enum class Phase {
    a,
    b,
    c,
};

namespace detail {

[[nodiscard]] std::size_t phase_index(Phase phase);

}  // namespace detail

// Source-monotonic time since the start of the source session (ADR 0001).
struct MeasurementTime {
    std::chrono::nanoseconds since_session_start;
};

struct PhaseMeasurement {
    Qualified<VoltsRms> voltage_line_to_neutral;
};

// Frame identity, UTC time, currents and frequency are added with the scenario.
struct MeasurementFrame {
    MeasurementTime measurement_time;
    std::array<PhaseMeasurement, 3> phases;

    [[nodiscard]] PhaseMeasurement& for_phase(Phase phase);
    [[nodiscard]] const PhaseMeasurement& for_phase(Phase phase) const;
};

}  // namespace field_device
