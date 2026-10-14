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

struct Host { size_t map_count = 0; size_t consumer_count = 0; };

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_map(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "mapNullableEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapNullableTree") ||
           name_is(operation->binding, operation->binding_length, "mapNullableObjectEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapNullableAlias") ||
           name_is(operation->binding, operation->binding_length, "mapInvalid");
}

bool is_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeEnvelopeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasDirect") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasWith");
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation->binding, operation->binding_length, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK ||
        index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 41);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1) return false;
    if (is_map(operation)) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        ++host->map_count;
        return true;
    }
    static constexpr char expected[] = "[null,null,null]";
    if (is_consumer(operation) && result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        arguments[0].string_value != nullptr && arguments[0].string_length == sizeof(expected) - 1 &&
        std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0) {
        ++host->consumer_count;
        return true;
    }
    return false;
}

bool accept_invalid_result_output(void*, const char* name, size_t length,
                                  const VjWorkflowArgumentSpec* value) {
    static constexpr char expected_name[] = "invalidValues";
    static constexpr char expected_json[] = "[null,null,null]";
    return name != nullptr && length == sizeof(expected_name) - 1 &&
           std::memcmp(name, expected_name, sizeof(expected_name) - 1) == 0 &&
           value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(expected_json) - 1 &&
           std::memcmp(value->string_value, expected_json, sizeof(expected_json) - 1) == 0;
}

}  // namespace

static void verify_non_nullable_map_result_is_rejected() {
    const char* source =
        "struct Payload { value: int, }\n"
        "activity mapInvalid(value: any) -> Payload effect external;\n"
        "func release() {\n"
        "  map item in records as invalidValues:\n"
        "    mapInvalid(item);\n"
        "  output invalidValues from invalidValues;\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultInvalidReturn.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-invalid-return");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = accept_invalid_result_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(
        vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
           result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

int main() {
    const char* source =
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>?]?, }\n"
        "struct ObjectEnvelope<T> { value: T, payload: object, }\n"
        "type EnvelopeAlias<T, U = T> = Envelope<U>;\n"
        "struct Order { id: int, }\n"
        "activity mapNullableEnvelope(value: any) -> Envelope<Order>? effect external;\n"
        "activity mapNullableTree(value: any) -> Tree<int>? effect external;\n"
        "activity mapNullableObjectEnvelope(value: any) -> ObjectEnvelope<Order>? effect external;\n"
        "activity mapNullableAlias(value: any) -> EnvelopeAlias<Order>? effect external;\n"
        "activity consumeEnvelopeDirect(values: [Envelope<Order>?]) effect external;\n"
        "activity consumeEnvelopeWith(values: [Envelope<Order>?]) effect external;\n"
        "activity consumeTreeDirect(values: [Tree<int>?]) effect external;\n"
        "activity consumeTreeWith(values: [Tree<int>?]) effect external;\n"
        "activity consumeObjectEnvelopeDirect(values: [ObjectEnvelope<Order>?]) effect external;\n"
        "activity consumeObjectEnvelopeWith(values: [ObjectEnvelope<Order>?]) effect external;\n"
        "activity consumeAliasDirect(values: [EnvelopeAlias<Order>?]) effect external;\n"
        "activity consumeAliasWith(values: [EnvelopeAlias<Order>?]) effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n    mapNullableEnvelope(item);\n"
        "  consumeEnvelopeDirect(envelopeValues);\n  consumeEnvelopeWith() with (envelopeValues);\n"
        "  map item in records as treeValues:\n    mapNullableTree(item);\n"
        "  consumeTreeDirect(treeValues);\n  consumeTreeWith() with (treeValues);\n"
        "  map item in records as objectEnvelopeValues:\n    mapNullableObjectEnvelope(item);\n"
        "  consumeObjectEnvelopeDirect(objectEnvelopeValues);\n  consumeObjectEnvelopeWith() with (objectEnvelopeValues);\n"
        "  map item in records as aliasValues:\n    mapNullableAlias(item);\n"
        "  consumeAliasDirect(aliasValues);\n  consumeAliasWith() with (aliasValues);\n"
        "}\n";
    Arena* arena = arena_create(320 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultNullableActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-nullable-map-aggregate-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(program, "release", 7, &context, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.map_count == 12 &&
           host.consumer_count == 8);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    verify_non_nullable_map_result_is_rejected();
    return 0;
}
