#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t artifact_count = 0; };

bool emit_artifact(void* raw, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 8 ||
        std::memcmp(name, "packaged", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN ||
        !value->boolean_value) return false;
    ++host->artifact_count;
    return true;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const auto& helper = program->operations[0];
    assert(helper.kind == VJ_WORKFLOW_OPERATION_EVALUATE && helper.binding_length == 11 &&
           std::memcmp(helper.binding, "makePayload", 11) == 0 && helper.argument_count == 0);
    const auto& greater_equal = program->operations[1];
    assert(greater_equal.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           greater_equal.binding_length == std::strlen("__vj.workflow.binary.int.ge") &&
           std::memcmp(greater_equal.binding, "__vj.workflow.binary.int.ge", greater_equal.binding_length) == 0 &&
           greater_equal.argument_count == 2 &&
           greater_equal.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           greater_equal.arguments[0].integer_value == static_cast<int64_t>(helper.id) &&
           greater_equal.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           greater_equal.arguments[1].integer_value == 42);
    const auto& artifact = program->operations[2];
    assert(artifact.kind == VJ_WORKFLOW_OPERATION_ARTIFACT && artifact.binding_length == 8 &&
           std::memcmp(artifact.binding, "packaged", 8) == 0 && artifact.argument_count == 1 &&
           artifact.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           artifact.arguments[0].integer_value == static_cast<int64_t>(greater_equal.id));
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr, nullptr, nullptr, emit_artifact,
        nullptr};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
