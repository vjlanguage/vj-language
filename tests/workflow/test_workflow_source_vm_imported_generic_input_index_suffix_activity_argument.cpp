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

struct Host { size_t payload_count = 0; size_t position_count = 0; size_t activity_count = 0; };

bool resolve_input(void* context, const char* name, size_t name_length,
                  const char* type_name, size_t type_length,
                  VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || out == nullptr || name == nullptr || type_name == nullptr) return false;
    *out = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0) {
        if (type_length != std::strlen("Envelope<Order>") ||
            std::memcmp(type_name, "Envelope<Order>", type_length) != 0) return false;
        out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = "{\"value\":{\"id\":41},\"history\":[{\"id\":42},{\"id\":43}]}";
        out->string_length = std::strlen(out->string_value);
        ++host->payload_count;
        return true;
    }
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out->integer_value = 1;
        ++host->position_count;
        return true;
    }
    return false;
}

bool execute_activity(void* context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(context);
    const bool ok = host != nullptr && operation != nullptr && activity != nullptr && arguments != nullptr &&
           out_result == nullptr && argument_count == 1 &&
           operation->binding_length == 7 && std::memcmp(operation->binding, "consume", 7) == 0 &&
           activity->parameter_count == 1 && activity->parameter_type_name_lengths[0] == 3 &&
           std::memcmp(activity->parameter_type_names[0], "int", 3) == 0 &&
           arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER && arguments[0].integer_value == 43;
    if (ok) ++host->activity_count;
    return ok;
}
} // namespace

int main() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "struct Order { id: int }\n"
        "activity consume(value: int) effect external;\n"
        "func release() { input payload: Envelope<Order>; input position: int; consume() with (payload.history[position].id); }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedGenericInputIndexSuffixActivityArgument.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-generic-input-index-suffix");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.payload_count == 1 && host.position_count == 1 && host.activity_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
