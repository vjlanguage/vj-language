#include "vj/l5.hpp"

#include <cstddef>
#include <cstring>

namespace {

struct Case {
    const char* source;
    VjL5SourceMode mode;
    const char* entry;
};

}  // namespace

int main() {
    constexpr Case cases[] = {
        {"1 + 2 * 3\n", VJ_L5_SOURCE_EXPRESSION, nullptr},
        {"func entry() -> any { return 42 }\n", VJ_L5_SOURCE_MODULE, "entry"},
        {"func entry() -> any { return [1, 2, 3] }\n", VJ_L5_SOURCE_MODULE, "entry"},
        {"1 +\n", VJ_L5_SOURCE_EXPRESSION, nullptr},
    };

    for (size_t iteration = 0; iteration < 200; ++iteration) {
        for (const Case& test_case : cases) {
            VjL5Error error{};
            VjL5Policy policy = vj_l5_default_policy();
            policy.max_source_bytes = 2048;
            policy.max_instructions = 20000;
            VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
            if (!capability) return 1;

            size_t const source_length = std::strlen(test_case.source);
            size_t const entry_length = test_case.entry ? std::strlen(test_case.entry) : 0;
            VjL5Artifact* artifact = vj_l5_compile_source(
                capability, test_case.mode, test_case.source, source_length,
                test_case.entry, entry_length, &error);
            if (artifact) {
                VjL5ExecutionResult result{};
                if (vj_l5_execute(capability, artifact, &result)) {
                    vj_l5_execution_result_release(&result);
                }
                vj_l5_artifact_destroy(artifact);
            }
            vj_l5_capability_destroy(capability);
        }
    }
    return 0;
}
