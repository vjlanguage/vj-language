#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t inputs = 0;
    size_t maps = 0;
    size_t outputs = 0;
    size_t publishes = 0;
    size_t artifacts = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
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

bool resolve_input(void* raw, const char* name, size_t length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || value == nullptr || type == nullptr ||
        !name_is(name, length, "position") || type_length != 3 ||
        std::memcmp(type, "int", type_length) != 0) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 1;
    ++host->inputs;
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || arguments == nullptr || count != 1 ||
        result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    static constexpr char envelope[] =
        "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
    static constexpr char tree[] =
        "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}] }";
    const char* json = name_is(operation->binding, operation->binding_length,
                                "mapEnvelopeProjection") ? envelope : tree;
    if (!name_is(operation->binding, operation->binding_length, "mapEnvelopeProjection") &&
        !name_is(operation->binding, operation->binding_length, "mapTreeProjection")) return false;
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    result->string_value = json;
    result->string_length = std::strlen(json);
    ++host->maps;
    return true;
}

bool output(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || value == nullptr ||
        (!name_is(name, length, "reducedEnvelopeDynamicId") &&
         !name_is(name, length, "reducedTreeDynamicValue"))) return false;
    if (name_is(name, length, "reducedEnvelopeDynamicId")) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
               value->string_length != std::strlen("{\"value\":7,\"children\":[]}") ||
               std::memcmp(value->string_value, "{\"value\":7,\"children\":[]}", value->string_length) != 0) {
        return false;
    }
    ++host->outputs;
    return true;
}

bool publish(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || value == nullptr ||
        (!name_is(name, length, "publishedReducedEnvelopeDynamicId") &&
         !name_is(name, length, "publishedReducedTreeDynamicValue"))) return false;
    if (name_is(name, length, "publishedReducedEnvelopeDynamicId")) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
               value->string_length != std::strlen("{\"value\":7,\"children\":[]}") ||
               std::memcmp(value->string_value, "{\"value\":7,\"children\":[]}", value->string_length) != 0) {
        return false;
    }
    ++host->publishes;
    return true;
}

bool artifact(void* raw, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || value == nullptr ||
        (!name_is(name, length, "packagedReducedEnvelopeDynamicId") &&
         !name_is(name, length, "packagedReducedTreeDynamicValue"))) return false;
    if (name_is(name, length, "packagedReducedEnvelopeDynamicId")) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
               value->string_length != std::strlen("{\"value\":7,\"children\":[]}") ||
               std::memcmp(value->string_value, "{\"value\":7,\"children\":[]}", value->string_length) != 0) {
        return false;
    }
    ++host->artifacts;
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
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = output;
    callbacks.emit_publish = publish;
    callbacks.emit_artifact = artifact;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.inputs == 6 &&
           host.maps == 6 && host.outputs == 2 && host.publishes == 2 && host.artifacts == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
