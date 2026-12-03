#include "field_device/validation.hpp"

#include "field_device/scenario.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <limits>
#include <string>
#include <vector>

namespace field_device {
namespace {

using namespace std::chrono_literals;

constexpr double not_a_number = std::numeric_limits<double>::quiet_NaN();
constexpr double infinity = std::numeric_limits<double>::infinity();

MeasurementFrame valid_frame()
{
    return make_phase_b_voltage_sag_scenario().at(0);
}

// The single error a frame produced, or a test failure if it produced another count.
ValidationError only_error(const MeasurementFrame& frame)
{
    const ValidationResult result = validate(frame);
    EXPECT_EQ(result.errors.size(), 1U);
    return result.errors.empty() ? ValidationError{} : result.errors.front();
}

TEST(Validate, AcceptsEveryScenarioFrame)
{
    for (const auto& frame : make_phase_b_voltage_sag_scenario()) {
        const ValidationResult result = validate(frame);
        EXPECT_TRUE(result.ok());
        EXPECT_TRUE(result.errors.empty());
    }
}

// Identity --------------------------------------------------------------------------

TEST(Validate, RejectsAnEmptySourceId)
{
    auto frame = valid_frame();
    frame.identity.source.value.clear();

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "source_id");
    EXPECT_EQ(error.issue, ValidationIssue::identifier_empty);
}

TEST(Validate, RejectsASessionIdLongerThan128Characters)
{
    auto frame = valid_frame();
    frame.identity.session.value = std::string(129, 'a');

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "session_id");
    EXPECT_EQ(error.issue, ValidationIssue::identifier_too_long);
}

TEST(Validate, AcceptsASessionIdOfExactly128Characters)
{
    auto frame = valid_frame();
    frame.identity.session.value = std::string(128, 'a');

    EXPECT_TRUE(validate(frame).ok());
}

TEST(Validate, RejectsAnIdentifierWithAForbiddenCharacter)
{
    for (const char* bad : {"lab feeder", "lab\nfeeder", "lab\"feeder", "fe\xC3\xA9" "der"}) {
        auto frame = valid_frame();
        frame.identity.source.value = bad;

        const auto error = only_error(frame);
        EXPECT_EQ(error.field, "source_id") << bad;
        EXPECT_EQ(error.issue, ValidationIssue::identifier_bad_character) << bad;
    }
}

// Time ------------------------------------------------------------------------------

TEST(Validate, RejectsNegativeMeasurementTime)
{
    auto frame = valid_frame();
    frame.measurement_time = MeasurementTime{-1ns};

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "measurement_time");
    EXPECT_EQ(error.issue, ValidationIssue::negative_time);
}

// Value presence --------------------------------------------------------------------

TEST(Validate, RejectsAGoodValueWithoutANumber)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::b).voltage_line_to_neutral.value.reset();

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_b.voltage");
    EXPECT_EQ(error.issue, ValidationIssue::value_missing);
}

TEST(Validate, RejectsAnInvalidValueWithoutANumber)
{
    auto frame = valid_frame();
    frame.frequency = {
        .value = std::nullopt,
        .usability = Usability::invalid,
        .reasons = {QualityReason::sensor_fault},
    };

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "frequency");
    EXPECT_EQ(error.issue, ValidationIssue::value_missing);
}

TEST(Validate, RejectsAnUnavailableValueWithANumber)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::a).line_current = {
        .value = AmperesRms{3.0},
        .usability = Usability::unavailable,
        .reasons = {QualityReason::sensor_fault},
    };

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_a.current");
    EXPECT_EQ(error.issue, ValidationIssue::value_unexpected);
}

TEST(Validate, AcceptsAnUnavailableValueWithAReason)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::a).line_current = {
        .value = std::nullopt,
        .usability = Usability::unavailable,
        .reasons = {QualityReason::sensor_fault},
    };

    EXPECT_TRUE(validate(frame).ok());
}

// Reasons ---------------------------------------------------------------------------

TEST(Validate, RejectsANonGoodValueWithoutAReason)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::c).voltage_line_to_neutral.usability = Usability::questionable;

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_c.voltage");
    EXPECT_EQ(error.issue, ValidationIssue::reasons_missing);
}

TEST(Validate, RejectsAGoodValueWithAReason)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::c).voltage_line_to_neutral.reasons.add(QualityReason::estimated);

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_c.voltage");
    EXPECT_EQ(error.issue, ValidationIssue::reasons_unexpected);
}

// Numbers ---------------------------------------------------------------------------

TEST(Validate, RejectsNaNWhateverTheUsability)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::b).voltage_line_to_neutral = {
        .value = VoltsRms{not_a_number},
        .usability = Usability::invalid,
        .reasons = {QualityReason::calculation_failed},
    };

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_b.voltage");
    EXPECT_EQ(error.issue, ValidationIssue::value_not_finite);
}

TEST(Validate, RejectsInfinity)
{
    auto frame = valid_frame();
    frame.frequency.value = Hertz{infinity};

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "frequency");
    EXPECT_EQ(error.issue, ValidationIssue::value_not_finite);
}

TEST(Validate, RejectsANegativeGoodVoltage)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::a).voltage_line_to_neutral.value = VoltsRms{-0.1};

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_a.voltage");
    EXPECT_EQ(error.issue, ValidationIssue::value_out_of_range);
}

TEST(Validate, RejectsANegativeQuestionableCurrent)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::b).line_current = {
        .value = AmperesRms{-2.0},
        .usability = Usability::questionable,
        .reasons = {QualityReason::estimated},
    };

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "phase_b.current");
    EXPECT_EQ(error.issue, ValidationIssue::value_out_of_range);
}

TEST(Validate, RejectsAZeroGoodFrequency)
{
    auto frame = valid_frame();
    frame.frequency.value = Hertz{0.0};

    const auto error = only_error(frame);
    EXPECT_EQ(error.field, "frequency");
    EXPECT_EQ(error.issue, ValidationIssue::value_out_of_range);
}

TEST(Validate, AcceptsZeroVoltageAndCurrent)
{
    // A dead phase reads zero: a real measurement, not a data error.
    auto frame = valid_frame();
    frame.for_phase(Phase::a).voltage_line_to_neutral.value = VoltsRms{0.0};
    frame.for_phase(Phase::a).line_current.value = AmperesRms{0.0};

    EXPECT_TRUE(validate(frame).ok());
}

TEST(Validate, AcceptsAnInvalidOutOfRangeValueThatSaysSo)
{
    auto frame = valid_frame();
    frame.for_phase(Phase::b).voltage_line_to_neutral = {
        .value = VoltsRms{-5.0},
        .usability = Usability::invalid,
        .reasons = {QualityReason::out_of_physical_range},
    };

    EXPECT_TRUE(validate(frame).ok());
}

// Several errors --------------------------------------------------------------------

TEST(Validate, ReportsEveryErrorInOnePassInFrameOrder)
{
    auto frame = valid_frame();
    frame.identity.source.value.clear();
    frame.measurement_time = MeasurementTime{-20ms};
    frame.for_phase(Phase::c).line_current.value = AmperesRms{not_a_number};
    frame.frequency.value = Hertz{-60.0};

    const ValidationResult result = validate(frame);

    EXPECT_FALSE(result.ok());
    ASSERT_EQ(result.errors.size(), 4U);
    EXPECT_EQ(result.errors[0].field, "source_id");
    EXPECT_EQ(result.errors[1].field, "measurement_time");
    EXPECT_EQ(result.errors[2].field, "phase_c.current");
    EXPECT_EQ(result.errors[3].field, "frequency");
}

TEST(ValidationIssue, HasAReadableName)
{
    EXPECT_EQ(to_string(ValidationIssue::identifier_empty), "identifier_empty");
    EXPECT_EQ(to_string(ValidationIssue::value_out_of_range), "value_out_of_range");
}

}  // namespace
}  // namespace field_device
