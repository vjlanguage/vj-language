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
    return name_is(operation->binding, operation->binding_length, "mapNullableInt") ||
           name_is(operation->binding, operation->binding_length, "mapNullableObject") ||
           name_is(operation->binding, operation->binding_length, "mapNullableArray") ||
           name_is(operation->binding, operation->binding_length, "mapNullableTree");
}

bool is_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeNullableInt") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableIntWith") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableObject") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableObjectWith") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableArray") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableArrayWith") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableTree") ||
           name_is(operation->binding, operation->binding_length, "consumeNullableTreeWith");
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
    if (is_map(operation)) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        static constexpr char object_value[] = "{\"value\":7}";
        static constexpr char array_value[] = "[7,null,8]";
        static constexpr char tree_value[] = "{\"value\":7,\"children\":[]}";
        if (name_is(operation->binding, operation->binding_length, "mapNullableInt")) {
            *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 7};
        } else {
            const char* json = name_is(operation->binding, operation->binding_length,
                                       "mapNullableObject") ? object_value :
                (name_is(operation->binding, operation->binding_length, "mapNullableArray")
                    ? array_value : tree_value);
            *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                             json, std::strlen(json)};
        }
        ++host->map_count;
        return true;
    }
    if (!is_consumer(operation) || result != nullptr) return false;
    const VjWorkflowArgumentSpec& argument = arguments[0];
    bool valid = false;
    if (name_is(operation->binding, operation->binding_length, "consumeNullableInt") ||
        name_is(operation->binding, operation->binding_length, "consumeNullableIntWith")) {
        valid = argument.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && argument.integer_value == 7;
    } else {
        const char* expected = name_is(operation->binding, operation->binding_length,
                                       "consumeNullableObject") ||
            name_is(operation->binding, operation->binding_length, "consumeNullableObjectWith")
            ? "{\"value\":7}" :
            (name_is(operation->binding, operation->binding_length, "consumeNullableArray") ||
             name_is(operation->binding, operation->binding_length, "consumeNullableArrayWith")
                ? "[7,null,8]" : "{\"value\":7,\"children\":[]}");
        valid = argument.kind == VJ_WORKFLOW_ARGUMENT_JSON && argument.string_value != nullptr &&
                argument.string_length == std::strlen(expected) &&
                std::memcmp(argument.string_value, expected, argument.string_length) == 0;
    }
    if (!valid) return false;
    ++host->consumer_count;
    return true;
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
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.map_count == 12 &&
           host.consumer_count == 8);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
