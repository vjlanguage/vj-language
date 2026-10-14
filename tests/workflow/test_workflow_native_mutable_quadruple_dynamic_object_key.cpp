#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t output_count = 0; };

bool resolve_input(void*, const char* name, size_t name_length, const char* type_name,
                  size_t type_length, VjWorkflowArgumentSpec* out_value) {
    constexpr char expected_type[] = "string";
    const char* names[] = {"first", "second", "third", "fourth"};
    const char* values[] = {"a", "b", "c", "d"};
    if (name == nullptr || type_name == nullptr || out_value == nullptr ||
        type_length != sizeof(expected_type) - 1 ||
        std::memcmp(type_name, expected_type, sizeof(expected_type) - 1) != 0) return false;
    for (size_t index = 0; index < 4; ++index) {
        if (name_length == std::strlen(names[index]) &&
            std::memcmp(name, names[index], name_length) == 0) {
            *out_value = VjWorkflowArgumentSpec{};
            out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
            out_value->string_value = values[index];
            out_value->string_length = 1;
            return true;
        }
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr char expected_name[] = "result";
    constexpr char expected_value[] = "{\"a\":{\"b\":{\"c\":{\"d\":{\"count\":0}}}}}";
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
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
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
