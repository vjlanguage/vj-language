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
    assert(parser);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host { size_t inputs = 0, outputs = 0, publishes = 0, artifacts = 0; };

bool resolve(void* context, const char* name, size_t name_length,
             const char* type, size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(context);
    static constexpr char json[] = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
    if (!host || !out || !name || !type || name_length != 7 ||
        std::memcmp(name, "payload", 7) != 0 ||
        type_length != std::strlen("Envelope<Order>") ||
        std::memcmp(type, "Envelope<Order>", type_length) != 0) {
        return false;
    }
    *out = VjWorkflowArgumentSpec{};
    out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json;
    out->string_length = std::strlen(json);
    ++host->inputs;
    return true;
}

bool sink(void* context, const char* name, size_t name_length,
          const VjWorkflowArgumentSpec* value, const char* expected,
          size_t* count) {
    auto* host = static_cast<Host*>(context);
    return host && name && value && name_length == std::strlen(expected) &&
           std::memcmp(name, expected, name_length) == 0 &&
           value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 41 && ++*count;
}

bool output(void* context, const char* name, size_t length,
            const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    return sink(context, name, length, value, "selected", &host->outputs);
}

bool publish(void* context, const char* name, size_t length,
             const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    return sink(context, name, length, value, "published", &host->publishes);
}

bool artifact(void* context, const char* name, size_t length,
              const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    return sink(context, name, length, value, "packaged", &host->artifacts);
}
}

int main() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "struct Order { id: int }\n"
        "func release() { input payload: Envelope<Order>; "
        "output selected from payload.value.id; "
        "publish payload.value.id as published; "
        "artifact packaged from payload.value.id; }\n";
    Arena* arena = arena_create(65536);
    assert(arena);
    ASTProgram* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedGenericInputMemberDataSinkBinding.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-generic-input-member-sinks");
    assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                   analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile_result);
    assert(workflow && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve;
    callbacks.emit_output = output;
    callbacks.emit_publish = publish;
    callbacks.emit_artifact = artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance);
    auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    assert(host.inputs == 3 && host.outputs == 1 && host.publishes == 1 &&
           host.artifacts == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
