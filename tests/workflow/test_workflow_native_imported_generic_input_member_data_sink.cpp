#include "vj/workflow_native.hpp"
#include <cassert>
#include <cstring>
#include <initializer_list>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {
struct Host { size_t inputs = 0, outputs = 0, publishes = 0, artifacts = 0; };
bool resolve(void* c, const char* n, size_t nl, const char* t, size_t tl,
             VjWorkflowArgumentSpec* o) {
    auto* h = static_cast<Host*>(c);
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (!h || !o || !n || !t || nl != 7 || std::memcmp(n, "payload", 7) != 0 ||
        tl != std::strlen("Envelope<Order>") ||
        std::memcmp(t, "Envelope<Order>", tl) != 0) return false;
    *o = VjWorkflowArgumentSpec{};
    o->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    o->string_value = json;
    o->string_length = std::strlen(json);
    ++h->inputs;
    return true;
}
bool sink(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v,
          const char* expected, size_t* count) {
    auto* h = static_cast<Host*>(c);
    if (!h || !n || !v || l != std::strlen(expected) ||
        std::memcmp(n, expected, l) != 0 || v->kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        v->integer_value != 41) return false;
    ++*count;
    return true;
}
bool output(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(c); return sink(c, n, l, v, "selected", &h->outputs);
}
bool publish(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(c); return sink(c, n, l, v, "published", &h->publishes);
}
bool artifact(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) {
    auto* h = static_cast<Host*>(c); return sink(c, n, l, v, "packaged", &h->artifacts);
}
}

int main() {
    const auto* p = vj_workflow_native_generated_program();
    assert(p && p->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    assert(p->operation_count == 3 && p->schema_count == 2);
    for (const size_t index : {0U, 1U, 2U}) {
        assert(p->operations[index].kind != VJ_WORKFLOW_OPERATION_EVALUATE);
        const auto& argument = p->operations[index].arguments[0];
        assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT &&
               argument.member_path_length == 8 &&
               std::memcmp(argument.member_path, "value.id", 8) == 0 &&
               argument.member_type_name_length == 3 &&
               std::memcmp(argument.member_type_name, "int", 3) == 0);
    }
    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve, output, publish, artifact, nullptr};
    auto* instance = vj_workflow_native_instance_create(p, 1, &callbacks);
    assert(instance);
    const auto result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.inputs == 3 &&
           host.outputs == 1 && host.publishes == 1 && host.artifacts == 1);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
