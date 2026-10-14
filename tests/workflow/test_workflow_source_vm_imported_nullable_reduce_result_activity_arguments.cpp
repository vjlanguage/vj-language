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
    return name_is(operation->binding, operation->binding_length, "mapEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapTree") ||
           name_is(operation->binding, operation->binding_length, "mapObjectEnvelope") ||
           name_is(operation->binding, operation->binding_length, "mapAlias");
}

bool is_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeEnvelope") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeTree") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelope") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAlias") ||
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
    if (is_consumer(operation) && result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_NULL) {
        ++host->consumer_count;
        return true;
    }
    return false;
}
}  // namespace

int main() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapEnvelope(value: any) -> Envelope<Order>? effect external;\n"
        "activity reduceEnvelope(left: Envelope<Order>?, right: Envelope<Order>?) -> Envelope<Order>? effect local { return left; }\n"
        "activity consumeEnvelope(value: Envelope<Order>?) effect external;\n"
        "activity consumeEnvelopeWith(value: Envelope<Order>?) effect external;\n"
        "activity mapTree(value: any) -> Tree<int>? effect external;\n"
        "activity reduceTree(left: Tree<int>?, right: Tree<int>?) -> Tree<int>? effect local { return left; }\n"
        "activity consumeTree(value: Tree<int>?) effect external;\n"
        "activity consumeTreeWith(value: Tree<int>?) effect external;\n"
        "activity mapObjectEnvelope(value: any) -> ObjectEnvelope<Order>? effect external;\n"
        "activity reduceObjectEnvelope(left: ObjectEnvelope<Order>?, right: ObjectEnvelope<Order>?) -> ObjectEnvelope<Order>? effect local { return left; }\n"
        "activity consumeObjectEnvelope(value: ObjectEnvelope<Order>?) effect external;\n"
        "activity consumeObjectEnvelopeWith(value: ObjectEnvelope<Order>?) effect external;\n"
        "activity mapAlias(value: any) -> EnvelopeAlias<Order>? effect external;\n"
        "activity reduceAlias(left: EnvelopeAlias<Order>?, right: EnvelopeAlias<Order>?) -> EnvelopeAlias<Order>? effect local { return left; }\n"
        "activity consumeAlias(value: EnvelopeAlias<Order>?) effect external;\n"
        "activity consumeAliasWith(value: EnvelopeAlias<Order>?) effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n    mapEnvelope(item);\n"
        "  reduce envelopeValues with reduceEnvelope as totalEnvelope\n  consumeEnvelope(totalEnvelope);\n  consumeEnvelopeWith() with (totalEnvelope);\n"
        "  map item in records as treeValues:\n    mapTree(item);\n"
        "  reduce treeValues with reduceTree as totalTree\n  consumeTree(totalTree);\n  consumeTreeWith() with (totalTree);\n"
        "  map item in records as objectEnvelopeValues:\n    mapObjectEnvelope(item);\n"
        "  reduce objectEnvelopeValues with reduceObjectEnvelope as totalObjectEnvelope\n  consumeObjectEnvelope(totalObjectEnvelope);\n  consumeObjectEnvelopeWith() with (totalObjectEnvelope);\n"
        "  map item in records as aliasValues:\n    mapAlias(item);\n"
        "  reduce aliasValues with reduceAlias as totalAlias\n  consumeAlias(totalAlias);\n  consumeAliasWith() with (totalAlias);\n}\n";
    Arena* arena = arena_create(320 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedNullableReduceResultActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-nullable-reduce-result-activity-arguments");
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
    return 0;
}
