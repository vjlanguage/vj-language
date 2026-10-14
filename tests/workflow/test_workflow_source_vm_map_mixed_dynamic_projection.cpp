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
    size_t resolved_count = 0;
    size_t activity_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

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

bool resolve_input(void* context, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || value == nullptr || type == nullptr || type_length != 3 ||
        std::memcmp(type, "int", type_length) != 0) return false;
    int64_t selected = 0;
    if (name_is(name, name_length, "position")) selected = 1;
    else if (name_is(name, name_length, "historyPosition") ||
             name_is(name, name_length, "childPosition")) selected = 0;
    else return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = selected;
    ++host->resolved_count;
    return true;
}

bool execute_activity(void* context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    if (name_is(operation->binding, operation->binding_length,
                "mapEnvelopeMixedDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length,
                       "mapTreeMixedDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else return false;
    ++host->activity_count;
    return true;
}

bool is_seven(const VjWorkflowArgumentSpec* value) {
    return value != nullptr &&
           ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
            (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
             value->string_length == 1 && value->string_value[0] == '7'));
}

bool is_tree(const VjWorkflowArgumentSpec* value) {
    static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
           std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
}

bool sink(void* context, const char* name, size_t length, const VjWorkflowArgumentSpec* value,
          const char* envelope_name, const char* tree_name, size_t* count) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || count == nullptr ||
        (!name_is(name, length, envelope_name) && !name_is(name, length, tree_name))) return false;
    if (name_is(name, length, envelope_name) ? !is_seven(value) : !is_tree(value)) return false;
    ++*count;
    return true;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "mappedEnvelopeMixedId", "mappedTreeMixedChild",
                &static_cast<Host*>(context)->output_count);
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "publishedMappedEnvelopeMixedId",
                "publishedMappedTreeMixedChild", &static_cast<Host*>(context)->publish_count);
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    return sink(context, name, length, value, "packagedMappedEnvelopeMixedId",
                "packagedMappedTreeMixedChild", &static_cast<Host*>(context)->artifact_count);
}

}  // namespace

int main() {
    const char* source =
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapEnvelopeMixedDynamicProjection(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTreeMixedDynamicProjection(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  input position: int;\n"
        "  input historyPosition: int;\n"
        "  input childPosition: int;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelopeMixedDynamicProjection(item);\n"
        "  output mappedEnvelopeMixedId from envelopeValues[position].history[historyPosition].id;\n"
        "  publish envelopeValues[position].history[historyPosition].id as publishedMappedEnvelopeMixedId;\n"
        "  artifact packagedMappedEnvelopeMixedId from envelopeValues[position].history[historyPosition].id;\n"
        "  map item in records as treeValues:\n"
        "    mapTreeMixedDynamicProjection(item);\n"
        "  output mappedTreeMixedChild from treeValues[position].children[childPosition];\n"
        "  publish treeValues[position].children[childPosition] as publishedMappedTreeMixedChild;\n"
        "  artifact packagedMappedTreeMixedChild from treeValues[position].children[childPosition];\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultMixedDynamicProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-result-mixed-dynamic-projection");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    size_t projected_arguments = 0;
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT ||
            operation.kind == VJ_WORKFLOW_OPERATION_PUBLISH ||
            operation.kind == VJ_WORKFLOW_OPERATION_ARTIFACT) {
            assert(operation.argument_count == 1 &&
                   operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
                   operation.arguments[0].dynamic_result_selector_count == 2);
            ++projected_arguments;
        }
    }
    assert(projected_arguments == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.resolved_count == 12 &&
           host.activity_count == 6 && host.output_count == 2 && host.publish_count == 2 &&
           host.artifact_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
