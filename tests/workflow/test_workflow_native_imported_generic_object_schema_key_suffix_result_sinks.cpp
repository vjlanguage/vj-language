#include "vj/workflow_native.hpp"
#include "dynamic_result_test_helpers.h"
#include <cassert>
#include <cstring>
#include <initializer_list>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);
namespace {
struct Host { size_t input_count = 0; size_t output_count = 0; size_t publish_count = 0; size_t artifact_count = 0; };
bool resolve_input(void* c, const char* n, size_t nl, const char* t, size_t tl, VjWorkflowArgumentSpec* out) { auto* h = static_cast<Host*>(c); if (h == nullptr || out == nullptr || n == nullptr || t == nullptr || nl != 5 || std::memcmp(n, "field", 5) != 0 || tl != 6 || std::memcmp(t, "string", 6) != 0) return false; *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_STRING; out->string_value = "ready"; out->string_length = 5; ++h->input_count; return true; }
bool emit_value(void* c, const char* n, size_t nl, const VjWorkflowArgumentSpec* v, const char* expected) { if (c == nullptr || n == nullptr || v == nullptr || nl != std::strlen(expected) || std::memcmp(n, expected, nl) != 0 || v->kind != VJ_WORKFLOW_ARGUMENT_JSON || v->string_value == nullptr) return false; return v->string_length == 2 && std::memcmp(v->string_value, "42", 2) == 0; }
bool emit_output(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"selected")) return false; ++h->output_count; return true; }
bool emit_publish(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"published")) return false; ++h->publish_count; return true; }
bool emit_artifact(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"packaged")) return false; ++h->artifact_count; return true; }
}

int main() { const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program(); assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION && program->operation_count == 6); for (const size_t index : {1U,3U,5U}) { assert(program->operations[index-1].kind == VJ_WORKFLOW_OPERATION_EVALUATE); const VjWorkflowArgumentSpec& a = program->operations[index].arguments[0]; assert(a.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT && a.integer_value == static_cast<int64_t>(program->operations[index-1].id) && a.member_path_length == 7 && std::memcmp(a.member_path, "payload", 7) == 0 && a.dynamic_member_suffix_path_length == 2 && std::memcmp(a.dynamic_member_suffix_path, "id", 2) == 0 && a.member_type_name_length == 3 && std::memcmp(a.member_type_name, "any", 3) == 0); assert_dynamic_result_selector(a, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field"); } Host host; const VjWorkflowHostCallbacks cb{nullptr,nullptr,&host,nullptr,nullptr,resolve_input,emit_output,emit_publish,emit_artifact,nullptr}; VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &cb); assert(instance != nullptr); const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance); assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 3 && host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1); vj_workflow_native_instance_destroy(instance); return 0; }
