#include "../parser/llstar_test_helpers.h"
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
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host { size_t output_count = 0; };

bool execute_activity(void*, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec*, size_t,
                      VjWorkflowArgumentSpec* out_result) {
    if (operation == nullptr || out_result == nullptr || operation->binding == nullptr) return false;
    const bool recognized = (operation->binding_length == 8 &&
                             std::memcmp(operation->binding, "approved", 8) == 0) ||
                            (operation->binding_length == 8 &&
                             std::memcmp(operation->binding, "fallback", 8) == 0);
    if (!recognized) return false;
    static constexpr char value[] = "{\"count\":0}";
    *out_result = VjWorkflowArgumentSpec{};
    out_result->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out_result->string_value = value;
    out_result->string_length = sizeof(value) - 1;
    return true;
}

bool emit_output(void* context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    constexpr char expected_name[] = "result";
    constexpr char branch_name[] = "branchResult";
    constexpr char expected_value[] = "{\"count\":0}";
    const bool is_result = name != nullptr && name_length == sizeof(expected_name) - 1 &&
        std::memcmp(name, expected_name, sizeof(expected_name) - 1) == 0;
    const bool is_branch = name != nullptr && name_length == sizeof(branch_name) - 1 &&
        std::memcmp(name, branch_name, sizeof(branch_name) - 1) == 0;
    if (host == nullptr || name == nullptr || value == nullptr || (!is_result && !is_branch) ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != sizeof(expected_value) - 1 ||
        std::memcmp(value->string_value, expected_value, sizeof(expected_value) - 1) != 0) return false;
    if (is_result) ++host->output_count;
    return true;
}
} // namespace

static void assert_parallel_mutation_rejected() {
    constexpr char source[] =
        "func makeObject() -> object { return {count: 10}; }\n"
        "activity touch() effect local { println(\"touch\"); }\n"
        "func release() { let mut values = makeObject();\n"
        "  parallel:\n"
        "    values.count = 7;\n"
        "    touch;\n"
        "}\n";
    Arena* arena = arena_create(32 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    const bool analyzed = semantic_analyze(analyzer, program);
    assert(!analyzed || analyzer->has_errors);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

int main() {
    assert_parallel_mutation_rejected();
    constexpr char source[] =
        "func makeObject() -> object { return {count: 10}; }\n"
        "func isApproved() -> bool { return true; }\n"
        "activity approved() -> object effect external;\n"
        "activity fallback() -> object effect external;\n"
        "func release() {\n"
        "  let mut values = makeObject();\n"
        "  choose as selected:\n"
        "    when isApproved():\n"
        "      values.count = 7;\n"
        "      values.count += 1;\n"
        "      values.count -= 2;\n"
        "      values.count *= 3;\n"
        "      values.count /= 2;\n"
        "      values.count %= 3;\n"
        "      approved();\n"
        "    else:\n"
        "      values.count = 99;\n"
        "      fallback();\n"
        "  output result from selected;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-choose-mutable-object-member");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 1);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
