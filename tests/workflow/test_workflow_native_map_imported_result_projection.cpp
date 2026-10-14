#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    bool mixed_projection = false;
    size_t input_count = 0;
    size_t activity_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    return operation != nullptr && count != nullptr && name_is(operation->binding,
                                                                operation->binding_length,
                                                                "records") &&
           (*count = 3, true);
}

bool resolve_item(void*, const VjWorkflowOperationSpec*, uint64_t, VjWorkflowArgumentSpec* value) {
    if (value == nullptr) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 7;
    return true;
}

bool resolve_position(void* raw_context, const char* name, size_t length, const char* type,
                     size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || type == nullptr ||
        type_length != 3 || std::memcmp(type, "int", 3) != 0 || value == nullptr) return false;
    if (!name_is(name, length, "position") &&
        !name_is(name, length, "historyPosition") &&
        !name_is(name, length, "childPosition")) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = name_is(name, length, "position") ? 1 : 0;
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr || result == nullptr ||
        argument_count != 1 || arguments == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        arguments[0].integer_value != 7) return false;
    if (name_is(operation->binding, operation->binding_length, "mapImportedEnvelope")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapImportedTree")) {
        static constexpr char json[] = "{\"value\":7,\"children\":[{\"value\":8,\"children\":[]}] }";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else {
        return false;
    }
    ++host->activity_count;
    return true;
}

bool accepts_value(const VjWorkflowArgumentSpec* value) {
    return value != nullptr &&
           ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
            (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
             value->string_length == 1 && value->string_value[0] == '7'));
}

bool accepts_mixed_value(const char* name, size_t length,
                         const VjWorkflowArgumentSpec* value) {
    if (name_is(name, length, "mixedEnvelopeValue") ||
        name_is(name, length, "publishedMixedEnvelopeValue") ||
        name_is(name, length, "packagedMixedEnvelopeValue")) {
        return value != nullptr &&
               ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
                (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                 value->string_length == 1 && value->string_value[0] == '7'));
    }
    if (name_is(name, length, "mixedTreeValue") ||
        name_is(name, length, "publishedMixedTreeValue") ||
        name_is(name, length, "packagedMixedTreeValue")) {
        static constexpr char expected[] = "{\"value\":8,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool known = name_is(name, length, "envelopeValue") ||
        name_is(name, length, "treeValue") || name_is(name, length, "dynamicEnvelopeValue") ||
        name_is(name, length, "dynamicTreeValue") || name_is(name, length, "mixedEnvelopeValue") ||
        name_is(name, length, "mixedTreeValue");
    if (host == nullptr || !known ||
        (host->mixed_projection ? !accepts_mixed_value(name, length, value) :
                                  !accepts_value(value))) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool known = name_is(name, length, "publishedEnvelopeValue") ||
        name_is(name, length, "publishedTreeValue") ||
        name_is(name, length, "publishedDynamicEnvelopeValue") ||
        name_is(name, length, "publishedDynamicTreeValue") ||
        name_is(name, length, "publishedMixedEnvelopeValue") ||
        name_is(name, length, "publishedMixedTreeValue");
    if (host == nullptr || !known ||
        (host->mixed_projection ? !accepts_mixed_value(name, length, value) :
                                  !accepts_value(value))) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool known = name_is(name, length, "packagedEnvelopeValue") ||
        name_is(name, length, "packagedTreeValue") ||
        name_is(name, length, "packagedDynamicEnvelopeValue") ||
        name_is(name, length, "packagedDynamicTreeValue") ||
        name_is(name, length, "packagedMixedEnvelopeValue") ||
        name_is(name, length, "packagedMixedTreeValue");
    if (host == nullptr || !known ||
        (host->mixed_projection ? !accepts_mixed_value(name, length, value) :
                                  !accepts_value(value))) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    size_t map_count = 0;
    size_t sink_count = 0;
    bool dynamic_projection = false;
    bool mixed_projection = false;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) {
            ++map_count;
        } else if (operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT ||
                   operation.kind == VJ_WORKFLOW_OPERATION_PUBLISH ||
                   operation.kind == VJ_WORKFLOW_OPERATION_ARTIFACT) {
            assert(operation.argument_count == 1 && operation.arguments != nullptr &&
                   (operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                    operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT));
            dynamic_projection = dynamic_projection ||
                name_is(operation.binding, operation.binding_length, "dynamicEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "dynamicTreeValue") ||
                name_is(operation.binding, operation.binding_length, "publishedDynamicEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "publishedDynamicTreeValue") ||
                name_is(operation.binding, operation.binding_length, "packagedDynamicEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "packagedDynamicTreeValue");
            mixed_projection = mixed_projection ||
                name_is(operation.binding, operation.binding_length, "mixedEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "mixedTreeValue") ||
                name_is(operation.binding, operation.binding_length, "publishedMixedEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "publishedMixedTreeValue") ||
                name_is(operation.binding, operation.binding_length, "packagedMixedEnvelopeValue") ||
                name_is(operation.binding, operation.binding_length, "packagedMixedTreeValue");
            ++sink_count;
        }
    }
    assert(map_count == 2 && sink_count == 6);
    dynamic_projection = dynamic_projection || mixed_projection;

    Host host;
    host.mixed_projection = mixed_projection;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, enumerate_records, resolve_item,
        dynamic_projection ? resolve_position : nullptr,
        emit_output, emit_publish, emit_artifact, execute_activity};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.input_count == (mixed_projection ? 12 : (dynamic_projection ? 6 : 0)) &&
           host.activity_count == 6 &&
           host.output_count == 2 && host.publish_count == 2 && host.artifact_count == 2);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
