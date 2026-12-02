#include "diagnostic_json.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <optional>
#include <string_view>

namespace grid_monitor {

namespace {

// Insertion-ordered, so key order is part of the output contract.
using Json = nlohmann::ordered_json;

using field_device::EventTransitionKind;
using field_device::Phase;
using field_device::Qualified;
using field_device::Usability;

std::string_view name(const Usability usability)
{
    switch (usability) {
    case Usability::good:
        return "good";
    case Usability::questionable:
        return "questionable";
    case Usability::invalid:
        return "invalid";
    case Usability::unavailable:
        return "unavailable";
    }
    return "unknown";
}

std::string_view name(const Phase phase)
{
    switch (phase) {
    case Phase::a:
        return "a";
    case Phase::b:
        return "b";
    case Phase::c:
        return "c";
    }
    return "unknown";
}

std::string_view name(const EventTransitionKind kind)
{
    switch (kind) {
    case EventTransitionKind::started:
        return "started";
    case EventTransitionKind::ended:
        return "ended";
    }
    return "unknown";
}

std::int64_t milliseconds(const std::chrono::nanoseconds duration)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

template <typename Quantity>
Json qualified(const Qualified<Quantity>& quantity)
{
    // Quality reasons are not modelled yet; the list stays empty until they are.
    return Json{
        {"value", quantity.value ? Json(quantity.value->value) : Json(nullptr)},
        {"usability", name(quantity.usability)},
        {"reasons", Json::array()},
    };
}

std::string line(const Json& record)
{
    return record.dump() + '\n';
}

}  // namespace

std::string to_json_line(const field_device::MeasurementFrame& frame)
{
    Json phases = Json::object();
    for (const Phase phase : {Phase::a, Phase::b, Phase::c}) {
        const auto& measurement = frame.for_phase(phase);
        phases[std::string{name(phase)}] = Json{
            {"voltage_v", qualified(measurement.voltage_line_to_neutral)},
            {"current_a", qualified(measurement.line_current)},
        };
    }

    return line(Json{
        {"type", "measurement"},
        {"source_id", frame.identity.source.value},
        {"session_id", frame.identity.session.value},
        {"sequence", frame.identity.sequence},
        {"measurement_time_ms", milliseconds(frame.measurement_time.since_session_start)},
        {"phases", phases},
        {"frequency_hz", qualified(frame.frequency)},
    });
}

std::string to_json_line(const field_device::VoltageSagTransition& transition)
{
    Json record{
        {"type", "event"},
        {"event", "voltage_sag"},
        {"phase", name(transition.phase)},
        {"transition", name(transition.kind)},
        {"measurement_time_ms", milliseconds(transition.time.since_session_start)},
        {"voltage_v", transition.observed_voltage.value},
    };
    if (transition.duration) {
        record["duration_ms"] = milliseconds(*transition.duration);
    }
    return line(record);
}

std::string to_json_line(const Summary& summary)
{
    return line(Json{
        {"type", "summary"},
        {"frames", summary.frames},
        {"events_started", summary.events_started},
        {"events_ended", summary.events_ended},
        {"active_events", summary.active_events},
    });
}

}  // namespace grid_monitor
