#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t input_count = 0; size_t activity_count = 0; };
bool resolve_input(void* raw, const char* name, size_t nl, const char* type, size_t tl,
                  VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !name || !type || !out || nl != 7 || std::memcmp(name, "orderId", 7) != 0 ||
        tl != 3 || std::memcmp(type, "int", 3) != 0) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out->integer_value = 41; ++host->input_count; return true;
}
bool execute_activity(void* raw, const VjWorkflowOperationSpec* op,
                      const VjWorkflowActivitySpec* activity, const VjWorkflowArgumentSpec* args,
                      size_t count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !op || !activity || !args || result != nullptr || op->binding_length != 7 ||
        std::memcmp(op->binding, "consume", 7) != 0 || !activity->host_bound ||
        activity->parameter_count != 1 || activity->parameter_type_name_lengths[0] != 3 ||
        std::memcmp(activity->parameter_type_names[0], "int", 3) != 0 || count != 1 ||
        args[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || args[0].integer_value != 23) return false;
    ++host->activity_count; return true;
}
bool binding(const VjWorkflowNativeOperation& op, const char* name) {
    return op.kind == VJ_WORKFLOW_OPERATION_EVALUATE && op.binding_length == std::strlen(name) &&
        std::memcmp(op.binding, name, op.binding_length) == 0;
}
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 6);
    const auto& divide = program->operations[0];
    const auto& multiply = program->operations[1];
    const auto& first_add = program->operations[2];
    const auto& modulo = program->operations[3];
    const auto& final_add = program->operations[4];
    assert(binding(divide, "__vj.workflow.binary.int.div") && divide.argument_count == 2 && divide.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT && divide.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && divide.arguments[1].integer_value == 2);
    assert(binding(multiply, "__vj.workflow.binary.int.mul") && multiply.argument_count == 2 && multiply.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && multiply.arguments[0].integer_value == 1 && multiply.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && multiply.arguments[1].integer_value == 2);
    assert(binding(first_add, "__vj.workflow.binary.int.add") && first_add.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT && first_add.arguments[0].integer_value == static_cast<int64_t>(divide.id) && first_add.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT && first_add.arguments[1].integer_value == static_cast<int64_t>(multiply.id));
    assert(binding(modulo, "__vj.workflow.binary.int.mod") && modulo.argument_count == 2 && modulo.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && modulo.arguments[0].integer_value == 5 && modulo.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && modulo.arguments[1].integer_value == 2);
    assert(binding(final_add, "__vj.workflow.binary.int.add") && final_add.arguments[0].integer_value == static_cast<int64_t>(first_add.id) && final_add.arguments[1].integer_value == static_cast<int64_t>(modulo.id));
    const auto& activity = program->operations[5];
    assert(activity.kind == VJ_WORKFLOW_OPERATION_TASK && activity.argument_count == 1 && activity.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT && activity.arguments[0].integer_value == static_cast<int64_t>(final_add.id));
    Host host; const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, nullptr, nullptr, resolve_input, nullptr, nullptr, nullptr, execute_activity};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 1 && host.activity_count == 1);
    vj_workflow_native_instance_destroy(instance); return 0;
}
