// BROKEN ON PURPOSE. Never copy or use this code.
//
// It holds one deliberate bug, the classic one: a length from outside is trusted.
// tools/fuzz.sh has to find it before it fuzzes the real decoder. That proves that the
// fuzzer reaches such code and that a crash is noticed; otherwise "nothing found" would
// mean nothing. It is built only with FIELD_DEVICE_FUZZING and is part of no library or
// program. The real decoder is src/frame_codec.cpp.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>

namespace weak {

constexpr std::size_t max_identifier_length = 128;

// Reads a length byte and that many characters.
bool read_identifier(std::span<const std::uint8_t>& rest, std::string& identifier)
{
    if (rest.empty()) {
        return false;
    }
    const std::size_t length = rest.front();
    rest = rest.subspan(1);
    if (length > rest.size()) {
        return false;
    }
    std::array<char, max_identifier_length> buffer{};
    // THE BUG: length can be 255, but the buffer has 128 bytes.
    std::memcpy(buffer.data(), rest.data(), length);
    identifier.assign(buffer.data(), length);
    rest = rest.subspan(length);
    return true;
}

// The start of a message of ADR 0009: version, source and session.
bool decode_identity(std::span<const std::uint8_t> message)
{
    if (message.empty() || message.front() != 1) {
        return false;
    }
    message = message.subspan(1);
    std::string source;
    std::string session;
    return read_identifier(message, source) && read_identifier(message, session);
}

}  // namespace weak

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* const data, const std::size_t size)
{
    static_cast<void>(weak::decode_identity({data, size}));
    return 0;
}
