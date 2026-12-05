#pragma once

#include "field_device/quality.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

namespace field_device {

struct VoltsRms {
    double value{0.0};
};

struct AmperesRms {
    double value{0.0};
};

struct Hertz {
    double value{0.0};
};

enum class Phase {
    a,
    b,
    c,
};

namespace detail {

[[nodiscard]] std::size_t phase_index(Phase phase);

}  // namespace detail

// One logical, ordered measurement stream (ADR 0002).
struct SourceId {
    std::string value;
};

// One continuous sequence and monotonic-time epoch of a source (ADR 0002).
struct SessionId {
    std::string value;
};

struct FrameIdentity {
    SourceId source;
    SessionId session;
    std::uint64_t sequence{0};
};

// Source-monotonic time since the start of the source session (ADR 0001).
struct MeasurementTime {
    std::chrono::nanoseconds since_session_start{0};
};

struct PhaseMeasurement {
    Qualified<VoltsRms> voltage_line_to_neutral;
    Qualified<AmperesRms> line_current;
};

// UTC time is added when a scenario has it; v1 has none (ADR 0001).
struct MeasurementFrame {
    FrameIdentity identity;
    MeasurementTime measurement_time;
    std::array<PhaseMeasurement, 3> phases;
    Qualified<Hertz> frequency;

    [[nodiscard]] PhaseMeasurement& for_phase(Phase phase);
    [[nodiscard]] const PhaseMeasurement& for_phase(Phase phase) const;
};

}  // namespace field_device
