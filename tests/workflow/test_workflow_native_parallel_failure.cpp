#include "vj/workflow_native.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstring>
#include <thread>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    std::atomic<uint32_t> sibling_completed{0};
};

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr || arguments != nullptr ||
        argument_count != 0 || out_result != nullptr || !activity->host_bound ||
        activity->effect_length != std::strlen("external") ||
        std::memcmp(activity->effect, "external", activity->effect_length) != 0) {
        return false;
    }
    if (operation->binding_length == std::strlen("failFirst") &&
        std::memcmp(operation->binding, "failFirst", operation->binding_length) == 0) {
        return false;
    }
    if (operation->binding_length == std::strlen("parallelSibling") &&
        std::memcmp(operation->binding, "parallelSibling", operation->binding_length) == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        host->sibling_completed.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

const VjWorkflowNativeOperation* find_operation(const VjWorkflowNativeProgram* program,
                                                const char* binding) {
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind == VJ_WORKFLOW_OPERATION_TASK &&
            operation.binding_length == std::strlen(binding) &&
            std::memcmp(operation.binding, binding, operation.binding_length) == 0) {
            return &operation;
        }
    }
    return nullptr;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    assert(program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    const VjWorkflowNativeOperation* failing = find_operation(program, "failFirst");
    const VjWorkflowNativeOperation* sibling = find_operation(program, "parallelSibling");
    assert(failing != nullptr && sibling != nullptr);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    for (int attempt = 0; attempt < 100; ++attempt) {
        host.sibling_completed.store(0, std::memory_order_relaxed);
        VjWorkflowNativeInstance* instance =
            vj_workflow_native_instance_create(program, 2, &callbacks);
        assert(instance != nullptr);
        const VjWorkflowNativeExecutionResult result =
            vj_workflow_native_instance_start(instance);
        assert(result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(result.failed_operation_id == failing->id);
        assert(host.sibling_completed.load(std::memory_order_relaxed) == 1);
        vj_workflow_native_instance_destroy(instance);
    }
    return 0;
}
