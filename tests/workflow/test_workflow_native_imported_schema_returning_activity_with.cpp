#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 2);
    const auto& produce = program->operations[0];
    const auto& consume = program->operations[1];
    assert(produce.kind == VJ_WORKFLOW_OPERATION_TASK && produce.binding_length == 7 &&
           !std::memcmp(produce.binding, "produce", 7) && produce.argument_count == 1 &&
           produce.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           produce.arguments[0].integer_value == 41);
    assert(consume.kind == VJ_WORKFLOW_OPERATION_TASK && consume.binding_length == 7 &&
           !std::memcmp(consume.binding, "consume", 7) && consume.argument_count == 1 &&
           consume.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
           consume.arguments[0].integer_value == static_cast<int64_t>(produce.id));
    VjWorkflowHostCallbacks callbacks{};
    callbacks.execute_activity = [](void*, const VjWorkflowOperationSpec* operation,
                                    const VjWorkflowActivitySpec* activity,
                                    const VjWorkflowArgumentSpec* arguments, size_t count,
                                    VjWorkflowArgumentSpec* result) {
        static constexpr char json[] = "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
        if (!operation || !activity || !arguments || count != 1) return false;
        if (operation->binding_length == 7 && std::memcmp(operation->binding, "produce", 7) == 0) {
            assert(result && activity->result_type_name_length == 8 &&
                   !std::memcmp(activity->result_type_name, "Customer", 8));
            result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
            result->string_value = json;
            result->string_length = sizeof(json) - 1;
            return true;
        }
        return result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == sizeof(json) - 1 &&
               std::memcmp(arguments[0].string_value, json, sizeof(json) - 1) == 0;
    };
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_native_instance_destroy(instance);
}
