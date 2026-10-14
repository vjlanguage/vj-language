#include "vj/l5.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

uint32_t next_random(uint32_t* state) {
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

void mutate(std::string* source, uint32_t* state) {
    if (!source || source->empty()) return;
    const size_t count = 1 + (next_random(state) % 6);
    for (size_t index = 0; index < count; ++index) {
        const size_t position = next_random(state) % source->size();
        (*source)[position] = static_cast<char>(32 + (next_random(state) % 95));
    }
}

bool run_one(const std::string& source, VjL5Capability* capability) {
    VjL5Error error{};
    const VjL5SourceMode mode = source.rfind("func ", 0) == 0
        ? VJ_L5_SOURCE_MODULE : VJ_L5_SOURCE_EXPRESSION;
    const char* entry = mode == VJ_L5_SOURCE_MODULE ? "entry" : nullptr;
    const size_t entry_length = entry ? 5 : 0;
    VjL5Artifact* artifact = vj_l5_compile_source(
        capability, mode, source.data(), source.size(), entry, entry_length, &error);
    if (!artifact) {
        if (std::getenv("VJ_L5_FUZZ_TRACE_ERRORS") && error.code == VJ_L5_ERROR_LOWERING) {
            std::fprintf(stderr, "L5 lowering rejection: %s | %s\n", error.message,
                         source.c_str());
        }
        return true;
    }
    VjL5ExecutionResult result{};
    const bool executed = vj_l5_execute(capability, artifact, &result);
    if (executed) vj_l5_execution_result_release(&result);
    vj_l5_artifact_destroy(artifact);
    return true;
}

} // namespace

int main() {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_source_bytes = 2048;
    policy.max_instructions = 20000;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    if (!capability) {
        std::fprintf(stderr, "failed to create L5 fuzz capability: %s\n", error.message);
        return 1;
    }

    static const char* const seeds[] = {
        "1 + 2 * 3",
        "(true && false) || true",
        "[1, 2, 3]",
        "func entry() -> int { return 42 }",
        "func entry() -> int { while true { return 1 } }",
        "print(1)",
        "_io_print(1)",
        "import fs from \"std.fs\"",
        "func entry() -> int { return randomInt(1, 4) }",
        "func entry() -> int { return 1 / 0 }",
    };
    uint32_t state = 0x4c35555aU;
    size_t iterations = 10000;
    if (const char* limit = std::getenv("VJ_L5_FUZZ_LIMIT")) {
        char* end = nullptr;
        const unsigned long parsed = std::strtoul(limit, &end, 10);
        if (end != limit && *end == '\0' && parsed <= iterations) {
            iterations = static_cast<size_t>(parsed);
        }
    }
    size_t trace_from = iterations;
    if (const char* start = std::getenv("VJ_L5_FUZZ_TRACE_FROM")) {
        char* end = nullptr;
        const unsigned long parsed = std::strtoul(start, &end, 10);
        if (end != start && *end == '\0') trace_from = static_cast<size_t>(parsed);
    }
    for (size_t iteration = 0; iteration < iterations; ++iteration) {
        std::string source = seeds[next_random(&state) % (sizeof(seeds) / sizeof(seeds[0]))];
        mutate(&source, &state);
        if (source.size() > policy.max_source_bytes) source.resize(policy.max_source_bytes);
        if (std::getenv("VJ_L5_FUZZ_TRACE") && iteration >= trace_from) {
            std::fprintf(stderr, "L5 fuzz case %zu: %s\n", iteration, source.c_str());
        }
        if (!run_one(source, capability)) {
            vj_l5_capability_destroy(capability);
            return 1;
        }
    }
    vj_l5_capability_destroy(capability);
    std::printf("L5 fuzz harness: %zu deterministic inputs completed\n", iterations);
    return 0;
}
