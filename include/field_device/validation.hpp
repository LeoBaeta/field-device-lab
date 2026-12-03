#pragma once

#include "field_device/measurement.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace field_device {

// Longest accepted source or session identifier, in bytes.
inline constexpr std::size_t max_identifier_length = 128;

enum class ValidationIssue {
    identifier_empty,
    identifier_too_long,
    identifier_bad_character,
    negative_time,
    value_missing,
    value_unexpected,
    reasons_missing,
    reasons_unexpected,
    value_not_finite,
    value_out_of_range,
};

[[nodiscard]] std::string_view to_string(ValidationIssue issue);

struct ValidationError {
    // Which part of the frame: "source_id", "measurement_time", "phase_b.voltage", ...
    std::string field;
    ValidationIssue issue{};
};

struct ValidationResult {
    std::vector<ValidationError> errors;

    [[nodiscard]] bool ok() const
    {
        return errors.empty();
    }
};

// Stateless checks of one frame (ADR 0003 and the v1 design): identifier rules,
// non-negative time, and the presence, reason, finiteness and range rules of every
// qualified value. Reports all errors in one pass, in frame order. Sequence gaps,
// duplicates and time regression need stream history and are not checked here.
[[nodiscard]] ValidationResult validate(const MeasurementFrame& frame);

}  // namespace field_device
