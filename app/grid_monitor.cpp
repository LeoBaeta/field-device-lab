#include "grid_monitor.hpp"

#include "diagnostic_json.hpp"

#include "field_device/scenario.hpp"
#include "field_device/voltage_sag.hpp"

#include <exception>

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

Summary process_phase_b_voltage_sag(std::ostream& out)
{
    field_device::VoltageSagDetector detector{contract_configuration};
    Summary summary;

    for (const auto& frame : field_device::make_phase_b_voltage_sag_scenario()) {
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
    return summary;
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
        err << "grid-monitor: unknown scenario '" << scenario << "'\n" << usage;
        return exit_usage;
    }

    try {
        const Summary summary = process_phase_b_voltage_sag(out);
        out << to_json_line(summary);
    } catch (const std::exception& error) {
        err << "grid-monitor: processing failed: " << error.what() << '\n';
        return exit_processing_failure;
    }

    return exit_success;
}

}  // namespace grid_monitor
