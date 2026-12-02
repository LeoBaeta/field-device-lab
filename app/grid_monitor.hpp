#pragma once

#include <ostream>
#include <span>
#include <string_view>

namespace grid_monitor {

inline constexpr int exit_success = 0;
inline constexpr int exit_processing_failure = 1;
inline constexpr int exit_usage = 2;

// The whole grid-monitor program behind a testable boundary: arguments exclude the
// program name; records go to `out`, diagnostics to `err`. Returns the exit status.
[[nodiscard]] int run(
    std::span<const std::string_view> args, std::ostream& out, std::ostream& err);

}  // namespace grid_monitor
