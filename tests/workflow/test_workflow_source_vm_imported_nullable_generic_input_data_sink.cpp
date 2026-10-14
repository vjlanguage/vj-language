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
ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}
struct Host { size_t inputs = 0; size_t outputs = 0; size_t publishes = 0; size_t artifacts = 0; };
bool resolve_input(void* context, const char* name, size_t name_length, const char* type,
                  size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context);
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (!host || !out || !name || !type || name_length != 7 || std::memcmp(name, "payload", 7) ||
        type_length != std::strlen("Envelope<Order>?") || std::memcmp(type, "Envelope<Order>?", type_length)) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json; out->string_length = std::strlen(json); ++host->inputs; return true;
}
bool emit(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value,
          const char* expected, size_t* count) {
    auto* host = static_cast<Host*>(context);
    static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (!host || !name || !value || length != std::strlen(expected) || std::memcmp(name, expected, length) ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_length != std::strlen(json) ||
        std::memcmp(value->string_value, json, value->string_length)) return false;
    ++*count; return true;
}
bool output(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h=static_cast<Host*>(c); return emit(c,n,l,v,"selected",&h->outputs); }
bool publish(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h=static_cast<Host*>(c); return emit(c,n,l,v,"published",&h->publishes); }
bool artifact(void* c, const char* n, size_t l, const VjWorkflowArgumentSpec* v) { auto* h=static_cast<Host*>(c); return emit(c,n,l,v,"packaged",&h->artifacts); }
}
int main() {
    const char* source = "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\nstruct Order { id: int }\nfunc release() { input payload: Envelope<Order>?; output selected from payload; publish payload as published; artifact packaged from payload; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext))); assert(types && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena); assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedNullableGenericInputDataSinkBinding.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-nullable-generic-input-sinks"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path}; VjWorkflowCompileResult cr{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &cr); assert(workflow && cr.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK); Host host; VjWorkflowHostCallbacks cb{}; cb.context=&host; cb.resolve_input=resolve_input; cb.emit_output=output; cb.emit_publish=publish; cb.emit_artifact=artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &cb); assert(instance); const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.inputs == 3 && host.outputs == 1 && host.publishes == 1 && host.artifacts == 1);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
