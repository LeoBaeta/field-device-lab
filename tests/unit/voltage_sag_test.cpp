#include "field_device/voltage_sag.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

namespace field_device {
namespace {

using namespace std::chrono_literals;

// Thresholds from the v1 executable contract (secondary RMS volts).
const VoltageSagConfiguration contract_configuration{
    .detection_threshold = VoltsRms{59.76},
    .recovery_threshold = VoltsRms{61.09},
};

constexpr double nominal_volts = 66.4;

Qualified<VoltsRms> good(const double volts)
{
    return {.value = VoltsRms{volts}, .usability = Usability::good};
}

MeasurementFrame frame_at(
    const std::chrono::milliseconds time,
    const double phase_a_volts,
    const double phase_b_volts,
    const double phase_c_volts)
{
    MeasurementFrame frame{};
    frame.measurement_time = MeasurementTime{time};
    frame.for_phase(Phase::a).voltage_line_to_neutral = good(phase_a_volts);
    frame.for_phase(Phase::b).voltage_line_to_neutral = good(phase_b_volts);
    frame.for_phase(Phase::c).voltage_line_to_neutral = good(phase_c_volts);
    return frame;
}

MeasurementFrame phase_b_at(const std::chrono::milliseconds time, const double volts)
{
    return frame_at(time, nominal_volts, volts, nominal_volts);
}

TEST(VoltageSagDetector, StartsSagWhenVoltageFallsBelowDetectionThreshold)
{
    VoltageSagDetector detector{contract_configuration};

    const auto transitions = detector.process(phase_b_at(40ms, 58.0));

    ASSERT_EQ(transitions.size(), 1U);
    EXPECT_EQ(transitions[0].phase, Phase::b);
    EXPECT_EQ(transitions[0].kind, EventTransitionKind::started);
    EXPECT_EQ(transitions[0].time.since_session_start, 40ms);
    EXPECT_DOUBLE_EQ(transitions[0].observed_voltage.value, 58.0);
    EXPECT_FALSE(transitions[0].duration.has_value());
}

TEST(VoltageSagDetector, ReportsNothingWhileSagContinuesBelowDetectionThreshold)
{
    VoltageSagDetector detector{contract_configuration};
    (void)detector.process(phase_b_at(40ms, 58.0));

    const auto transitions = detector.process(phase_b_at(60ms, 55.0));

    EXPECT_TRUE(transitions.empty());
}

TEST(VoltageSagDetector, EndsSagAtRecoveryThresholdAndReportsDuration)
{
    VoltageSagDetector detector{contract_configuration};
    (void)detector.process(phase_b_at(40ms, 58.0));

    // Exactly at the recovery threshold ends the sag ("at or above").
    const auto transitions = detector.process(phase_b_at(100ms, 61.09));

    ASSERT_EQ(transitions.size(), 1U);
    EXPECT_EQ(transitions[0].phase, Phase::b);
    EXPECT_EQ(transitions[0].kind, EventTransitionKind::ended);
    EXPECT_EQ(transitions[0].time.since_session_start, 100ms);
    EXPECT_DOUBLE_EQ(transitions[0].observed_voltage.value, 61.09);
    EXPECT_EQ(transitions[0].duration, std::optional{std::chrono::nanoseconds{60ms}});
}

TEST(VoltageSagDetector, KeepsSagActiveBetweenDetectionAndRecoveryThresholds)
{
    VoltageSagDetector detector{contract_configuration};
    (void)detector.process(phase_b_at(40ms, 58.0));

    // 60.5 V is above detection (59.76 V) but below recovery (61.09 V).
    const auto transitions = detector.process(phase_b_at(80ms, 60.5));

    EXPECT_TRUE(transitions.empty());
}

TEST(VoltageSagDetector, TracksEachPhaseIndependently)
{
    VoltageSagDetector detector{contract_configuration};

    const auto started = detector.process(frame_at(40ms, 58.0, nominal_volts, 57.0));
    ASSERT_EQ(started.size(), 2U);
    EXPECT_EQ(started[0].phase, Phase::a);
    EXPECT_EQ(started[1].phase, Phase::c);

    // Phase A recovers while Phase C stays low: only Phase A ends.
    const auto ended = detector.process(frame_at(60ms, nominal_volts, nominal_volts, 57.0));
    ASSERT_EQ(ended.size(), 1U);
    EXPECT_EQ(ended[0].phase, Phase::a);
    EXPECT_EQ(ended[0].kind, EventTransitionKind::ended);
    EXPECT_EQ(ended[0].duration, std::optional{std::chrono::nanoseconds{20ms}});
}

TEST(VoltageSagDetector, RejectsRecoveryThresholdNotAboveDetectionThreshold)
{
    const VoltageSagConfiguration equal{
        .detection_threshold = VoltsRms{60.0},
        .recovery_threshold = VoltsRms{60.0},
    };
    const VoltageSagConfiguration reversed{
        .detection_threshold = VoltsRms{61.09},
        .recovery_threshold = VoltsRms{59.76},
    };

    // The temporaries are built on purpose: constructing one is what must throw.
    // cppcheck-suppress unusedScopedObject
    EXPECT_THROW(VoltageSagDetector{equal}, std::invalid_argument);
    // cppcheck-suppress unusedScopedObject
    EXPECT_THROW(VoltageSagDetector{reversed}, std::invalid_argument);
}

TEST(VoltageSagDetector, IgnoresLowVoltageThatIsNotGood)
{
    VoltageSagDetector detector{contract_configuration};
    MeasurementFrame frame = phase_b_at(40ms, nominal_volts);
    frame.for_phase(Phase::b).voltage_line_to_neutral = {
        .value = VoltsRms{50.0},
        .usability = Usability::questionable,
    };

    EXPECT_TRUE(detector.process(frame).empty());
}

TEST(VoltageSagDetector, KeepsActiveSagThroughUnavailableVoltage)
{
    VoltageSagDetector detector{contract_configuration};
    (void)detector.process(phase_b_at(40ms, 58.0));

    MeasurementFrame dropout = phase_b_at(60ms, nominal_volts);
    dropout.for_phase(Phase::b).voltage_line_to_neutral = {
        .value = std::nullopt,
        .usability = Usability::unavailable,
    };
    EXPECT_TRUE(detector.process(dropout).empty());

    // The sag is still active, so duration counts from the original start.
    const auto transitions = detector.process(phase_b_at(100ms, 62.5));
    ASSERT_EQ(transitions.size(), 1U);
    EXPECT_EQ(transitions[0].kind, EventTransitionKind::ended);
    EXPECT_EQ(transitions[0].duration, std::optional{std::chrono::nanoseconds{60ms}});
}

}  // namespace
}  // namespace field_device
