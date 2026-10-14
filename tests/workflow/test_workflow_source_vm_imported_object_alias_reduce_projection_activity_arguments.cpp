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

struct Host { size_t input_count = 0; size_t map_count = 0; size_t consumer_count = 0; };

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool is_integer_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeObjectValueId") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectValueIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasValueId") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasValueIdWith") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasHistoryId") ||
           name_is(operation->binding, operation->binding_length, "consumeAliasHistoryIdWith");
}

bool is_object_consumer(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "consumeObjectPayload") ||
           name_is(operation->binding, operation->binding_length, "consumeObjectPayloadWith");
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
        std::memcmp(type, "int", 3) != 0 || !name_is(name, name_length, "historyPosition")) {
        return false;
    }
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
    if (name_is(operation->binding, operation->binding_length, "mapImportedObjectEnvelope") ||
        name_is(operation->binding, operation->binding_length, "mapImportedAlias")) {
        if (result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        static constexpr char object_envelope[] =
            "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        static constexpr char alias[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        const char* json = name_is(operation->binding, operation->binding_length,
                                   "mapImportedObjectEnvelope") ? object_envelope : alias;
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
    if (is_object_consumer(operation)) {
        static constexpr char expected[] = "{\"ready\":true}";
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
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedObjectEnvelope(value: any) -> ObjectEnvelope<Order> effect external;\n"
        "activity reduceImportedObjectEnvelope(left: ObjectEnvelope<Order>, right: ObjectEnvelope<Order>) -> ObjectEnvelope<Order> effect local { return left; }\n"
        "activity mapImportedAlias(value: any) -> EnvelopeAlias<Order> effect external;\n"
        "activity reduceImportedAlias(left: EnvelopeAlias<Order>, right: EnvelopeAlias<Order>) -> EnvelopeAlias<Order> effect local { return left; }\n"
        "activity consumeObjectValueId(value: int) effect external;\n"
        "activity consumeObjectValueIdWith(value: int) effect external;\n"
        "activity consumeObjectPayload(value: object) effect external;\n"
        "activity consumeObjectPayloadWith(value: object) effect external;\n"
        "activity consumeAliasValueId(value: int) effect external;\n"
        "activity consumeAliasValueIdWith(value: int) effect external;\n"
        "activity consumeAliasHistoryId(value: int) effect external;\n"
        "activity consumeAliasHistoryIdWith(value: int) effect external;\n"
        "func release() {\n"
        "  input historyPosition: int;\n"
        "  map item in records as objectEnvelopeValues:\n"
        "    mapImportedObjectEnvelope(item);\n"
        "  reduce objectEnvelopeValues with reduceImportedObjectEnvelope as totalObjectEnvelope\n"
        "  consumeObjectValueId(totalObjectEnvelope.value.id);\n"
        "  consumeObjectValueIdWith() with (totalObjectEnvelope.value.id);\n"
        "  consumeObjectPayload(totalObjectEnvelope.payload);\n"
        "  consumeObjectPayloadWith() with (totalObjectEnvelope.payload);\n"
        "  map item in records as aliasValues:\n"
        "    mapImportedAlias(item);\n"
        "  reduce aliasValues with reduceImportedAlias as totalAlias\n"
        "  consumeAliasValueId(totalAlias.value.id);\n"
        "  consumeAliasValueIdWith() with (totalAlias.value.id);\n"
        "  consumeAliasHistoryId(totalAlias.history[historyPosition].id);\n"
        "  consumeAliasHistoryIdWith() with (totalAlias.history[historyPosition].id);\n"
        "}\n";
    Arena* arena = arena_create(256 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedObjectAliasReduceResultProjectionActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-object-alias-reduce-projection-activity-arguments");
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
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 2 &&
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
