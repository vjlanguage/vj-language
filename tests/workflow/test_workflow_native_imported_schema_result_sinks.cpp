#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>
#include <initializer_list>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool emit_sink(void* raw_context, const char* name, size_t name_length,
               const VjWorkflowArgumentSpec* value, const char* expected_name) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr || expected_name == nullptr ||
        name_length != std::strlen(expected_name) || std::memcmp(name, expected_name, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 41) {
        return false;
    }
    return true;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_sink(context, name, length, value, "selected")) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_sink(context, name, length, value, "published")) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_sink(context, name, length, value, "packaged")) return false;
    ++host->artifact_count;
    return true;
}

void assert_imported_member_result(const VjWorkflowNativeOperation& operation,
                                   VjWorkflowOperationKind expected_kind,
                                   const char* expected_name,
                                   VjWorkflowOperationId expected_evaluator_id) {
    assert(operation.kind == expected_kind && operation.binding_length == std::strlen(expected_name) &&
           std::memcmp(operation.binding, expected_name, operation.binding_length) == 0 &&
           operation.argument_count == 1 && operation.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = operation.arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           argument.integer_value == static_cast<int64_t>(expected_evaluator_id) &&
           argument.member_path_length == 5 && std::memcmp(argument.member_path, "value", 5) == 0 &&
           argument.member_type_name_length == 3 &&
           std::memcmp(argument.member_type_name, "int", 3) == 0);
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    for (const size_t index : {1U, 3U, 5U}) {
        assert(program->operations[index - 1].kind == VJ_WORKFLOW_OPERATION_EVALUATE);
    }
    assert_imported_member_result(program->operations[1], VJ_WORKFLOW_OPERATION_OUTPUT, "selected",
                                  program->operations[0].id);
    assert_imported_member_result(program->operations[3], VJ_WORKFLOW_OPERATION_PUBLISH, "published",
                                  program->operations[2].id);
    assert_imported_member_result(program->operations[5], VJ_WORKFLOW_OPERATION_ARTIFACT, "packaged",
                                  program->operations[4].id);

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1 &&
           host.publish_count == 1 && host.artifact_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
