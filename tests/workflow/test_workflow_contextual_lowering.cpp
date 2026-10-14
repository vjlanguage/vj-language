#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/ast.hpp"

using enum ASTWorkflowControlKind;
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow.hpp"
#include "vj/workflow_runtime.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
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

void expect_parse_error(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    (void)llstar_parse_program(parser);
    assert(llstar_has_errors(parser));
    llstar_parser_destroy(parser);
}

void analyze(Arena* arena, ASTProgram* program) {
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    semantic_analyzer_destroy(analyzer);
}

void expect_operation(const VjWorkflowIr* workflow, size_t index,
                      VjWorkflowOperationKind kind, uint64_t numeric_value,
                      const char* binding = nullptr) {
    const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, 1, index);
    VjWorkflowOperationSpec operation{};
    assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
    assert(operation.kind == kind && operation.numeric_value == numeric_value);
    const size_t binding_length = binding == nullptr ? 0 : std::strlen(binding);
    assert(operation.binding_length == binding_length);
    if (binding != nullptr) {
        assert(operation.binding != nullptr &&
               std::memcmp(operation.binding, binding, binding_length) == 0);
    } else {
        assert(operation.binding == nullptr);
    }
    assert(operation.argument_count == 0);
    assert(vj_workflow_ir_operation_child_count(workflow, id) == 0);
}

struct RuntimeHost {
    std::vector<VjWorkflowOperationKind> registrations;
    std::vector<uint64_t> suspension_ids;
};

bool register_contextual_timer(void* raw_context, const VjWorkflowOperationSpec* operation,
                               const VjWorkflowExecutionContext*, uint64_t suspension_id) {
    RuntimeHost* host = static_cast<RuntimeHost*>(raw_context);
    assert(host != nullptr && operation != nullptr);
    host->registrations.push_back(operation->kind);
    host->suspension_ids.push_back(suspension_id);
    return true;
}

bool register_contextual_event(void* raw_context, const VjWorkflowOperationSpec* operation,
                               const VjWorkflowExecutionContext*, uint64_t suspension_id) {
    return register_contextual_timer(raw_context, operation, nullptr, suspension_id);
}

} // namespace

int main() {
    Arena* arena = arena_create(16 * 1024);
    assert(arena != nullptr);

    ASTProgram* program = parse(arena,
        "func release() {\n"
        "  delay 250ms\n"
        "  timer 5s\n"
        "  awaitEvent \"order.approved\" timeout 3s\n"
        "}\n");
    ASTFuncDecl& function = program->declarations[0]->as.func;
    assert(function.body != nullptr && function.body->as.block.count == 3);
    assert(function.body->as.block.statements[0]->as.block.workflow_control ==
           AST_WORKFLOW_CONTROL_DELAY);
    assert(function.body->as.block.statements[1]->as.block.workflow_control ==
           AST_WORKFLOW_CONTROL_TIMER);
    assert(function.body->as.block.statements[2]->as.block.workflow_control ==
           AST_WORKFLOW_CONTROL_AWAIT_EVENT);
    assert(function.body->as.block.statements[0]->as.block.workflow_duration_ms == 250);
    assert(function.body->as.block.statements[1]->as.block.workflow_duration_ms == 5000);
    assert(function.body->as.block.statements[2]->as.block.workflow_timeout_ms == 3000);

    analyze(arena, program);
    VjWorkflowCompileResult result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &result);
    if (workflow == nullptr) {
        std::fprintf(stderr, "contextual lowering failed: error=%d ir=%d statement=%zu\n",
                     static_cast<int>(result.error), static_cast<int>(result.ir_error),
                     result.statement_index);
    }
    assert(workflow != nullptr && result.error == VJ_WORKFLOW_COMPILE_OK);
    assert(vj_workflow_ir_block_operation_count(workflow, 1) == 3);
    expect_operation(workflow, 0, VJ_WORKFLOW_OPERATION_DELAY, 250);
    expect_operation(workflow, 1, VJ_WORKFLOW_OPERATION_TIMER, 5000);
    expect_operation(workflow, 2, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, 3000,
                     "order.approved");

    RuntimeHost host;
    VjWorkflowRuntimeCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.register_timer = register_contextual_timer;
    callbacks.register_event_with_suspension = register_contextual_event;
    VjWorkflowRuntime* runtime = vj_workflow_runtime_create(workflow, &callbacks);
    assert(runtime != nullptr);
    assert(vj_workflow_runtime_run(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 1 &&
           host.registrations[0] == VJ_WORKFLOW_OPERATION_DELAY && host.suspension_ids[0] == 1);
    assert(vj_workflow_runtime_resume_suspension(runtime, 1));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 2 &&
           host.registrations[1] == VJ_WORKFLOW_OPERATION_TIMER && host.suspension_ids[1] == 2);
    assert(vj_workflow_runtime_resume_suspension(runtime, 2));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(host.registrations.size() == 3 &&
           host.registrations[2] == VJ_WORKFLOW_OPERATION_AWAIT_EVENT && host.suspension_ids[2] == 3);
    assert(vj_workflow_runtime_resume_suspension(runtime, 3));
    assert(vj_workflow_runtime_status(runtime) == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_runtime_destroy(runtime);
    vj_workflow_ir_destroy(workflow);

    expect_parse_error(arena, "func release() { delay 0ms }\n");
    expect_parse_error(arena, "func release() { timer 1m }\n");

    ASTProgram* dynamic_event = parse(arena,
        "func eventName() { return \"x\" }\n"
        "func release() { awaitEvent eventName() timeout 1s }\n");
    analyze(arena, dynamic_event);
    VjWorkflowCompileResult dynamic_result{};
    VjWorkflowIr* dynamic_workflow = vj_workflow_compile_program(
        dynamic_event, "release", 7, &dynamic_result);
    assert(dynamic_workflow == nullptr);
    assert(dynamic_result.error == VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION);

    arena_destroy(arena);
    return 0;
}
