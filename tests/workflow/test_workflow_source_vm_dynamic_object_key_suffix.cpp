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
#include <cstdio>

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
    size_t output_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value =
            "{\"customer\":{\"value\":41},\"envelope\":{\"customer\":{\"value\":42}},\"items\":[{\"value\":43}]}";
        out_value->string_length = std::strlen(out_value->string_value);
    } else if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
    } else if (name_length == 14 && std::memcmp(name, "containerField", 14) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "items";
        out_value->string_length = 5;
    } else if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) {
        return false;
    }
    const char* expected_name = nullptr;
    const char* expected_value = nullptr;
    if (name_length == 8 && std::memcmp(name, "selected", 8) == 0) {
        expected_name = "selected";
        expected_value = "41";
    } else if (name_length == 14 && std::memcmp(name, "selectedNested", 14) == 0) {
        expected_name = "selectedNested";
        expected_value = "42";
    } else if (name_length == 20 && std::memcmp(name, "selectedKeyThenIndex", 20) == 0) {
        expected_name = "selectedKeyThenIndex";
        expected_value = "43";
    } else {
        return false;
    }
    assert(name_length == std::strlen(expected_name));
    assert(value->string_length == std::strlen(expected_value));
    assert(std::memcmp(value->string_value, expected_value, value->string_length) == 0);
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "func release() {\n"
        "  input payload: object;\n"
        "  input field: string;\n"
        "  input containerField: string;\n"
        "  input position: int;\n"
        "  output selected from payload[field].value;\n"
        "  output selectedNested from payload.envelope[field].value;\n"
        "  output selectedKeyThenIndex from payload[containerField][position].value;\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer) &&
           semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-object-key-suffix");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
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
    callbacks.resolve_input = resolve_input;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 7 &&
           host.output_count == 3);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
