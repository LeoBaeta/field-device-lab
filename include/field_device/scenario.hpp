#pragma once

#include "field_device/measurement.hpp"

#include <vector>

namespace field_device {

// The six frames of the v1 "phase-b-voltage-sag" scenario, in sequence order
// (docs/specs/v1-executable-contract.md). Values are secondary quantities.
[[nodiscard]] std::vector<MeasurementFrame> make_phase_b_voltage_sag_scenario();

}  // namespace field_device
