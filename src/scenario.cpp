#include "field_device/scenario.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace field_device {

namespace {

using namespace std::chrono_literals;

constexpr double nominal_volts = 66.4;
constexpr double line_current_amperes = 3.0;
constexpr double frequency_hertz = 60.0;
constexpr auto frame_interval = 20ms;

constexpr std::array phase_b_volts{66.4, 66.4, 58.0, 55.0, 60.5, 62.5};

template <typename Quantity>
Qualified<Quantity> good(const double value)
{
    return {.value = Quantity{value}, .usability = Usability::good};
}

}  // namespace

std::vector<MeasurementFrame> make_phase_b_voltage_sag_scenario()
{
    std::vector<MeasurementFrame> frames;
    frames.reserve(phase_b_volts.size());

    for (std::size_t index = 0; index < phase_b_volts.size(); ++index) {
        MeasurementFrame frame{};
        frame.identity = {
            .source = SourceId{"lab/feeder-01/measurements"},
            .session = SessionId{"phase-b-voltage-sag-001"},
            .sequence = static_cast<std::uint64_t>(index),
        };
        frame.measurement_time = MeasurementTime{frame_interval * index};

        for (const Phase phase : {Phase::a, Phase::b, Phase::c}) {
            const double volts = phase == Phase::b ? phase_b_volts.at(index) : nominal_volts;
            frame.for_phase(phase) = {
                .voltage_line_to_neutral = good<VoltsRms>(volts),
                .line_current = good<AmperesRms>(line_current_amperes),
            };
        }
        frame.frequency = good<Hertz>(frequency_hertz);

        frames.push_back(frame);
    }

    return frames;
}

}  // namespace field_device
