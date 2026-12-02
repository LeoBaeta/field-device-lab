#include "grid_monitor.hpp"

#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char* argv[])
{
    const std::vector<std::string_view> args(argv + 1, argv + argc);
    return grid_monitor::run(args, std::cout, std::cerr);
}
