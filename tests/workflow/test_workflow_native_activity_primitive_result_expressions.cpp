#include "vj/workflow_native.hpp"

#include <cassert>
#include <cmath>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t activities = 0; size_t outputs = 0; size_t publishes = 0; };

bool resolve_input(void*, const char*, size_t, const char*, size_t, VjWorkflowArgumentSpec*) {
    return false;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !operation || !activity || !arguments || result == nullptr || count != 1 ||
        !activity->host_bound || activity->parameter_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 2) {
        return false;
    }
    ++host->activities;
    if (operation->binding_length == 12 &&
        std::memcmp(operation->binding, "produceFloat", 12) == 0) {
        assert(activity->result_type_name_length == 5 &&
               std::memcmp(activity->result_type_name, "float", 5) == 0);
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 2.5};
        return true;
    }
    if (operation->binding_length == 11 &&
        std::memcmp(operation->binding, "produceBool", 11) == 0) {
        assert(activity->result_type_name_length == 4 &&
               std::memcmp(activity->result_type_name, "bool", 4) == 0);
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        return true;
    }
    return false;
}

bool emit_output(void* raw, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !name || !value || length != 10 || std::memcmp(name, "floatValue", 10) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT || std::fabs(value->float_value - 4.0) > 1e-9) {
        return false;
    }
    ++host->outputs;
    return true;
}

bool emit_publish(void* raw, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw);
    if (!host || !name || !value || length != 9 || std::memcmp(name, "boolValue", 9) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) return false;
    ++host->publishes;
    return true;
}
}  // namespace

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 6);
    const char* bindings[] = {"produceFloat", "__vj.workflow.binary.float.add", "floatValue",
                              "produceBool", "__vj.workflow.binary.bool.and", "boolValue"};
    for (size_t index = 0; index < 6; ++index) {
        const auto& operation = program->operations[index];
        assert(operation.binding_length == std::strlen(bindings[index]) &&
               std::memcmp(operation.binding, bindings[index], operation.binding_length) == 0);
        if (index == 1 || index == 4) {
            assert(operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE && operation.argument_count == 2 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                   operation.arguments[0].integer_value ==
                       static_cast<int64_t>(program->operations[index - 1].id));
        }
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, nullptr, nullptr,
        resolve_input, emit_output, emit_publish, nullptr, execute_activity};
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.activities == 2 &&
           host.outputs == 1 && host.publishes == 1);
    vj_workflow_native_instance_destroy(instance);
}
