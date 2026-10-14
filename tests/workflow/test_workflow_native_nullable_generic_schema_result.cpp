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

bool is_named(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_value(const VjWorkflowArgumentSpec* value) {
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 41;
}

bool is_history(const VjWorkflowArgumentSpec* value) {
    const char expected[] = "[1,null,3]";
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

bool emit_output(void* raw_context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr) return false;
    if (is_named(name, length, "value") && is_value(value)) {
        ++host->output_count;
        return true;
    }
    if (is_named(name, length, "history") && is_history(value)) {
        ++host->output_count;
        return true;
    }
    return false;
}

bool emit_named_sink(void* raw_context, const char* name, size_t length,
                     const VjWorkflowArgumentSpec* value, const char* value_name,
                     const char* history_name) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr) return false;
    if (is_named(name, length, value_name) && is_value(value)) return true;
    return is_named(name, length, history_name) && is_history(value);
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_named_sink(context, name, length, value, "published", "historyPublished")) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!emit_named_sink(context, name, length, value, "packaged", "historyPackaged")) {
        return false;
    }
    ++host->artifact_count;
    return true;
}

void assert_member_result(const VjWorkflowNativeOperation& operation,
                          VjWorkflowOperationKind kind, const char* binding,
                          const char* member, const char* type,
                          VjWorkflowOperationId evaluator_id) {
    assert(operation.kind == kind && operation.binding_length == std::strlen(binding) &&
           std::memcmp(operation.binding, binding, operation.binding_length) == 0 &&
           operation.argument_count == 1 && operation.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = operation.arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           argument.integer_value == static_cast<int64_t>(evaluator_id) &&
           argument.member_path_length == std::strlen(member) &&
           std::memcmp(argument.member_path, member, argument.member_path_length) == 0 &&
           argument.member_type_name_length == std::strlen(type) &&
           std::memcmp(argument.member_type_name, type, argument.member_type_name_length) == 0);
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 12);
    for (const size_t index : {1U, 3U, 5U, 7U, 9U, 11U}) {
        assert(program->operations[index - 1].kind == VJ_WORKFLOW_OPERATION_EVALUATE);
    }
    assert_member_result(program->operations[1], VJ_WORKFLOW_OPERATION_OUTPUT, "value", "value",
                         "int?", program->operations[0].id);
    assert_member_result(program->operations[3], VJ_WORKFLOW_OPERATION_PUBLISH, "published",
                         "value", "int?", program->operations[2].id);
    assert_member_result(program->operations[5], VJ_WORKFLOW_OPERATION_ARTIFACT, "packaged",
                         "value", "int?", program->operations[4].id);
    assert_member_result(program->operations[7], VJ_WORKFLOW_OPERATION_OUTPUT, "history", "history",
                         "[int?]?", program->operations[6].id);
    assert_member_result(program->operations[9], VJ_WORKFLOW_OPERATION_PUBLISH, "historyPublished",
                         "history", "[int?]?", program->operations[8].id);
    assert_member_result(program->operations[11], VJ_WORKFLOW_OPERATION_ARTIFACT, "historyPackaged",
                         "history", "[int?]?", program->operations[10].id);

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, nullptr,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2 &&
           host.publish_count == 2 && host.artifact_count == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
