#include "field_device/scenario.hpp"
#include "field_device/voltage_sag.hpp"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace field_device {
namespace {

using namespace std::chrono_literals;

constexpr std::array all_phases{Phase::a, Phase::b, Phase::c};

// Phase-B voltages from the v1 executable contract, in sequence order.
constexpr std::array expected_phase_b_volts{66.4, 66.4, 58.0, 55.0, 60.5, 62.5};

TEST(PhaseBVoltageSagScenario, HasSixFrames)
{
    EXPECT_EQ(make_phase_b_voltage_sag_scenario().size(), 6U);
}

TEST(PhaseBVoltageSagScenario, UsesTheContractSourceAndSession)
{
    for (const auto& frame : make_phase_b_voltage_sag_scenario()) {
        EXPECT_EQ(frame.identity.source.value, "lab/feeder-01/measurements");
        EXPECT_EQ(frame.identity.session.value, "phase-b-voltage-sag-001");
    }
}

TEST(PhaseBVoltageSagScenario, NumbersFramesFromZeroEveryTwentyMilliseconds)
{
    const auto frames = make_phase_b_voltage_sag_scenario();

    for (std::size_t index = 0; index < frames.size(); ++index) {
        EXPECT_EQ(frames[index].identity.sequence, static_cast<std::uint64_t>(index));
        EXPECT_EQ(frames[index].measurement_time.since_session_start, 20ms * index);
    }
}

TEST(PhaseBVoltageSagScenario, OnlyPhaseBVoltageChanges)
{
    const auto frames = make_phase_b_voltage_sag_scenario();

    for (std::size_t index = 0; index < frames.size(); ++index) {
        const auto& frame = frames[index];
        const auto& phase_b = frame.for_phase(Phase::b).voltage_line_to_neutral;
        ASSERT_TRUE(phase_b.value.has_value());
        EXPECT_DOUBLE_EQ(phase_b.value->value, expected_phase_b_volts.at(index));

        for (const Phase phase : {Phase::a, Phase::c}) {
            const auto& voltage = frame.for_phase(phase).voltage_line_to_neutral;
            ASSERT_TRUE(voltage.value.has_value());
            EXPECT_DOUBLE_EQ(voltage.value->value, 66.4);
        }
    }
}

TEST(PhaseBVoltageSagScenario, HasConstantCurrentsAndFrequency)
{
    for (const auto& frame : make_phase_b_voltage_sag_scenario()) {
        for (const Phase phase : all_phases) {
            const auto& current = frame.for_phase(phase).line_current;
            ASSERT_TRUE(current.value.has_value());
            EXPECT_DOUBLE_EQ(current.value->value, 3.0);
        }
        ASSERT_TRUE(frame.frequency.value.has_value());
        EXPECT_DOUBLE_EQ(frame.frequency.value->value, 60.0);
    }
}

TEST(PhaseBVoltageSagScenario, MarksEveryValueGood)
{
    for (const auto& frame : make_phase_b_voltage_sag_scenario()) {
        for (const Phase phase : all_phases) {
            EXPECT_EQ(frame.for_phase(phase).voltage_line_to_neutral.usability, Usability::good);
            EXPECT_EQ(frame.for_phase(phase).line_current.usability, Usability::good);
        }
        EXPECT_EQ(frame.frequency.usability, Usability::good);
    }
}

TEST(PhaseBVoltageSagScenario, ProducesTheContractSagThroughTheDetector)
{
    VoltageSagDetector detector{{
        .detection_threshold = VoltsRms{59.76},
        .recovery_threshold = VoltsRms{61.09},
    }};

    std::vector<VoltageSagTransition> transitions;
    for (const auto& frame : make_phase_b_voltage_sag_scenario()) {
        for (const auto& transition : detector.process(frame)) {
            transitions.push_back(transition);
        }
    }

    ASSERT_EQ(transitions.size(), 2U);
    EXPECT_EQ(transitions[0].phase, Phase::b);
    EXPECT_EQ(transitions[0].kind, EventTransitionKind::started);
    EXPECT_EQ(transitions[0].time.since_session_start, 40ms);
    EXPECT_EQ(transitions[1].phase, Phase::b);
    EXPECT_EQ(transitions[1].kind, EventTransitionKind::ended);
    EXPECT_EQ(transitions[1].time.since_session_start, 100ms);
    EXPECT_EQ(transitions[1].duration, std::optional<std::chrono::nanoseconds>{60ms});
}

}  // namespace
}  // namespace field_device
