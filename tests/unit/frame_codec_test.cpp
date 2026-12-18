#include "field_device/frame_codec.hpp"

#include "field_device/scenario.hpp"
#include "field_device/validation.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace field_device {
namespace {

using Message = std::vector<std::byte>;

Message bytes(const std::initializer_list<unsigned> values)
{
    Message message;
    for (const unsigned value : values) {
        message.push_back(static_cast<std::byte>(value));
    }
    return message;
}

// The example of ADR 0009, written out by hand.
Message example_message()
{
    return bytes({
        0x01,                                                              // version
        0x06, 0x6c, 0x61, 0x62, 0x2f, 0x66, 0x31,                          // "lab/f1"
        0x02, 0x73, 0x31,                                                  // "s1"
        0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,                    // sequence
        0x00, 0x87, 0x93, 0x03, 0x00, 0x00, 0x00, 0x00,                    // time
        0x00, 0x00, 0x00, 0x9a, 0x99, 0x99, 0x99, 0x99, 0x99, 0x50, 0x40,  // A voltage
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x40,  // A current
        0x01, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4d, 0x40,  // B voltage
        0x03, 0x02, 0x00,                                                  // B current
        0x00, 0x00, 0x00, 0x9a, 0x99, 0x99, 0x99, 0x99, 0x99, 0x50, 0x40,  // C voltage
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x40,  // C current
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4e, 0x40,  // frequency
    });
}

// Where fields of the example start.
constexpr std::size_t source_length_at = 1;
constexpr std::size_t session_length_at = 8;
constexpr std::size_t first_measurement_at = 27;

MeasurementFrame example_frame()
{
    MeasurementFrame frame{};
    frame.identity = {.source = {"lab/f1"}, .session = {"s1"}, .sequence = 3};
    frame.measurement_time = {std::chrono::milliseconds{60}};
    for (const Phase phase : {Phase::a, Phase::b, Phase::c}) {
        frame.for_phase(phase) = {
            .voltage_line_to_neutral = {.value = VoltsRms{66.4}, .usability = Usability::good},
            .line_current = {.value = AmperesRms{3.0}, .usability = Usability::good},
        };
    }
    frame.for_phase(Phase::b) = {
        .voltage_line_to_neutral = {.value = VoltsRms{58.0},
                                    .usability = Usability::questionable,
                                    .reasons = {QualityReason::estimated}},
        .line_current = {.value = std::nullopt,
                         .usability = Usability::unavailable,
                         .reasons = {QualityReason::sensor_fault}},
    };
    frame.frequency = {.value = Hertz{60.0}, .usability = Usability::good};
    return frame;
}

template <typename Quantity>
void expect_equal(const Qualified<Quantity>& actual, const Qualified<Quantity>& expected)
{
    EXPECT_EQ(actual.usability, expected.usability);
    EXPECT_EQ(actual.reasons, expected.reasons);
    ASSERT_EQ(actual.value.has_value(), expected.value.has_value());
    if (expected.value) {
        EXPECT_EQ(actual.value->value, expected.value->value);
    }
}

void expect_equal(const MeasurementFrame& actual, const MeasurementFrame& expected)
{
    EXPECT_EQ(actual.identity.source.value, expected.identity.source.value);
    EXPECT_EQ(actual.identity.session.value, expected.identity.session.value);
    EXPECT_EQ(actual.identity.sequence, expected.identity.sequence);
    EXPECT_EQ(actual.measurement_time.since_session_start,
              expected.measurement_time.since_session_start);
    for (const Phase phase : {Phase::a, Phase::b, Phase::c}) {
        expect_equal(actual.for_phase(phase).voltage_line_to_neutral,
                     expected.for_phase(phase).voltage_line_to_neutral);
        expect_equal(actual.for_phase(phase).line_current, expected.for_phase(phase).line_current);
    }
    expect_equal(actual.frequency, expected.frequency);
}

// Encodes and decodes the frame and expects the same frame.
void expect_round_trip(const MeasurementFrame& frame)
{
    const auto message = encode(frame);
    ASSERT_TRUE(message.has_value());
    const auto decoded = decode(*message);
    ASSERT_TRUE(std::holds_alternative<MeasurementFrame>(decoded));
    expect_equal(std::get<MeasurementFrame>(decoded), frame);
}

void expect_error(const std::span<const std::byte> message, const DecodeError expected)
{
    const auto result = decode(message);
    ASSERT_TRUE(std::holds_alternative<DecodeError>(result));
    EXPECT_EQ(std::get<DecodeError>(result), expected);
}

Message example_with(const std::size_t position, const unsigned value)
{
    Message message = example_message();
    message.at(position) = static_cast<std::byte>(value);
    return message;
}

TEST(FrameEncode, WritesTheDocumentedExample)
{
    EXPECT_EQ(encode(example_frame()), example_message());
}

TEST(FrameEncode, LongestFrameHasTheMaximumSize)
{
    MeasurementFrame frame = make_phase_b_voltage_sag_scenario().front();
    frame.identity.source.value.assign(max_identifier_length, 'a');
    frame.identity.session.value.assign(max_identifier_length, 'b');

    const auto message = encode(frame);

    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->size(), max_frame_message_size);
    expect_round_trip(frame);
}

TEST(FrameEncode, RefusesTooLongIdentifiers)
{
    MeasurementFrame long_source = example_frame();
    long_source.identity.source.value.assign(max_identifier_length + 1, 'a');
    EXPECT_EQ(encode(long_source), std::nullopt);

    MeasurementFrame long_session = example_frame();
    long_session.identity.session.value.assign(max_identifier_length + 1, 'a');
    EXPECT_EQ(encode(long_session), std::nullopt);
}

TEST(FrameEncode, RefusesAValueThatContradictsItsUsability)
{
    MeasurementFrame missing = example_frame();
    missing.frequency.value.reset();
    EXPECT_EQ(encode(missing), std::nullopt);

    MeasurementFrame unexpected = example_frame();
    unexpected.for_phase(Phase::b).line_current.value = AmperesRms{1.0};
    EXPECT_EQ(encode(unexpected), std::nullopt);
}

TEST(FrameDecode, ReadsTheDocumentedExample)
{
    const auto result = decode(example_message());

    ASSERT_TRUE(std::holds_alternative<MeasurementFrame>(result));
    expect_equal(std::get<MeasurementFrame>(result), example_frame());
}

TEST(FrameDecode, RoundTripsEveryScenarioFrame)
{
    for (const MeasurementFrame& frame : make_phase_b_voltage_sag_scenario()) {
        expect_round_trip(frame);
    }
}

// The numbers of ADR 0009, independent of the order of the C++ enumerations.
TEST(FrameDecode, MapsEveryUsability)
{
    constexpr std::array expected{
        Usability::good, Usability::questionable, Usability::invalid, Usability::unavailable};
    for (std::size_t code = 0; code < expected.size(); ++code) {
        SCOPED_TRACE(code);
        Message message = example_with(first_measurement_at, static_cast<unsigned>(code));
        if (expected.at(code) == Usability::unavailable) {
            const auto value = message.begin() + first_measurement_at + 3;
            message.erase(value, value + 8);
        }

        const auto result = decode(message);

        ASSERT_TRUE(std::holds_alternative<MeasurementFrame>(result));
        const auto& frame = std::get<MeasurementFrame>(result);
        EXPECT_EQ(frame.for_phase(Phase::a).voltage_line_to_neutral.usability, expected.at(code));
        EXPECT_EQ(encode(frame), message);
    }
}

TEST(FrameDecode, MapsEveryReason)
{
    constexpr std::array expected{
        QualityReason::out_of_physical_range, QualityReason::sensor_fault,
        QualityReason::calculation_failed,    QualityReason::insufficient_samples,
        QualityReason::estimated,             QualityReason::substituted,
        QualityReason::source_stale,          QualityReason::configuration_error,
        QualityReason::overflow,              QualityReason::unknown,
    };
    ASSERT_EQ(expected.size(), quality_reason_count);
    for (std::size_t bit = 0; bit < expected.size(); ++bit) {
        SCOPED_TRACE(bit);
        const unsigned bits = 1U << bit;
        Message message = example_with(first_measurement_at + 1, bits & 0xffU);
        message.at(first_measurement_at + 2) = static_cast<std::byte>(bits >> 8U);

        const auto result = decode(message);

        ASSERT_TRUE(std::holds_alternative<MeasurementFrame>(result));
        const auto& frame = std::get<MeasurementFrame>(result);
        EXPECT_EQ(frame.for_phase(Phase::a).voltage_line_to_neutral.reasons,
                  QualityReasons{expected.at(bit)});
        EXPECT_EQ(encode(frame), message);
    }
}

TEST(FrameDecode, RejectsAMessageCutAtEveryLength)
{
    const Message message = example_message();
    for (std::size_t length = 0; length < message.size(); ++length) {
        SCOPED_TRACE(length);
        // An exact copy, so that AddressSanitizer sees one byte too many.
        const Message cut(message.begin(), message.begin() + static_cast<std::ptrdiff_t>(length));
        expect_error(cut, DecodeError::truncated);
    }
}

TEST(FrameDecode, RejectsOtherVersions)
{
    expect_error(example_with(0, 0), DecodeError::unsupported_version);
    expect_error(example_with(0, 2), DecodeError::unsupported_version);
}

TEST(FrameDecode, RejectsTooLongIdentifiers)
{
    // The bytes are all there: only the length is wrong.
    for (const std::size_t position : {source_length_at, session_length_at}) {
        for (const unsigned length : {129U, 255U}) {
            Message message = example_with(position, length);
            message.resize(message.size() + length);
            expect_error(message, DecodeError::identifier_too_long);
        }
    }
}

TEST(FrameDecode, RejectsUnknownUsability)
{
    expect_error(example_with(first_measurement_at, 4), DecodeError::unknown_usability);
    expect_error(example_with(first_measurement_at, 255), DecodeError::unknown_usability);
}

TEST(FrameDecode, RejectsEveryUndefinedReasonBit)
{
    for (unsigned bit = 10; bit < 16; ++bit) {
        SCOPED_TRACE(bit);
        expect_error(example_with(first_measurement_at + 2, (1U << bit) >> 8U),
                     DecodeError::unknown_reason);
    }
}

TEST(FrameDecode, RejectsBytesLeftOver)
{
    Message message = example_message();
    message.push_back(std::byte{0});
    expect_error(message, DecodeError::trailing_bytes);
}

// Content that is wrong but well formed passes the decoder and is stopped by validate().
TEST(FrameDecode, LeavesTheContentToValidation)
{
    MeasurementFrame frame = example_frame();
    frame.identity.source.value = std::string{"lab\0\x1b", 5};
    frame.identity.session.value.clear();
    frame.measurement_time = {std::chrono::nanoseconds{-1}};
    frame.for_phase(Phase::a).voltage_line_to_neutral.value =
        VoltsRms{std::numeric_limits<double>::quiet_NaN()};
    const auto message = encode(frame);
    ASSERT_TRUE(message.has_value());

    const auto result = decode(*message);

    ASSERT_TRUE(std::holds_alternative<MeasurementFrame>(result));
    const ValidationResult validation = validate(std::get<MeasurementFrame>(result));
    const auto reports = [&validation](const ValidationIssue issue) {
        return std::ranges::any_of(validation.errors, [issue](const ValidationError& error) {
            return error.issue == issue;
        });
    };
    EXPECT_TRUE(reports(ValidationIssue::identifier_bad_character));
    EXPECT_TRUE(reports(ValidationIssue::identifier_empty));
    EXPECT_TRUE(reports(ValidationIssue::negative_time));
    EXPECT_TRUE(reports(ValidationIssue::value_not_finite));
}

TEST(FrameDecode, KeepsTheWholeNumberRange)
{
    MeasurementFrame frame = example_frame();
    frame.identity.sequence = std::numeric_limits<std::uint64_t>::max();
    frame.measurement_time = {std::chrono::nanoseconds::min()};
    expect_round_trip(frame);
}

}  // namespace
}  // namespace field_device
