#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>

namespace field_device {

enum class Usability {
    good,
    questionable,
    invalid,
    unavailable,
};

// Protocol-neutral reasons a value is not simply good (ADR 0003). Declaration order is
// the iteration order of QualityReasons. `unknown` stays last: quality_reason_count is
// checked against it below.
enum class QualityReason : std::uint8_t {
    out_of_physical_range,
    sensor_fault,
    calculation_failed,
    insufficient_samples,
    estimated,
    substituted,
    source_stale,
    configuration_error,
    overflow,
    unknown,
};

inline constexpr std::size_t quality_reason_count = 10;

// A reason added without updating the count would be silently skipped by iteration.
static_assert(static_cast<std::size_t>(QualityReason::unknown) + 1 == quality_reason_count);
// One bit per reason in a std::uint16_t.
static_assert(quality_reason_count <= std::numeric_limits<std::uint16_t>::digits);

// A set of quality reasons. Each reason is held at most once and iteration follows the
// vocabulary order, so equal sets always serialize the same way. Callers use the named
// operations; the bit representation is private.
class QualityReasons {
public:
    class Iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = QualityReason;
        using difference_type = std::ptrdiff_t;
        using pointer = void;
        using reference = QualityReason;

        Iterator() = default;

        [[nodiscard]] QualityReason operator*() const
        {
            return static_cast<QualityReason>(index_);
        }

        Iterator& operator++()
        {
            ++index_;
            skip_absent();
            return *this;
        }

        Iterator operator++(int)
        {
            Iterator previous = *this;
            ++*this;
            return previous;
        }

        [[nodiscard]] bool operator==(const Iterator& other) const = default;

    private:
        friend class QualityReasons;

        Iterator(const std::uint16_t bits, const std::size_t index)
            : bits_{bits}, index_{index}
        {
            skip_absent();
        }

        void skip_absent()
        {
            while (index_ < quality_reason_count && (bits_ & (1U << index_)) == 0U) {
                ++index_;
            }
        }

        std::uint16_t bits_{0};
        std::size_t index_{quality_reason_count};
    };

    QualityReasons() = default;

    QualityReasons(const std::initializer_list<QualityReason> reasons)
    {
        for (const QualityReason reason : reasons) {
            add(reason);
        }
    }

    void add(const QualityReason reason)
    {
        bits_ = static_cast<std::uint16_t>(bits_ | bit(reason));
    }

    [[nodiscard]] bool contains(const QualityReason reason) const
    {
        return (bits_ & bit(reason)) != 0U;
    }

    [[nodiscard]] bool empty() const
    {
        return bits_ == 0U;
    }

    [[nodiscard]] Iterator begin() const
    {
        return Iterator{bits_, 0};
    }

    [[nodiscard]] Iterator end() const
    {
        return Iterator{bits_, quality_reason_count};
    }

    [[nodiscard]] bool operator==(const QualityReasons& other) const = default;

private:
    [[nodiscard]] static std::uint16_t bit(const QualityReason reason)
    {
        return static_cast<std::uint16_t>(1U << static_cast<unsigned>(reason));
    }

    std::uint16_t bits_{0};
};

// A measured quantity together with how far it can be trusted and why (ADR 0003).
template <typename Quantity>
struct Qualified {
    std::optional<Quantity> value;
    Usability usability{Usability::unavailable};
    QualityReasons reasons{};
};

}  // namespace field_device
