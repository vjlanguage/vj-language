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

bool enumerate_records(void* context, const VjWorkflowOperationSpec* operation,
                       uint64_t* count) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || operation == nullptr || count == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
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
    if (host == nullptr || value == nullptr || type == nullptr ||
        !name_is(name, name_length, "position") || type_length != 3 ||
        std::memcmp(type, "int", type_length) != 0) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 1;
    ++host->resolved_count;
    return true;
}

bool execute_activity(void* context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    if (name_is(operation->binding, operation->binding_length, "mapEnvelopeProjection")) {
        static constexpr char json[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapTreeProjection")) {
        static constexpr char json[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else {
        return false;
    }
    ++host->activity_count;
    return true;
}

bool is_scalar_seven(const VjWorkflowArgumentSpec* value) {
    return value != nullptr &&
           ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
            (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
             value->string_length == 1 && value->string_value[0] == '7'));
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr ||
        (!name_is(name, length, "reducedEnvelopeDynamicId") &&
         !name_is(name, length, "reducedTreeDynamicValue"))) return false;
    const bool tree = name_is(name, length, "reducedTreeDynamicValue");
    static constexpr char tree_json[] = "{\"value\":7,\"children\":[]}";
    const bool valid = tree
        ? (value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == sizeof(tree_json) - 1 &&
           std::memcmp(value->string_value, tree_json, sizeof(tree_json) - 1) == 0)
        : is_scalar_seven(value);
    if (!valid) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    const bool valid_name = name_is(name, length, "publishedReducedEnvelopeDynamicId") ||
                            name_is(name, length, "publishedReducedTreeDynamicValue");
    if (host == nullptr || !valid_name) return false;
    const bool tree = name_is(name, length, "publishedReducedTreeDynamicValue");
    static constexpr char tree_json[] = "{\"value\":7,\"children\":[]}";
    if (tree && (value == nullptr || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
                 value->string_value == nullptr || value->string_length != sizeof(tree_json) - 1 ||
                 std::memcmp(value->string_value, tree_json, sizeof(tree_json) - 1) != 0)) return false;
    if (!tree && !is_scalar_seven(value)) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    const bool valid_name = name_is(name, length, "packagedReducedEnvelopeDynamicId") ||
                            name_is(name, length, "packagedReducedTreeDynamicValue");
    if (host == nullptr || !valid_name) return false;
    const bool tree = name_is(name, length, "packagedReducedTreeDynamicValue");
    static constexpr char tree_json[] = "{\"value\":7,\"children\":[]}";
    if (tree && (value == nullptr || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
                 value->string_value == nullptr || value->string_length != sizeof(tree_json) - 1 ||
                 std::memcmp(value->string_value, tree_json, sizeof(tree_json) - 1) != 0)) return false;
    if (!tree && !is_scalar_seven(value)) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapEnvelopeProjection(value: any) -> Envelope<Order> effect external;\n"
        "activity reduceEnvelopeProjection(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mapTreeProjection(value: any) -> Tree<int> effect external;\n"
        "activity reduceTreeProjection(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "func release() {\n"
        "  input position: int;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelopeProjection(item);\n"
        "  reduce envelopeValues with reduceEnvelopeProjection as totalEnvelope\n"
        "  output reducedEnvelopeDynamicId from totalEnvelope.history[position].id;\n"
        "  publish totalEnvelope.history[position].id as publishedReducedEnvelopeDynamicId;\n"
        "  artifact packagedReducedEnvelopeDynamicId from totalEnvelope.history[position].id;\n"
        "  map item in records as treeValues:\n"
        "    mapTreeProjection(item);\n"
        "  reduce treeValues with reduceTreeProjection as totalTree\n"
        "  output reducedTreeDynamicValue from totalTree.children[position];\n"
        "  publish totalTree.children[position] as publishedReducedTreeDynamicValue;\n"
        "  artifact packagedReducedTreeDynamicValue from totalTree.children[position];\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowReduceResultDynamicProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-reduce-result-dynamic-projection");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t dynamic_projection_count = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        for (size_t argument_index = 0; argument_index < operation.argument_count; ++argument_index) {
            if (operation.arguments[argument_index].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
                ++dynamic_projection_count;
            }
        }
    }
    assert(dynamic_projection_count == 6);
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
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.resolved_count == 6 && host.activity_count == 6 && host.output_count == 2 &&
           host.publish_count == 2 && host.artifact_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
