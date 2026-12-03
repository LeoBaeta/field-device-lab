#include "field_device/validation.hpp"

#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace field_device {

namespace {

constexpr std::array all_phases{Phase::a, Phase::b, Phase::c};

bool allowed_identifier_character(const char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z')
           || (character >= '0' && character <= '9') || character == '.' || character == '_'
           || character == '/' || character == '-';
}

std::optional<ValidationIssue> identifier_issue(const std::string& identifier)
{
    if (identifier.empty()) {
        return ValidationIssue::identifier_empty;
    }
    if (identifier.size() > max_identifier_length) {
        return ValidationIssue::identifier_too_long;
    }
    for (const char character : identifier) {
        if (!allowed_identifier_character(character)) {
            return ValidationIssue::identifier_bad_character;
        }
    }
    return std::nullopt;
}

enum class Range {
    non_negative,
    positive,
};

bool in_range(const double value, const Range range)
{
    return range == Range::positive ? value > 0.0 : value >= 0.0;
}

// At most one issue per value: the first rule it breaks, in the order below.
template <typename Quantity>
std::optional<ValidationIssue> value_issue(const Qualified<Quantity>& quantity, const Range range)
{
    const bool has_number = quantity.value.has_value();
    const bool unavailable = quantity.usability == Usability::unavailable;

    if (!unavailable && !has_number) {
        return ValidationIssue::value_missing;
    }
    if (unavailable && has_number) {
        return ValidationIssue::value_unexpected;
    }
    if (quantity.usability == Usability::good && !quantity.reasons.empty()) {
        return ValidationIssue::reasons_unexpected;
    }
    if (quantity.usability != Usability::good && quantity.reasons.empty()) {
        return ValidationIssue::reasons_missing;
    }
    if (!has_number) {
        return std::nullopt;
    }

    const double number = quantity.value->value;
    if (!std::isfinite(number)) {
        return ValidationIssue::value_not_finite;
    }
    // Invalid values exist to carry out-of-range numbers for diagnosis.
    const bool usable = quantity.usability == Usability::good
                        || quantity.usability == Usability::questionable;
    if (usable && !in_range(number, range)) {
        return ValidationIssue::value_out_of_range;
    }
    return std::nullopt;
}

std::string_view phase_name(const Phase phase)
{
    switch (phase) {
    case Phase::a:
        return "phase_a";
    case Phase::b:
        return "phase_b";
    case Phase::c:
        return "phase_c";
    }
    return "phase_unknown";
}

class Collector {
public:
    void check(std::string field, const std::optional<ValidationIssue> issue)
    {
        if (issue) {
            result_.errors.push_back({.field = std::move(field), .issue = *issue});
        }
    }

    [[nodiscard]] ValidationResult take()
    {
        return std::move(result_);
    }

private:
    ValidationResult result_;
};

}  // namespace

std::string_view to_string(const ValidationIssue issue)
{
    switch (issue) {
    case ValidationIssue::identifier_empty:
        return "identifier_empty";
    case ValidationIssue::identifier_too_long:
        return "identifier_too_long";
    case ValidationIssue::identifier_bad_character:
        return "identifier_bad_character";
    case ValidationIssue::negative_time:
        return "negative_time";
    case ValidationIssue::value_missing:
        return "value_missing";
    case ValidationIssue::value_unexpected:
        return "value_unexpected";
    case ValidationIssue::reasons_missing:
        return "reasons_missing";
    case ValidationIssue::reasons_unexpected:
        return "reasons_unexpected";
    case ValidationIssue::value_not_finite:
        return "value_not_finite";
    case ValidationIssue::value_out_of_range:
        return "value_out_of_range";
    }
    return "unknown";
}

ValidationResult validate(const MeasurementFrame& frame)
{
    Collector collector;

    collector.check("source_id", identifier_issue(frame.identity.source.value));
    collector.check("session_id", identifier_issue(frame.identity.session.value));

    if (frame.measurement_time.since_session_start.count() < 0) {
        collector.check("measurement_time", ValidationIssue::negative_time);
    }

    for (const Phase phase : all_phases) {
        const auto& measurement = frame.for_phase(phase);
        const std::string prefix{phase_name(phase)};
        collector.check(
            prefix + ".voltage", value_issue(measurement.voltage_line_to_neutral, Range::non_negative));
        collector.check(
            prefix + ".current", value_issue(measurement.line_current, Range::non_negative));
    }

    collector.check("frequency", value_issue(frame.frequency, Range::positive));

    return collector.take();
}

}  // namespace field_device
