#include "grid_monitor.hpp"

#include "field_device/scenario.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace grid_monitor {
namespace {

struct RunResult {
    int status;
    std::string out;
    std::string err;
};

RunResult run_with(const std::vector<std::string_view>& args)
{
    std::ostringstream out;
    std::ostringstream err;
    const int status = run(args, out, err);
    return {status, out.str(), err.str()};
}

RunResult process_with(const std::vector<field_device::MeasurementFrame>& frames)
{
    std::ostringstream out;
    std::ostringstream err;
    const int status = process_frames(frames, out, err);
    return {status, out.str(), err.str()};
}

std::vector<std::string> lines_of(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream stream{text};
    for (std::string line; std::getline(stream, line);) {
        lines.push_back(line);
    }
    return lines;
}

std::size_t count_containing(const std::vector<std::string>& lines, std::string_view text)
{
    std::size_t count = 0;
    for (const auto& line : lines) {
        if (line.find(text) != std::string::npos) {
            ++count;
        }
    }
    return count;
}

TEST(GridMonitor, RunsThePhaseBScenarioSuccessfullyAndQuietly)
{
    const auto result = run_with({"--scenario", "phase-b-voltage-sag"});

    EXPECT_EQ(result.status, 0);
    EXPECT_TRUE(result.err.empty()) << result.err;
}

TEST(GridMonitor, EmitsSixMeasurementsTwoEventsAndOneSummary)
{
    const auto lines = lines_of(run_with({"--scenario", "phase-b-voltage-sag"}).out);

    ASSERT_EQ(lines.size(), 9U);
    EXPECT_EQ(count_containing(lines, R"("type":"measurement")"), 6U);
    EXPECT_EQ(count_containing(lines, R"("type":"event")"), 2U);
    EXPECT_EQ(
        lines.back(),
        R"({"type":"summary","frames":6,"events_started":1,"events_ended":1,"active_events":0})");
}

TEST(GridMonitor, ShowsControlCharactersInAnUnknownScenarioNameAsCodes)
{
    // Escape sequences (ESC, 8-bit CSI), a new line and DEL would act on a terminal.
    const auto result = run_with({"--scenario", "x\x1b[2J\x9b\n\x7f\\"});

    EXPECT_EQ(result.status, exit_usage);
    EXPECT_NE(result.err.find(R"(unknown scenario 'x\x1b[2J\x9b\x0a\x7f\x5c')"), std::string::npos)
        << result.err;
    for (const char letter : result.err) {
        const auto code = static_cast<unsigned char>(letter);
        EXPECT_TRUE(letter == '\n' || (code >= 0x20U && code < 0x7fU))
            << "raw character " << static_cast<unsigned>(code) << " in: " << result.err;
    }
}

TEST(GridMonitor, ShowsAnUnknownPrintableScenarioNameUnchanged)
{
    const auto result = run_with({"--scenario", "Phase B: swell #2"});

    EXPECT_NE(result.err.find("unknown scenario 'Phase B: swell #2'"), std::string::npos)
        << result.err;
}

TEST(GridMonitor, PutsEachEventRightAfterTheMeasurementThatCausedIt)
{
    const auto lines = lines_of(run_with({"--scenario", "phase-b-voltage-sag"}).out);

    ASSERT_EQ(lines.size(), 9U);
    // Frames 0, 1, 2, then the start; frames 3, 4, 5, then the end.
    EXPECT_NE(lines[2].find(R"("sequence":2)"), std::string::npos);
    EXPECT_NE(lines[3].find(R"("transition":"started")"), std::string::npos);
    EXPECT_NE(lines[6].find(R"("sequence":5)"), std::string::npos);
    EXPECT_NE(lines[7].find(R"("transition":"ended")"), std::string::npos);
    EXPECT_NE(lines[7].find(R"("duration_ms":60)"), std::string::npos);
}

TEST(GridMonitor, RejectsMissingArgumentsWithUsage)
{
    const auto result = run_with({});

    EXPECT_NE(result.status, 0);
    EXPECT_TRUE(result.out.empty());
    EXPECT_NE(result.err.find("usage: grid-monitor --scenario <name>"), std::string::npos)
        << result.err;
}

TEST(GridMonitor, RejectsAnUnknownOptionWithUsage)
{
    const auto result = run_with({"--frobnicate"});

    EXPECT_NE(result.status, 0);
    EXPECT_TRUE(result.out.empty());
    EXPECT_NE(result.err.find("usage:"), std::string::npos) << result.err;
}

TEST(GridMonitor, RejectsAScenarioOptionWithoutAName)
{
    const auto result = run_with({"--scenario"});

    EXPECT_NE(result.status, 0);
    EXPECT_NE(result.err.find("usage:"), std::string::npos) << result.err;
}

TEST(GridMonitor, NamesAnUnknownScenario)
{
    const auto result = run_with({"--scenario", "phase-z-swell"});

    EXPECT_NE(result.status, 0);
    EXPECT_TRUE(result.out.empty());
    EXPECT_NE(result.err.find("unknown scenario 'phase-z-swell'"), std::string::npos)
        << result.err;
}

TEST(ProcessFrames, MatchesRunForTheBuiltInScenario)
{
    const auto processed = process_with(field_device::make_phase_b_voltage_sag_scenario());
    const auto ran = run_with({"--scenario", "phase-b-voltage-sag"});

    EXPECT_EQ(processed.status, exit_success);
    EXPECT_EQ(processed.out, ran.out);
    EXPECT_TRUE(processed.err.empty());
}

TEST(ProcessFrames, StopsAtAnInvalidFrameWithoutASummary)
{
    auto frames = field_device::make_phase_b_voltage_sag_scenario();
    frames.at(3).frequency.value = field_device::Hertz{0.0};

    const auto result = process_with(frames);
    const auto lines = lines_of(result.out);

    EXPECT_EQ(result.status, exit_processing_failure);
    // Frames 0-2 and the sag start were already written; frame 3 is not.
    EXPECT_EQ(count_containing(lines, R"("type":"measurement")"), 3U);
    EXPECT_EQ(count_containing(lines, R"("sequence":3)"), 0U);
    EXPECT_EQ(count_containing(lines, R"("type":"summary")"), 0U);
}

TEST(ProcessFrames, NamesTheRejectedFrameAndEveryError)
{
    auto frames = field_device::make_phase_b_voltage_sag_scenario();
    frames.at(3).frequency.value = field_device::Hertz{0.0};
    frames.at(3).for_phase(field_device::Phase::a).line_current.value.reset();

    const auto result = process_with(frames);

    EXPECT_NE(
        result.err.find("grid-monitor: frame 3 rejected: "
                        "phase_a.current: value_missing; frequency: value_out_of_range\n"),
        std::string::npos)
        << result.err;
}

}  // namespace
}  // namespace grid_monitor
