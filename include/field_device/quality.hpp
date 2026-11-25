#pragma once

#include <optional>

namespace field_device {

enum class Usability {
    good,
    questionable,
    invalid,
    unavailable,
};

// A measured quantity together with how far it can be trusted (ADR 0003).
// Quality reasons are added with frame validation.
template <typename Quantity>
struct Qualified {
    std::optional<Quantity> value;
    Usability usability{Usability::unavailable};
};

}  // namespace field_device
