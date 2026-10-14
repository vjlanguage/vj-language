#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <cstring>

namespace {
ASTProgram* parse(Arena* arena, const char* source) { LLStarParser* p = llstar_parser_create(source, arena); assert(p != nullptr); ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(p)); assert(program != nullptr && !llstar_has_errors(p)); llstar_parser_destroy(p); return program; }
struct Host { size_t input_count = 0; size_t output_count = 0; size_t publish_count = 0; size_t artifact_count = 0; };
bool resolve_input(void* c, const char* n, size_t nl, const char* t, size_t tl, VjWorkflowArgumentSpec* out) { auto* h = static_cast<Host*>(c); if (h == nullptr || out == nullptr || n == nullptr || t == nullptr || nl != 5 || std::memcmp(n, "field", 5) != 0 || tl != 6 || std::memcmp(t, "string", 6) != 0) return false; *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_STRING; out->string_value = "ready"; out->string_length = 5; ++h->input_count; return true; }
bool emit_value(void* c, const char* n, size_t nl, const VjWorkflowArgumentSpec* v, const char* expected_name) { if (c == nullptr || n == nullptr || v == nullptr || nl != std::strlen(expected_name) || std::memcmp(n, expected_name, nl) != 0 || v->kind != VJ_WORKFLOW_ARGUMENT_JSON || v->string_value == nullptr) return false; return v->string_length == 2 && std::memcmp(v->string_value, "42", 2) == 0; }
bool emit_output(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"selected")) return false; ++h->output_count; return true; }
bool emit_publish(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"published")) return false; ++h->publish_count; return true; }
bool emit_artifact(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h = static_cast<Host*>(c); if (!emit_value(c,n,l,v,"packaged")) return false; ++h->artifact_count; return true; }
}  // namespace
int main() {
    const char* source = "struct Item { id: int }\nstruct Envelope<T> { value: T, payload: object }\nfunc makeEnvelope() -> Envelope<Item> { return Envelope { value: Item { id: 41 }, payload: {ready: {id: 42, label: \"ready\"}} }; }\nfunc release() { input field: string; output selected from makeEnvelope().payload[field].id; publish makeEnvelope().payload[field].id as published; artifact packaged from makeEnvelope().payload[field].id; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena != nullptr); ASTProgram* program = parse(arena, source); TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext))); assert(types != nullptr && type_context_init(types, arena)); SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena); assert(analyzer != nullptr && semantic_register_builtins(analyzer) && semantic_analyze(analyzer, program) && !analyzer->has_errors); IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-generic-key-suffix-sinks"); assert(builder != nullptr); ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr)); BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode != nullptr); VjWorkflowCompileResult cr{}; VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &cr); assert(workflow != nullptr && cr.error == VJ_WORKFLOW_COMPILE_OK); VjVM* vm = vj_vm_create(); assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK); Host host; VjWorkflowHostCallbacks cb{}; cb.context = &host; cb.resolve_input = resolve_input; cb.emit_output = emit_output; cb.emit_publish = emit_publish; cb.emit_artifact = emit_artifact; VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &cb); assert(instance != nullptr); const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance); assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 3 && host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1); vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
