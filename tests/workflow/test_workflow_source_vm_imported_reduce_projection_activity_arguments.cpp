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

struct Host {
    size_t input_count = 0;
    size_t map_count = 0;
    size_t consumer_count = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_integer_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeEnvelopeValueId") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeValueIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeHistoryId") ||
           name_is(operation->binding, operation->binding_length, "consumeEnvelopeHistoryIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeValue") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeValueWith");
}

bool is_tree_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeTreeChild") ||
           name_is(operation->binding, operation->binding_length, "consumeTreeChildWith");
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

bool resolve_input(void* raw_context, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || type == nullptr || type_length != 3 ||
        std::memcmp(type, "int", 3) != 0 ||
        (!name_is(name, name_length, "historyPosition") &&
         !name_is(name, name_length, "childPosition"))) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 0;
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1) {
        return false;
    }
    if (name_is(operation->binding, operation->binding_length, "mapImportedEnvelope") ||
        name_is(operation->binding, operation->binding_length, "mapImportedTree")) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        static constexpr char envelope[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        static constexpr char tree[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        const char* json = name_is(operation->binding, operation->binding_length,
                                   "mapImportedEnvelope") ? envelope : tree;
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, std::strlen(json)};
        ++host->map_count;
        return true;
    }
    if (is_integer_consumer(operation)) {
        if (result != nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[0].integer_value != 7) return false;
        ++host->consumer_count;
        return true;
    }
    if (is_tree_consumer(operation)) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        if (result != nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_value == nullptr || arguments[0].string_length != sizeof(expected) - 1 ||
            std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) != 0) return false;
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
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity reduceImportedEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "activity reduceImportedTree(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "activity consumeEnvelopeValueId(value: int) effect external;\n"
        "activity consumeEnvelopeValueIdWith(value: int) effect external;\n"
        "activity consumeEnvelopeHistoryId(value: int) effect external;\n"
        "activity consumeEnvelopeHistoryIdWith(value: int) effect external;\n"
        "activity consumeTreeValue(value: int?) effect external;\n"
        "activity consumeTreeValueWith(value: int?) effect external;\n"
        "activity consumeTreeChild(value: Tree<int>?) effect external;\n"
        "activity consumeTreeChildWith(value: Tree<int>?) effect external;\n"
        "func release() {\n"
        "  input historyPosition: int; input childPosition: int;\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  reduce envelopeValues with reduceImportedEnvelope as totalEnvelope\n"
        "  consumeEnvelopeValueId(totalEnvelope.value.id);\n"
        "  consumeEnvelopeValueIdWith() with (totalEnvelope.value.id);\n"
        "  consumeEnvelopeHistoryId(totalEnvelope.history[historyPosition].id);\n"
        "  consumeEnvelopeHistoryIdWith() with (totalEnvelope.history[historyPosition].id);\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  reduce treeValues with reduceImportedTree as totalTree\n"
        "  consumeTreeValue(totalTree.value);\n"
        "  consumeTreeValueWith() with (totalTree.value);\n"
        "  consumeTreeChild(totalTree.children[childPosition]);\n"
        "  consumeTreeChildWith() with (totalTree.children[childPosition]);\n"
        "}\n";
    Arena* arena = arena_create(256 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedReduceResultProjectionActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-reduce-projection-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 4 &&
           host.map_count == 6 && host.consumer_count == 8);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
