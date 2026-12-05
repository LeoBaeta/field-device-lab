#pragma once

#include "field_device/measurement.hpp"

#include <array>
#include <chrono>
#include <optional>
#include <vector>

namespace field_device {

struct VoltageSagConfiguration {
    VoltsRms detection_threshold;
    VoltsRms recovery_threshold;
};

enum class EventTransitionKind {
    started,
    ended,
};

struct VoltageSagTransition {
    Phase phase{Phase::a};
    EventTransitionKind kind{EventTransitionKind::started};
    MeasurementTime time;
    VoltsRms observed_voltage;
    std::optional<std::chrono::nanoseconds> duration;
};

class VoltageSagDetector {
public:
    explicit VoltageSagDetector(VoltageSagConfiguration configuration);

    [[nodiscard]] std::vector<VoltageSagTransition> process(const MeasurementFrame& frame);

private:
    VoltageSagConfiguration configuration_;
    // Start time of the active sag on each phase, indexed through detail::phase_index.
    std::array<std::optional<MeasurementTime>, 3> active_since_{};
};

}  // namespace field_device
