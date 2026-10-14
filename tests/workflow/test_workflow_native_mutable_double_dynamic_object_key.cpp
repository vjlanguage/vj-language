#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool resolve_input(void*, const char* name, size_t name_length, const char* type_name,
                  size_t type_length, VjWorkflowArgumentSpec* out_value) {
    constexpr char group_name[] = "group";
    constexpr char field_name[] = "field";
    constexpr char expected_type[] = "string";
    if (name == nullptr || type_name == nullptr || out_value == nullptr ||
        type_length != sizeof(expected_type) - 1 ||
        std::memcmp(type_name, expected_type, sizeof(expected_type) - 1) != 0) return false;
    const char* value = nullptr;
    size_t value_length = 0;
    if (name_length == sizeof(group_name) - 1 &&
        std::memcmp(name, group_name, sizeof(group_name) - 1) == 0) {
        value = "group";
        value_length = 5;
    } else if (name_length == sizeof(field_name) - 1 &&
               std::memcmp(name, field_name, sizeof(field_name) - 1) == 0) {
        value = "target";
        value_length = 6;
    } else {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    out_value->string_value = value;
    out_value->string_length = value_length;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr char expected_name[] = "result";
    constexpr char expected_value[] =
        "{\"group\":{\"target\":{\"count\":0}},\"other\":20}";
    if (host == nullptr || name == nullptr || value == nullptr ||
        name_length != sizeof(expected_name) - 1 ||
        std::memcmp(name, expected_name, sizeof(expected_name) - 1) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != sizeof(expected_value) - 1 ||
        std::memcmp(value->string_value, expected_value, sizeof(expected_value) - 1) != 0) return false;
    ++host->output_count;
    return true;
}
} // namespace

int main() {
    constexpr const char* expected_bindings[] = {
        "makeObject", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.binary.int.add",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "__vj.workflow.binary.int.sub", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.binary.int.mul",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "__vj.workflow.binary.int.div", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.get", "__vj.workflow.object.member.get",
        "__vj.workflow.object.member.get", "__vj.workflow.binary.int.mod",
        "__vj.workflow.object.member.set", "__vj.workflow.object.member.set",
        "__vj.workflow.object.member.set", "result"};
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == sizeof(expected_bindings) / sizeof(expected_bindings[0]));
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        assert(operation.binding != nullptr &&
               operation.binding_length == std::strlen(expected_bindings[index]) &&
               std::memcmp(operation.binding, expected_bindings[index], operation.binding_length) == 0);
    }
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
