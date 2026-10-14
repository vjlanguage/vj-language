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

bool is_named(const char* name, size_t name_length, const char* expected) {
    return name != nullptr && expected != nullptr && name_length == std::strlen(expected) &&
           std::memcmp(name, expected, name_length) == 0;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr) return false;
    if (is_named(name, name_length, "nickname") && value->kind == VJ_WORKFLOW_ARGUMENT_NULL) {
        ++host->output_count;
        return true;
    }
    const char expected[] = "[41,null,42]";
    if (is_named(name, name_length, "history") && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr && value->string_length == std::strlen(expected) &&
        std::memcmp(value->string_value, expected, value->string_length) == 0) {
        ++host->output_count;
        return true;
    }
    return false;
}

bool emit_named_sink(void* raw_context, const char* name, size_t name_length,
                     const VjWorkflowArgumentSpec* value, const char* null_name,
                     const char* json_name) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr) return false;
    if (is_named(name, name_length, null_name) && value->kind == VJ_WORKFLOW_ARGUMENT_NULL) {
        return true;
    }
    const char expected[] = "[41,null,42]";
    return is_named(name, name_length, json_name) && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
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
    if (!emit_named_sink(context, name, length, value, "packaged", "historyPackaged")) return false;
    ++host->artifact_count;
    return true;
}

void assert_nullable_result(const VjWorkflowNativeOperation& operation,
                            VjWorkflowOperationKind expected_kind, const char* expected_name,
                            const char* member_name, VjWorkflowOperationId expected_evaluator_id,
                            const char* member_type) {
    assert(operation.kind == expected_kind && operation.binding_length == std::strlen(expected_name) &&
           std::memcmp(operation.binding, expected_name, operation.binding_length) == 0 &&
           operation.argument_count == 1 && operation.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = operation.arguments[0];
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
           argument.integer_value == static_cast<int64_t>(expected_evaluator_id) &&
           argument.member_path_length == std::strlen(member_name) &&
           std::memcmp(argument.member_path, member_name, argument.member_path_length) == 0 &&
           argument.member_type_name_length == std::strlen(member_type) &&
           std::memcmp(argument.member_type_name, member_type, argument.member_type_name_length) == 0);
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 12);
    for (const size_t index : {1U, 3U, 5U, 7U, 9U, 11U}) {
        assert(program->operations[index - 1].kind == VJ_WORKFLOW_OPERATION_EVALUATE);
    }
    assert_nullable_result(program->operations[1], VJ_WORKFLOW_OPERATION_OUTPUT, "nickname",
                           "nickname", program->operations[0].id, "string?");
    assert_nullable_result(program->operations[3], VJ_WORKFLOW_OPERATION_PUBLISH, "published",
                           "nickname", program->operations[2].id, "string?");
    assert_nullable_result(program->operations[5], VJ_WORKFLOW_OPERATION_ARTIFACT, "packaged",
                           "nickname", program->operations[4].id, "string?");
    assert_nullable_result(program->operations[7], VJ_WORKFLOW_OPERATION_OUTPUT, "history",
                           "history", program->operations[6].id, "[int?]?");
    assert_nullable_result(program->operations[9], VJ_WORKFLOW_OPERATION_PUBLISH, "historyPublished",
                           "history", program->operations[8].id, "[int?]?");
    assert_nullable_result(program->operations[11], VJ_WORKFLOW_OPERATION_ARTIFACT, "historyPackaged",
                           "history", program->operations[10].id, "[int?]?");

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
