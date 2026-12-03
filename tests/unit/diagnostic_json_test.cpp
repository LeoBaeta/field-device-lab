#include "diagnostic_json.hpp"

#include "field_device/scenario.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace grid_monitor {
namespace {

using namespace std::chrono_literals;
using field_device::EventTransitionKind;
using field_device::MeasurementTime;
using field_device::Phase;
using field_device::QualityReason;
using field_device::Usability;
using field_device::VoltageSagTransition;
using field_device::VoltsRms;

TEST(DiagnosticJson, WritesTheSummaryRecord)
{
    const Summary summary{.frames = 6, .events_started = 1, .events_ended = 1, .active_events = 0};

    EXPECT_EQ(
        to_json_line(summary),
        R"({"type":"summary","frames":6,"events_started":1,"events_ended":1,"active_events":0})"
        "\n");
}

TEST(DiagnosticJson, WritesAStartedEventWithoutDuration)
{
    const VoltageSagTransition started{
        .phase = Phase::b,
        .kind = EventTransitionKind::started,
        .time = MeasurementTime{40ms},
        .observed_voltage = VoltsRms{58.0},
        .duration = std::nullopt,
    };

    EXPECT_EQ(
        to_json_line(started),
        R"({"type":"event","event":"voltage_sag","phase":"b","transition":"started",)"
        R"("measurement_time_ms":40,"voltage_v":58.0})"
        "\n");
}

TEST(DiagnosticJson, WritesAnEndedEventWithDuration)
{
    const VoltageSagTransition ended{
        .phase = Phase::b,
        .kind = EventTransitionKind::ended,
        .time = MeasurementTime{100ms},
        .observed_voltage = VoltsRms{62.5},
        .duration = 60ms,
    };

    EXPECT_EQ(
        to_json_line(ended),
        R"({"type":"event","event":"voltage_sag","phase":"b","transition":"ended",)"
        R"("measurement_time_ms":100,"voltage_v":62.5,"duration_ms":60})"
        "\n");
}

TEST(DiagnosticJson, WritesAMeasurementRecord)
{
    const auto frame = field_device::make_phase_b_voltage_sag_scenario().at(2);

    const std::string good_volts = R"({"value":66.4,"usability":"good","reasons":[]})";
    const std::string sag_volts = R"({"value":58.0,"usability":"good","reasons":[]})";
    const std::string amperes = R"({"value":3.0,"usability":"good","reasons":[]})";

    EXPECT_EQ(
        to_json_line(frame),
        R"({"type":"measurement","source_id":"lab/feeder-01/measurements",)"
        R"("session_id":"phase-b-voltage-sag-001","sequence":2,"measurement_time_ms":40,)"
        R"("phases":{"a":{"voltage_v":)" + good_volts + R"(,"current_a":)" + amperes + "},"
        R"("b":{"voltage_v":)" + sag_volts + R"(,"current_a":)" + amperes + "},"
        R"("c":{"voltage_v":)" + good_volts + R"(,"current_a":)" + amperes + "}},"
        R"("frequency_hz":{"value":60.0,"usability":"good","reasons":[]}})"
        "\n");
}

TEST(DiagnosticJson, WritesAnUnavailableValueAsNull)
{
    auto frame = field_device::make_phase_b_voltage_sag_scenario().at(0);
    frame.frequency = {.value = std::nullopt, .usability = Usability::unavailable};

    const std::string line = to_json_line(frame);

    EXPECT_NE(
        line.find(R"("frequency_hz":{"value":null,"usability":"unavailable","reasons":[]})"),
        std::string::npos)
        << line;
}

TEST(DiagnosticJson, WritesQualityReasonsByNameInVocabularyOrder)
{
    auto frame = field_device::make_phase_b_voltage_sag_scenario().at(0);
    frame.for_phase(Phase::c).line_current = {
        .value = field_device::AmperesRms{-1.0},
        .usability = Usability::invalid,
        .reasons = {QualityReason::sensor_fault, QualityReason::out_of_physical_range},
    };

    const std::string line = to_json_line(frame);

    EXPECT_NE(
        line.find(R"("current_a":{"value":-1.0,"usability":"invalid",)"
                  R"("reasons":["out_of_physical_range","sensor_fault"]})"),
        std::string::npos)
        << line;
}

TEST(DiagnosticJson, NamesEveryQualityReason)
{
    auto frame = field_device::make_phase_b_voltage_sag_scenario().at(0);
    frame.frequency = {
        .value = std::nullopt,
        .usability = Usability::unavailable,
        .reasons = {
            QualityReason::out_of_physical_range,
            QualityReason::sensor_fault,
            QualityReason::calculation_failed,
            QualityReason::insufficient_samples,
            QualityReason::estimated,
            QualityReason::substituted,
            QualityReason::source_stale,
            QualityReason::configuration_error,
            QualityReason::overflow,
            QualityReason::unknown,
        },
    };

    const std::string line = to_json_line(frame);

    EXPECT_NE(
        line.find(R"("reasons":["out_of_physical_range","sensor_fault","calculation_failed",)"
                  R"("insufficient_samples","estimated","substituted","source_stale",)"
                  R"("configuration_error","overflow","unknown"])"),
        std::string::npos)
        << line;
}

}  // namespace
}  // namespace grid_monitor
