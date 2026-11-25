#include "field_device/voltage_sag.hpp"

#include <array>
#include <stdexcept>

namespace field_device {

namespace {

constexpr std::array all_phases{Phase::a, Phase::b, Phase::c};

VoltageSagConfiguration checked(const VoltageSagConfiguration configuration)
{
    // Written as "not greater" so that NaN thresholds are rejected too.
    if (!(configuration.recovery_threshold.value > configuration.detection_threshold.value)) {
        throw std::invalid_argument{
            "Voltage-sag recovery threshold must be above the detection threshold"};
    }
    return configuration;
}

}  // namespace

VoltageSagDetector::VoltageSagDetector(const VoltageSagConfiguration configuration)
    : configuration_{checked(configuration)}
{
}

std::vector<VoltageSagTransition> VoltageSagDetector::process(const MeasurementFrame& frame)
{
    std::vector<VoltageSagTransition> transitions;

    for (const Phase phase : all_phases) {
        const auto& voltage = frame.for_phase(phase).voltage_line_to_neutral;
        if (voltage.usability != Usability::good || !voltage.value) {
            // Only good values drive transitions; anything else leaves the state alone.
            continue;
        }

        const VoltsRms observed = *voltage.value;
        auto& active_since = active_since_.at(detail::phase_index(phase));

        if (!active_since && observed.value < configuration_.detection_threshold.value) {
            active_since = frame.measurement_time;
            transitions.push_back({
                .phase = phase,
                .kind = EventTransitionKind::started,
                .time = frame.measurement_time,
                .observed_voltage = observed,
                .duration = std::nullopt,
            });
        } else if (active_since && observed.value >= configuration_.recovery_threshold.value) {
            transitions.push_back({
                .phase = phase,
                .kind = EventTransitionKind::ended,
                .time = frame.measurement_time,
                .observed_voltage = observed,
                .duration = frame.measurement_time.since_session_start
                            - active_since->since_session_start,
            });
            active_since.reset();
        }
    }

    return transitions;
}

}  // namespace field_device
