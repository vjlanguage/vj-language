#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t payloads = 0; size_t positions = 0; size_t outputs = 0; size_t publishes = 0; size_t artifacts = 0; };
bool resolve(void* context, const char* name, size_t name_length, const char* type,
             size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || out == nullptr || name == nullptr || type == nullptr) return false;
    *out = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_length == std::strlen("Envelope<Order>") &&
        std::memcmp(type, "Envelope<Order>", type_length) == 0) {
        static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}";
        out->kind = VJ_WORKFLOW_ARGUMENT_JSON; out->string_value = json;
        out->string_length = std::strlen(json); ++host->payloads; return true;
    }
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_length == 3 && std::memcmp(type, "int", 3) == 0) {
        out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER; out->integer_value = 1;
        ++host->positions; return true;
    }
    return false;
}
bool sink(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value,
          const char* expected, size_t* count) {
    if (context == nullptr || name == nullptr || value == nullptr || expected == nullptr ||
        length != std::strlen(expected) || std::memcmp(name, expected, length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 43) return false;
    ++*count; return true;
}
bool output(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(c,n,l,v,"selected",&static_cast<Host*>(c)->outputs); }
bool publish(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(c,n,l,v,"published",&static_cast<Host*>(c)->publishes); }
bool artifact(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { return sink(c,n,l,v,"packaged",&static_cast<Host*>(c)->artifacts); }
}

int main() {
    const auto* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 3 && program->schema_count == 2);
    for (size_t index = 0; index < 3; ++index) {
        const auto& argument = program->operations[index].arguments[0];
        assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT &&
               argument.member_path_length == 7 && std::memcmp(argument.member_path, "history", 7) == 0 &&
               argument.dynamic_member_suffix_path_length == 2 &&
               std::memcmp(argument.dynamic_member_suffix_path, "id", 2) == 0 &&
               argument.member_type_name_length == 3 &&
               std::memcmp(argument.member_type_name, "int", 3) == 0 &&
               argument.dynamic_input_selector_count == 1 &&
               argument.dynamic_input_selectors[0].kind == VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER);
    }
    Host host;
    VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host; callbacks.resolve_input = resolve;
    callbacks.emit_output = output; callbacks.emit_publish = publish; callbacks.emit_artifact = artifact;
    auto* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.payloads == 3 &&
           host.positions == 3 && host.outputs == 1 && host.publishes == 1 && host.artifacts == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
