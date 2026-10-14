#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t activity_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr ||
        name_length != 7 || std::memcmp(name, "orderId", 7) != 0 || type_name_length != 5 ||
        std::memcmp(type_name, "float", 5) != 0) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
    out_value->float_value = 41.0;
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec*,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec*, size_t,
                      VjWorkflowArgumentSpec*) {
    auto* host = static_cast<Host*>(raw_context);
    assert(host != nullptr);
    ++host->activity_count;
    return false;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->activity_spec_count == 1 && program->activity_specs[0].host_bound);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
           result.failed_operation_id != VJ_WORKFLOW_INVALID_ID && host.input_count == 1 &&
           host.activity_count == 0);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
