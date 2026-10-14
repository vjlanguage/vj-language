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
    LLStarParser* parser = llstar_parser_create(source, arena); assert(parser);
    auto* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program && !llstar_has_errors(parser)); llstar_parser_destroy(parser); return program;
}
struct Host { uint64_t inputs = 0; uint64_t activities = 0; };
bool resolve_input(void* raw, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* out) {
    auto* host = static_cast<Host*>(raw);
    const char* json = "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    if (!host || !name || !type || !out || name_length != 8 || std::memcmp(name, "customer", 8) ||
        type_length != 8 || std::memcmp(type, "Customer", 8)) return false;
    *out = VjWorkflowArgumentSpec{}; out->kind = VJ_WORKFLOW_ARGUMENT_JSON;
    out->string_value = json; out->string_length = std::strlen(json); ++host->inputs; return true;
}
bool execute_activity(void* raw, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity, const VjWorkflowArgumentSpec* args,
                      size_t count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw);
    const char* json = "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},\"tags\":[\"priority\",\"retail\"]}";
    if (!host || !operation || !activity || !args || result || count != 1 ||
        operation->binding_length != 7 || std::memcmp(operation->binding, "consume", 7) ||
        !activity->host_bound || activity->parameter_count != 1 ||
        activity->parameter_type_name_lengths[0] != 8 ||
        std::memcmp(activity->parameter_type_names[0], "Customer", 8) ||
        args[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || args[0].string_length != std::strlen(json) ||
        std::memcmp(args[0].string_value, json, args[0].string_length)) return false;
    ++host->activities; return true;
}
}

int main() {
    const char* source = "struct Address { city: string, }\nstruct Customer { id: int, active: bool, address: Address, tags: [string], }\nactivity consume(value: Customer) effect external;\nfunc release() { input customer: Customer; consume() with customer; }\n";
    Arena* arena = arena_create(64 * 1024); assert(arena); auto* program = parse(arena, source);
    auto* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types && type_context_init(types, arena)); auto* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer && semantic_register_builtins(analyzer) && semantic_analyze(analyzer, program) && !analyzer->has_errors);
    auto* builder = ir_builder_create("workflow-vm-named-schema-input-with-activity"); assert(builder);
    ir_builder_set_excluded_function(builder, "release", 7); assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    auto* bytecode = bc_emit_module(ir_builder_get_module(builder)); assert(bytecode); VjWorkflowCompileResult compile_result{};
    auto* workflow = vj_workflow_compile_program(program, "release", 7, &compile_result); assert(workflow && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    auto* vm = vj_vm_create(); assert(vm && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK); Host host; VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host; callbacks.resolve_input = resolve_input; callbacks.execute_activity = execute_activity;
    auto* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks); assert(instance); auto result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.inputs == 1 && host.activities == 1);
    vj_workflow_vm_instance_destroy(instance); vj_vm_destroy(vm); vj_workflow_ir_destroy(workflow); bc_module_destroy(bytecode);
    ir_builder_destroy(builder); semantic_analyzer_destroy(analyzer); arena_destroy(arena); return 0;
}
