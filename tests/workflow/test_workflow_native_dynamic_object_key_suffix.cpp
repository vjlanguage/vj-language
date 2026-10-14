#include "vj/workflow_native.hpp"
#include "dynamic_input_test_helpers.h"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        ++host->input_count;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value =
            "{\"customer\":{\"value\":42,\"label\":\"ready\"},"
            "\"envelope\":{\"customer\":{\"value\":42}}}";
        out_value->string_value =
            "{\"customer\":{\"value\":42,\"label\":\"ready\"},"
            "\"envelope\":{\"customer\":{\"value\":42}},"
            "\"items\":[{\"value\":42}]}";
        out_value->string_length = std::strlen(out_value->string_value);
        return true;
    }
    if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        ++host->input_count;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
        return true;
    }
    if (name_length == 14 && std::memcmp(name, "containerField", 14) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        ++host->input_count;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "items";
        out_value->string_length = 5;
        return true;
    }
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        ++host->input_count;
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
        return true;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool selected = name_length == 8 && std::memcmp(name, "selected", 8) == 0;
    const bool selected_nested = name_length == 14 &&
        std::memcmp(name, "selectedNested", 14) == 0;
    const bool selected_key_then_index = name_length == 20 &&
        std::memcmp(name, "selectedKeyThenIndex", 20) == 0;
    if (host == nullptr || value == nullptr || name == nullptr ||
        (!selected && !selected_nested && !selected_key_then_index) ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != 2 ||
        std::memcmp(value->string_value, "42", 2) != 0) return false;
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const VjWorkflowNativeOperation& output = program->operations[0];
    const VjWorkflowNativeOperation& nested_output = program->operations[1];
    const VjWorkflowNativeOperation& key_then_index_output = program->operations[2];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.argument_count == 1 &&
           output.arguments != nullptr && nested_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           nested_output.argument_count == 1 && nested_output.arguments != nullptr &&
           key_then_index_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           key_then_index_output.argument_count == 1 &&
           key_then_index_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = output.arguments[0];
    assert_dynamic_input_shape(argument, 1, nullptr, "value");
    assert_dynamic_input_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                                  "field", nullptr);
    assert(argument.member_type_name_length == 3 &&
           std::memcmp(argument.member_type_name, "any", 3) == 0);
    const VjWorkflowArgumentSpec& nested_argument = nested_output.arguments[0];
    assert_dynamic_input_shape(nested_argument, 1, "envelope", "value");
    assert_dynamic_input_selector(nested_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr);
    assert(nested_argument.member_type_name_length == 3 &&
           std::memcmp(nested_argument.member_type_name, "any", 3) == 0);
    const VjWorkflowArgumentSpec& key_then_index_argument =
        key_then_index_output.arguments[0];
    assert_dynamic_input_shape(key_then_index_argument, 2, nullptr, "value");
    assert_dynamic_input_selector(key_then_index_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                                  "containerField", nullptr);
    assert_dynamic_input_selector(key_then_index_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                                  "position", nullptr);

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 7 &&
           host.output_count == 3);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
