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
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host { size_t output_count = 0; };

bool resolve_input(void*, const char* name, size_t name_length, const char* type_name,
                  size_t type_length, VjWorkflowArgumentSpec* out_value) {
    constexpr char group_name[] = "group";
    constexpr char field_name[] = "field";
    constexpr char expected_type[] = "string";
    if (name == nullptr || type_name == nullptr || out_value == nullptr ||
        type_length != sizeof(expected_type) - 1 ||
        std::memcmp(type_name, expected_type, sizeof(expected_type) - 1) != 0) return false;
    const char* value = nullptr;
    size_t value_length = 0;
    if (name_length == sizeof(group_name) - 1 &&
        std::memcmp(name, group_name, sizeof(group_name) - 1) == 0) {
        value = "group";
        value_length = 5;
    } else if (name_length == sizeof(field_name) - 1 &&
               std::memcmp(name, field_name, sizeof(field_name) - 1) == 0) {
        value = "target";
        value_length = 6;
    } else {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
    out_value->string_value = value;
    out_value->string_length = value_length;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    constexpr char expected_name[] = "result";
    constexpr char expected_value[] =
        "{\"group\":{\"target\":{\"count\":0}},\"other\":20}";
    if (host == nullptr || name == nullptr || value == nullptr ||
        name_length != sizeof(expected_name) - 1 ||
        std::memcmp(name, expected_name, sizeof(expected_name) - 1) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr ||
        value->string_length != sizeof(expected_value) - 1 ||
        std::memcmp(value->string_value, expected_value, sizeof(expected_value) - 1) != 0) return false;
    ++host->output_count;
    return true;
}

void assert_immutable_assignment_rejected() {
    constexpr char source[] =
        "func makeObject() -> object { return {group: {target: {count: 10}}, other: 20}; }\n"
        "func release() { input group: string; input field: string; let values = makeObject(); "
        "values[group][field].count = 7; output invalid from values; }\n";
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
} // namespace

int main() {
    assert_immutable_assignment_rejected();
    constexpr char source[] =
        "func makeObject() -> object { return {group: {target: {count: 10}}, other: 20}; }\n"
        "func release() { input group: string; input field: string; let mut values = makeObject(); "
        "values[group][field].count = 7; values[group][field].count += 2; "
        "values[group][field].count -= 1; values[group][field].count *= 3; "
        "values[group][field].count /= 3; values[group][field].count %= 4; "
        "output result from values; }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-mutable-double-dynamic-object-key");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 42);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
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
