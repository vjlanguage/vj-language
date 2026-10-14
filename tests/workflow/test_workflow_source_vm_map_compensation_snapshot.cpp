#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_runtime_view.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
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
    std::mutex mutex;
    std::condition_variable condition;
    bool started = false;
    bool release = false;
    bool restored = false;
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
    if (operation == nullptr || value == nullptr || operation->kind != VJ_WORKFLOW_OPERATION_TASK || index >= 3) return false;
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
        {
            std::lock_guard<std::mutex> lock(host->mutex);
            host->calls.emplace_back("apply:" + std::to_string(item));
            if (!host->restored && item == 1) {
                host->started = true;
                host->condition.notify_all();
            }
        }
        if (!host->restored && item == 1) {
            std::unique_lock<std::mutex> lock(host->mutex);
            host->condition.wait(lock, [host]() { return host->release; });
        }
        if (item == 3 || result == nullptr) return false;
        *result = VjWorkflowArgumentSpec{};
        result->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        result->integer_value = item + 9;
        return true;
    }
    if (name_is(operation, "undo")) {
        if (result != nullptr) return false;
        std::lock_guard<std::mutex> lock(host->mutex);
        host->calls.emplace_back("undo:" + std::to_string(item));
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
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-compensation-snapshot");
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
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    VjWorkflowVmExecutionResult first_result{};
    std::thread runner([&]() { first_result = vj_workflow_vm_instance_start(instance); });
    {
        std::unique_lock<std::mutex> lock(host.mutex);
        host.condition.wait(lock, [&host]() { return host.started; });
    }
    assert(vj_workflow_vm_instance_request_map_checkpoint(instance));
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        host.release = true;
    }
    host.condition.notify_all();
    runner.join();
    assert(first_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    vj::WorkflowMapReduceSnapshotGuard snapshot(
        vj_workflow_vm_instance_snapshot_map_reduce(instance));
    assert(snapshot);
    vj::WorkflowMapReduceSnapshotGuard moved_snapshot(std::move(snapshot));
    assert(!snapshot && moved_snapshot);
    const size_t size = vj_workflow_map_reduce_snapshot_serialized_size(moved_snapshot.raw());
    assert(size > 0);
    std::vector<uint8_t> bytes(size);
    assert(!vj_workflow_map_reduce_snapshot_serialize(
        moved_snapshot.raw(), bytes.data(), bytes.size() - 1));
    assert(vj_workflow_map_reduce_snapshot_serialize(
        moved_snapshot.raw(), bytes.data(), bytes.size()));
    vj::WorkflowMapReduceSnapshotGuard decoded(
        vj_workflow_map_reduce_snapshot_deserialize(bytes.data(), bytes.size()));
    assert(decoded);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    host.restored = true;
    vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    VjWorkflowVmInstance* restored = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(restored != nullptr &&
           vj_workflow_vm_instance_restore_map_reduce(restored, decoded.raw()));
    const VjWorkflowVmExecutionResult restored_result =
        vj_workflow_vm_instance_start(restored);
    assert(restored_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert((host.calls == std::vector<std::string>{"apply:1", "apply:2", "apply:3", "undo:2", "undo:1"}));
    vj_workflow_vm_instance_destroy(restored);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
