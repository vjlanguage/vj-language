/**
 * @file native_pipeline_test.cpp
 * @brief End-to-end native compilation pipeline regressions.
 */

// Each case runs in its own process and scopes generated files to its module root.
// NOLINTBEGIN(concurrency-mt-unsafe)
// NOLINTBEGIN(cert-env33-c)
// NOLINTBEGIN(readability-function-size)

#include <doctest/doctest.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

#include <unistd.h>
#include "vj/ir.hpp"
#include "vj/native_continuation_plan.hpp"
#include "vj/native_codegen.hpp"
#include "utils/vj_alloc.hpp"
#include "support/isolated_module_runner.hpp"

extern "C" int64_t jit_host_answer(void) {
    return 7;
}

static void* portable_bitcode_test_symbol_resolver(const char*, void*) {
    return reinterpret_cast<void*>(jit_host_answer);
}

namespace {

static void assert_program_builds_and_runs(const char* source_path, const char* output_name,
                                          const char* required_output = nullptr);
static void assert_program_source_and_vjp_match(const char* source_path,
                                                const char* output_name,
                                                const char* required_output);

bool make_module_temp_dir(char* out, size_t out_size) {
    std::string const pattern = vj::test::module_temp_pattern("vj_native_pipeline_XXXXXX");
    if (pattern.size() + 1 > out_size) return false;
    std::memcpy(out, pattern.c_str(), pattern.size() + 1);
    return mkdtemp(out) != nullptr;
}

void cleanup_path(const char* path) {
    if (!path) {
        return;
    }
    unlink(path);
}

bool write_text_file(const char* path, const char* content) {
    FILE* file = std::fopen(path, "wb");
    if (!file) {
        return false;
    }
    size_t const length = std::strlen(content);
    bool const ok = std::fwrite(content, 1, length, file) == length;
    if (std::fclose(file) != 0) {
        return false;
    }
    return ok;
}

void build_path(char* out, size_t out_size, const char* dir, const char* name) {
    snprintf(out, out_size, "%s/%s", dir, name);
}

char* read_command_output_with_status(const char* command, size_t* out_len, int* exit_status) {
    char captured_command[4096];
    int const command_length = std::snprintf(captured_command, sizeof(captured_command),
                                             "%s 2>&1", command);
    if (command_length < 0 || static_cast<size_t>(command_length) >= sizeof(captured_command)) {
        return nullptr;
    }
    FILE* pipe = popen(captured_command, "r"); // NOLINT(misc-include-cleaner): popen is the POSIX extension exposed alongside stdio on this target.
    if (!pipe) {
        return nullptr;
    }

    size_t capacity = 256;
    size_t length = 0;
    char* buffer = static_cast<char*>(malloc(capacity));
    if (!buffer) {
        pclose(pipe); // NOLINT(misc-include-cleaner): pclose is the POSIX extension paired with popen().
        return nullptr;
    }

    while (true) {
        if (length == capacity) {
            capacity *= 2;
            char* grown = static_cast<char*>(realloc(buffer, capacity));
            if (!grown) {
                free(buffer);
                pclose(pipe);
                return nullptr;
            }
            buffer = grown;
        }

        size_t const n = fread(buffer + length, 1, capacity - length, pipe);
        length += n;

        if (n == 0) {
            break;
        }
    }

    int const rc = pclose(pipe);
    if (exit_status) {
        *exit_status = rc;
    }

    if (length > 0) {
        size_t write = 0;
        for (size_t read = 0; read < length; ++read) {
            if (buffer[read] == '\n' || buffer[read] == '\r') {
                continue;
            }
            buffer[write++] = buffer[read];
        }
        length = write;
    }

    if (length == capacity) {
        char* grown = static_cast<char*>(realloc(buffer, capacity + 1));
        if (!grown) {
            free(buffer);
            return nullptr;
        }
        buffer = grown;
    }
    buffer[length] = '\0';

    *out_len = length;
    return buffer;
}

char* read_command_output(const char* command, size_t* out_len) {
    int exit_status = 0;
    char* buffer = read_command_output_with_status(command, out_len, &exit_status);
    if (exit_status != 0) {
        if (buffer != nullptr && out_len != nullptr) {
            std::fprintf(stderr, "\n    command failed (%d): %.*s\n", exit_status,
                         static_cast<int>(*out_len), buffer);
        }
        free(buffer);
        return nullptr;
    }
    return buffer;
}

void compile_source_to_executable(const char* source, const char* output_path) {
    char source_path[1024];
    const char* last_slash = std::strrchr(output_path, '/');
    if (last_slash) {
        size_t const dir_len = static_cast<size_t>(last_slash - output_path);
        REQUIRE((dir_len + std::strlen("/source.vj") < sizeof(source_path)));
        std::memcpy(source_path, output_path, dir_len);
        std::memcpy(source_path + dir_len, "/source.vj", std::strlen("/source.vj") + 1);
    } else {
        std::snprintf(source_path, sizeof(source_path), "source.vj");
    }
    REQUIRE((write_text_file(source_path, source)));

    char command[2048];
    std::snprintf(command, sizeof(command),
                  "$VJ_VJ_BINARY build \"%s\" --emit executable -o \"%s\"",
                  source_path,
                  output_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    if (output && exit_status != 0) {
        std::printf("\n    compile error (%d): %.*s\n", exit_status, static_cast<int>(output_len), output);
    }

    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    free(output);
    cleanup_path(source_path);
}

void compile_program_to_executable_via_cli(const char* source_path, const char* output_path) {
    char command[2048];
    const bool repository_source = std::strncmp(source_path, "tests/", 6) == 0;
    std::snprintf(command, sizeof(command),
                  repository_source
                      ? "cd \"$VJ_GA_TEST_SOURCE_ROOT\" && \"$VJ_VJ_BINARY\" build \"%s\" --emit executable -o \"%s\""
                      : "\"$VJ_VJ_BINARY\" build \"%s\" --emit executable -o \"%s\"",
                  source_path,
                  output_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    if (output && exit_status != 0) {
        std::printf("\n    cli build failed (%d): %.*s\n", exit_status, static_cast<int>(output_len), output);
    }

    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    free(output);
}

void assert_program_rejected_at_checked_type_boundary(const char* source_path,
                                                      const char* output_name,
                                                      const char* diagnostic) {
    char directory[1024];
    REQUIRE((make_module_temp_dir(directory, sizeof(directory))));
    char output_path[1024];
    build_path(output_path, sizeof(output_path), directory, output_name);

    char command[2048];
    std::snprintf(command, sizeof(command),
                  "cd \"$VJ_GA_TEST_SOURCE_ROOT\" && \"$VJ_VJ_BINARY\" build \"%s\" --emit executable -o \"%s\"",
                  source_path,
                  output_path);
    size_t output_length = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_length, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) != (0));
    REQUIRE((std::string_view(output, output_length).find(diagnostic) != std::string_view::npos));
    free(output);
    cleanup_path(output_path);
    REQUIRE((rmdir(directory)) == (0));
}

TEST_CASE("native_pipeline_executes_in_process_jit_entry") {
    IRModule* module = ir_module_create("jit-contract");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* host_declaration = ir_function_create(module, "jitHostAnswer", function_type);
    REQUIRE((host_declaration != nullptr));
    host_declaration->is_external = true;
    IRFunction* function = ir_function_create(module, "jitEntry", function_type);
    REQUIRE((function != nullptr));
    IRBasicBlock* block = ir_block_create(function, "entry");
    REQUIRE((block != nullptr));

    IRValue* host_ref = ir_value_create_register(function_type, "jitHostAnswer");
    REQUIRE((host_ref != nullptr));
    host_ref->kind = IR_VALUE_FUNCTION;
    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    REQUIRE((call != nullptr));
    call->call.function = host_ref;
    call->call.arg_count = 0;
    call->call.args = nullptr;
    call->result = ir_value_create_register(i64, "hostResult");
    REQUIRE((call->result != nullptr));
    ir_block_append_inst(block, call);
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    REQUIRE((ret != nullptr));
    ir_inst_add_operand(ret, call->result);
    ir_block_append_inst(block, ret);

    NativeJIT* jit = native_jit_create();
    REQUIRE((jit != nullptr));
    REQUIRE((native_jit_register_symbol(jit, "jitHostAnswer",
                                      reinterpret_cast<void*>(&jit_host_answer))));
    REQUIRE((native_jit_add_module(jit, module)));
    REQUIRE((native_jit_run(jit, "jitEntry")) == (7));
    REQUIRE((native_jit_get_function(jit, "jitEntry") != nullptr));
    native_jit_destroy(jit);
    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_builds_continuation_plan_for_multi_block_async_body") {
    IRModule* module = ir_module_create("continuation-plan");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* function = ir_function_create(module, "planProbe$asyncBody", function_type);
    REQUIRE((function != nullptr));
    function->is_async = true;

    IRBasicBlock* first = ir_block_create(function, "first");
    IRBasicBlock* second = ir_block_create(function, "second");
    IRBasicBlock* finish = ir_block_create(function, "finish");
    REQUIRE((first != nullptr && second != nullptr && finish != nullptr));
    ir_block_add_successor(first, second);
    ir_block_add_successor(second, finish);

    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I64);
    IRValue* two = ir_value_create_const_int(2, IR_TYPE_I64);
    IRValue* three = ir_value_create_const_int(3, IR_TYPE_I64);
    REQUIRE((one != nullptr && two != nullptr && three != nullptr));

    IRInstruction* live_add = ir_inst_create(IR_ADD, i64);
    live_add->result = ir_value_create_register(i64, "liveAcrossAwait");
    ir_inst_add_operand(live_add, one);
    ir_inst_add_operand(live_add, two);
    ir_block_append_inst(first, live_add);

    IRValue* await_ref = ir_value_create_register(function_type,
                                                   "stdlib/std/promise.vj::awaitValue");
    await_ref->kind = IR_VALUE_FUNCTION;
    IRInstruction* first_await = ir_inst_create(IR_CALL, i64);
    first_await->call.function = await_ref;
    first_await->call.arg_count = 1;
    first_await->call.args = static_cast<IRValue**>(
        vj_heap_calloc(1, sizeof(IRValue*)));
    first_await->call.args[0] = one;
    first_await->result = ir_value_create_register(i64, "firstAwaitValue");
    ir_block_append_inst(first, first_await);

    IRInstruction* second_add = ir_inst_create(IR_ADD, i64);
    second_add->result = ir_value_create_register(i64, "secondLiveValue");
    ir_inst_add_operand(second_add, live_add->result);
    ir_inst_add_operand(second_add, three);
    ir_block_append_inst(second, second_add);

    IRInstruction* second_await = ir_inst_create(IR_CALL, i64);
    second_await->call.function = await_ref;
    second_await->call.arg_count = 1;
    second_await->call.args = static_cast<IRValue**>(
        vj_heap_calloc(1, sizeof(IRValue*)));
    second_await->call.args[0] = two;
    second_await->result = ir_value_create_register(i64, "secondAwaitValue");
    ir_block_append_inst(second, second_await);

    IRInstruction* result_add = ir_inst_create(IR_ADD, i64);
    result_add->result = ir_value_create_register(i64, "result");
    ir_inst_add_operand(result_add, second_add->result);
    ir_inst_add_operand(result_add, second_await->result);
    ir_block_append_inst(finish, result_add);
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    ir_inst_add_operand(ret, result_add->result);
    ir_block_append_inst(finish, ret);

    vj::codegen::NativeContinuationPlan const plan =
        vj::codegen::native_build_continuation_plan(function);
    REQUIRE((plan.valid));
    REQUIRE((plan.cfg_valid));
    REQUIRE((plan.multi_block));
    REQUIRE((plan.states.size()) == (2U));
    REQUIRE((plan.states[0].await == first_await));
    REQUIRE((plan.states[0].block == first));
    REQUIRE((plan.states[0].resume_block == first));
    REQUIRE((plan.states[0].source_successors.size()) == (1U));
    REQUIRE((plan.states[0].source_successors[0] == second));
    REQUIRE((plan.states[1].await == second_await));
    REQUIRE((plan.states[1].block == second));
    REQUIRE((plan.states[1].resume_block == second));
    REQUIRE((plan.states[1].source_successors.size()) == (1U));
    REQUIRE((plan.states[1].source_successors[0] == finish));
    bool found_live_value = false;
    for (IRValue* value : plan.states[0].live_values) {
        if (value == live_add->result) found_live_value = true;
    }
    REQUIRE((found_live_value));
    bool found_live_slot = false;
    for (vj::codegen::NativeContinuationSlot const& slot : plan.slots) {
        if (slot.value == live_add->result) {
            REQUIRE((slot.type == i64));
            REQUIRE((slot.index) == (0U));
            found_live_slot = true;
        }
    }
    REQUIRE((found_live_slot));

    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_uses_cfg_reachability_for_branch_continuation_liveness") {
    IRModule* module = ir_module_create("continuation-branch-plan");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* function = ir_function_create(module, "branchPlanProbe$asyncBody", function_type);
    REQUIRE((function != nullptr));
    function->is_async = true;

    IRBasicBlock* first = ir_block_create(function, "first");
    IRBasicBlock* left = ir_block_create(function, "left");
    IRBasicBlock* right = ir_block_create(function, "right");
    IRBasicBlock* merge = ir_block_create(function, "merge");
    IRBasicBlock* finish = ir_block_create(function, "finish");
    IRBasicBlock* dead = ir_block_create(function, "dead");
    REQUIRE((first != nullptr && left != nullptr && right != nullptr && merge != nullptr &&
           finish != nullptr && dead != nullptr));
    ir_block_add_successor(first, left);
    ir_block_add_successor(first, right);
    ir_block_add_successor(left, merge);
    ir_block_add_successor(right, merge);
    ir_block_add_successor(merge, finish);

    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I64);
    IRValue* two = ir_value_create_const_int(2, IR_TYPE_I64);
    REQUIRE((one != nullptr && two != nullptr));
    IRInstruction* live_add = ir_inst_create(IR_ADD, i64);
    live_add->result = ir_value_create_register(i64, "branchLive");
    ir_inst_add_operand(live_add, one);
    ir_inst_add_operand(live_add, two);
    ir_block_append_inst(first, live_add);
    IRInstruction* dead_def = ir_inst_create(IR_ADD, i64);
    dead_def->result = ir_value_create_register(i64, "unreachableBeforeResume");
    ir_inst_add_operand(dead_def, one);
    ir_inst_add_operand(dead_def, two);
    ir_block_append_inst(first, dead_def);

    IRValue* await_ref = ir_value_create_register(function_type,
                                                   "stdlib/std/promise.vj::awaitValue");
    await_ref->kind = IR_VALUE_FUNCTION;
    IRInstruction* first_await = ir_inst_create(IR_CALL, i64);
    first_await->call.function = await_ref;
    first_await->call.arg_count = 1;
    first_await->call.args = static_cast<IRValue**>(vj_heap_calloc(1, sizeof(IRValue*)));
    first_await->call.args[0] = one;
    first_await->result = ir_value_create_register(i64, "branchAwaitValue");
    ir_block_append_inst(first, first_await);

    IRInstruction* left_use = ir_inst_create(IR_ADD, i64);
    left_use->result = ir_value_create_register(i64, "leftUse");
    ir_inst_add_operand(left_use, live_add->result);
    ir_inst_add_operand(left_use, one);
    ir_block_append_inst(left, left_use);
    IRInstruction* right_use = ir_inst_create(IR_ADD, i64);
    right_use->result = ir_value_create_register(i64, "rightUse");
    ir_inst_add_operand(right_use, two);
    ir_inst_add_operand(right_use, two);
    ir_block_append_inst(right, right_use);

    IRInstruction* second_await = ir_inst_create(IR_CALL, i64);
    second_await->call.function = await_ref;
    second_await->call.arg_count = 1;
    second_await->call.args = static_cast<IRValue**>(vj_heap_calloc(1, sizeof(IRValue*)));
    second_await->call.args[0] = two;
    second_await->result = ir_value_create_register(i64, "mergeAwaitValue");
    ir_block_append_inst(merge, second_await);
    IRInstruction* result = ir_inst_create(IR_ADD, i64);
    result->result = ir_value_create_register(i64, "branchResult");
    ir_inst_add_operand(result, live_add->result);
    ir_inst_add_operand(result, second_await->result);
    ir_block_append_inst(finish, result);
    IRInstruction* dead_use = ir_inst_create(IR_ADD, i64);
    dead_use->result = ir_value_create_register(i64, "deadUse");
    ir_inst_add_operand(dead_use, dead_def->result);
    ir_inst_add_operand(dead_use, one);
    ir_block_append_inst(dead, dead_use);

    vj::codegen::NativeContinuationPlan const plan =
        vj::codegen::native_build_continuation_plan(function);
    REQUIRE((plan.valid));
    REQUIRE((plan.cfg_valid));
    REQUIRE((plan.multi_block));
    REQUIRE((plan.states.size()) == (2U));
    REQUIRE((plan.states[0].source_successors.size()) == (2U));
    REQUIRE((plan.states[1].source_successors.size()) == (1U));
    bool found_live = false;
    bool found_unreachable = false;
    for (IRValue* value : plan.states[0].live_values) {
        if (value == live_add->result) found_live = true;
        if (value == dead_def->result) found_unreachable = true;
    }
    REQUIRE((found_live));
    REQUIRE((!found_unreachable));

    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_runs_branch_merge_stackless_await") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeStacklessBranchMergeAwait.vj",
        "native_stackless_branch_merge_await.out",
        "NATIVE_STACKLESS_BRANCH_MERGE_AWAIT_OK");
}

TEST_CASE("native_pipeline_runs_explicit_stackless_rejection_resume") {
    assert_program_builds_and_runs("tests/misc/testNativeStacklessReject.vj",
                                   "native_stackless_reject_resume.out",
                                   "NATIVE_STACKLESS_REJECT_OK");
}

TEST_CASE("native_pipeline_fuses_tail_async_await_activation") {
    assert_program_builds_and_runs("tests/misc/testNativeTailAwaitFusion.vj",
                                   "native_tail_await_fusion.out",
                                   "NATIVE_TAIL_AWAIT_FUSION_OK");
}

TEST_CASE("native_pipeline_preserves_stackless_tail_await_value") {
    assert_program_builds_and_runs("tests/misc/testNativeStacklessTailAwait.vj",
                                   "native_stackless_tail_await.out",
                                   "NATIVE_STACKLESS_TAIL_AWAIT_OK");
}

TEST_CASE("native_pipeline_preserves_tail_async_await_rejection") {
    assert_program_builds_and_runs("tests/misc/testNativeTailAwaitRejection.vj",
                                   "native_tail_await_rejection.out",
                                   "NATIVE_TAIL_AWAIT_REJECT_OK");
}

TEST_CASE("native_pipeline_promotes_retained_ir_function") {
    IRModule* module = ir_module_create("jit-promotion");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* function = ir_function_create(module, "promotedEntry", function_type);
    REQUIRE((function != nullptr));
    IRBasicBlock* block = ir_block_create(function, "entry");
    REQUIRE((block != nullptr));
    IRValue* answer = ir_value_create_const_int(73, IR_TYPE_I64);
    REQUIRE((answer != nullptr));
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    REQUIRE((ret != nullptr));
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(module);
    REQUIRE((bytecode != nullptr));
    REQUIRE((bc_module_retain_ir(bytecode, module)));

    NativeJIT* jit = native_jit_create();
    REQUIRE((jit != nullptr));
    JITFunction* promoted_entry = nullptr;
    REQUIRE((native_jit_promote_function(jit, bytecode->retained_ir, "promotedEntry",
                                       &promoted_entry)));
    REQUIRE((promoted_entry != nullptr));
    REQUIRE(((*promoted_entry)()) == (73));

    native_jit_destroy(jit);
    bc_module_destroy(bytecode);
    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_promotes_parameterized_ir_function") {
    IRModule* module = ir_module_create("jit-parameterized-promotion");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* parameters[1] = {i64};
    IRType* function_type = ir_type_create_function(i64, parameters, 1);
    IRFunction* function = ir_function_create(module, "promotedParameterizedEntry", function_type);
    REQUIRE((function != nullptr));
    IRValue* parameter = ir_value_create_register(i64, "value");
    REQUIRE((parameter != nullptr));
    parameter->kind = IR_VALUE_ARGUMENT;
    parameter->arg.function = function;
    parameter->arg.index = 0;
    ir_function_add_param(function, parameter);
    IRBasicBlock* block = ir_block_create(function, "entry");
    REQUIRE((block != nullptr));

    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I64);
    IRInstruction* add = ir_inst_create(IR_ADD, i64);
    REQUIRE((one != nullptr));
    REQUIRE((add != nullptr));
    add->result = ir_value_create_register(i64, "result");
    REQUIRE((add->result != nullptr));
    ir_inst_add_operand(add, parameter);
    ir_inst_add_operand(add, one);
    ir_block_append_inst(block, add);
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    REQUIRE((ret != nullptr));
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(block, ret);

    BCModule* bytecode = bc_emit_module(module);
    REQUIRE((bytecode != nullptr));
    REQUIRE((bc_module_retain_ir(bytecode, module)));

    NativeJIT* jit = native_jit_create();
    REQUIRE((jit != nullptr));
    void* promoted_entry = nullptr;
    int64_t param_count = 0;
    bool variadic = true;
    uint64_t signature = 0;
    REQUIRE((native_jit_promote_function_ex(
        jit, bytecode->retained_ir, "promotedParameterizedEntry", &promoted_entry,
        &param_count, &variadic, &signature)));
    REQUIRE((promoted_entry != nullptr));
    REQUIRE((param_count) == (1));
    REQUIRE((!variadic));
    REQUIRE(((signature & 0xffU)) == (UINT64_C(1)));
    using ParameterizedEntry = int64_t (*)(uintptr_t);
    REQUIRE((reinterpret_cast<ParameterizedEntry>(promoted_entry)(41)) == (42));

    native_jit_destroy(jit);
    bc_module_destroy(bytecode);
    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_promotes_portable_bitcode_function") {
    IRModule* module = ir_module_create("jit-portable-bitcode-promotion");
    REQUIRE((module != nullptr));
    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* function = ir_function_create(module, "portableBitcodeEntry", function_type);
    REQUIRE((function != nullptr));
    IRBasicBlock* block = ir_block_create(function, "entry");
    REQUIRE((block != nullptr));
    IRValue* answer = ir_value_create_const_int(79, IR_TYPE_I64);
    REQUIRE((answer != nullptr));
    IRInstruction* ret = ir_inst_create(IR_RET, i64);
    REQUIRE((ret != nullptr));
    ir_inst_add_operand(ret, answer);
    ir_block_append_inst(block, ret);

    uint8_t* bitcode = nullptr;
    size_t bitcode_size = 0;
    REQUIRE((native_compile_bitcode(module, &bitcode, &bitcode_size)));
    REQUIRE((bitcode != nullptr));
    REQUIRE((bitcode_size != 0));

    uint8_t* invalid_bitcode = static_cast<uint8_t*>(vj_heap_alloc(bitcode_size));
    REQUIRE((invalid_bitcode != nullptr));
    std::memcpy(invalid_bitcode, bitcode, bitcode_size);
    auto* invalid_header = reinterpret_cast<VjNativeTierInputHeader*>(invalid_bitcode);
    invalid_header->backend_abi_version++;
    NativeJIT* rejecting_jit = native_jit_create();
    REQUIRE((rejecting_jit != nullptr));
    REQUIRE((!native_jit_add_bitcode(rejecting_jit, invalid_bitcode, bitcode_size)));
    REQUIRE((std::strstr(native_jit_get_error(rejecting_jit), "fingerprint mismatch") != nullptr));
    native_jit_destroy(rejecting_jit);
    vj_heap_free(invalid_bitcode);

    NativeJIT* wrong_module_jit = native_jit_create();
    REQUIRE((wrong_module_jit != nullptr));
    REQUIRE((!native_jit_add_bitcode_for_module(
        wrong_module_jit, bitcode, bitcode_size, "different-module")));
    REQUIRE((std::strstr(native_jit_get_error(wrong_module_jit), "fingerprint mismatch") != nullptr));
    native_jit_destroy(wrong_module_jit);

    NativeJIT* jit = native_jit_create();
    REQUIRE((jit != nullptr));
    REQUIRE((native_jit_set_symbol_resolver(jit, portable_bitcode_test_symbol_resolver, nullptr)));
    if (!native_jit_add_bitcode(jit, bitcode, bitcode_size)) {
        fprintf(stderr, "portable bitcode load failed: %s\n", native_jit_get_error(jit));
        REQUIRE((false));
    }
    void* promoted_entry = nullptr;
    int64_t param_count = -1;
    bool variadic = true;
    uint64_t signature = 0;
    REQUIRE((native_jit_resolve_function_ex(
        jit, "portableBitcodeEntry", &promoted_entry, &param_count,
        &variadic, &signature)));
    REQUIRE((promoted_entry != nullptr));
    REQUIRE((param_count) == (0));
    REQUIRE((!variadic));
    REQUIRE(((signature & 0xffU)) == (UINT64_C(0)));
    REQUIRE((reinterpret_cast<int64_t (*)()>(promoted_entry)()) == (79));

    native_jit_destroy(jit);
    vj_heap_free(bitcode);
    ir_module_destroy(module);
}

TEST_CASE("native_pipeline_prints_embedded_null_bytes") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "print_null_bytes.out");

    const char* source =
        "import io from \"std.io\";\n"
        "func main() -> int {\n"
        "    io.write(\"a\\0b\");\n"
        "    return 0;\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    char* output = read_command_output(command, &output_len);
    REQUIRE((output != nullptr));
    REQUIRE((output_len) == (3));
    REQUIRE((std::memcmp(output, "a\0b", 3) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_builds_introspection_artifact_outside_source_checkout") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char source_path[512];
    char exe_path[512];
    build_path(source_path, sizeof(source_path), temp_dir, "source.vj");
    build_path(exe_path, sizeof(exe_path), temp_dir, "isolated.out");
    REQUIRE((write_text_file(source_path,
                                "func main() -> int {\n"
                                "    return 0\n"
                                "}\n")));

    char command[2048];
    std::snprintf(command, sizeof(command),
                  "cd \"%s\" && \"$VJ_VJ_BINARY\" build source.vj --emit executable "
                  "-o isolated.out",
                  temp_dir);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    if (output && exit_status != 0) {
        std::printf("\n    isolated build failed (%d): %.*s\n", exit_status,
                    static_cast<int>(output_len), output);
    }
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    free(output);

    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    free(output);

    cleanup_path(exe_path);
    cleanup_path(source_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_preserves_concat_across_embedded_null_bytes") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "concat_null_bytes.out");

    const char* source =
        "import io from \"std.io\";\n"
        "func main() -> int {\n"
        "    let text = \"a\\0b\" + \"c\";\n"
        "    io.write(text);\n"
        "    return 0;\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    char* output = read_command_output(command, &output_len);
    REQUIRE((output != nullptr));
    REQUIRE((output_len) == (4));
    REQUIRE((std::memcmp(output, "a\0bc", 4) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_json_any_runtime_flow") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "json_any_runtime.out");

    const char* source =
        "import json from \"intrinsic.json\";\n"
        "func main() -> int {\n"
        "    let obj = json.createJsonObject()\n"
        "    if !json.setJsonObject(obj, \"name\", \"vj\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !json.setJsonObject(obj, \"user age\", 3.5) {\n"
        "        return 6\n"
        "    }\n"
        "    if json.objectGetIntPairDefault(obj, \"user\", \"age\", 7) != 3 {\n"
        "        return 7\n"
        "    }\n"
        "    if json.objectGetIntPairDefault(obj, \"missing\", \"age\", 7) != 7 {\n"
        "        return 8\n"
        "    }\n"
        "    let narrowed = json.asObjectValue(obj)\n"
        "    if !json.setJsonObject(narrowed, \"age\", 3) {\n"
        "        return 4\n"
        "    }\n"
        "    let primitive: any = 17\n"
        "    let empty = json.asObjectValue(primitive)\n"
        "    if json.objectKeyCount(empty) != 0 {\n"
        "        return 5\n"
        "    }\n"
        "    let text = json.stringifyJson(obj)\n"
        "    if text != \"{\\\"name\\\":\\\"vj\\\",\\\"user age\\\":3.5,\\\"age\\\":3}\" {\n"
        "        return 3\n"
        "    }\n"
        "    if json.arraySetJsonText(\"[1]\", 2, \"3\") != \"[1,null,3]\" {\n"
        "        return 9\n"
        "    }\n"
        "    if json.arrayGetJsonText(\"[1,2]\", 1) != \"2\" {\n"
        "        return 12\n"
        "    }\n"
        "    if json.arrayGetJsonText(\"[1,2]\", 5) != \"\" {\n"
        "        return 13\n"
        "    }\n"
        "    if json.arrayGetJsonText(\"[1,2]\", -1) != \"\" {\n"
        "        return 14\n"
        "    }\n"
        "    if !json.hasJsonPath(\"{\\\"a\\\":[null]}\", \"a[0]\") || json.hasJsonPath(\"{\\\"a\\\":[null]}\", \"a[1]\") {\n"
        "        return 15\n"
        "    }\n"
        "    let stringValue: any = \"abc\"\n"
        "    if json.dynamicLength(stringValue) != 3 {\n"
        "        return 10\n"
        "    }\n"
        "    let arrayValue: any = [\"a\", \"b\"]\n"
        "    if json.dynamicLength(arrayValue) != 2 {\n"
        "        return 11\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    char* output = read_command_output(command, &output_len);
    REQUIRE((output != nullptr));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_any_cast_narrow_contract") {
    assert_program_builds_and_runs("tests/misc/testAnyAsObjectNarrowContract.vj",
                                   "any_cast_object.out");
    assert_program_builds_and_runs("tests/misc/testAnyAsIntNarrowContract.vj", "any_cast_int.out");
}

TEST_CASE("native_pipeline_runs_object_type_annotation_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "object_type_annotation.out");

    const char* source =
        "func main() -> int {\n"
        "    let o: object = { x: 1, name: \"vj\" }\n"
        "    let asAny: any = o\n"
        "    let again: object = asAny as object\n"
        "    if o.x != 1 {\n"
        "        return 2\n"
        "    }\n"
        "    if again.name != \"vj\" {\n"
        "        return 3\n"
        "    }\n"
        "    print(\"ok\")\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    char* output = read_command_output(command, &output_len);
    REQUIRE((output != nullptr));
    REQUIRE((output_len) == (std::strlen("ok")));
    REQUIRE((std::memcmp(output, "ok", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_json_node_type_runtime_flow") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "json_node_type_runtime.out");

    const char* source =
        "import std.json as json\n"
        "import io from \"std.io\";\n"
        "\n"
        "func main() -> int {\n"
        "    let obj = json.object()\n"
        "    let ok = json.objectSet(obj, \"name\", \"vj\")\n"
        "    if !ok {\n"
        "        return 2\n"
        "    }\n"
        "    let arr = json.array()\n"
        "    if !json.arrayPushValue(arr, 1) {\n"
        "        return 3\n"
        "    }\n"
        "    io.write(json.nodeType(obj) + \":\")\n"
        "    io.write(json.nodeType(arr) + \":\")\n"
        "    io.write(json.nodeType(\"x\"))\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("object:array:string")));
    REQUIRE((std::memcmp(output, "object:array:string", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_unboxes_any_string_for_typed_runtime_calls") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "json_any_string_unbox_runtime.out");

    const char* source =
        "import std.json as json\n"
        "\n"
        "func bounce(value: any) -> any {\n"
        "    return value\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    let raw = bounce(\"{}\")\n"
        "    let obj = json.normalizeObject(raw)\n"
        "    print(json.stringifyValue(obj))\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("{}")));
    REQUIRE((std::memcmp(output, "{}", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_json_object_keys_runtime_flow") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "json_object_keys_runtime.out");

    const char* source =
        "import std.json as json\n"
        "\n"
        "func main() -> int {\n"
        "    let obj = json.object()\n"
        "    if !json.objectSet(obj, \"alpha\", 1) {\n"
        "        return 2\n"
        "    }\n"
        "    if !json.objectSet(obj, \"beta\", 2) {\n"
        "        return 3\n"
        "    }\n"
        "    let keys = json.objectKeys(obj)\n"
        "    if len(keys) != 2 {\n"
        "        return 4\n"
        "    }\n"
        "    print(keys[0] + \":\")\n"
        "    print(keys[1])\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("alpha:beta")));
    REQUIRE((std::memcmp(output, "alpha:beta", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_json_array_length_runtime_flow") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "json_array_length_runtime.out");

    const char* source =
        "import std.json as json\n"
        "\n"
        "func main() -> int {\n"
        "    let arr = json.array()\n"
        "    if !json.arrayPushValue(arr, \"alpha\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !json.arrayPushValue(arr, \"beta\") {\n"
        "        return 3\n"
        "    }\n"
        "    if json.arrayLength(arr) != 2 {\n"
        "        return 4\n"
        "    }\n"
        "    if json.arrayLength(arr) != 2 {\n"
        "        return 5\n"
        "    }\n"
        "    if json.nodeType(arr) != \"array\" {\n"
        "        return 6\n"
        "    }\n"
        "    if !json.isJsonArray(arr) {\n"
        "        return 7\n"
        "    }\n"
        "    print(\"ok\")\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("ok")));
    REQUIRE((std::memcmp(output, "ok", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_std_net_supported_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "std_net_supported_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    let _encoded = net.encodeUrl(\"a b\")\n"
        "    let _decoded = net.decodeUrl(_encoded)\n"
        "    let _header = net.getHeader(\"{\\\"headers\\\":{\\\"X-Test\\\":\\\"ok\\\"}}\", \"x-test\")\n"
        "    if len(_encoded) == 0 || _decoded != \"a b\" || _header != \"ok\" {\n"
        "        return 2\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0U));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_http_status_returns_real_status") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "http_status_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    let code = net.httpStatus(\":///\")\n"
        "    if code == 200 {\n"
        "        return 2\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_http_request_keeps_headers_body_order") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "http_request_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    let body = net.httpRequest(\"POST\", \"http://127.0.0.1:18123/echo\", \"X-Trace: from-header\\r\\n\", \"payload-body\")\n"
        "    if body != \"payload-body\" {\n"
        "        return 2\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    const char* server_script =
        "import threading\n"
        "from http.server import BaseHTTPRequestHandler, HTTPServer\n"
        "\n"
        "class EchoHandler(BaseHTTPRequestHandler):\n"
        "    def do_POST(self):\n"
        "        content_length = int(self.headers.get('Content-Length', '0'))\n"
        "        body = self.rfile.read(content_length)\n"
        "        self.send_response(200)\n"
        "        self.send_header('Content-Type', 'text/plain')\n"
        "        self.end_headers()\n"
        "        self.wfile.write(body)\n"
        "\n"
        "    def log_message(self, format, *args):\n"
        "        pass\n"
        "\n"
        "server = HTTPServer(('127.0.0.1', 18123), EchoHandler)\n"
        "thread = threading.Thread(target=server.serve_forever, daemon=True)\n"
        "thread.start()\n"
        "\n"
        "import time\n"
        "time.sleep(10)\n"
        "server.shutdown()\n"
        "server.server_close()\n";

    char server_file[256];
    snprintf(server_file, sizeof(server_file), "%s/echo_server.py", temp_dir);
    FILE* sf = fopen(server_file, "w");
    REQUIRE((sf != nullptr));
    fputs(server_script, sf);
    fclose(sf);

    char command[3072];
    snprintf(command, sizeof(command),
             "python3 \"%s\" >/dev/null 2>&1 &\n"
             "server_pid=$!\n"
             "sleep 0.5\n"
             "\"%s\"\n"
             "status=$?\n"
             "kill \"$server_pid\" 2>/dev/null || true\n"
             "wait \"$server_pid\" 2>/dev/null || true\n"
             "rm -f \"%s\"\n"
             "exit \"$status\"",
             server_file, exe_path, server_file);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}




TEST_CASE("native_pipeline_server_reply_sets_sent_state_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "response_sent_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 2\n"
        "    }\n"
        "    if net.responseSent(11, 22) {\n"
        "        return 3\n"
        "    }\n"
        "    let ok = net.serverReply(11, 22, 200, \"Content-Type: text/plain\\r\\n\", \"hello\")\n"
        "    if !ok {\n"
        "        return 7\n"
        "    }\n"
        "    if !net.responseSent(11, 22) {\n"
        "        return 4\n"
        "    }\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 5\n"
        "    }\n"
        "    if net.responseSent(11, 22) {\n"
        "        return 6\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_server_reply_rejects_double_send_when_already_sent") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "response_double_send_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 2\n"
        "    }\n"
        "    if !net.serverReply(11, 22, 200, \"Content-Type: text/plain\\r\\n\", \"hello\") {\n"
        "        return 3\n"
        "    }\n"
        "    if net.serverReply(11, 22, 201, \"Content-Type: text/plain\\r\\n\", \"again\") {\n"
        "        return 4\n"
        "    }\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 5\n"
        "    }\n"
        "    if !net.serverReply(11, 22, 201, \"Content-Type: text/plain\\r\\n\", \"again\") {\n"
        "        return 6\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_server_reply_rejects_invalid_content_length_header") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "response_invalid_content_length_runtime.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 2\n"
        "    }\n"
        "    if net.serverReply(11, 22, 200, \"Content-Length: abc\\r\\n\", \"hello\") {\n"
        "        return 3\n"
        "    }\n"
        "    if net.serverReply(11, 22, 200, \"Content-Length: -1\\r\\n\", \"\") {\n"
        "        return 4\n"
        "    }\n"
        "    if net.serverReply(11, 22, 200, \"Content-Length: 12abc\\r\\n\", \"hello\") {\n"
        "        return 5\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_response_mark_sent_is_idempotent_guarded") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "response_mark_sent_guarded.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 2\n"
        "    }\n"
        "    if net.responseMarkSent(11, 22) {\n"
        "        return 3\n"
        "    }\n"
        "    if !net.serverReply(11, 22, 200, \"Content-Type: text/plain\\r\\n\", \"hello\") {\n"
        "        return 4\n"
        "    }\n"
        "    if !net.responseSent(11, 22) {\n"
        "        return 5\n"
        "    }\n"
        "    if net.responseMarkSent(11, 22) {\n"
        "        return 6\n"
        "    }\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 7\n"
        "    }\n"
        "    if !net.serverReply(11, 22, 200, \"Content-Type: text/plain\\r\\n\", \"again\") {\n"
        "        return 10\n"
        "    }\n"
        "    if !net.responseSent(11, 22) {\n"
        "        return 11\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_response_mark_sent_fails_without_reset_state") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "response_mark_sent_missing_state.out");

    const char* source =
        "import std.net as net\n"
        "\n"
        "func main() -> int {\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 2\n"
        "    }\n"
        "    if net.responseMarkSent(11, 22) {\n"
        "        return 3\n"
        "    }\n"
        "    if !net.responseReset(11, 22) {\n"
        "        return 4\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_direct_dispatch_callback_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_callback_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "func direct(req: string, res: string) -> void {\n"
        "    print(req)\n"
        "    print(res)\n"
        "}\n"
        "\n"
        "func invoke(handler: func(string, string) -> void, req: string, res: string) -> bool {\n"
        "    return dispatch.tryCall2(handler, req, res)\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    if !invoke(direct, \"a\", \"b\") {\n"
        "        print(dispatch.errorCodeName())\n"
        "        return 2\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (2));
    REQUIRE((std::memcmp(output, "ab", 2) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_struct_function_field_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "struct_function_field_runtime.out");

    const char* source =
        "struct Wrapper {\n"
        "    f: func(int) -> int\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    let double = (x: int) => x * 2\n"
        "    let w = Wrapper { f: double }\n"
        "    let f_ref = w.f\n"
        "    if f_ref(5) != 10 {\n"
        "        return 2\n"
        "    }\n"
        "    print(\"ok\")\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("ok")));
    REQUIRE((std::memcmp(output, "ok", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_named_dispatch_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_named_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "export func named(req: string, res: string) -> void {\n"
        "    print(req)\n"
        "    print(res)\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    if !dispatch.handlerExists(\"named\") {\n"
        "        print(\"missing\")\n"
        "        return 2\n"
        "    }\n"
        "    if !dispatch.tryNamedCall2(\"named\", \"x\", \"y\") {\n"
        "        print(dispatch.errorCodeName())\n"
        "        return 3\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (2));
    REQUIRE((std::memcmp(output, "xy", 2) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_named_dispatch_struct_arg_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_named_struct_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "struct ErrorPayload {\n"
        "    code: string\n"
        "    path: string\n"
        "}\n"
        "\n"
        "export func namedError(err: ErrorPayload) -> void {\n"
        "    print(err.code)\n"
        "    print(\":\")\n"
        "    print(err.path)\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    let err = ErrorPayload { code: \"METHOD_NOT_ALLOWED\", path: \"/health\" }\n"
        "    if !dispatch.handlerExists(\"namedError\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !dispatch.tryNamedCall1(\"namedError\", err) {\n"
        "        print(dispatch.errorCodeName())\n"
        "        return 3\n"
        "    }\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("METHOD_NOT_ALLOWED:/health")));
    REQUIRE((std::memcmp(output, "METHOD_NOT_ALLOWED:/health", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_reports_named_dispatch_lookup_failure") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_named_missing_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "func main() -> int {\n"
        "    if dispatch.handlerExists(\"missingNamedHandler\") {\n"
        "        return 2\n"
        "    }\n"
        "    if dispatch.tryNamedCall2(\"missingNamedHandler\", \"x\", \"y\") {\n"
        "        return 3\n"
        "    }\n"
        "    if !dispatch.hasError() {\n"
        "        return 4\n"
        "    }\n"
        "    print(dispatch.errorKind() + \":\")\n"
        "    print(dispatch.errorCodeName() + \":\")\n"
        "    print(dispatch.errorMessage())\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("resolution_error:HANDLER_NOT_FOUND:Handler not found: missingNamedHandler")));
    REQUIRE((std::memcmp(output,
                            "resolution_error:HANDLER_NOT_FOUND:Handler not found: missingNamedHandler",
                            output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_reports_direct_dispatch_non_callable_failure") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_direct_non_callable_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "func main() -> int {\n"
        "    if dispatch.tryCall2(\"not callable\", \"x\", \"y\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !dispatch.hasError() {\n"
        "        return 3\n"
        "    }\n"
        "    print(dispatch.errorKind() + \":\")\n"
        "    print(dispatch.errorCodeName() + \":\")\n"
        "    print(dispatch.errorMessage())\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("resolution_error:NON_CALLABLE_DISPATCH_TARGET:Dispatch target is not callable")));
    REQUIRE((std::memcmp(output,
                            "resolution_error:NON_CALLABLE_DISPATCH_TARGET:Dispatch target is not callable",
                            output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_reports_direct_dispatch_null_failure") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_direct_null_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "func main() -> int {\n"
        "    if dispatch.tryCall2(null, \"x\", \"y\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !dispatch.hasError() {\n"
        "        return 3\n"
        "    }\n"
        "    print(dispatch.errorKind() + \":\")\n"
        "    print(dispatch.errorCodeName() + \":\")\n"
        "    print(dispatch.errorMessage())\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("resolution_error:NON_CALLABLE_DISPATCH_TARGET:Dispatch target is not callable")));
    REQUIRE((std::memcmp(output,
                            "resolution_error:NON_CALLABLE_DISPATCH_TARGET:Dispatch target is not callable",
                            output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_reports_direct_dispatch_arity_limit") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "dispatch_direct_arity_limit_runtime.out");

    const char* source =
        "import std.dispatch as dispatch\n"
        "\n"
        "func direct(a: string, b: string, c: string, d: string, e: string, f: string, g: string) -> void {\n"
        "    print(a)\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    if dispatch.tryCall7(direct, \"a\", \"b\", \"c\", \"d\", \"e\", \"f\", \"g\") {\n"
        "        return 2\n"
        "    }\n"
        "    if !dispatch.hasError() {\n"
        "        return 3\n"
        "    }\n"
        "    print(dispatch.errorKind() + \":\")\n"
        "    print(dispatch.errorCodeName() + \":\")\n"
        "    print(dispatch.errorMessage())\n"
        "    return 0\n"
        "}\n";

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("resolution_error:UNSUPPORTED_DISPATCH_ARITY:Native dispatch currently supports up to 6 packed arguments")));
    REQUIRE((std::memcmp(output,
                            "resolution_error:UNSUPPORTED_DISPATCH_ARITY:Native dispatch currently supports up to 6 packed arguments",
                            output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_fs_runtime_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    char data_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "fs_runtime.out");
    build_path(data_path, sizeof(data_path), temp_dir, "payload.bin");

    char escaped_path[1024];
    snprintf(escaped_path, sizeof(escaped_path), "%s", data_path);

    char source[4096];
    snprintf(source, sizeof(source),
             "import std.fs as fs\n"
             "\n"
             "func main() -> int {\n"
             "    let path = \"%s\"\n"
             "    if fs.exists(path) {\n"
             "        return 2\n"
             "    }\n"
             "    if !fs.write(path, \"a\\0b\") {\n"
             "        return 3\n"
             "    }\n"
             "    if !fs.append(path, \"c\") {\n"
             "        return 4\n"
             "    }\n"
             "    if !fs.exists(path) {\n"
             "        return 5\n"
             "    }\n"
             "    let entries = fs.listDir(\"%s\")\n"
             "    if len(entries) < 1 {\n"
             "        return 55\n"
             "    }\n"
             "    if !fs.isFile(path) {\n"
             "        return 6\n"
             "    }\n"
             "    if fs.fileSize(path) != 4 {\n"
             "        return 7\n"
             "    }\n"
             "    print(fs.read(path))\n"
             "    return 0\n"
             "}\n",
             escaped_path,
             temp_dir);

    compile_source_to_executable(source, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (4));
    REQUIRE((std::memcmp(output, "a\0bc", 4) == 0));

    free(output);
    cleanup_path(data_path);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_cli_builds_multimodule_json_builtin_shadow_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char main_path[512];
    char helper_path[512];
    char exe_path[512];
    build_path(main_path, sizeof(main_path), temp_dir, "main.vj");
    build_path(helper_path, sizeof(helper_path), temp_dir, "helper.vj");
    build_path(exe_path, sizeof(exe_path), temp_dir, "multimodule_json_cli.out");

    const char* helper_source =
        "import * as json from \"std/json\";\n"
        "\n"
        "export func array() -> any {\n"
        "    return json.array();\n"
        "}\n"
        "\n"
        "export func read_name(raw: string) -> string {\n"
        "    let obj = json.parseValue(raw);\n"
        "    return json.objectGetString(obj, \"name\");\n"
        "}\n";

    const char* main_source =
        "import * as helper from \"./helper\";\n"
        "import * as json from \"std/json\";\n"
        "\n"
        "func main() -> int {\n"
        "    let arr = helper.array();\n"
        "    if !json.arrayPushValue(arr, 1) {\n"
        "        return 2;\n"
        "    }\n"
        "    if json.arrayLength(arr) != 1 {\n"
        "        return 3;\n"
        "    }\n"
        "    if helper.read_name(\"{\\\"name\\\":\\\"vj\\\"}\") != \"vj\" {\n"
        "        return 4;\n"
        "    }\n"
        "    print(\"ok\");\n"
        "    return 0;\n"
        "}\n";

    REQUIRE((write_text_file(helper_path, helper_source)));
    REQUIRE((write_text_file(main_path, main_source)));

    compile_program_to_executable_via_cli(main_path, exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);

    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    REQUIRE((output_len) == (std::strlen("ok")));
    REQUIRE((std::memcmp(output, "ok", output_len) == 0));

    free(output);
    cleanup_path(exe_path);
    cleanup_path(main_path);
    cleanup_path(helper_path);
    rmdir(temp_dir);
}

TEST_CASE("vm_cli_propagates_uncaught_runtime_errors") {
    const char* command =
        "$VJ_VJ_BINARY run tests/bugs/testPublicArrayBoundsInvalid.vj 2>&1";
    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);

    REQUIRE((output != nullptr));
    REQUIRE((exit_status != 0));
    REQUIRE((std::strstr(output, "=== Run Failed ===") != nullptr));
    REQUIRE((std::strstr(output, "Runtime error (code") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_composed_scalar_literal_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "composed_scalar_literal_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComposedScalarLiteralContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output =
        read_command_output_with_status(command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_composed_object_literal_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "composed_object_literal_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComposedObjectLiteralContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output =
        read_command_output_with_status(command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_composed_array_literal_contract") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));

    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "composed_array_literal_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComposedArrayLiteralContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output =
        read_command_output_with_status(command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_reexport_contract_in_vm_and_native") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/bugs/testReexportContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "reexport_contract.out");
    compile_program_to_executable_via_cli("tests/bugs/testReexportContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_comptime_materialization_in_vm_and_native") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeExpressionContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeExpressionContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_aggregate_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionAggregateContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_aggregate.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionAggregateContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_aggregate_shapes_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionAggregateShapesContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_shapes.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionAggregateShapesContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_generic_aggregate_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeGenericAggregateContract.vj",
                                   "comptime_generic_aggregate.out");
}

TEST_CASE("native_pipeline_runs_imported_comptime_function_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedFunctionContract.vj",
                                   "comptime_imported_function.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_comptime_function_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedGenericFunctionContract.vj",
                                   "comptime_imported_generic_function.out");
}

TEST_CASE("native_pipeline_runs_imported_comptime_method_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedMethodContract.vj",
                                   "comptime_imported_method.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_comptime_method_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedGenericMethodContract.vj",
                                   "comptime_imported_generic_method.out");
}

TEST_CASE("native_pipeline_runs_comptime_const_initializer_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeConstInitializerContract.vj",
                                   "comptime_const_initializer.out");
}

TEST_CASE("native_pipeline_runs_comptime_closure_capture_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeClosureCaptureContract.vj",
                                   "comptime_closure_capture.out");
}

TEST_CASE("native_pipeline_runs_comptime_closure_value_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeClosureValueContract.vj",
                                   "comptime_closure_value.out");
}

TEST_CASE("native_pipeline_runs_comptime_constrained_generic_closure_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testComptimeConstrainedGenericClosureContract.vj",
        "comptime_constrained_generic_closure.out");
}

TEST_CASE("native_pipeline_rejects_comptime_constrained_generic_closure") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testComptimeConstrainedGenericClosureInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Generic type 'bool' does not satisfy constraint 'Comparable'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_function_returning_closure_contract") {
    assert_program_builds_and_runs("tests/misc/testFunctionReturningClosureContract.vj",
                                   "function_returning_closure.out");
}

TEST_CASE("native_pipeline_runs_returning_mutable_closure_contract") {
    assert_program_builds_and_runs("tests/misc/testReturningMutableClosureContract.vj",
                                   "returning_mutable_closure.out");
}

TEST_CASE("native_pipeline_runs_imported_comptime_closure_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedClosureContract.vj",
                                   "comptime_imported_closure.out");
}

TEST_CASE("native_pipeline_runs_imported_comptime_nested_closure_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeImportedNestedClosureContract.vj",
                                   "comptime_imported_nested_closure.out");
}

TEST_CASE("native_pipeline_runs_imported_closure_transport_contract") {
    assert_program_builds_and_runs("tests/misc/testImportedClosureTransportContract.vj",
                                   "imported_closure_transport.out");
}

TEST_CASE("native_pipeline_runs_cross_module_function_field_aggregate_contract") {
    assert_program_builds_and_runs("tests/misc/testCrossModuleFn.vj",
                                   "cross_module_function_field_aggregate.out");
}

TEST_CASE("native_pipeline_runs_cross_module_route_handler_aggregate_contract") {
    assert_program_builds_and_runs("tests/misc/testCrossModuleHandler.vj",
                                   "cross_module_route_handler_aggregate.out");
}

TEST_CASE("native_pipeline_runs_external_route_callable_contract") {
    assert_program_builds_and_runs("tests/express/testAppRouteBuilderContract.vj",
                                   "external_route_callable.out");
}

TEST_CASE("native_pipeline_runs_route_index_boundaries_contract") {
    assert_program_builds_and_runs("tests/integration/routeIndexBoundaries.vj",
                                   "route_index_boundaries.out", "ROUTE_INDEX_PASS");
}

// A user module under a directory named "express" must remain an application
// link unit. The prebuilt stdlib classifier must not turn this imported route
// wrapper into an unresolved external declaration.
TEST_CASE("native_pipeline_runs_imported_express_directory_route_contract") {
    assert_program_builds_and_runs("tests/express/testRouterImportedDirectReturn.vj",
                                   "imported_express_directory_route.out");
}

TEST_CASE("native_pipeline_runs_cross_module_dynamic_callable_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleDynamicCallable.vj",
                                   "cross_module_dynamic_callable.out");
}

TEST_CASE("native_pipeline_runs_cross_module_dynamic_callable_alias_ownership_contract") {
    assert_program_builds_and_runs(
        "tests/bugs/testCrossModuleDynamicCallableAliasOwnership.vj",
        "cross_module_dynamic_callable_alias_ownership.out");
}

TEST_CASE("native_pipeline_runs_closure_serialization_boundary_contract") {
    assert_program_builds_and_runs("tests/bugs/testClosureSerializationBoundaryContract.vj",
                                   "closure_serialization_boundary.out");
}

TEST_CASE("native_pipeline_runs_closure_clone_boundary_contract") {
    assert_program_builds_and_runs("tests/bugs/testClosureCloneBoundaryContract.vj",
                                   "closure_clone_boundary.out");
}

TEST_CASE("native_pipeline_runs_cross_module_wide_fixed_callable_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleWideFixedCallable.vj",
                                   "cross_module_wide_fixed_callable.out");
}

TEST_CASE("native_pipeline_runs_cross_module_nine_fixed_callable_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleNineFixedCallable.vj",
                                   "cross_module_nine_fixed_callable.out");
}

TEST_CASE("native_pipeline_runs_cross_module_variadic_callable_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleVariadicCallable.vj",
                                   "cross_module_variadic_callable.out");
}

TEST_CASE("native_pipeline_runs_cross_module_mixed_callable_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleMixedFixedCallable.vj",
                                   "cross_module_mixed_fixed_callable.out");
}

TEST_CASE("native_pipeline_runs_cross_module_callable_parameter_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleCallableParameter.vj",
                                   "cross_module_callable_parameter.out");
}

TEST_CASE("native_pipeline_runs_cross_module_callable_parameter_expansion_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleCallableParameterExpansion.vj",
                                   "cross_module_callable_parameter_expansion.out");
}

TEST_CASE("native_pipeline_runs_nested_mutable_closure_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedMutableClosureContract.vj",
                                   "nested_mutable_closure.out");
}

TEST_CASE("native_pipeline_runs_nested_capture_types_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedCaptureTypesContract.vj",
                                   "nested_capture_types.out");
}

TEST_CASE("native_pipeline_runs_nested_defer_closure_shared_cell_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedDeferClosureSharedCellContract.vj",
                                   "nested_defer_closure_shared_cell.out");
}

TEST_CASE("native_pipeline_runs_native_closure_abi_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeClosureAbiContract.vj",
                                   "native_closure_abi.out");
}

TEST_CASE("native_pipeline_runs_native_closure_descriptor_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeClosureDescriptorContract.vj",
                                   "native_closure_descriptor.out", "closure descriptor contract passed");
}

TEST_CASE("native_pipeline_runs_native_closure_typed_indirect_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeTypedIndirectCallContract.vj",
                                   "native_typed_indirect_contract.out",
                                   "typed indirect call contract passed");
}

TEST_CASE("native_pipeline_runs_native_discarded_closure_reclamation_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeDiscardedClosureContract.vj",
                                   "native_discarded_closure_reclamation.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_closure_escape_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeUnknownCalleeClosureEscapeContract.vj",
                                   "native_unknown_callee_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_aggregate_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAggregateClosureEscapeContract.vj",
        "native_unknown_callee_aggregate_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_closure_array_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeClosureArrayEscapeContract.vj",
        "native_unknown_callee_closure_array_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_any_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAnyClosureEscapeContract.vj",
        "native_unknown_callee_any_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_any_aggregate_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAnyAggregateClosureEscapeContract.vj",
        "native_unknown_callee_any_aggregate_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_any_array_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAnyArrayClosureEscapeContract.vj",
        "native_unknown_callee_any_array_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_any_multi_param_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAnyMultiParamClosureEscapeContract.vj",
        "native_unknown_callee_any_multi_param_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_variadic_any_closure_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeVariadicAnyClosureEscapeContract.vj",
        "native_unknown_callee_variadic_any_closure_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_variadic_aggregate_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeVariadicAggregateEscapeContract.vj",
        "native_unknown_callee_variadic_aggregate_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_any_mixed_aggregate_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeAnyMixedAggregateEscapeContract.vj",
        "native_unknown_callee_any_mixed_aggregate_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_typed_mixed_aggregate_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeTypedMixedAggregateEscapeContract.vj",
        "native_unknown_callee_typed_mixed_aggregate_escape.out");
}

TEST_CASE("native_pipeline_runs_unknown_callee_typed_aggregate_argument_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeUnknownCalleeTypedAggregateArgumentEscapeContract.vj",
        "native_unknown_callee_typed_aggregate_argument_escape.out");
}

TEST_CASE("native_pipeline_runs_direct_typed_aggregate_argument_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectTypedAggregateArgumentEscapeContract.vj",
        "native_direct_typed_aggregate_argument_escape.out");
}

TEST_CASE("native_pipeline_runs_fixed_struct_argument_scope_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeFixedStructArgumentScopeContract.vj",
        "native_fixed_struct_argument_scope.out");
}

TEST_CASE("native_pipeline_runs_nested_json_response_field_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeNestedJsonResponseFieldContract.vj",
        "native_nested_json_response_field.out");
}

TEST_CASE("native_pipeline_preserves_dynamic_nested_json_response_fallback") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDynamicNestedJsonResponseFallback.vj",
        "native_dynamic_nested_json_response_fallback.out");
}

TEST_CASE("native_pipeline_runs_direct_response_array_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectResponseArrayContract.vj",
        "native_direct_response_array.out");
}

TEST_CASE("native_pipeline_preserves_direct_response_array_fallback") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectResponseArrayFallback.vj",
        "native_direct_response_array_fallback.out");
}

TEST_CASE("native_pipeline_elides_direct_response_array_tracker") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectResponseArrayTrackerElision.vj",
        "native_direct_response_array_tracker_elision.out");
}

TEST_CASE("native_pipeline_preserves_direct_response_array_nested_scopes") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectResponseArrayNestedScopes.vj",
        "native_direct_response_array_nested_scopes.out");
}

TEST_CASE("native_pipeline_preserves_direct_response_array_post_send_use") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeResponseArrayPostSendUse.vj",
        "native_direct_response_array_post_send_use.out");
}

TEST_CASE("native_pipeline_preserves_managed_storage_for_rejected_fixed_struct_parameter") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeFixedStructParameterClassification.vj",
        "native_fixed_struct_parameter_classification.out");
}

TEST_CASE("native_pipeline_runs_direct_typed_aggregate_return_escape_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeDirectTypedAggregateReturnEscapeContract.vj",
        "native_direct_typed_aggregate_return_escape.out");
}

TEST_CASE("native_pipeline_runs_aggregate_return_through_local_slot_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNativeAggregateReturnThroughLocalSlot.vj",
        "native_aggregate_return_through_local_slot.out");
}

TEST_CASE("native_pipeline_runs_native_interface_call_only_lifecycle_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeInterfaceCallOnlyLifecycleContract.vj",
                                   "native_interface_call_only_lifecycle.out");
}

TEST_CASE("native_pipeline_runs_cross_module_interface_dispatch_contract") {
    assert_program_builds_and_runs("tests/misc/testImportedInterfaceRuntimeDispatchContract.vj",
                                   "cross_module_interface_dispatch.out");
}

TEST_CASE("native_pipeline_runs_interface_any_roundtrip_contract") {
    assert_program_builds_and_runs("tests/misc/testInterfaceAnyRoundtripContract.vj",
                                   "interface_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_interface_any_aggregate_roundtrip_contract") {
    assert_program_builds_and_runs("tests/misc/testInterfaceAnyAggregateRoundtripContract.vj",
                                   "interface_any_aggregate_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_interface_any_nullable_roundtrip_contract") {
    assert_program_builds_and_runs("tests/misc/testInterfaceAnyNullableRoundtripContract.vj",
                                   "interface_any_nullable_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_imported_nullable_interface_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedNullableInterfaceAnyRoundtripContract.vj",
        "imported_nullable_interface_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_instantiation_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceInstantiationContract.vj",
        "generic_interface_instantiation.out");
}

TEST_CASE("native_pipeline_runs_interface_union_any_roundtrip_contract") {
    assert_program_builds_and_runs("tests/misc/testInterfaceUnionAnyRoundtripContract.vj",
                                   "interface_union_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_union_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionAnyRoundtripContract.vj",
        "generic_interface_union_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_union_int_return_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionIntReturnContract.vj",
        "generic_interface_union_int_return.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_union_generic_return_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionGenericReturnContract.vj",
        "generic_interface_union_generic_return.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_union_generic_parameter_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionGenericParameterContract.vj",
        "generic_interface_union_generic_parameter.out");
}

TEST_CASE("native_pipeline_runs_generic_interface_union_nullable_parameter_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionNullableParameterContract.vj",
        "generic_interface_union_nullable_parameter.out");
}

TEST_CASE("native_pipeline_runs_imported_nullable_generic_interface_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedNullableGenericInterfaceAnyRoundtripContract.vj",
        "imported_nullable_generic_interface_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_interface_union_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedGenericInterfaceUnionAnyRoundtripContract.vj",
        "imported_generic_interface_union_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_imported_nullable_generic_interface_union_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedNullableGenericInterfaceUnionAnyRoundtripContract.vj",
        "imported_nullable_generic_interface_union_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_interface_field_any_roundtrip_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedGenericInterfaceFieldAnyRoundtripContract.vj",
        "imported_generic_interface_field_any_roundtrip.out");
}

TEST_CASE("native_pipeline_runs_native_closure_string_return_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeClosureStringReturnContract.vj",
                                   "native_closure_string_return.out");
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_local_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionLocalContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_local.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionLocalContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_conditional_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionConditionalContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_conditional.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionConditionalContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_mutation_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionMutationContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_mutation.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionMutationContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_loop_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionLoopContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_loop.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionLoopContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_break_continue_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionBreakContinueContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_control.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionBreakContinueContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_for_range_contract") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComptimeFunctionForRangeContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "comptime_function_for_range.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testComptimeFunctionForRangeContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_pure_comptime_function_for_collection_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeFunctionForCollectionContract.vj",
                                   "comptime_function_for_collection.out");
}

TEST_CASE("native_pipeline_runs_match_literal_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testMatchLiteralLoweringContract.vj",
                                   "match_literal_lowering.out");
}

TEST_CASE("native_pipeline_runs_match_range_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testMatchRangeLoweringContract.vj",
                                   "match_range_lowering.out");
}

TEST_CASE("native_pipeline_runs_match_or_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testMatchOrLoweringContract.vj",
                                   "match_or_lowering.out");
}

TEST_CASE("native_pipeline_runs_match_guard_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testMatchGuardLoweringContract.vj",
                                   "match_guard_lowering.out");
}

TEST_CASE("native_pipeline_runs_enum_variant_match_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testEnumVariantGrammarContract.vj",
                                   "enum_variant_match_lowering.out");
}

TEST_CASE("native_pipeline_runs_nested_variant_match_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testMatchUnionPayloadNarrowingContract.vj",
                                   "nested_variant_match_lowering.out");
}

TEST_CASE("native_pipeline_runs_cross_module_variant_match_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testCrossModuleVariantMatchContract.vj",
                                   "cross_module_variant_match_lowering.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_variant_match_lowering_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumVariantMatchContract.vj",
                                   "generic_enum_variant_match_lowering.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_enum_variant_match_contract") {
    assert_program_builds_and_runs("tests/misc/testCrossModuleGenericEnumVariantMatchContract.vj",
                                   "cross_module_generic_enum_variant_match_lowering.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_shape_match_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumShapeMatchContract.vj",
                                   "generic_enum_shape_match.out");
}

TEST_CASE("native_pipeline_runs_nested_generic_enum_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedGenericEnumPatternContract.vj",
                                   "nested_generic_enum_pattern.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_destructure_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumDestructurePatternContract.vj",
                                   "generic_enum_destructure_pattern.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_struct_array_payload_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumStructArrayPayloadContract.vj",
                                   "generic_enum_struct_array_payload.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_object_json_payload_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumObjectJsonPayloadContract.vj",
                                   "generic_enum_object_json_payload.out");
}

TEST_CASE("native_pipeline_rejects_generic_enum_object_array_at_checked_type_boundary") {
    assert_program_rejected_at_checked_type_boundary(
        "tests/misc/testGenericEnumObjectArrayInferenceContract.vj",
        "generic_enum_object_array_inference.out",
        "source type graph kind is not implemented");
}

TEST_CASE("native_pipeline_infers_generic_enum_arguments_from_array_payload") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumArrayPayloadInferenceContract.vj",
                                   "generic_enum_array_payload_inference.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_literal_composition_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumLiteralCompositionContract.vj",
                                   "generic_enum_literal_composition.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_implicit_struct_literal_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumImplicitStructLiteralContract.vj",
                                   "generic_enum_implicit_struct_literal.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_inline_match_inference_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericEnumInlineMatchInferenceContract.vj",
                                   "generic_enum_inline_match_inference.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_enum_inline_match_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericEnumInlineMatchContract.vj",
        "cross_module_generic_enum_inline_match.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_enum_object_nested_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj",
        "cross_module_generic_enum_object_nested.out");
}

TEST_CASE("native_pipeline_runs_generic_enum_dynamic_object_field_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericEnumDynamicObjectFieldContract.vj",
        "generic_enum_dynamic_object_field.out");
}

TEST_CASE("native_pipeline_runs_multiline_match_guard_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testMultilineMatchGuardContract.vj",
        "multiline_match_guard.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_enum_pattern_composition_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj",
        "cross_module_generic_enum_pattern_composition.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_enum_destructure_composition_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericEnumDestructureCompositionContract.vj",
        "cross_module_generic_enum_destructure_composition.out");
}

TEST_CASE("native_pipeline_runs_cross_module_nested_generic_enum_struct_rest_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleNestedGenericEnumStructRestContract.vj",
        "cross_module_nested_generic_enum_struct_rest.out");
}

TEST_CASE("native_pipeline_runs_cross_module_nested_generic_enum_json_payload_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleNestedGenericEnumJsonPayloadContract.vj",
        "cross_module_nested_generic_enum_json_payload.out");
}

TEST_CASE("native_pipeline_runs_cross_module_nested_generic_enum_json_nested_fields_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleNestedGenericEnumJsonNestedFieldsContract.vj",
        "cross_module_nested_generic_enum_json_nested_fields.out");
}

TEST_CASE("native_pipeline_runs_struct_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testStructPatternNativeContract.vj",
                                   "struct_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_variant_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testVariantPatternNativeContract.vj",
                                   "variant_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testNamedTypePatternContract.vj",
                                   "named_type_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_alias_contract") {
    assert_program_builds_and_runs("tests/misc/testNamedTypePatternAliasContract.vj",
                                   "named_type_pattern_alias_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_union_contract") {
    assert_program_builds_and_runs("tests/misc/testNamedTypePatternUnionContract.vj",
                                   "named_type_pattern_union_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_nullable_contract") {
    assert_program_builds_and_runs("tests/misc/testNamedTypePatternNullableContract.vj",
                                   "named_type_pattern_nullable_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleContract.vj",
        "named_type_pattern_cross_module_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_union_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleUnionContract.vj",
        "named_type_pattern_cross_module_union_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_struct_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleStructContract.vj",
        "named_type_pattern_cross_module_struct_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_struct_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericStructContract.vj",
        "named_type_pattern_cross_module_generic_struct_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_nullable_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericNullableContract.vj",
        "named_type_pattern_cross_module_generic_nullable_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_union_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericUnionContract.vj",
        "named_type_pattern_cross_module_generic_union_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_nullable_union_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericNullableUnionContract.vj",
        "named_type_pattern_cross_module_generic_nullable_union_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyContract.vj",
        "named_type_pattern_cross_module_generic_any_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_mutation_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyMutationContract.vj",
        "named_type_pattern_cross_module_generic_any_mutation_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_json_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyJsonContract.vj",
        "named_type_pattern_cross_module_generic_any_json_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_aggregate_json_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyAggregateJsonContract.vj",
        "named_type_pattern_cross_module_generic_any_aggregate_json_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_struct_json_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj",
        "named_type_pattern_cross_module_generic_any_struct_json_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_clone_merge_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyCloneMergeContract.vj",
        "named_type_pattern_cross_module_generic_any_clone_merge_native.out");
}

TEST_CASE("native_pipeline_runs_named_type_pattern_cross_module_generic_any_closure_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamedTypePatternCrossModuleGenericAnyClosureContract.vj",
        "named_type_pattern_cross_module_generic_any_closure_native.out");
}

TEST_CASE("native_pipeline_runs_comptime_imported_generic_any_closure_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testComptimeImportedGenericAnyClosureContract.vj",
        "comptime_imported_generic_any_closure_native.out");
}

TEST_CASE("native_pipeline_runs_range_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testRangePatternNativeContract.vj",
                                   "range_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_or_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testOrPatternNativeContract.vj",
                                   "or_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_guard_pattern_contract") {
    assert_program_builds_and_runs("tests/misc/testGuardPatternNativeContract.vj",
                                   "guard_pattern_native.out");
}

TEST_CASE("native_pipeline_runs_identifier_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testIdentifierExpressionNativeContract.vj",
                                   "identifier_expression_native.out");
}

TEST_CASE("native_pipeline_runs_scope_access_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testScopeAccessExpressionNativeContract.vj",
                                   "scope_access_expression_native.out");
}

TEST_CASE("native_pipeline_runs_nested_module_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedModuleContract.vj",
                                   "nested_module_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_primitive_type_contract") {
    assert_program_builds_and_runs("tests/misc/testPrimitiveTypeContract.vj",
                                   "primitive_type_native.out");
}

TEST_CASE("native_pipeline_runs_array_type_contract") {
    assert_program_builds_and_runs("tests/misc/testArrayTypeContract.vj",
                                   "array_type_native.out");
}

TEST_CASE("native_pipeline_runs_function_type_callback_contract_in_vm_and_native") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testFunctionTypeCallbackNativeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testFunctionTypeCallbackNativeContract.vj",
                                   "function_type_callback_native.out");
}

TEST_CASE("native_pipeline_runs_never_type_contract_in_vm_and_native") {
    const char* command = "$VJ_VJ_BINARY run tests/misc/testNeverTypeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testNeverTypeContract.vj",
                                   "never_type_native.out");
}

TEST_CASE("native_pipeline_runs_void_type_callback_contract_in_vm_and_native") {
    const char* command = "$VJ_VJ_BINARY run tests/misc/testVoidTypeNativeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testVoidTypeNativeContract.vj",
                                   "void_type_native.out");
}

TEST_CASE("native_pipeline_runs_null_type_function_contract_in_vm_and_native") {
    const char* command = "$VJ_VJ_BINARY run tests/misc/testNullTypeNativeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testNullTypeNativeContract.vj",
                                   "null_type_native.out");
}

TEST_CASE("native_pipeline_runs_generic_pointer_reference_type_contract_in_vm_and_native") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testGenericPointerReferenceArgumentContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testGenericPointerReferenceArgumentContract.vj",
                                   "generic_pointer_reference_native.out");
}

TEST_CASE("native_pipeline_runs_primitive_type_alias_contract_in_vm_and_native") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testPrimitiveTypeAliasNativeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testPrimitiveTypeAliasNativeContract.vj",
                                   "primitive_type_alias_native.out");
}

TEST_CASE("native_pipeline_runs_tuple_runtime_contract_in_vm_and_native") {
    const char* command = "$VJ_VJ_BINARY run tests/misc/testTupleRuntimeNativeContract.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    assert_program_builds_and_runs("tests/misc/testTupleRuntimeNativeContract.vj",
                                   "tuple_runtime_native.out");
}

TEST_CASE("native_pipeline_rejects_unimplemented_numeric_conversion_calls") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testNumericConversionInvalid.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Expression is not callable") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_lambda_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testLambdaExpressionNativeContract.vj",
                                   "lambda_expression_native.out");
}

TEST_CASE("native_pipeline_runs_core_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testCoreExpressionNativeContract.vj",
                                   "core_expression_native.out");
}

TEST_CASE("native_pipeline_runs_grouping_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testGroupingExpressionNativeContract.vj",
                                   "grouping_expression_native.out");
}

TEST_CASE("native_pipeline_runs_comptime_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testComptimeExpressionNativeContract.vj",
                                   "comptime_expression_native.out");
}

TEST_CASE("native_pipeline_runs_macro_call_expression_contract") {
    assert_program_builds_and_runs("tests/misc/testMacroCallExpressionNativeContract.vj",
                                   "macro_call_expression_native.out");
}

TEST_CASE("native_pipeline_runs_expression_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testExpressionStatementNativeContract.vj",
                                   "expression_statement_native.out");
}

TEST_CASE("native_pipeline_runs_block_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testBlockStatementNativeContract.vj",
                                   "block_statement_native.out");
}

TEST_CASE("native_pipeline_runs_if_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testIfStatementNativeContract.vj",
                                   "if_statement_native.out");
}

TEST_CASE("native_pipeline_runs_while_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testWhileStatementNativeContract.vj",
                                   "while_statement_native.out");
}

TEST_CASE("native_pipeline_runs_for_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testForStatementNativeContract.vj",
                                   "for_statement_native.out");
}

TEST_CASE("native_pipeline_runs_for_in_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testForLoopContract.vj",
                                   "for_in_statement_native.out");
}

TEST_CASE("native_pipeline_runs_break_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testBreakStatementNativeContract.vj",
                                   "break_statement_native.out");
}

TEST_CASE("native_pipeline_runs_continue_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testContinueStatementNativeContract.vj",
                                   "continue_statement_native.out");
}

TEST_CASE("native_pipeline_runs_defer_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testDeferStatementNativeContract.vj",
                                   "defer_statement_native.out");
}

TEST_CASE("native_pipeline_runs_empty_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testEmptyStatementNativeContract.vj",
                                   "empty_statement_native.out");
}

TEST_CASE("native_pipeline_runs_declaration_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testDeclarationStatementNativeContract.vj",
                                   "declaration_statement_native.out");
}

TEST_CASE("native_pipeline_runs_function_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testFunctionDeclarationNativeContract.vj",
                                   "function_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_struct_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testStructDeclarationNativeContract.vj",
                                   "struct_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_enum_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testEnumDeclarationNativeContract.vj",
                                   "enum_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_std_result_representation_contract") {
    assert_program_builds_and_runs("tests/misc/testStdResultRepresentationContract.vj",
                                   "std_result_representation_native.out");
}

TEST_CASE("native_pipeline_rejects_std_result_representation_invalid") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testStdResultRepresentationInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Return type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_std_result_match_payload_invalid") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testStdResultMatchPayloadInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Enum pattern literal type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_std_result_propagation_contract") {
    assert_program_builds_and_runs("tests/misc/testStdResultPropagationContract.vj",
                                   "std_result_propagation_native.out");
}

TEST_CASE("native_pipeline_runs_std_result_serialization_contract") {
    assert_program_builds_and_runs("tests/misc/testStdResultSerializationContract.vj",
                                   "std_result_serialization_native.out");
}

TEST_CASE("native_pipeline_runs_std_result_async_contract") {
    assert_program_builds_and_runs("tests/misc/testStdResultAsyncContract.vj",
                                   "std_result_async_native.out");
}

TEST_CASE("native_pipeline_rejects_std_result_async_invalid") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testStdResultAsyncInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Enum constructor payload type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "Return type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_std_result_ignored_contract") {
    assert_program_builds_and_runs("tests/misc/testStdResultIgnoredContract.vj",
                                   "std_result_ignored_native.out");
}

TEST_CASE("native_pipeline_rejects_std_result_ignored_invalid") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testStdResultIgnoredInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Result value must be handled") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_std_result_serialization_invalid") {
    assert_program_builds_and_runs("tests/misc/testStdResultSerializationInvalid.vj",
                                   "std_result_serialization_invalid_native.out");
}

TEST_CASE("native_pipeline_rejects_std_result_propagation_invalid") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testStdResultPropagationInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Enum constructor payload type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_interface_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testInterfaceDeclarationNativeContract.vj",
                                   "interface_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_implicit_interface_method_set_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImplicitInterfaceMethodSetNativeContract.vj",
        "implicit_interface_method_set_native.out");
}

TEST_CASE("native_pipeline_runs_imported_implicit_interface_method_set_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedImplicitInterfaceMethodSetContract.vj",
        "imported_implicit_interface_method_set.out");
}

TEST_CASE("native_pipeline_runs_impl_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testImplDeclarationNativeContract.vj",
                                   "impl_declaration_native.out");
}

TEST_CASE("native_pipeline_runs_macro_declaration_contract") {
    assert_program_builds_and_runs("tests/misc/testMacroDeclarationNativeContract.vj",
                                   "macro_declaration_native.out");
}

TEST_CASE("native_pipeline_rejects_unmaterialized_comptime_inputs") {
    const char* const commands[] = {
        "$VJ_VJ_BINARY run tests/misc/testComptimeRuntimeDependencyInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testComptimeBlockInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testMethodGenericClosureComptimeInvalid.vj 2>&1",
    };
    const char* const expected[] = {
        "comptime evaluation failed: identifier is not available at compile time",
        "comptime statement blocks are not supported",
        "comptime evaluation failed: function is not available at compile time",
    };

    for (size_t i = 0; i < 3; i++) {
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(
            commands[i], &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_runs_language_macro_contract_in_vm_and_native") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroExpressionContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "language_macro_contract.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testLanguageMacroExpressionContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_language_macro_hygiene_contract_in_vm_and_native") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroHygieneContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "language_macro_hygiene.out");
    compile_program_to_executable_via_cli(
        "tests/misc/testLanguageMacroHygieneContract.vj", exe_path);

    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(
        command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    REQUIRE((native_output_len) == (0));

    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_preprocessor_language_macro_contracts_in_vm_and_native") {
    const char* const fixtures[] = {
        "tests/misc/testPreprocessorLanguageMacroComposition.vj",
        "tests/misc/testPreprocessorLanguageMacroNameCollision.vj",
    };

    for (size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); i++) {
        char vm_command[512];
        std::snprintf(vm_command, sizeof(vm_command),
                      "$VJ_VJ_BINARY run %s 2>&1", fixtures[i]);
        size_t vm_output_len = 0;
        int vm_status = 0;
        char* vm_output = read_command_output_with_status(
            vm_command, &vm_output_len, &vm_status);
        REQUIRE((vm_output != nullptr));
        REQUIRE((vm_status) == (0));
        REQUIRE((std::strstr(vm_output, "=== Run Succeeded ===") != nullptr));
        free(vm_output);

        char temp_dir[4096];

        REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
        char exe_path[512];
        build_path(exe_path, sizeof(exe_path), temp_dir, "preprocessor_language_macro.out");
        compile_program_to_executable_via_cli(fixtures[i], exe_path);

        char native_command[768];
        std::snprintf(native_command, sizeof(native_command), "\"%s\"", exe_path);
        size_t native_output_len = 0;
        int native_status = 0;
        char* native_output = read_command_output_with_status(
            native_command, &native_output_len, &native_status);
        REQUIRE((native_output != nullptr));
        REQUIRE((native_status) == (0));
        REQUIRE((native_output_len) == (0));
        free(native_output);
        cleanup_path(exe_path);
        rmdir(temp_dir);
    }
}

TEST_CASE("native_pipeline_runs_power_operator_contract_in_vm_and_native") {
    size_t vm_output_len = 0;
    int vm_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testOperatorPowerContract.vj 2>&1",
        &vm_output_len, &vm_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_status) == (0));
    free(vm_output);
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "power_contract.out");
    compile_program_to_executable_via_cli("tests/misc/testOperatorPowerContract.vj", exe_path);
    char command[768];
    std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    int native_status = 0;
    char* native_output = read_command_output_with_status(command, &native_output_len, &native_status);
    REQUIRE((native_output != nullptr));
    REQUIRE((native_status) == (0));
    free(native_output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_runs_mutating_operator_contracts_in_vm_and_native") {
    const char* const fixtures[] = {
        "tests/misc/testExecutableOperatorMatrixContract.vj",
        "tests/misc/testOperatorOverloadContract.vj",
        "tests/misc/testGenericOperatorOverloadContract.vj",
        "tests/misc/testImplOperatorOverloadContract.vj",
        "tests/misc/testImportedOperatorOverloadContract.vj",
        "tests/misc/testCompoundModuloAssignmentContract.vj",
        "tests/misc/testIncrementDecrementContract.vj",
        "tests/misc/testNullCoalesceContract.vj",
        "tests/misc/testOptionalChainContract.vj",
        "tests/misc/testElvisOperatorContract.vj",
    };
    for (size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); i++) {
        char vm_command[512];
        std::snprintf(vm_command, sizeof(vm_command),
                      "$VJ_VJ_BINARY run %s 2>&1", fixtures[i]);
        size_t vm_output_len = 0;
        int vm_status = 0;
        char* vm_output = read_command_output_with_status(
            vm_command, &vm_output_len, &vm_status);
        REQUIRE((vm_output != nullptr));
        REQUIRE((vm_status) == (0));
        free(vm_output);

        char temp_dir[4096];

        REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
        char exe_path[512];
        build_path(exe_path, sizeof(exe_path), temp_dir, "mutating_operator.out");
        compile_program_to_executable_via_cli(fixtures[i], exe_path);
        char command[768];
        std::snprintf(command, sizeof(command), "\"%s\"", exe_path);
        size_t native_output_len = 0;
        int native_status = 0;
        char* native_output = read_command_output_with_status(
            command, &native_output_len, &native_status);
        REQUIRE((native_output != nullptr));
        REQUIRE((native_status) == (0));
        free(native_output);
        cleanup_path(exe_path);
        rmdir(temp_dir);
    }
}

TEST_CASE("native_pipeline_rejects_reserved_operator_contracts") {
    const char* const fixtures[] = {
        "tests/misc/testRangeReservedInvalid.vj",
        "tests/misc/testInclusiveRangeReservedInvalid.vj",
        "tests/misc/testPointerValueOperatorsReservedInvalid.vj",
        "tests/misc/testDereferenceValueOperatorReservedInvalid.vj",
        "tests/misc/testReservedKeywordExpressionInvalid.vj",
        "tests/misc/testTypeofExpressionReservedInvalid.vj",
        "tests/misc/testDeleteExpressionReservedInvalid.vj",
        "tests/misc/testInstanceofExpressionReservedInvalid.vj",
        "tests/misc/testIncrementMemberInvalid.vj",
        "tests/misc/testOperatorWrongArityInvalid.vj",
        "tests/misc/testOperatorComparisonReturnInvalid.vj",
        "tests/misc/testOperatorDefaultParameterInvalid.vj",
        "tests/misc/testTopLevelOperatorInvalid.vj",
        "tests/misc/testOperatorIndexAssignmentInvalid.vj",
        "tests/misc/testOperatorArityOverloadInvalid.vj",
        "tests/misc/testNullableOperatorOverloadInvalid.vj",
        "tests/misc/testUnionOperatorOverloadInvalid.vj",
        "tests/misc/testCompoundOperatorUseInvalid.vj",
    };
    const char* const expected[] = {
        "range expressions are reserved",
        "range expressions are reserved",
        "address-of and dereference expressions are reserved",
        "address-of and dereference expressions are reserved",
        "typeof, new, and delete expressions are reserved",
        "typeof, new, and delete expressions are reserved",
        "typeof, new, and delete expressions are reserved",
        "instanceof expressions are reserved",
        "increment and decrement currently require a variable identifier",
        "Binary operator overload requires self and one operand",
        "Comparison and logical-not operator overloads must return bool",
        "Operator overload parameters cannot be defaulted or variadic",
        "Operator overloads must be declared inside a struct or impl",
        "Overloaded index access is read-only until an index-set operator contract exists",
        "Duplicate operator declaration for this type; operator overloading by arity or parameter type is not supported",
        "Invalid operand types for binary operator",
        "Invalid operand types for binary operator",
        "Compound assignment is not defined for overloaded struct operators",
    };
    for (size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); i++) {
        char command[512];
        std::snprintf(command, sizeof(command),
                      "$VJ_VJ_BINARY run %s 2>&1", fixtures[i]);
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(command, &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_rejects_unimplemented_named_arguments") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testNamedArgumentsInvalid.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Expected ')' after call arguments") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_unresolved_defer_body") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testDeferSemanticInvalid.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Undefined variable") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_unknown_type_at_ir_boundary") {
    const char* command =
        "$VJ_VJ_BINARY run tests/misc/testUnknownTypeNativeInvalid.vj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Undefined parameter type") != nullptr));
    REQUIRE((std::strstr(output, "Unknown type name:") == nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_invalid_generic_type_arity") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericTypeCompositionInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Generic type 'TypeBox' expects exactly 1 type argument, got 2") !=
                nullptr));
    REQUIRE((std::strstr(output, "Undefined parameter type") == nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_imported_invalid_generic_type_arity") {
    const char* command =
        "$VJ_VJ_BINARY build tests/bugs/testImportedGenericArityInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Generic type 'TypeBox' expects exactly 1 type argument, got 2") !=
                nullptr));
    REQUIRE((std::strstr(output, "Undefined parameter type") == nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_generic_alias_default_constraint_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericAliasDefaultConstraintValid.vj",
                                   "generic_alias_default_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_invalid_generic_alias_default_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericAliasDefaultConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'int' does not satisfy constraint 'NonPrimitive'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_generic_interface_default_constraint_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericInterfaceDefaultConstraintValid.vj",
                                   "generic_interface_default_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_invalid_generic_interface_default_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericInterfaceDefaultConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'int' does not satisfy constraint 'NonPrimitive'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_generic_interface_union_any_constraint_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceUnionAnyConstraintValid.vj",
        "generic_interface_union_any_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_generic_interface_union_any_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericInterfaceUnionAnyConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'bool' does not satisfy constraint") != nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_generic_interface_nullable_constraint_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericInterfaceNullableConstraintValid.vj",
        "generic_interface_nullable_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_generic_interface_nullable_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericInterfaceNullableConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'bool' does not satisfy constraint 'int?'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_nullable_default_for_non_nullable_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testGenericInterfaceNonNullableConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'int?' does not satisfy constraint 'int'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_imported_generic_interface_default_constraint_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testImportedGenericInterfaceDefaultConstraintValid.vj",
        "imported_generic_interface_default_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_imported_generic_interface_default_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testImportedGenericInterfaceDefaultConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'int' does not satisfy constraint 'NonPrimitive'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_reexported_generic_interface_default_constraint_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testReexportedGenericInterfaceDefaultConstraintValid.vj",
        "reexported_generic_interface_default_constraint_native.out");
}

TEST_CASE("native_pipeline_runs_namespace_reexported_generic_interface_default_constraint_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamespaceReexportedGenericInterfaceDefaultConstraintValid.vj",
        "namespace_reexported_generic_interface_default_constraint_native.out");
}

TEST_CASE("native_pipeline_rejects_reexported_generic_interface_default_constraint") {
    const char* command =
        "$VJ_VJ_BINARY build tests/misc/testReexportedGenericInterfaceDefaultConstraintInvalid.vj --emit obj 2>&1";
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Default type 'int' does not satisfy constraint 'NonPrimitive'") !=
                nullptr));
    REQUIRE((std::strstr(output, "=== Build Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_invalid_binding_patterns") {
    const char* const fixtures[] = {
        "tests/misc/testRefutableAssignmentPatternInvalid.vj",
        "tests/misc/testDuplicateBindingPatternInvalid.vj",
        "tests/misc/testRefutableDeclarationPatternInvalid.vj",
        "tests/misc/testRefutableForInPatternInvalid.vj",
        "tests/misc/testImmutableBindingPatternAssignmentInvalid.vj",
        "tests/misc/testDuplicateForInPatternInvalid.vj",
        "tests/misc/testTypedStructPatternMismatchInvalid.vj",
    };
    const char* const expected[] = {
        "Only identifier, wildcard, array, tuple, and struct patterns are valid assignment targets",
        "Duplicate binding name in destructuring declaration",
        "Refutable patterns are not valid destructuring declarations",
        "Refutable patterns are not valid for-in bindings",
        "Cannot assign to immutable binding 'value'",
        "Duplicate binding name in for-in pattern",
        "Struct binding pattern expects 'Point'",
    };

    for (size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); i++) {
        char command[512];
        std::snprintf(command, sizeof(command),
                      "$VJ_VJ_BINARY run %s 2>&1", fixtures[i]);
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(command, &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_rejects_invalid_array_literal_contracts") {
    const char* const commands[] = {
        "$VJ_VJ_BINARY run tests/misc/testFixedArrayLengthMismatchInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testArrayElementTypeMismatchInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/bugs/testArrayLiteralSpreadInvalid.vj 2>&1",
    };
    const char* const expected[] = {
        "Initializer type does not match declared type",
        "Array element type mismatch: expected int, got string",
        "Array literal spread requires an array value",
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(commands[i], &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_preserves_composed_literal_diagnostics") {
    const char* const commands[] = {
        "$VJ_VJ_BINARY run tests/misc/testComposedLiteralParserInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testComposedArrayLiteralInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testComposedScalarLiteralInvalid.vj 2>&1",
    };
    const char* const expected[] = {
        "Expected ']' after array type",
        "Array element type mismatch: expected Scalar, got bool",
        "Field type mismatch: expected Scalar?, got [int]",
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(commands[i], &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_rejects_top_level_destructuring_in_ir") {
    const char* source_path = "tests/misc/testTopLevelDestructuringNativeInvalid.vj";
    std::string const output_path =
        (vj::test::module_temp_root() / "native_top_level_destructuring_invalid.out").string();
    char command[2048];
    std::snprintf(command, sizeof(command),
                  "cd \"$VJ_GA_TEST_SOURCE_ROOT\" && \"$VJ_VJ_BINARY\" build %s --emit executable -o \"%s\" 2>&1",
                  source_path, output_path.c_str());
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(command, &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "Top-level destructuring declarations are not supported by native IR") !=
                nullptr));
    free(output);
    cleanup_path(output_path.c_str());
}

TEST_CASE("native_pipeline_runs_native_untyped_exception_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeExceptionsSupported.vj",
                                   "native_untyped_exception.out");
}

TEST_CASE("native_pipeline_runs_vm_untyped_exception_value_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTryCatchAnyValueContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_string_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchStringContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_catch_chain_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchChainContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_union_nullable_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchUnionNullableContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_applied_union_nullable_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchAppliedUnionNullableContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_dynamic_any_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchDynamicAnyContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);

    output_len = 0;
    status = 0;
    output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchDynamicAnyContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "Cache hit") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_nested_applied_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchNestedAppliedContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_catch_rethrow_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchRethrowContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_primitive_values_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchPrimitiveValuesContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_user_struct_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchUserStructContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_imported_struct_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchImportedStructContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_generic_struct_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchGenericTypeExprContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_vm_typed_imported_generic_struct_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchImportedGenericContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_native_typed_string_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchStringContract.vj",
                                   "native_typed_string_catch.out");
}

TEST_CASE("native_pipeline_runs_native_typed_union_nullable_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchUnionNullableContract.vj",
                                   "native_typed_union_nullable_catch.out");
}

TEST_CASE("native_pipeline_runs_native_typed_applied_union_nullable_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchAppliedUnionNullableContract.vj",
                                   "native_typed_applied_union_nullable_catch.out");
}

TEST_CASE("native_pipeline_runs_native_typed_dynamic_any_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchDynamicAnyContract.vj",
                                   "native_typed_dynamic_any_catch.out");
}

TEST_CASE("native_pipeline_runs_native_typed_nested_applied_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchNestedAppliedContract.vj",
                                   "native_typed_nested_applied_catch.out");
}

TEST_CASE("native_pipeline_runs_native_generic_struct_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchGenericTypeExprContract.vj",
                                   "native_generic_struct_catch.out");
}

TEST_CASE("native_pipeline_runs_native_imported_generic_struct_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchImportedGenericContract.vj",
                                   "native_imported_generic_struct_catch.out");
}

TEST_CASE("native_pipeline_runs_native_reexported_generic_alias_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchReexportedGenericAliasContract.vj",
                                   "native_reexported_generic_alias_catch.out");
}

TEST_CASE("native_pipeline_runs_vm_typed_multi_hop_reexport_catch_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testTypedCatchMultiHopReexportContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_native_typed_multi_hop_reexport_catch_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchMultiHopReexportContract.vj",
                                   "native_typed_multi_hop_reexport_catch.out");
}

TEST_CASE("native_pipeline_runs_native_typed_primitive_values_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchPrimitiveValuesContract.vj",
                                   "native_typed_primitive_values.out");
}

TEST_CASE("native_pipeline_runs_native_return_from_catch_finally_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeReturnFromCatchFinallyContract.vj",
                                   "native_return_from_catch_finally.out");
}

TEST_CASE("native_pipeline_runs_native_nested_rethrow_contract") {
    assert_program_builds_and_runs("tests/misc/testTypedCatchRethrowContract.vj",
                                   "native_nested_rethrow.out");
}

TEST_CASE("native_pipeline_runs_native_finally_rethrow_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeFinallyRethrowContract.vj",
                                   "native_finally_rethrow.out");
}

TEST_CASE("native_pipeline_runs_native_nested_finally_control_flow_contract") {
    assert_program_builds_and_runs("tests/misc/testNativeNestedFinallyControlFlowContract.vj",
                                   "native_nested_finally_control_flow.out");
}

TEST_CASE("native_pipeline_runs_defer_try_finally_contract") {
    assert_program_builds_and_runs("tests/misc/testDeferTryFinallyContract.vj",
                                   "defer_try_finally.out");
}

TEST_CASE("native_pipeline_runs_defer_control_flow_contract") {
    assert_program_builds_and_runs("tests/misc/testDeferControlFlowContract.vj",
                                   "defer_control_flow.out");
}

TEST_CASE("native_pipeline_runs_defer_closure_imported_contract") {
    assert_program_builds_and_runs("tests/misc/testDeferClosureImportedContract.vj",
                                   "defer_closure_imported.out");
}

TEST_CASE("native_pipeline_runs_canonical_destructuring_assignment_contract") {
    assert_program_builds_and_runs("tests/misc/testCanonicalDestructuringAssignmentContract.vj",
                                   "canonical_destructuring_assignment.out");
}

TEST_CASE("native_pipeline_runs_declaration_destructuring_contract") {
    assert_program_builds_and_runs("tests/misc/testDeclarationDestructuringContract.vj",
                                   "declaration_destructuring.out");
}

TEST_CASE("native_pipeline_runs_array_literal_composition_contract") {
    assert_program_builds_and_runs("tests/misc/testArrayLiteralCompositionContract.vj",
                                   "array_literal_composition.out");
}

TEST_CASE("native_pipeline_runs_runtime_indexed_any_struct_field_contract") {
    assert_program_builds_and_runs("tests/bugs/testAnyStructRuntimeFieldNameContract.vj",
                                   "any_struct_runtime_field.out");
}

TEST_CASE("native_pipeline_runs_object_literal_composition_contract") {
    assert_program_builds_and_runs("tests/misc/testObjectLiteralCompositionContract.vj",
                                   "object_literal_composition.out");
}

TEST_CASE("native_pipeline_runs_cross_module_clone_merge_ownership_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleCloneMergeOwnership.vj",
                                   "cross_module_clone_merge_ownership.out");
}

TEST_CASE("native_pipeline_runs_cross_module_json_cycle_boundary_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleJsonCycleBoundary.vj",
                                   "cross_module_json_cycle_boundary.out");
}

TEST_CASE("native_pipeline_runs_cross_module_nested_any_aggregate_transport_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleDynamicStateMutation.vj",
                                   "cross_module_nested_any_aggregate_transport.out");
}

TEST_CASE("native_pipeline_runs_cross_module_heterogeneous_aggregate_contract") {
    assert_program_builds_and_runs(
        "tests/bugs/testCrossModuleHeterogeneousAggregateContract.vj",
        "cross_module_heterogeneous_aggregate.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_nullable_union_aggregate_contract") {
    assert_program_builds_and_runs("tests/bugs/testCrossModuleGenericAggregateContract.vj",
                                   "cross_module_generic_nullable_union_aggregate.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_higher_order_inference_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericHigherOrderInferenceContract.vj",
        "cross_module_generic_higher_order_inference.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_nullable_union_higher_order_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj",
        "cross_module_generic_nullable_union_higher_order.out");
}

TEST_CASE("native_pipeline_runs_generic_nullable_array_any_contract") {
    assert_program_builds_and_runs("tests/bugs/testGenericNullableArrayAnyContract.vj",
                                   "generic_nullable_array_any.out");
}

TEST_CASE("native_pipeline_runs_generic_nullable_union_array_any_contract") {
    assert_program_builds_and_runs("tests/bugs/testGenericNullableUnionArrayAnyContract.vj",
                                   "generic_nullable_union_array_any.out");
}

TEST_CASE("native_pipeline_runs_generic_object_literal_boundary_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericObjectLiteralBoundaryContract.vj",
                                   "generic_object_literal_boundary.out");
}

TEST_CASE("native_pipeline_runs_cross_module_generic_object_literal_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testCrossModuleGenericObjectLiteralContract.vj",
        "cross_module_generic_object_literal.out");
}

TEST_CASE("native_pipeline_runs_import_binding_contract") {
    assert_program_builds_and_runs("tests/misc/testImportBindingContract.vj",
                                   "import_binding_contract.out");
}

TEST_CASE("native_pipeline_rejects_reserved_use_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testUseReservedInvalid.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "'use' declarations are reserved but not supported") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_collections_public_contract") {
    assert_program_builds_and_runs("tests/misc/testCollectionsPublicContract.vj",
                                   "collections_public_contract.out");
}

TEST_CASE("native_pipeline_runs_computed_index_nullable_narrowing_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testComputedIndexNullableNarrowingContract.vj",
        "computed_index_nullable_narrowing.out");
}

TEST_CASE("native_pipeline_rejects_computed_index_nullable_narrowing_mismatch") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testComputedIndexNullableNarrowingInvalid.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Return type mismatch") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_invalid_dynamic_index_key") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testDynamicIndexKeyInvalid.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output,
                            "index access on any requires narrowing to object") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_duplicate_object_key") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testDuplicateObjectKeyInvalid.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status != 0));
    REQUIRE((std::strstr(output, "Duplicate object key 'name'") != nullptr));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
    free(output);
}

TEST_CASE("native_pipeline_rejects_invalid_language_macro_contracts") {
    const char* const commands[] = {
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroUndefinedInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroArityInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroBodyInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroRecursionInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroMutualRecursionInvalid.vj 2>&1",
        "$VJ_VJ_BINARY run tests/misc/testLanguageMacroImportedInvalid.vj 2>&1",
    };
    const char* const expected[] = {
        "undefined language macro",
        "language macro argument count mismatch",
        "Language macro body must contain exactly one expression",
        "language macro expansion depth exceeded: recurse -> recurse",
        "language macro expansion depth exceeded: first -> second -> first",
        "undefined language macro",
    };

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        size_t output_len = 0;
        int status = 0;
        char* output = read_command_output_with_status(
            commands[i], &output_len, &status);
        REQUIRE((output != nullptr));
        REQUIRE((status != 0));
        REQUIRE((std::strstr(output, expected[i]) != nullptr));
        REQUIRE((std::strstr(output, "=== Run Succeeded ===") == nullptr));
        free(output);
    }
}

TEST_CASE("native_pipeline_resets_mutable_locals_on_every_call") {
    size_t vm_output_len = 0;
    int vm_exit_status = 0;
    char* vm_output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/bugs/testRepeatedMutableLocalReset.vj 2>&1",
        &vm_output_len, &vm_exit_status);
    REQUIRE((vm_output != nullptr));
    REQUIRE((vm_exit_status) == (0));
    free(vm_output);

    char temp_dir[4096];

    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "mutable_local_reset.out");
    compile_program_to_executable_via_cli(
        "tests/bugs/testRepeatedMutableLocalReset.vj", exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t native_output_len = 0;
    char* native_output = read_command_output(command, &native_output_len);
    REQUIRE((native_output != nullptr));
    free(native_output);

    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_preserves_mutable_closure_captures") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "mutable_closure_capture.out");
    compile_program_to_executable_via_cli(
        "tests/bugs/testMutableClosureCapture.vj", exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    if (output && exit_status != 0) {
        std::printf("\n    program failed (%d): %.*s\n", exit_status,
                    static_cast<int>(output_len), output);
    }
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    free(output);

    cleanup_path(exe_path);
    rmdir(temp_dir);
}

TEST_CASE("native_pipeline_preserves_const_expression_values") {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, "const_expression.out");
    compile_program_to_executable_via_cli("tests/bugs/testConstContract.vj", exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t output_len = 0;
    char* output = read_command_output(command, &output_len);
    REQUIRE((output != nullptr));
    free(output);

    cleanup_path(exe_path);
    rmdir(temp_dir);
}

void assert_program_builds_and_runs(const char* source_path, const char* output_name,
                                   const char* required_output) {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    char exe_path[512];
    build_path(exe_path, sizeof(exe_path), temp_dir, output_name);
    compile_program_to_executable_via_cli(source_path, exe_path);

    char command[768];
    snprintf(command, sizeof(command), "\"%s\"", exe_path);
    size_t output_len = 0;
    int exit_status = 0;
    char* output = read_command_output_with_status(command, &output_len, &exit_status);
    if (output && exit_status != 0) {
        std::printf("\n    program failed (%d): %.*s\n", exit_status,
                    static_cast<int>(output_len), output);
    }
    REQUIRE((output != nullptr));
    REQUIRE((exit_status) == (0));
    if (required_output) REQUIRE((std::strstr(output, required_output) != nullptr));
    free(output);
    cleanup_path(exe_path);
    rmdir(temp_dir);
}

void assert_program_source_and_vjp_match(const char* source_path, const char* output_name,
                                         const char* required_output) {
    char temp_dir[4096];
    REQUIRE(make_module_temp_dir(temp_dir, sizeof(temp_dir)));
    struct Cleanup final {
        const char* temp_dir = nullptr;
        std::string vjp_path;
        std::string manifest_path;
        char* build_output = nullptr;
        char* source_output = nullptr;
        char* vjp_output = nullptr;
        ~Cleanup() {
            free(build_output);
            free(source_output);
            free(vjp_output);
            cleanup_path(vjp_path.c_str());
            cleanup_path(manifest_path.c_str());
            if (temp_dir) rmdir(temp_dir);
        }
    } cleanup{temp_dir};
    const char* source_root = std::getenv("VJ_GA_TEST_SOURCE_ROOT");
    const std::filesystem::path source_file = std::filesystem::path(
        source_root && *source_root ? source_root : ".") / source_path;
    const std::string absolute_source_path = source_file.string();
    char vjp_name[256];
    REQUIRE(std::snprintf(vjp_name, sizeof(vjp_name), "%s.vjp", output_name) > 0);
    char vjp_path[512];
    build_path(vjp_path, sizeof(vjp_path), temp_dir, vjp_name);
    cleanup.vjp_path = vjp_path;
    char manifest_path[520];
    REQUIRE(std::snprintf(manifest_path, sizeof(manifest_path), "%s.manifest", vjp_path) > 0);
    cleanup.manifest_path = manifest_path;

    char command[4096];
    const int build_command_length = std::snprintf(command, sizeof(command),
        "\"$VJ_VJ_BINARY\" build \"%s\" --emit program -o \"%s\"",
        absolute_source_path.c_str(), vjp_path);
    REQUIRE((build_command_length > 0 &&
        static_cast<std::size_t>(build_command_length) < sizeof(command)));
    size_t build_output_len = 0;
    int build_status = 0;
    char* build_output = read_command_output_with_status(command, &build_output_len, &build_status);
    cleanup.build_output = build_output;
    REQUIRE((build_output != nullptr));
    if (build_status != 0) {
        std::printf("\n    VJP build failed (%d): %.*s\n", build_status,
                    static_cast<int>(build_output_len), build_output);
    }
    REQUIRE((build_status) == (0));

    const int source_command_length = std::snprintf(command, sizeof(command),
        "\"$VJ_VJ_BINARY\" run \"%s\"", absolute_source_path.c_str());
    REQUIRE((source_command_length > 0 &&
        static_cast<std::size_t>(source_command_length) < sizeof(command)));
    size_t source_output_len = 0;
    int source_status = 0;
    char* source_output = read_command_output_with_status(command, &source_output_len, &source_status);
    cleanup.source_output = source_output;
    REQUIRE((source_output != nullptr));
    if (source_status != 0) {
        std::printf("\n    source run failed (%d): %.*s\n", source_status,
                    static_cast<int>(source_output_len), source_output);
    }
    REQUIRE((source_status) == (0));

    const int vjp_command_length = std::snprintf(command, sizeof(command),
        "\"$VJ_VJ_BINARY\" run \"%s\"", vjp_path);
    REQUIRE((vjp_command_length > 0 &&
        static_cast<std::size_t>(vjp_command_length) < sizeof(command)));
    size_t vjp_output_len = 0;
    int vjp_status = 0;
    char* vjp_output = read_command_output_with_status(command, &vjp_output_len, &vjp_status);
    cleanup.vjp_output = vjp_output;
    REQUIRE((vjp_output != nullptr));
    if (vjp_status != 0) {
        std::printf("\n    VJP run failed (%d): %.*s\n", vjp_status,
                    static_cast<int>(vjp_output_len), vjp_output);
    }
    REQUIRE((vjp_status) == (0));
    if (source_output_len != vjp_output_len ||
        std::memcmp(source_output, vjp_output, source_output_len) != 0) {
        std::printf("\n    source/VJP output differs\n    source: %.*s\n    VJP: %.*s\n",
                    static_cast<int>(source_output_len), source_output,
                    static_cast<int>(vjp_output_len), vjp_output);
    }
    CHECK((source_output_len) == (vjp_output_len));
    CHECK((source_output_len == vjp_output_len &&
        std::memcmp(source_output, vjp_output, source_output_len) == 0));
    if (required_output) CHECK((std::strstr(source_output, required_output) != nullptr));
}

TEST_CASE("native_pipeline_runs_process_contracts") {
    assert_program_builds_and_runs("tests/misc/testProcessBasic.vj",
                                   "process_basic.out");
    assert_program_builds_and_runs("tests/misc/testProcessNegative.vj",
                                   "process_negative.out");
    assert_program_builds_and_runs("tests/misc/testProcessChannel.vj",
                                   "process_channel.out");
    assert_program_builds_and_runs("tests/misc/testNetServerPollOption.vj",
                                   "net_server_poll_option.out");
    assert_program_builds_and_runs("tests/misc/testProcessShellRejection.vj",
                                   "process_shell_rejection.out");
}

TEST_CASE("native_pipeline_runs_default_parameter_contract") {
    assert_program_builds_and_runs("tests/misc/testDefaultParameterContract.vj",
                                   "default_parameter.out");
}

TEST_CASE("native_pipeline_runs_generic_pair_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericPairNativeContract.vj",
                                   "generic_pair.out");
}

TEST_CASE("native_pipeline_runs_generic_alias_impl_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericAliasImplNativeContract.vj",
                                   "generic_alias_impl.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_alias_impl_contract") {
    assert_program_builds_and_runs("tests/misc/testImportedGenericAliasImplNativeContract.vj",
                                   "imported_generic_alias_impl.out");
}

TEST_CASE("native_pipeline_runs_namespace_imported_generic_alias_impl_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamespaceImportedGenericAliasImplNativeContract.vj",
        "namespace_imported_generic_alias_impl.out");
}

TEST_CASE("native_pipeline_runs_reexported_generic_alias_impl_contract") {
    assert_program_builds_and_runs("tests/misc/testReexportedGenericAliasImplNativeContract.vj",
                                   "reexported_generic_alias_impl.out");
}

TEST_CASE("native_pipeline_runs_namespace_reexported_generic_alias_impl_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testNamespaceReexportedGenericAliasImplNativeContract.vj",
        "namespace_reexported_generic_alias_impl.out");
}

TEST_CASE("native_pipeline_runs_generic_type_composition_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericTypeCompositionContract.vj",
                                   "generic_type_composition.out");
}

TEST_CASE("native_pipeline_runs_generic_nullable_array_inference_contract") {
    assert_program_builds_and_runs(
        "tests/misc/testGenericNullableArrayInferenceContract.vj",
        "generic_nullable_array_inference.out");
}

TEST_CASE("native_pipeline_runs_generic_impl_semantic_contract") {
    assert_program_builds_and_runs("tests/misc/testGenericImplSemanticContract.vj",
                                   "generic_impl_semantic.out");
}

TEST_CASE("native_pipeline_runs_imported_generic_impl_semantic_contract") {
    assert_program_builds_and_runs("tests/misc/testImportedGenericImplSemanticContract.vj",
                                   "imported_generic_impl_semantic.out");
}

TEST_CASE("native_pipeline_runs_namespace_imported_generic_impl_semantic_contract") {
    assert_program_builds_and_runs("tests/misc/testNamespaceImportedGenericImplSemanticContract.vj",
                                   "namespace_imported_generic_impl_semantic.out");
}

TEST_CASE("native_pipeline_packages_variadic_callback_arguments") {
    assert_program_builds_and_runs("tests/misc/testVariadicCallbackContract.vj",
                                   "variadic_callback.out");
}

TEST_CASE("native_pipeline_binds_json_value_type_without_other_json_operations") {
    assert_program_source_and_vjp_match("tests/misc/testJsonValueTypeOnlyContract.vj",
                                        "json_value_type_only", "json-value-type-pass");
}

TEST_CASE("native_pipeline_packages_static_variadic_arguments") {
    assert_program_source_and_vjp_match("tests/misc/testVariadicStaticContract.vj",
                                        "variadic_static", "variadic-static-pass");
}

TEST_CASE("native_pipeline_packages_generated_variadic_rest_layout") {
    assert_program_source_and_vjp_match("tests/misc/testVariadicGeneratedRestContract.vj",
                                        "variadic_generated_rest", nullptr);
}

TEST_CASE("native_pipeline_packages_named_variadic_dispatch_arguments") {
    assert_program_builds_and_runs("tests/express/testDispatchNamedVariadicContract.vj",
                                   "variadic_dispatch.out");
}

TEST_CASE("native_pipeline_runs_this_receiver_contract") {
    assert_program_builds_and_runs("tests/misc/testThisReceiverContract.vj",
                                   "this_receiver.out");
}

TEST_CASE("native_pipeline_runs_nested_module_this_receiver_contract") {
    assert_program_builds_and_runs("tests/misc/testNestedModuleThisReceiverContract.vj",
                                   "nested_module_this_receiver.out");
}

TEST_CASE("native_pipeline_runs_vm_any_struct_array_boxing_contract") {
    size_t output_len = 0;
    int status = 0;
    char* output = read_command_output_with_status(
        "$VJ_VJ_BINARY run tests/misc/testAnyStructArrayBoxingContract.vj 2>&1",
        &output_len, &status);
    REQUIRE((output != nullptr));
    REQUIRE((status) == (0));
    REQUIRE((std::strstr(output, "=== Run Succeeded ===") != nullptr));
    free(output);
}

TEST_CASE("native_pipeline_runs_native_any_struct_array_boxing_contract") {
    assert_program_builds_and_runs("tests/misc/testAnyStructArrayBoxingContract.vj",
                                   "native_any_struct_array_boxing.out");
}

TEST_CASE("native_pipeline_runs_string_interpolation_contract") {
    assert_program_builds_and_runs("tests/misc/testStringInterpolationCompositeContract.vj",
                                   "string_interpolation.out");
}

TEST_CASE("native_pipeline_runs_string_index_contract") {
    assert_program_builds_and_runs("tests/misc/testStringIndexNativeContract.vj",
                                   "string_index.out");
}

TEST_CASE("native_pipeline_runs_inline_union_type_contract") {
    assert_program_builds_and_runs("tests/misc/testInlineUnionTypeNativeContract.vj",
                                   "inline_union_type.out");
}

TEST_CASE("native_pipeline_runs_return_statement_contract") {
    assert_program_builds_and_runs("tests/misc/testReturnStatementNativeContract.vj",
                                   "return_statement.out");
}

TEST_CASE("native_pipeline_runs_struct_loop_field_writeback") {
    assert_program_builds_and_runs("tests/bugs/testNativeStructLoopFieldUpdate.vj",
                                   "struct_loop_field_writeback.out");
}

TEST_CASE("native_pipeline_runs_named_struct_export_boundary") {
    assert_program_builds_and_runs("tests/bugs/testNativeNamedStructDispatch.vj",
                                   "named_struct_export_boundary.out");
}

} // namespace

// NOLINTEND(readability-function-size)
// NOLINTEND(cert-env33-c)
// NOLINTEND(concurrency-mt-unsafe)
