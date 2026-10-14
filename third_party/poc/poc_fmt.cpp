// Phase 2 PoC: fmt 11.x integration test
// Compile with: -std=c++20 -DFMT_HEADER_ONLY -I../vendor/fmt/include
#define FMT_HEADER_ONLY
#include <fmt/core.h>
#include <fmt/format.h>
#include <cstdlib>

int main() {
    // Basic formatting
    fmt::print("fmt PoC: Hello, {}!\n", "VJ Language");

    // Format to string
    std::string s = fmt::format("Version: {}.{}.{}", 11, 1, 4);
    fmt::print("{}\n", s);

    // Numeric formatting
    fmt::print("Pi ≈ {:.4f}\n", 3.14159265358979);

    // Named args
    fmt::print("Build: {arch}-{os}\n",
               fmt::arg("arch", "x86_64"),
               fmt::arg("os", "macos"));

    fmt::print("fmt PoC PASSED\n");
    return EXIT_SUCCESS;
}
