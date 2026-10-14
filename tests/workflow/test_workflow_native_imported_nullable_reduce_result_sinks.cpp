#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t map_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_map(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "mapEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapTree") ||
           name_is(operation->binding, operation->binding_length, "mapObjectEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapAlias");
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
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || !is_map(operation) ||
        result == nullptr) return false;
    *result = VjWorkflowArgumentSpec{};
    result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
    ++host->map_count;
    return true;
}

bool is_null(const VjWorkflowArgumentSpec* value) {
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}

bool is_output_name(const char* name, size_t length) {
    return name_is(name, length, "envelopeOutput") || name_is(name, length, "treeOutput") ||
           name_is(name, length, "objectEnvelopeOutput") || name_is(name, length, "aliasOutput");
}

bool is_publish_name(const char* name, size_t length) {
    return name_is(name, length, "publishedEnvelope") || name_is(name, length, "publishedTree") ||
           name_is(name, length, "publishedObjectEnvelope") || name_is(name, length, "publishedAlias");
}

bool emit_output(void* raw_context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !is_null(value) || !is_output_name(name, length)) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !is_null(value) || !is_publish_name(name, length)) return false;
    ++host->publish_count;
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
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.map_count == 12 &&
           host.output_count == 4 && host.publish_count == 4);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
