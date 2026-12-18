#include "field_device/frame_codec.hpp"

#include "field_device/validation.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <iterator>
#include <limits>
#include <ranges>
#include <string>
#include <utility>

namespace field_device {

namespace {

constexpr std::uint8_t format_version = 1;
constexpr unsigned bits_per_byte = 8;

// The numbers of ADR 0009: a code is its position here. They belong to the format, so
// reordering the enumerations must not change them.
constexpr std::array usability_codes{
    Usability::good,
    Usability::questionable,
    Usability::invalid,
    Usability::unavailable,
};
constexpr std::array reason_bits{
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
};
static_assert(reason_bits.size() == quality_reason_count);

constexpr std::array all_phases{Phase::a, Phase::b, Phase::c};

static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == sizeof(std::uint64_t));

class Writer {
public:
    template <std::unsigned_integral Number>
    void number(const Number value)
    {
        for (std::size_t index = 0; index < sizeof(Number); ++index) {
            message_.push_back(static_cast<std::byte>(value >> (index * bits_per_byte)));
        }
    }

    [[nodiscard]] bool identifier(const std::string& text)
    {
        if (text.size() > max_identifier_length) {
            return false;
        }
        number(static_cast<std::uint8_t>(text.size()));
        std::ranges::transform(text, std::back_inserter(message_), [](const char character) {
            return static_cast<std::byte>(character);
        });
        return true;
    }

    template <typename Quantity>
    [[nodiscard]] bool measurement(const Qualified<Quantity>& quantity)
    {
        const auto* const code = std::ranges::find(usability_codes, quantity.usability);
        const bool unavailable = quantity.usability == Usability::unavailable;
        if (code == usability_codes.end() || quantity.value.has_value() == unavailable) {
            return false;
        }
        number(static_cast<std::uint8_t>(std::distance(usability_codes.begin(), code)));

        std::uint16_t reasons = 0;
        for (std::size_t bit = 0; bit < reason_bits.size(); ++bit) {
            if (quantity.reasons.contains(reason_bits.at(bit))) {
                reasons = static_cast<std::uint16_t>(reasons | (1U << bit));
            }
        }
        number(reasons);

        if (quantity.value) {
            number(std::bit_cast<std::uint64_t>(quantity.value->value));
        }
        return true;
    }

    [[nodiscard]] std::vector<std::byte> take()
    {
        return std::move(message_);
    }

private:
    std::vector<std::byte> message_;
};

// Reads the fields in order. After the first problem, error() says what it was and the
// remaining message must not be read.
class Reader {
public:
    explicit Reader(const std::span<const std::byte> message) : rest_{message} {}

    template <std::unsigned_integral Number>
    [[nodiscard]] std::optional<Number> number()
    {
        const auto field = take(sizeof(Number));
        if (!field) {
            return std::nullopt;
        }
        std::uint64_t value = 0;
        for (const std::byte byte : *field | std::views::reverse) {
            value = (value << bits_per_byte) | std::to_integer<std::uint64_t>(byte);
        }
        return static_cast<Number>(value);
    }

    [[nodiscard]] std::optional<std::string> identifier()
    {
        const auto length = number<std::uint8_t>();
        if (!length) {
            return std::nullopt;
        }
        if (*length > max_identifier_length) {
            return fail(DecodeError::identifier_too_long);
        }
        const auto field = take(*length);
        if (!field) {
            return std::nullopt;
        }
        std::string text;
        text.reserve(field->size());
        std::ranges::transform(*field, std::back_inserter(text), [](const std::byte byte) {
            return std::to_integer<char>(byte);
        });
        return text;
    }

    template <typename Quantity>
    [[nodiscard]] bool measurement(Qualified<Quantity>& quantity)
    {
        const auto code = number<std::uint8_t>();
        if (!code) {
            return false;
        }
        if (*code >= usability_codes.size()) {
            error_ = DecodeError::unknown_usability;
            return false;
        }
        quantity.usability = usability_codes.at(*code);

        const auto reasons = number<std::uint16_t>();
        if (!reasons) {
            return false;
        }
        if ((*reasons >> reason_bits.size()) != 0) {
            error_ = DecodeError::unknown_reason;
            return false;
        }
        for (std::size_t bit = 0; bit < reason_bits.size(); ++bit) {
            if ((*reasons & (1U << bit)) != 0U) {
                quantity.reasons.add(reason_bits.at(bit));
            }
        }

        if (quantity.usability == Usability::unavailable) {
            return true;
        }
        const auto value = number<std::uint64_t>();
        if (!value) {
            return false;
        }
        quantity.value = Quantity{std::bit_cast<double>(*value)};
        return true;
    }

    [[nodiscard]] bool at_end() const
    {
        return rest_.empty();
    }

    [[nodiscard]] DecodeError error() const
    {
        return error_;
    }

private:
    // The only place that moves through the message, so the only bounds check.
    [[nodiscard]] std::optional<std::span<const std::byte>> take(const std::size_t count)
    {
        if (count > rest_.size()) {
            return fail(DecodeError::truncated);
        }
        const auto field = rest_.first(count);
        rest_ = rest_.subspan(count);
        return field;
    }

    [[nodiscard]] std::nullopt_t fail(const DecodeError error)
    {
        error_ = error;
        return std::nullopt;
    }

    std::span<const std::byte> rest_;
    DecodeError error_{DecodeError::truncated};
};

}  // namespace

std::optional<std::vector<std::byte>> encode(const MeasurementFrame& frame)
{
    Writer writer;
    writer.number(format_version);
    if (!writer.identifier(frame.identity.source.value)
        || !writer.identifier(frame.identity.session.value)) {
        return std::nullopt;
    }
    writer.number(frame.identity.sequence);
    writer.number(
        std::bit_cast<std::uint64_t>(std::int64_t{frame.measurement_time.since_session_start.count()}));
    for (const Phase phase : all_phases) {
        const PhaseMeasurement& measurement = frame.for_phase(phase);
        if (!writer.measurement(measurement.voltage_line_to_neutral)
            || !writer.measurement(measurement.line_current)) {
            return std::nullopt;
        }
    }
    if (!writer.measurement(frame.frequency)) {
        return std::nullopt;
    }
    return writer.take();
}

std::variant<MeasurementFrame, DecodeError> decode(const std::span<const std::byte> message)
{
    Reader reader{message};

    const auto version = reader.number<std::uint8_t>();
    if (!version) {
        return reader.error();
    }
    if (*version != format_version) {
        return DecodeError::unsupported_version;
    }

    auto source = reader.identifier();
    if (!source) {
        return reader.error();
    }
    auto session = reader.identifier();
    if (!session) {
        return reader.error();
    }
    const auto sequence = reader.number<std::uint64_t>();
    if (!sequence) {
        return reader.error();
    }
    const auto time = reader.number<std::uint64_t>();
    if (!time) {
        return reader.error();
    }

    MeasurementFrame frame{};
    frame.identity = {
        .source = SourceId{*std::move(source)},
        .session = SessionId{*std::move(session)},
        .sequence = *sequence,
    };
    frame.measurement_time = {std::chrono::nanoseconds{std::bit_cast<std::int64_t>(*time)}};

    for (const Phase phase : all_phases) {
        PhaseMeasurement& measurement = frame.for_phase(phase);
        if (!reader.measurement(measurement.voltage_line_to_neutral)
            || !reader.measurement(measurement.line_current)) {
            return reader.error();
        }
    }
    if (!reader.measurement(frame.frequency)) {
        return reader.error();
    }
    if (!reader.at_end()) {
        return DecodeError::trailing_bytes;
    }
    return frame;
}

}  // namespace field_device
