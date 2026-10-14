#include "vj/l5.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (!data || size == 0) return 0;
    constexpr size_t kMaxSource = 2048;
    size = size > kMaxSource ? kMaxSource : size;

    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_source_bytes = kMaxSource;
    policy.max_instructions = 20000;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    if (!capability) return 0;

    const VjL5SourceMode mode = size >= 5 && std::memcmp(data, "func ", 5) == 0
        ? VJ_L5_SOURCE_MODULE : VJ_L5_SOURCE_EXPRESSION;
    const char* entry = mode == VJ_L5_SOURCE_MODULE ? "entry" : nullptr;
    const size_t entry_length = entry ? 5 : 0;
    VjL5Artifact* artifact = vj_l5_compile_source(
        capability, mode, reinterpret_cast<const char*>(data), size,
        entry, entry_length, &error);
    if (artifact) {
        VjL5ExecutionResult result{};
        if (vj_l5_execute(capability, artifact, &result)) {
            vj_l5_execution_result_release(&result);
        }
        vj_l5_artifact_destroy(artifact);
    }
    vj_l5_capability_destroy(capability);
    return 0;
}
