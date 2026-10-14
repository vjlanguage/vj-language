#include "vj/workflow_native.hpp"
#include "dynamic_result_test_helpers.h"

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
    if (host == nullptr || out_value == nullptr || name == nullptr ||
        type_name == nullptr || type_name_length != 3 ||
        std::memcmp(type_name, "int", 3) != 0) return false;
    int64_t value = 0;
    if (name_length == 3 && std::memcmp(name, "row", 3) == 0) {
        value = 1;
    } else if (name_length == 5 && std::memcmp(name, "layer", 5) == 0) {
        value = 0;
    } else if (name_length == 6 && std::memcmp(name, "column", 6) == 0) {
        value = 1;
    } else {
        return false;
    }
    ++host->input_count;
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_value->integer_value = value;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr ||
        name_length != 6 || std::memcmp(name, "result", 6) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 213) return false;
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3);
    const VjWorkflowNativeOperation& binary = program->operations[1];
    assert(binary.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           binary.binding_length == std::strlen("__vj.workflow.binary.int.add") &&
           std::memcmp(binary.binding, "__vj.workflow.binary.int.add",
                       binary.binding_length) == 0 && binary.argument_count == 2);
    assert(binary.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
           binary.arguments[0].integer_value == 1 &&
           binary.arguments[0].member_path_length == std::strlen("cube") &&
           binary.arguments[0].member_type_name_length == std::strlen("int") &&
           binary.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           binary.arguments[1].integer_value == 1);
    assert_dynamic_result_selector(
        binary.arguments[0], 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "row");
    assert_dynamic_result_selector(
        binary.arguments[0], 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer");
    assert_dynamic_result_selector(
        binary.arguments[0], 2, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column");

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.input_count == 3 && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
