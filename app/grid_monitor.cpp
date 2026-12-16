#include "grid_monitor.hpp"

#include "diagnostic_json.hpp"

#include "field_device/scenario.hpp"
#include "field_device/validation.hpp"
#include "field_device/voltage_sag.hpp"

#include <exception>
#include <string>

namespace grid_monitor {

namespace {

using field_device::EventTransitionKind;

constexpr std::string_view usage = "usage: grid-monitor --scenario <name>\n"
                                   "scenarios: phase-b-voltage-sag\n";

constexpr std::string_view phase_b_voltage_sag = "phase-b-voltage-sag";

// Secondary-side thresholds from the v1 executable contract.
constexpr field_device::VoltageSagConfiguration contract_configuration{
    .detection_threshold = field_device::VoltsRms{59.76},
    .recovery_threshold = field_device::VoltsRms{61.09},
};

void report_rejected(
    const field_device::MeasurementFrame& frame,
    const field_device::ValidationResult& result,
    std::ostream& err)
{
    err << "grid-monitor: frame " << frame.identity.sequence << " rejected: ";
    std::string_view separator;
    for (const auto& error : result.errors) {
        err << separator << error.field << ": " << field_device::to_string(error.issue);
        separator = "; ";
    }
    err << '\n';
}

// Text from the command line, made safe to show: printable ASCII stays as it is, and every
// other byte becomes \xNN, so that it can't act on a terminal or start a new line in a log.
std::string printable(const std::string_view text)
{
    constexpr std::string_view hex_digits = "0123456789abcdef";
    constexpr unsigned char first_printable = 0x20;
    constexpr unsigned char last_printable = 0x7e;
    constexpr unsigned digit_bits = 4;
    constexpr unsigned digit_mask = 0x0f;

    std::string shown;
    shown.reserve(text.size());
    for (const char letter : text) {
        const auto code = static_cast<unsigned char>(letter);
        if (code >= first_printable && code <= last_printable && letter != '\\') {
            shown += letter;
        } else {
            shown += "\\x";
            shown += hex_digits[code >> digit_bits];
            shown += hex_digits[code & digit_mask];
        }
    }
    return shown;
}

}  // namespace

int run(const std::span<const std::string_view> args, std::ostream& out, std::ostream& err)
{
    if (args.size() != 2 || args[0] != "--scenario") {
        err << usage;
        return exit_usage;
    }

    const std::string_view scenario = args[1];
    if (scenario != phase_b_voltage_sag) {
        err << "grid-monitor: unknown scenario '" << printable(scenario) << "'\n" << usage;
        return exit_usage;
    }

    return process_frames(field_device::make_phase_b_voltage_sag_scenario(), out, err);
}

int process_frames(
    const std::span<const field_device::MeasurementFrame> frames,
    std::ostream& out,
    std::ostream& err)
{
    try {
        field_device::VoltageSagDetector detector{contract_configuration};
        Summary summary;

        for (const auto& frame : frames) {
            // Validation before processing, visibly in the caller (v1 design).
            const auto validation = field_device::validate(frame);
            if (!validation.ok()) {
                report_rejected(frame, validation, err);
                return exit_processing_failure;
            }

            out << to_json_line(frame);
            ++summary.frames;

            for (const auto& transition : detector.process(frame)) {
                out << to_json_line(transition);
                if (transition.kind == EventTransitionKind::started) {
                    ++summary.events_started;
                } else {
                    ++summary.events_ended;
                }
            }
        }

        summary.active_events = summary.events_started - summary.events_ended;
        out << to_json_line(summary);
    } catch (const std::exception& error) {
        err << "grid-monitor: processing failed: " << error.what() << '\n';
        return exit_processing_failure;
    }

    return exit_success;
}

}  // namespace grid_monitor
