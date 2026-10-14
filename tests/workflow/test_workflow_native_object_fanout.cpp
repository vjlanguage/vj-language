#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    uint64_t resolved_count = 0;
    uint64_t activity_count = 0;
};

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || item_count == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_FOR_EACH ||
        operation->binding_length != std::strlen("records") ||
        std::memcmp(operation->binding, "records", operation->binding_length) != 0) {
        return false;
    }
    *item_count = 3;
    return true;
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_TASK || iteration_index >= 3) {
        return false;
    }
    static const char* const values[] = {
        "{\"id\":41}", "{\"id\":42}", "{\"id\":43}"};
    *out_item = VjWorkflowArgumentSpec{};
    out_item->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_item->string_value = values[iteration_index];
    out_item->string_length = std::strlen(values[iteration_index]);
    ++host->resolved_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec*,
                      const VjWorkflowActivitySpec*,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || arguments == nullptr || argument_count != 1 || result != nullptr ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || arguments[0].string_value == nullptr) {
        return false;
    }
    ++host->activity_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->operation_count == 4);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 2, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.resolved_count == 6 && host.activity_count == 6);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
