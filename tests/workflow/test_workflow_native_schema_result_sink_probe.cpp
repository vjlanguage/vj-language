#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (length == 6 && std::memcmp(name, "result", 6) == 0 &&
        value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
        value->string_length == std::strlen("{\"value\":41}") &&
        std::memcmp(value->string_value, "{\"value\":41}", value->string_length) == 0) {
        ++host->output_count;
        return true;
    }
    if (length == 12 && std::memcmp(name, "memberResult", 12) == 0 &&
        value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 41) {
        ++host->output_count;
        return true;
    }
    return false;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    assert(program->operation_count == 5);
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
