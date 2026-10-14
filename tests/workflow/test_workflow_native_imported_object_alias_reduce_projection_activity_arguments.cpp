#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host { size_t input_count = 0; size_t map_count = 0; size_t consumer_count = 0; };

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_integer_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeObjectValueId") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectValueIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasValueId") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasValueIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasHistoryId") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasHistoryIdWith");
}

bool is_object_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeObjectPayload") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectPayloadWith");
}

bool resolve_input(void* raw_context, const char* name, size_t name_length, const char* type,
                  size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || type == nullptr || type_length != 3 ||
        std::memcmp(type, "int", 3) != 0 || !name_is(name, name_length, "historyPosition")) {
        return false;
    }
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 0;
    ++host->input_count;
    return true;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation->binding, operation->binding_length, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK ||
        index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 41);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1) {
        return false;
    }
    if (name_is(operation->binding, operation->binding_length, "mapImportedObjectEnvelope") ||
        name_is(operation->binding, operation->binding_length, "mapImportedAlias")) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        static constexpr char object_envelope[] =
            "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        static constexpr char alias[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        const char* json = name_is(operation->binding, operation->binding_length,
                                   "mapImportedObjectEnvelope") ? object_envelope : alias;
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, std::strlen(json)};
        ++host->map_count;
        return true;
    }
    if (is_integer_consumer(operation)) {
        if (result != nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[0].integer_value != 7) return false;
        ++host->consumer_count;
        return true;
    }
    if (is_object_consumer(operation)) {
        static constexpr char expected[] = "{\"ready\":true}";
        if (result != nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_value == nullptr || arguments[0].string_length != sizeof(expected) - 1 ||
            std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->consumer_count;
        return true;
    }
    return false;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    size_t dynamic_projection_count = 0;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        for (size_t argument_index = 0; argument_index < operation.argument_count; ++argument_index) {
            if (operation.arguments[argument_index].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
                ++dynamic_projection_count;
            }
        }
    }
    assert(dynamic_projection_count == 2);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 2 &&
           host.map_count == 6 && host.consumer_count == 8);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
