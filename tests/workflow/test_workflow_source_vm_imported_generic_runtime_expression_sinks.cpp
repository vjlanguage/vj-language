#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include "../parser/llstar_test_helpers.h"

#include <cassert>
#include <cstring>

namespace {

ASTProgram* parse(Arena* arena, const char* source) {
    auto* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool matches(const char* name, size_t length, const char* expected_name,
             const VjWorkflowArgumentSpec* value,
             VjWorkflowArgumentKind expected_kind, const char* expected_string) {
    return name != nullptr && expected_name != nullptr && value != nullptr &&
           length == std::strlen(expected_name) &&
           std::memcmp(name, expected_name, length) == 0 &&
           value->kind == expected_kind && value->string_value != nullptr &&
           value->string_length == std::strlen(expected_string) &&
           std::memcmp(value->string_value, expected_string, value->string_length) == 0;
}

bool emit_output(void* context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr) return false;
    const bool valid = matches(name, length, "textResult", value,
                               VJ_WORKFLOW_ARGUMENT_STRING, "hello") ||
                       (name != nullptr && length == 6 &&
                        std::memcmp(name, "result", 6) == 0 && value != nullptr &&
                        value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                        value->integer_value == 7);
    if (!valid) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || name == nullptr || value == nullptr || length != 14 ||
        std::memcmp(name, "floatPublished", 14) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT || value->float_value != 2.5) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(context);
    if (host == nullptr || name == nullptr || value == nullptr || length != 12 ||
        std::memcmp(name, "boolPackaged", 12) != 0 ||
        value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) {
        return false;
    }
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "import { identity } from \"./importedGenericRuntimeSinkHelper\"\n"
        "func release() {\n"
        "  output result from identity<int>(7);\n"
        "  publish identity<float>(2.5) as floatPublished;\n"
        "  artifact boolPackaged from identity<bool>(true);\n"
        "  output textResult from identity<string>(\"hello\");\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    auto* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowImportedGenericRuntimeExpressionSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);

    auto* builder = ir_builder_create("workflow-vm-imported-generic-runtime-expression-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);

    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile{};
    auto* workflow = vj_workflow_compile_program_with_context(
        program, "release", 7, &context, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);

    auto* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID &&
           host.output_count == 2 && host.publish_count == 1 && host.artifact_count == 1);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
