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
#include <string>
#include <vector>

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
    std::vector<std::string> calls;
};

bool name_is(const VjWorkflowOperationSpec* operation, const char* expected) {
    return operation != nullptr && expected != nullptr && operation->binding != nullptr &&
           operation->binding_length == std::strlen(expected) &&
           std::memcmp(operation->binding, expected, operation->binding_length) == 0;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    if (operation == nullptr || count == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_MAP ||
        !name_is(operation, "records")) return false;
    *count = 3;
    return true;
}

bool resolve_item(void*, const VjWorkflowOperationSpec* operation, uint64_t index,
                 VjWorkflowArgumentSpec* value) {
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK ||
        index >= 3) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = static_cast<int64_t>(index + 1);
    return true;
}

bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    const int64_t item = arguments[0].integer_value;
    if (name_is(operation, "apply")) {
        host->calls.emplace_back("apply:" + std::to_string(item - 1));
        if (item == 3 || result == nullptr) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = item + 9;
        return true;
    }
    if (name_is(operation, "undo")) {
        if (result != nullptr) return false;
        host->calls.emplace_back("undo:" + std::to_string(item - 1));
        return true;
    }
    return false;
}

}  // namespace

int main() {
    const char* source =
        "activity apply(value: any) -> int effect external;\n"
        "activity undo(value: any) effect external;\n"
        "func release() {\n"
        "  map item in records as normalized limit 1:\n"
        "    apply(item)\n"
        "    compensate:\n"
        "      undo(item)\n"
        "}\n";
    Arena* arena = arena_create(96 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapCompensation.vj";
    if (!semantic_analyze(analyzer, program) || analyzer->has_errors) {
        semantic_print_errors(analyzer);
        assert(false);
    }
    IRBuilder* builder = ir_builder_create("workflow-vm-map-compensation");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", 7, &compile);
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
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<std::string>{"apply:0", "apply:1", "apply:2", "undo:1", "undo:0"}));
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
