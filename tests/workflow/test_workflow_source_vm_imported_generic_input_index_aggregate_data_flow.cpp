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
struct Host { size_t payloads = 0, positions = 0, activities = 0, outputs = 0, publishes = 0, artifacts = 0; };
bool resolve(void* c, const char* n, size_t nl, const char* t, size_t tl, VjWorkflowArgumentSpec* o) {
    auto* h = static_cast<Host*>(c); if (!h || !n || !t || !o) return false; *o = VjWorkflowArgumentSpec{};
    if (nl == 7 && !std::memcmp(n, "payload", 7) && tl == std::strlen("Envelope<Order>") && !std::memcmp(t, "Envelope<Order>", tl)) {
        static const char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}";
        o->kind = VJ_WORKFLOW_ARGUMENT_JSON; o->string_value = json; o->string_length = std::strlen(json); ++h->payloads; return true;
    }
    if (nl == 8 && !std::memcmp(n, "position", 8) && tl == 3 && !std::memcmp(t, "int", 3)) {
        o->kind = VJ_WORKFLOW_ARGUMENT_INTEGER; o->integer_value = 1; ++h->positions; return true;
    }
    return false;
}
bool activity(void* c, const VjWorkflowOperationSpec* op, const VjWorkflowActivitySpec* a,
              const VjWorkflowArgumentSpec* args, size_t count, VjWorkflowArgumentSpec* result) {
    auto* h = static_cast<Host*>(c);
    if (!h || !op || !a || !args || result != nullptr || count != 1 || args[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        args[0].string_length != 9 || std::memcmp(args[0].string_value, "{\"id\":43}", 9) != 0) return false;
    ++h->activities; return true;
}
bool sink(void* c, const VjWorkflowArgumentSpec* v, size_t* count) {
    auto* h = static_cast<Host*>(c);
    if (!h || !v || v->kind != VJ_WORKFLOW_ARGUMENT_JSON || v->string_length != 9 ||
        std::memcmp(v->string_value, "{\"id\":43}", 9) != 0) return false;
    ++*count; return true;
}
bool output(void* c, const char*, size_t, const VjWorkflowArgumentSpec* v) { return sink(c, v, &static_cast<Host*>(c)->outputs); }
bool publish(void* c, const char*, size_t, const VjWorkflowArgumentSpec* v) { return sink(c, v, &static_cast<Host*>(c)->publishes); }
bool artifact(void* c, const char*, size_t, const VjWorkflowArgumentSpec* v) { return sink(c, v, &static_cast<Host*>(c)->artifacts); }
}
int main() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "struct Order { id: int }\n"
        "activity consume(value: Order) effect external;\n"
        "func release() { input payload: Envelope<Order>; input position: int; "
        "consume() with (payload.history[position]); output selected from payload.history[position]; "
        "publish payload.history[position] as published; artifact packaged from payload.history[position]; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena); ASTProgram* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena)); auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer)); analyzer->source_path = "tests/workflow/workflowImportedGenericInputIndexAggregateDataFlow.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-imported-generic-input-index-aggregate"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path}; VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &compile);
    assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK); VjVM* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host; VjWorkflowHostCallbacks callbacks{}; callbacks.context = &host; callbacks.resolve_input = resolve; callbacks.execute_activity = activity;
    callbacks.emit_output = output; callbacks.emit_publish = publish; callbacks.emit_artifact = artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.payloads == 4 && host.positions == 4 && host.activities == 1 && host.outputs == 1 && host.publishes == 1 && host.artifacts == 1);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode);
    ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
