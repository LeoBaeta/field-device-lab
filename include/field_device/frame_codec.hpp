#pragma once

#include "field_device/measurement.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace field_device {

// The binary message of the internal link (ADR 0009).

// Longest message that encode() writes and decode() accepts, in bytes.
inline constexpr std::size_t max_frame_message_size = 352;

enum class DecodeError {
    truncated,
    unsupported_version,
    identifier_too_long,
    unknown_usability,
    unknown_reason,
    trailing_bytes,
};

// Nothing if the format cannot represent the frame: an identifier longer than
// max_identifier_length, or a value that is absent or present against its usability.
[[nodiscard]] std::optional<std::vector<std::byte>> encode(const MeasurementFrame& frame);

// Reads exactly one complete message, which nobody else may change meanwhile. Reports the
// first problem. Checks the structure only: do not use the frame before validate() accepts it.
[[nodiscard]] std::variant<MeasurementFrame, DecodeError> decode(std::span<const std::byte> message);

}  // namespace field_device
