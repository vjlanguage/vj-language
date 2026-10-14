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
    size_t map_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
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

bool is_map(const VjWorkflowOperationSpec* operation) {
    return name_is(operation->binding, operation->binding_length, "mapNullableInt") ||
           name_is(operation->binding, operation->binding_length, "mapNullableObject") ||
           name_is(operation->binding, operation->binding_length, "mapNullableArray") ||
           name_is(operation->binding, operation->binding_length, "mapNullableTree");
}

bool is_null(const VjWorkflowArgumentSpec* value) {
    return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_NULL;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    if (is_map(operation)) {
        if (result == nullptr) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_NULL;
        ++host->map_count;
        return true;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !is_null(value) ||
        (!name_is(name, length, "nullableIntOutput") &&
         !name_is(name, length, "nullableObjectOutput") &&
         !name_is(name, length, "nullableArrayOutput") &&
         !name_is(name, length, "nullableTreeOutput"))) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !is_null(value) ||
        (!name_is(name, length, "publishedNullableInt") &&
         !name_is(name, length, "publishedNullableObject") &&
         !name_is(name, length, "publishedNullableArray") &&
         !name_is(name, length, "publishedNullableTree"))) return false;
    ++host->publish_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapNullableInt(value: any) -> int? effect external;\n"
        "activity reduceNullableInt(left: int?, right: int?) -> int? effect local { return left; }\n"
        "activity mapNullableObject(value: any) -> object? effect external;\n"
        "activity reduceNullableObject(left: object?, right: object?) -> object? effect local { return left; }\n"
        "activity mapNullableArray(value: any) -> [int?]? effect external;\n"
        "activity reduceNullableArray(left: [int?]?, right: [int?]?) -> [int?]? effect local { return left; }\n"
        "activity mapNullableTree(value: any) -> Tree<int>? effect external;\n"
        "activity reduceNullableTree(left: Tree<int>?, right: Tree<int>?) -> Tree<int>? effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as nullableIntValues:\n"
        "    mapNullableInt(item);\n"
        "  reduce nullableIntValues with reduceNullableInt as totalNullableInt\n"
        "  output nullableIntOutput from totalNullableInt;\n"
        "  publish totalNullableInt as publishedNullableInt;\n"
        "  map item in records as nullableObjectValues:\n"
        "    mapNullableObject(item);\n"
        "  reduce nullableObjectValues with reduceNullableObject as totalNullableObject\n"
        "  output nullableObjectOutput from totalNullableObject;\n"
        "  publish totalNullableObject as publishedNullableObject;\n"
        "  map item in records as nullableArrayValues:\n"
        "    mapNullableArray(item);\n"
        "  reduce nullableArrayValues with reduceNullableArray as totalNullableArray\n"
        "  output nullableArrayOutput from totalNullableArray;\n"
        "  publish totalNullableArray as publishedNullableArray;\n"
        "  map item in records as nullableTreeValues:\n"
        "    mapNullableTree(item);\n"
        "  reduce nullableTreeValues with reduceNullableTree as totalNullableTree\n"
        "  output nullableTreeOutput from totalNullableTree;\n"
        "  publish totalNullableTree as publishedNullableTree;\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowNullableReduceResultSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-nullable-reduce-result-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_records;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.map_count == 12 &&
           host.output_count == 4 && host.publish_count == 4);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
