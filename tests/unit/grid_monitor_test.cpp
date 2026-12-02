#include "grid_monitor.hpp"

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

}  // namespace
}  // namespace grid_monitor
