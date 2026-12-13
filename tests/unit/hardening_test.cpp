// The build must stop the program on an out-of-range container index instead of reading
// other memory (docs/security/compiler-hardening.md). No binary checker can see this
// option, so this test uses it. Sanitizer builds leave it out: they have their own checks.

#include <array>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

namespace {

// Known only at run time, so neither the compiler nor a static analyser sees the mistake.
std::size_t index_after_last(std::size_t size) {
    const volatile std::size_t index = size;
    return index;
}

TEST(HardeningDeathTest, VectorIndexOutOfRangeStopsTheProgram) {
    const std::vector<int> values(3);
    EXPECT_DEATH(static_cast<void>(values[index_after_last(values.size())]), "Assertion");
}

TEST(HardeningDeathTest, ArrayIndexOutOfRangeStopsTheProgram) {
    const std::array<int, 3> values{};
    // The mistake is the point of the test.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
    EXPECT_DEATH(static_cast<void>(values[index_after_last(values.size())]), "Assertion");
}

}  // namespace
