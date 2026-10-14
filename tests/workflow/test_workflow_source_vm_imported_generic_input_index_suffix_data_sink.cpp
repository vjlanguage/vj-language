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
        out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out->string_value = json;
        out->string_length = std::strlen(json);
        ++host->payloads;
        return true;
    }
    if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
        type_length == 3 && std::memcmp(type, "int", 3) == 0) {
        out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out->integer_value = 1;
        ++host->positions;
        return true;
    }
    return false;
}

bool sink(void* context, const char* name, size_t name_length,
          const VjWorkflowArgumentSpec* value, const char* expected, size_t* count) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || name == nullptr || value == nullptr || expected == nullptr ||
        name_length != std::strlen(expected) || std::memcmp(name, expected, name_length) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 43) {
        return false;
    }
    ++*count;
    return true;
}

bool output(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "selected",
                &static_cast<Host*>(context)->outputs);
}
bool publish(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "published",
                &static_cast<Host*>(context)->publishes);
}
bool artifact(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "packaged",
                &static_cast<Host*>(context)->artifacts);
}
} // namespace

int main() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "struct Order { id: int }\n"
        "func release() { input payload: Envelope<Order>; input position: int; "
        "output selected from payload.history[position].id; "
        "publish payload.history[position].id as published; "
        "artifact packaged from payload.history[position].id; }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedGenericInputIndexSuffixDataSinkBinding.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-generic-input-index-suffix-sinks");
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
    callbacks.resolve_input = resolve;
    callbacks.emit_output = output;
    callbacks.emit_publish = publish;
    callbacks.emit_artifact = artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.payloads == 3 &&
           host.positions == 3 && host.outputs == 1 && host.publishes == 1 && host.artifacts == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
