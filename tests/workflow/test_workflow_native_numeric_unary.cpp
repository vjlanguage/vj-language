#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host {};

bool resolve_input(void*, const char* name, size_t name_length, const char* type_name,
                  size_t type_name_length, VjWorkflowArgumentSpec* out_value) {
    if (out_value == nullptr || name == nullptr || type_name == nullptr) return false;
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "orderId", 7) == 0 &&
        type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 41;
        return true;
    }
    if (name_length == 5 && std::memcmp(name, "ratio", 5) == 0 &&
        type_name_length == 5 && std::memcmp(type_name, "float", 5) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
        out_value->float_value = 2.5;
        return true;
    }
    return false;
}

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* out_result) {
    if (operation == nullptr || arguments == nullptr || argument_count != 1 || out_result != nullptr) {
        return false;
    }
    if (operation->binding_length == 10 && std::memcmp(operation->binding, "consumeInt", 10) == 0) {
        return arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && arguments[0].integer_value == -41;
    }
    if (operation->binding_length == 12 && std::memcmp(operation->binding, "consumeFloat", 12) == 0) {
        return arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(arguments[0].float_value + 2.5) < 1e-12;
    }
    return false;
}
}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 4);
    assert(program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           program->operations[1].kind == VJ_WORKFLOW_OPERATION_TASK &&
           program->operations[2].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
           program->operations[3].kind == VJ_WORKFLOW_OPERATION_TASK);
    assert(program->operations[0].task_with_result != nullptr &&
           program->operations[2].task_with_result != nullptr);
    assert(program->operations[0].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           program->operations[0].arguments[0].string_length == 7 &&
           std::memcmp(program->operations[0].arguments[0].string_value, "orderId", 7) == 0 &&
           program->operations[0].arguments[0].input_type_name_length == 3 &&
           std::memcmp(program->operations[0].arguments[0].input_type_name, "int", 3) == 0);
    assert(program->operations[2].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
           program->operations[2].arguments[0].input_type_name_length == 5 &&
           std::memcmp(program->operations[2].arguments[0].input_type_name, "float", 5) == 0);
    VjWorkflowArgumentSpec integer_argument{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
    VjWorkflowArgumentSpec integer_result{};
    assert(program->operations[0].task_with_result(
               &integer_argument, 1, &integer_result) &&
           integer_result.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           integer_result.integer_value == -41);
    VjWorkflowArgumentSpec float_argument{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 2.5};
    VjWorkflowArgumentSpec float_result{};
    assert(program->operations[2].task_with_result(
               &float_argument, 1, &float_result) &&
           float_result.kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
           std::fabs(float_result.float_value + 2.5) < 1e-12);
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        nullptr, nullptr, nullptr, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult runtime_result =
        vj_workflow_native_instance_start(instance);
    std::fprintf(stderr, "runtime status=%d failed=%llu\n",
                 static_cast<int>(runtime_result.status),
                 static_cast<unsigned long long>(runtime_result.failed_operation_id));
    assert(runtime_result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           runtime_result.failed_operation_id == 0);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
