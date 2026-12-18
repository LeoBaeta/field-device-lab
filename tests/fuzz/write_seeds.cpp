// Writes the messages that a fuzzer starts from, one per file. They come from encode(), so
// they always have the current format.
//
// Usage: frame-decoder-seeds FOLDER

#include "field_device/frame_codec.hpp"
#include "field_device/scenario.hpp"
#include "field_device/validation.hpp"

#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace field_device;

void write(const std::filesystem::path& path, const MeasurementFrame& frame)
{
    const auto message = encode(frame);
    if (!message) {
        throw std::runtime_error{"cannot encode " + path.string()};
    }
    std::ofstream file{path, std::ios::binary};
    for (const std::byte byte : *message) {
        file.put(std::to_integer<char>(byte));
    }
    file.close();
    if (!file) {
        throw std::runtime_error{"cannot write " + path.string()};
    }
}

// Every usability and every reason at least once.
MeasurementFrame every_quality()
{
    using enum QualityReason;
    MeasurementFrame frame{};
    frame.identity = {.source = {"lab/f1"}, .session = {"s1"}, .sequence = 1};
    frame.for_phase(Phase::a) = {
        .voltage_line_to_neutral = {.value = VoltsRms{66.4}, .usability = Usability::good},
        .line_current = {.value = AmperesRms{3.0},
                         .usability = Usability::questionable,
                         .reasons = {estimated, substituted, source_stale}},
    };
    frame.for_phase(Phase::b) = {
        .voltage_line_to_neutral = {.value = VoltsRms{-1.0},
                                    .usability = Usability::invalid,
                                    .reasons = {out_of_physical_range, overflow}},
        .line_current = {.value = std::nullopt,
                         .usability = Usability::unavailable,
                         .reasons = {sensor_fault, configuration_error}},
    };
    frame.for_phase(Phase::c) = {
        .voltage_line_to_neutral = {.value = std::nullopt,
                                    .usability = Usability::unavailable,
                                    .reasons = {calculation_failed, insufficient_samples}},
        .line_current = {.value = AmperesRms{0.0}, .usability = Usability::good},
    };
    frame.frequency = {
        .value = std::nullopt, .usability = Usability::unavailable, .reasons = {unknown}};
    return frame;
}

void write_seeds(const std::filesystem::path& folder)
{
    std::filesystem::create_directories(folder);
    const auto scenario = make_phase_b_voltage_sag_scenario();
    for (const MeasurementFrame& frame : scenario) {
        write(folder / ("scenario-" + std::to_string(frame.identity.sequence) + ".bin"), frame);
    }
    write(folder / "every-quality.bin", every_quality());

    MeasurementFrame longest = scenario.front();
    longest.identity.source.value.assign(max_identifier_length, 'a');
    longest.identity.session.value.assign(max_identifier_length, 'b');
    write(folder / "longest.bin", longest);
}

}  // namespace

int main(int argc, char* argv[])
{
    try {
        const std::vector<std::string> arguments(argv + 1, argv + argc);
        if (arguments.size() != 1) {
            throw std::runtime_error{"usage: frame-decoder-seeds FOLDER"};
        }
        write_seeds(arguments.front());
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 2;
    }
}
