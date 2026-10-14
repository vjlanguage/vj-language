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

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (name_length == 11 && std::memcmp(name, "countResult", 11) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
    } else if (name_length == 11 && std::memcmp(name, "labelResult", 11) == 0) {
        const bool is_string = value->kind == VJ_WORKFLOW_ARGUMENT_STRING &&
            value->string_value != nullptr && value->string_length == 5 &&
            std::memcmp(value->string_value, "ready", 5) == 0;
        const bool is_json = value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
            value->string_value != nullptr && value->string_length == 7 &&
            std::memcmp(value->string_value, "\"ready\"", 7) == 0;
        if (!is_string && !is_json) {
            return false;
        }
    } else {
        return false;
    }
    ++host->output_count;
    return true;
}
} // namespace

int main() {
    constexpr char source[] =
        "struct Inner { count: int, label: string }\n"
        "struct Outer { value: Inner }\n"
        "func makeObject() -> Outer { return Outer { value: Inner { count: 7, label: \"ready\" } }; }\n"
        "func release() { let {value: {count, label}} = makeObject(); "
        "output countResult from count; output labelResult from label; }\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-nested-struct-destructuring");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.output_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
