#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host { size_t map_count = 0; size_t consumer_count = 0; };

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_map(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "mapNullableEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapNullableTree") ||
           name_is(operation->binding, operation->binding_length, "mapNullableObjectEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapNullableAlias") ||
           name_is(operation->binding, operation->binding_length, "mapInvalid");
}

bool is_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeEnvelopeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasWith");
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation->binding, operation->binding_length, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK || index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 41);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1) return false;
    if (is_map(operation)) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        ++host->map_count;
        return true;
    }
    static constexpr char expected[] = "[null,null,null]";
    if (is_consumer(operation) && result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        arguments[0].string_value != nullptr && arguments[0].string_length == sizeof(expected) - 1 &&
        std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0) {
        ++host->consumer_count;
        return true;
    }
    return false;
}

bool accept_invalid_result_output(void*, const char* name, size_t length,
                                  const VjWorkflowArgumentSpec* value) {
    static constexpr char expected_name[] = "invalidValues";
    static constexpr char expected_json[] = "[null,null,null]";
    return name != nullptr && length == sizeof(expected_name) - 1 &&
           std::memcmp(name, expected_name, sizeof(expected_name) - 1) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(expected_json) - 1 &&
           std::memcmp(value->string_value, expected_json, sizeof(expected_json) - 1) == 0;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    bool invalid_result_case = false;
    for (size_t index = 0; index < program->operation_count; ++index) {
        if (name_is(program->operations[index].binding,
                    program->operations[index].binding_length, "mapInvalid")) {
            invalid_result_case = true;
            break;
        }
    }
    if (invalid_result_case) callbacks.emit_output = accept_invalid_result_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    if (invalid_result_case) {
        assert(result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
               result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
    } else {
        assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.map_count == 12 &&
               host.consumer_count == 8);
    }
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
