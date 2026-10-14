// Phase 2 PoC: spdlog 1.15.x integration test (header-only mode)
// Compile with: -std=c++20 -DSPDLOG_HEADER_ONLY -DSPDLOG_FMT_EXTERNAL
//               -DFMT_HEADER_ONLY -I../vendor/spdlog/include -I../vendor/fmt/include
#define FMT_HEADER_ONLY
#define SPDLOG_HEADER_ONLY
#define SPDLOG_FMT_EXTERNAL
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <cstdlib>

int main() {
    // Default logger
    spdlog::info("spdlog PoC: VJ Language logger initialized");
    spdlog::warn("This is a {} message", "warning");
    spdlog::error("Error code: {}", 42);

    // Named logger
    auto logger = spdlog::stdout_color_mt("poc");
    logger->set_level(spdlog::level::debug);
    logger->debug("Debug output from named logger");
    logger->info("spdlog PoC PASSED");

    return EXIT_SUCCESS;
}
