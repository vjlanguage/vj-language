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
    auto* parser = llstar_parser_create(source, arena); assert(parser);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program && !llstar_has_errors(parser)); llstar_parser_destroy(parser); return program;
}
bool resolve_input(void*, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* out) {
    static const char json[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    if (!name || !type || !out || name_length != 8 || std::memcmp(name, "customer", 8) != 0 ||
        type_length != 8 || std::memcmp(type, "Customer", 8) != 0) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json; out->string_length = sizeof(json) - 1; return true;
}
bool emit_publish(void*, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    static const char expected[] =
        "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    return name && name_length == 9 && std::memcmp(name, "published", 9) == 0 && value &&
           value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}
}

int main() {
    const char* source =
        "import { ImportedCustomer as Customer } from \"./importedCustomerSchema\"\n"
        "func release() { input customer: Customer; publish customer as published; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena); auto* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedSchemaInputPublish.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-imported-schema-input-publish"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile{};
    auto* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &compile);
    assert(workflow && compile.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowHostCallbacks callbacks{}; callbacks.resolve_input = resolve_input; callbacks.emit_publish = emit_publish;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode); ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena);
    return 0;
}
