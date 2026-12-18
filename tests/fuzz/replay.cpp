// Runs the fuzz target on saved inputs, without a fuzzer. CTest uses it in every build, and
// it repeats a crash that a fuzzer saved.
//
// Usage: frame-decoder-replay FILE-OR-FOLDER...
// A broken rule or a sanitizer report ends the program. Exit status 2: it could not run.

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

namespace {

void replay(const std::filesystem::path& path)
{
    std::ifstream file{path, std::ios::binary};
    std::vector<std::uint8_t> input;
    for (auto position = std::istreambuf_iterator<char>{file};
         position != std::istreambuf_iterator<char>{}; ++position) {
        input.push_back(static_cast<std::uint8_t>(*position));
    }
    if (!file) {
        throw std::runtime_error{"cannot read " + path.string()};
    }
    // Flushed first, so that the last line names the input that crashes.
    std::cout << path.filename().string() << ", " << input.size() << " bytes\n" << std::flush;
    LLVMFuzzerTestOneInput(input.data(), input.size());
}

std::size_t replay_all(const std::filesystem::path& path)
{
    if (!std::filesystem::is_directory(path)) {
        replay(path);
        return 1;
    }
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator{path}) {
        // AFL++ keeps a folder of its own among the inputs.
        if (entry.is_regular_file()) {
            replay(entry.path());
            ++count;
        }
    }
    if (count == 0) {
        throw std::runtime_error{"no inputs in " + path.string()};
    }
    return count;
}

}  // namespace

int main(int argc, char* argv[])
{
    try {
        const std::vector<std::string> arguments(argv + 1, argv + argc);
        if (arguments.empty()) {
            throw std::runtime_error{"usage: frame-decoder-replay FILE-OR-FOLDER..."};
        }
        std::size_t count = 0;
        for (const std::string& argument : arguments) {
            count += replay_all(argument);
        }
        std::cout << count << " inputs replayed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 2;
    }
}
