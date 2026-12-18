// Fuzz target for decode() (docs/security/fuzzing.md). AFL++ and libFuzzer call it with one
// input after another, and tests/fuzz/replay.cpp with saved ones.

#include "field_device/frame_codec.hpp"
#include "field_device/validation.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

namespace {

void require(const bool condition, const std::string_view rule)
{
    if (!condition) {
        std::cerr << "broken rule: " << rule << '\n';
        std::abort();
    }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* const data, const std::size_t size)
{
    // A copy of exactly the right size: a fuzzer may keep the input in a larger buffer, where
    // AddressSanitizer would not notice a read just past the end.
    std::vector<std::byte> message;
    message.reserve(size);
    for (const std::uint8_t byte : std::span{data, size}) {
        message.push_back(std::byte{byte});
    }

    const auto result = field_device::decode(message);
    if (const auto* const frame = std::get_if<field_device::MeasurementFrame>(&result)) {
        require(message.size() <= field_device::max_frame_message_size,
                "an accepted message is not longer than the maximum");
        require(field_device::encode(*frame) == message,
                "encoding a decoded message gives the same bytes");
        // Any answer is fine, but it has to cope with whatever decode() accepts.
        static_cast<void>(field_device::validate(*frame));
    }
    return 0;
}
