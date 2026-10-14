#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t map_count = 0;
    size_t reduce_count = 0;
    size_t consumer_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation->binding, operation->binding_length, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 41);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr) return false;

    if (name_is(operation->binding, operation->binding_length, "mapValue")) {
        if (argument_count != 1 || result == nullptr ||
            arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = 7;
        ++host->map_count;
        return true;
    }

    if (name_is(operation->binding, operation->binding_length, "mergeValues")) {
        if (argument_count != 2 || result == nullptr ||
            arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[1].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = arguments[0].integer_value;
        ++host->reduce_count;
        return true;
    }

    if (!name_is(operation->binding, operation->binding_length, "consume") ||
        result != nullptr || argument_count != 1) return false;
    const bool scalar = arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                        arguments[0].integer_value == 7;
    static constexpr char aggregate[] = "[7,7,7]";
    const bool array = arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                       arguments[0].string_value != nullptr &&
                       arguments[0].string_length == sizeof(aggregate) - 1 &&
                       std::memcmp(arguments[0].string_value, aggregate, sizeof(aggregate) - 1) == 0;
    if (!scalar && !array) return false;
    ++host->consumer_count;
    return true;
}

bool emit_sink(void* raw_context, const char*, size_t, const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr) return false;
    const bool scalar = value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7;
    static constexpr char aggregate[] = "[7,7,7]";
    const bool array = value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                       value->string_length == sizeof(aggregate) - 1 &&
                       std::memcmp(value->string_value, aggregate, sizeof(aggregate) - 1) == 0;
    return scalar || array;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!name_is(name, length, "result") && !name_is(name, length, "mapped")) return false;
    if (!emit_sink(context, name, length, value)) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!name_is(name, length, "published")) return false;
    if (!emit_sink(context, name, length, value)) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (!name_is(name, length, "packaged")) return false;
    if (!emit_sink(context, name, length, value)) return false;
    ++host->artifact_count;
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
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    callbacks.execute_activity = execute_activity;
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    assert(host.map_count == 3 && host.consumer_count == 1 && host.output_count == 1 &&
           host.publish_count == 1 && host.artifact_count == 1);
    assert(host.reduce_count == 0 || host.reduce_count == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
