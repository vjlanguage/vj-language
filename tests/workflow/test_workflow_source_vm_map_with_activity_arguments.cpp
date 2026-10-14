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

struct Host { size_t activity_count = 0; };

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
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

bool matches(const VjWorkflowOperationSpec* operation, const VjWorkflowArgumentSpec* argument,
             const char* binding, const char* expected) {
    return operation != nullptr && argument != nullptr && name_is(operation->binding,
           operation->binding_length, binding) && argument->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           argument->string_value != nullptr && argument->string_length == std::strlen(expected) &&
           std::memcmp(argument->string_value, expected, argument->string_length) == 0;
}

bool execute_activity(void* context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1) {
        return false;
    }
    if (matches(operation, arguments, "consumeFloatValuesWith", "[1.5,1.5,1.5]") ||
        matches(operation, arguments, "consumeBoolValuesWith", "[true,true,true]") ||
        matches(operation, arguments, "consumeStringValuesWith", "[\"mapped\",\"mapped\",\"mapped\"]") ||
        matches(operation, arguments, "consumeNullValuesWith", "[null,null,null]") ||
        matches(operation, arguments, "consumeObjectValuesWith", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
        matches(operation, arguments, "consumePayloadValuesWith", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
        matches(operation, arguments, "consumeEnvelopeValuesWith", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
        matches(operation, arguments, "consumeTreeValuesWith", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]") ) {
        ++host->activity_count;
        return true;
    }
    if (result == nullptr) return false;
    if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    if (name_is(operation->binding, operation->binding_length, "mapFloat")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 1.5};
    } else if (name_is(operation->binding, operation->binding_length, "mapBool")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
    } else if (name_is(operation->binding, operation->binding_length, "mapString")) {
        static constexpr char mapped[] = "mapped";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false,
                                         mapped, sizeof(mapped) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapNull")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL};
    } else if (name_is(operation->binding, operation->binding_length, "mapObject") ||
               name_is(operation->binding, operation->binding_length, "mapPayload")) {
        static constexpr char json[] = "{\"value\":7}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapEnvelope")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapTree")) {
        static constexpr char json[] = "{\"value\":7,\"children\":[]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else return false;
    ++host->activity_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapFloat(value: any) -> float effect external;\n"
        "activity mapBool(value: any) -> bool effect external;\n"
        "activity mapString(value: any) -> string effect external;\n"
        "activity mapNull(value: any) -> null effect external;\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "activity consumeFloatValuesWith(values: [float]) effect external;\n"
        "activity consumeBoolValuesWith(values: [bool]) effect external;\n"
        "activity consumeStringValuesWith(values: [string]) effect external;\n"
        "activity consumeNullValuesWith(values: [null]) effect external;\n"
        "activity consumeObjectValuesWith(values: [object]) effect external;\n"
        "activity consumePayloadValuesWith(values: [Payload]) effect external;\n"
        "activity consumeEnvelopeValuesWith(values: [Envelope<Order>]) effect external;\n"
        "activity consumeTreeValuesWith(values: [Tree<int>]) effect external;\n"
        "func release() {\n"
        "  map item in records as floatValues:\n    mapFloat(item);\n"
        "  consumeFloatValuesWith() with (floatValues);\n"
        "  map item in records as boolValues:\n    mapBool(item);\n"
        "  consumeBoolValuesWith() with (boolValues);\n"
        "  map item in records as stringValues:\n    mapString(item);\n"
        "  consumeStringValuesWith() with (stringValues);\n"
        "  map item in records as nullValues:\n    mapNull(item);\n"
        "  consumeNullValuesWith() with (nullValues);\n"
        "  map item in records as objectValues:\n    mapObject(item);\n"
        "  consumeObjectValuesWith() with (objectValues);\n"
        "  map item in records as payloadValues:\n    mapPayload(item);\n"
        "  consumePayloadValuesWith() with (payloadValues);\n"
        "  map item in records as envelopeValues:\n    mapEnvelope(item);\n"
        "  consumeEnvelopeValuesWith() with (envelopeValues);\n"
        "  map item in records as treeValues:\n    mapTree(item);\n"
        "  consumeTreeValuesWith() with (treeValues);\n}\n";
    Arena* arena = arena_create(256 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultWithActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-result-with-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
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
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 32);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
