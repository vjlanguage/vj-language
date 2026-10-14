#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    std::vector<VjWorkflowOperationKind> registrations;
    std::vector<uint64_t> suspension_ids;
};

bool register_timer(void* raw_context, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*, uint64_t suspension_id) {
    Host* host = static_cast<Host*>(raw_context);
    assert(host != nullptr && operation != nullptr);
    host->registrations.push_back(operation->kind);
    host->suspension_ids.push_back(suspension_id);
    return true;
}

bool register_event(void* raw_context, const VjWorkflowOperationSpec* operation,
                    const VjWorkflowExecutionContext*, uint64_t suspension_id) {
    Host* host = static_cast<Host*>(raw_context);
    assert(host != nullptr && operation != nullptr);
    host->registrations.push_back(operation->kind);
    host->suspension_ids.push_back(suspension_id);
    return true;
}

} // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    assert(program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    assert(program->operation_count == 3);

    const VjWorkflowNativeOperation& delay = program->operations[0];
    const VjWorkflowNativeOperation& timer = program->operations[1];
    const VjWorkflowNativeOperation& event = program->operations[2];
    assert(delay.kind == VJ_WORKFLOW_OPERATION_DELAY && delay.numeric_value == 5);
    assert(timer.kind == VJ_WORKFLOW_OPERATION_TIMER && timer.numeric_value == 7);
    assert(event.kind == VJ_WORKFLOW_OPERATION_AWAIT_EVENT && event.numeric_value == 9);
    assert(event.binding_length == 14 &&
           std::memcmp(event.binding, "order.approved", 14) == 0);

    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_timer = register_timer;
    callbacks.register_event_with_suspension = register_event;

    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);

    VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 1 &&
           host.registrations[0] == VJ_WORKFLOW_OPERATION_DELAY);
    assert(host.suspension_ids[0] == 1);

    result = vj_workflow_native_instance_resume_suspension(instance, 1);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 2 &&
           host.registrations[1] == VJ_WORKFLOW_OPERATION_TIMER);
    assert(host.suspension_ids[1] == 2);

    result = vj_workflow_native_instance_resume_suspension(instance, 2);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 3 &&
           host.registrations[2] == VJ_WORKFLOW_OPERATION_AWAIT_EVENT);
    assert(host.suspension_ids[2] == 3);

    result = vj_workflow_native_instance_resume_suspension(instance, 3);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
