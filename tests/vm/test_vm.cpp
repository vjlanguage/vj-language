/**
 * @file test_vm.cpp
 * @brief Tests for VJ Virtual Machine
 */

// The standalone VM test runner deliberately terminates the process from its
// assertion macro on failure; this is a serialized test-harness boundary.
// NOLINTBEGIN(concurrency-mt-unsafe)

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <limits>
#include <atomic>
#include <barrier>
#include <thread>
#include <chrono>
#include <algorithm>
#include <new>
#include "semantic/builtin_contract_types.hpp"

#include "vj/value.hpp"
#include "vj/value_memory_impl.hpp"
#include "vj/mem_profile.hpp"
#include "vj/value_gc_impl.hpp"
#include "vj/value_objects_impl.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"
#include "vj/gc_diagnostics.hpp"
#include "vj/vm_stdlib_string_impl.hpp"
#include "vj/vm_stdlib_json_impl.hpp"
#include "vj/vm_stdlib_array_impl.hpp"
#include "vj/types.hpp"
#include "vj/json.hpp"
#include "vj/stack.hpp"
#include "vj/async.hpp"
#include "vj/async_view.hpp"
#include "vj/interpreter.hpp"
#include "vj/exceptions.hpp"
#include "vj/bytecode.hpp"
#include "vj/baseline_compiler.hpp"
#include "vj/mid_tier_compiler.hpp"
#include "vj/vm_call_value_impl.hpp"
#include "vj/runtime_feedback.hpp"
#include "vj/shape.hpp"
#include "vj/vm_module_impl.hpp"
#include "vj/vm_closure_impl.hpp"
#include "vj/io.hpp"
#include "vj/runtime/vj_native_dispatch_impl.hpp"

#include "../../src/utils/vj_alloc.hpp"
#include "heap_failure_support.hpp"
#include "../../src/semantic/net_http_builtin_contracts.hpp"
#include "../../src/semantic/json_builtin_contracts.hpp"
#include "../../src/semantic/fs_builtin_contracts.hpp"
#include "../../src/vm/vm_stdlib.hpp"

// Test-only observation of ordinary C++ allocations. Managed-value byte
// accounting cannot see the temporary std::vector used by compiled calls.
static thread_local bool observe_cpp_allocations = false;
static thread_local size_t observed_cpp_allocations = 0;

void* operator new(std::size_t size) {
    void* memory = std::malloc(size ? size : 1);
    if (!memory) std::abort();
    if (observe_cpp_allocations) ++observed_cpp_allocations;
    return memory;
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }


// ============================================================================
// Opcode Compatibility - use BC_* from bytecode.hpp
// ============================================================================

#define OP_NOP          BC_NOP
#define OP_POP          BC_POP
#define OP_DUP          BC_DUP
#define OP_DUP2         BC_DUP2
#define OP_SWAP         BC_SWAP

#define OP_NULL         BC_CONST_NULL
#define OP_TRUE         BC_CONST_TRUE
#define OP_FALSE        BC_CONST_FALSE
#define OP_CONST        BC_CONST
#define OP_CONST_LONG   BC_CONST_W

// Use CONST_I8 for small int literals in tests
#define OP_INT_0        0xE8
#define OP_INT_1        0xE9
#define OP_INT_2        0xEA
#define OP_INT_N1       0xEB

#define OP_LOAD_LOCAL   BC_LOAD_LOCAL
#define OP_STORE_LOCAL  BC_STORE_LOCAL
#define OP_LOAD_LOCAL_0 BC_LOAD_LOCAL_0
#define OP_LOAD_LOCAL_1 BC_LOAD_LOCAL_1
#define OP_LOAD_LOCAL_2 BC_LOAD_LOCAL_2
#define OP_LOAD_LOCAL_3 BC_LOAD_LOCAL_3

#define OP_LOAD_GLOBAL  BC_LOAD_GLOBAL
#define OP_STORE_GLOBAL BC_STORE_GLOBAL

#define OP_ADD          BC_I_ADD
#define OP_SUB          BC_I_SUB
#define OP_MUL          BC_I_MUL
#define OP_DIV          BC_I_DIV
#define OP_MOD          BC_I_MOD
#define OP_NEG          BC_I_NEG
#define OP_INC          BC_I_INC
#define OP_DEC          BC_I_DEC

#define OP_EQ           BC_CMP_EQ
#define OP_NE           BC_CMP_NE
#define OP_LT           BC_CMP_LT
#define OP_LE           BC_CMP_LE
#define OP_GT           BC_CMP_GT
#define OP_GE           BC_CMP_GE

#define OP_NOT          BC_LOG_NOT

#define OP_JUMP_IF_FALSE BC_JUMP_IF_FALSE

#define OP_HALT         BC_HALT

static int tests_run = 0;
static int tests_passed = 0;
static std::atomic<int> g_vm_task_scalar_calls{0};
static std::atomic<int> g_baseline_native_calls{0};
static std::atomic<int> g_typed_scalar_calls{0};
static std::atomic<int> g_typed_tagged3_calls{0};
static std::atomic<int> g_direct_dispatch_probe_calls{0};
static std::atomic<int> g_direct_middleware_probe_calls{0};
static std::atomic<int> g_feedback_checkpoint_calls{0};
static std::atomic<int> g_host_native_gc_calls{0};
struct InterpreterLazyGcState {
    VjVM* vm = nullptr;
    VjObject* receiver = nullptr;
    bool receiver_survived_collection = false;
};
static InterpreterLazyGcState* g_interpreter_lazy_gc_state = nullptr;
static VjObj* g_expected_mid_tier_root = nullptr;
static bool g_expected_mid_tier_root_seen = false;

static void collect_expected_mid_tier_root(VjObj* object) {
    if (object == g_expected_mid_tier_root) g_expected_mid_tier_root_seen = true;
}

static void test_feedback_checkpoint(void*, const VjVM*, const BCModule*) {
    g_feedback_checkpoint_calls.fetch_add(1, std::memory_order_relaxed);
}

static VjValue host_native_collect_and_observe(int arg_count, VjValue* args) {
    g_host_native_gc_calls.fetch_add(1, std::memory_order_relaxed);
    VjVM* const vm = vj_vm_current();
    if (!vm || arg_count != 1 || !args) return vj_value_bool(false);
    vj_vm_collect_garbage(vm);
    if (!vj_is_string(args[0])) return vj_value_bool(false);
    VjObj* const object = reinterpret_cast<VjObj*>(vj_as_string(args[0]));
    return vj_value_bool(vj_gc_is_registered_object(object, VJ_OBJ_STRING) &&
                          vj::vm::vj_gc_object_owned_by_impl(object, vm));
}

static VjValue interpreter_return_lazy_gc_receiver(int arg_count, VjValue*) {
    if (arg_count != 0 || !g_interpreter_lazy_gc_state ||
        !g_interpreter_lazy_gc_state->receiver) {
        return vj_value_null();
    }
    return vj_value_object(g_interpreter_lazy_gc_state->receiver);
}

static VjValue interpreter_lazy_gc_field(void* opaque, size_t index) {
    auto* const state = static_cast<InterpreterLazyGcState*>(opaque);
    if (!state || !state->vm || !state->receiver || index != 0) {
        return vj_value_null();
    }
    vj_vm_collect_garbage(state->vm);
    state->receiver_survived_collection = vj_gc_is_registered_object(
        reinterpret_cast<const VjObj*>(state->receiver), VJ_OBJ_OBJECT);
    return vj_value_int(42);
}

struct LazyBytecodeTestState {
    BCModule* module;
    uint32_t function_index;
    unsigned provider_calls;
};

static bool test_lazy_bytecode_provider(void* context, BCModule* module,
                                        uint32_t function_index) {
    auto* const state = static_cast<LazyBytecodeTestState*>(context);
    if (!state || module != state->module || function_index != state->function_index ||
        !module->func_table.functions || function_index >= module->func_table.count) {
        return false;
    }
    ++state->provider_calls;
    module->func_table.functions[function_index].reserved = BC_FUNC_BODY_READY;
    return true;
}

static VjValue baseline_counting_native(int arg_count, VjValue* args) {
    g_baseline_native_calls.fetch_add(1, std::memory_order_relaxed);
    return arg_count == 1 && args ? args[0] : vj_value_null();
}

static VjValue direct_dispatch_probe(int arg_count, VjValue* args) {
    if (arg_count == 2 && args && vj_is_int(args[0]) && vj_is_int(args[1]) &&
        vj_as_int(args[0]) == 7 && vj_as_int(args[1]) == 42) {
        g_direct_dispatch_probe_calls.fetch_add(1, std::memory_order_relaxed);
    }
    return vj_value_null();
}

static VjValue direct_middleware_probe(int arg_count, VjValue* args) {
    if (arg_count == 3 && args && vj_is_int(args[0]) && vj_is_int(args[1]) &&
        vj_is_int(args[2]) && vj_as_int(args[0]) == 7 &&
        vj_as_int(args[1]) == 42 && vj_as_int(args[2]) == 99) {
        g_direct_middleware_probe_calls.fetch_add(1, std::memory_order_relaxed);
    }
    return vj_value_null();
}

static int64_t typed_scalar_bool_probe(const int64_t* args, uint32_t arg_count) {
    g_typed_scalar_calls.fetch_add(1, std::memory_order_relaxed);
    return args && arg_count == 1U && args[0] == 42 ? 1 : 0;
}

static bool typed_tagged3_bool_probe(VjVM*, VjValue first, VjValue second,
                                     VjValue third) {
    g_typed_tagged3_calls.fetch_add(1, std::memory_order_relaxed);
    return vj_is_int(first) && vj_as_int(first) == 7 &&
        vj_is_string(second) && vj_is_int(third) && vj_as_int(third) == 42;
}

static VjValue typed_scalar_rebound(int, VjValue*) {
    return vj_value_bool(false);
}

#define TEST(name) [[maybe_unused]] static void test_##name(void)
static bool should_run_vm_test(const char* name) {
    const char* const filter = std::getenv("VJ_VM_TEST_FILTER");
    return !filter || filter[0] == '\0' || std::strcmp(filter, name) == 0;
}
#define RUN_TEST(name) do { \
    if (should_run_vm_test(#name)) { \
        printf("  Running %s...", #name); \
        fflush(stdout); \
        test_##name(); \
        printf(" PASSED\n"); \
        tests_run++; \
        tests_passed++; \
    } \
} while(0)

#define ASSERT(cond) do { \
    if (static_cast<bool>(cond) == false) { \
        printf("\n    ASSERTION FAILED: %s\n    at %s:%d\n", #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_TRUE(a) ASSERT((a))
#define ASSERT_FALSE(a) ASSERT(!(a))

static const VjNativeEntry* find_native_entry(const VjVM* vm, const char* name) {
    for (size_t i = 0; i < vm->natives.count; ++i) {
        const VjNativeEntry* entry = &vm->natives.entries[i];
        if (strcmp(entry->name, name) == 0) {
            return entry;
        }
    }
    return nullptr;
}

static BCModule* create_named_function_module(const char* module_name,
                                              const char* function_name);

// ============================================================================
// Value Tests
// ============================================================================

TEST(value_null) {
    VjValue const v = vj_value_null();
    ASSERT_TRUE(vj_is_null(v));
    ASSERT_FALSE(vj_is_bool(v));
    ASSERT_FALSE(vj_is_int(v));
    ASSERT_FALSE(vj_is_double(v));
    ASSERT_FALSE(vj_value_truthy(v));
}

TEST(db_resources_close_at_vm_boundary) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    const VjNativeEntry* connect = find_native_entry(vm, "_db_connect");
    const VjNativeEntry* exec = find_native_entry(vm, "_db_exec");
    const VjNativeEntry* query = find_native_entry(vm, "_db_query");
    ASSERT_NE(connect, nullptr);
    ASSERT_NE(exec, nullptr);
    ASSERT_NE(query, nullptr);

    VjValue args[1] = {vj_value_string(vj_string_new("sqlite::memory:", 15))};
    VjValue const handle = connect->function(1, args);
    ASSERT_TRUE(vj_is_int(handle));
    ASSERT_TRUE(vj_as_int(handle) >= 0);
    ASSERT_EQ(vj_stdlib_db_active_handle_count(), 1U);

    VjValue exec_args[2] = {
        handle,
        vj_value_string(vj_string_new("CREATE TABLE t (id INTEGER)", 27)),
    };
    VjValue const exec_rc = exec->function(2, exec_args);
    ASSERT_TRUE(vj_is_int(exec_rc));
    ASSERT_TRUE(vj_as_int(exec_rc) >= 0);

    VjValue query_args[2] = {
        handle,
        vj_value_string(vj_string_new("SELECT 1", 8)),
    };
    VjValue const result = query->function(2, query_args);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_TRUE(vj_as_int(result) >= 0);
    ASSERT_EQ(vj_stdlib_db_active_handle_count(), 2U);

    vj_vm_destroy(vm);
    ASSERT_EQ(vj_stdlib_db_active_handle_count(), 0U);
}

TEST(vm_db_short_text_cache_reuses_immutable_values_across_rows) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    const VjNativeEntry* connect = find_native_entry(vm, "_db_connect");
    const VjNativeEntry* exec = find_native_entry(vm, "_db_exec");
    const VjNativeEntry* query = find_native_entry(vm, "_db_query");
    const VjNativeEntry* next = find_native_entry(vm, "_db_next");
    const VjNativeEntry* get_str = find_native_entry(vm, "_db_get_str");
    ASSERT_NE(connect, nullptr);
    ASSERT_NE(exec, nullptr);
    ASSERT_NE(query, nullptr);
    ASSERT_NE(next, nullptr);
    ASSERT_NE(get_str, nullptr);

    VjValue connect_args[] = {
        vj_value_string(vj_string_new("sqlite::memory:", 15))};
    VjValue const connection = connect->function(1, connect_args);
    ASSERT_TRUE(vj_is_int(connection));
    VjValue exec_args[] = {
        connection,
        vj_value_string(vj_string_new("CREATE TABLE t (value TEXT)", 27))};
    ASSERT_TRUE(vj_is_int(exec->function(2, exec_args)));
    exec_args[1] = vj_value_string(
        vj_string_new("INSERT INTO t VALUES ('shared'), ('shared')", 43));
    ASSERT_TRUE(vj_is_int(exec->function(2, exec_args)));
    VjValue query_args[] = {
        connection,
        vj_value_string(vj_string_new("SELECT value FROM t ORDER BY rowid", 34))};
    VjValue const result = query->function(2, query_args);
    ASSERT_TRUE(vj_is_int(result));

    VjValue next_args[] = {result};
    ASSERT_TRUE(vj_as_bool(next->function(1, next_args)));
    VjValue get_args[] = {result, vj_value_int(0)};
    VjValue const first = get_str->function(2, get_args);
    ASSERT_TRUE(vj_is_string(first));
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(&vj_as_string(first)->obj, VJ_OBJ_STRING));
    ASSERT_TRUE(vj_as_bool(next->function(1, next_args)));
    VjValue const second = get_str->function(2, get_args);
    ASSERT_TRUE(vj_is_string(second));
    ASSERT_EQ(vj_as_string(first), vj_as_string(second));

    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_stdlib_db_active_handle_count(), 0U);
}

TEST(vm_compact_typed_db_rows_preserve_stride_and_promote) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* module = bc_module_create("vm-compact-typed-db-rows");
    ASSERT_NE(module, nullptr);
    const char type_descriptor[] =
        "test:VmCompactTypedDbRow:struct_2_id_901:id,title";
    const uint32_t type_index = bc_const_add_string(
        module, type_descriptor, std::strlen(type_descriptor));
    const uint32_t spec_index = bc_const_add_string(module, "0,1", 3);
    const uint32_t function_name = bc_const_add_string(module, "main", 4);
    const uint32_t code_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op(module, BC_RETURN_VOID);
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = 1,
        .max_stack = 0,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_NULL,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(module, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    {
        VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
        const VjNativeEntry* connect = find_native_entry(vm, "_db_connect");
        const VjNativeEntry* query = find_native_entry(vm, "_db_query");
        const VjNativeEntry* next = find_native_entry(vm, "_db_next");
        const VjNativeEntry* stringify = find_native_entry(vm, "_json_stringify_value");
        ASSERT_NE(connect, nullptr);
        ASSERT_NE(query, nullptr);
        ASSERT_NE(next, nullptr);
        ASSERT_NE(stringify, nullptr);

        VjValue connect_args[] = {
            vj_value_string(vj_string_new("sqlite::memory:", 15))};
        VjValue const connection = connect->function(1, connect_args);
        ASSERT_TRUE(vj_is_int(connection));
        const char query_sql[] = "SELECT 7, 'alpha' UNION ALL SELECT 8, 'beta'";
        VjValue query_args[] = {
            connection,
            vj_value_string(vj_string_new(query_sql, std::strlen(query_sql)))};
        VjValue const result_id = query->function(2, query_args);
        ASSERT_TRUE(vj_is_int(result_id));

        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        VjArray* const array = vj_array_new(1);
        ASSERT_NE(array, nullptr);
        VjValue const collection = vj_value_array(array);
        ASSERT_TRUE(vj_vm_set_global(vm, "compactRows", collection));

        VjValue next_args[] = {result_id};
        ASSERT_TRUE(vj_as_bool(next->function(1, next_args)));
        VjValue appended = vj_value_null();
        ASSERT_TRUE(vj::vm::vj_vm_array_push_typed_db_row_impl(
            vm, module, collection, result_id, type_index, spec_index, &appended));
        ASSERT_EQ(array->count, 1U);
        ASSERT_TRUE(vj::vm::vj_vm_array_has_typed_db_rows_impl(array));

        ASSERT_TRUE(vj_as_bool(next->function(1, next_args)));
        ASSERT_TRUE(vj::vm::vj_vm_array_push_typed_db_row_impl(
            vm, module, collection, result_id, type_index, spec_index, &appended));
        ASSERT_EQ(array->count, 2U);
        ASSERT_TRUE(vj::vm::vj_vm_array_has_typed_db_rows_impl(array));
        vj_vm_collect_garbage(vm);

        VjValue const second_title =
            vj::vm::vj_vm_array_get_typed_db_row_field_impl(array, 1, 1);
        ASSERT_TRUE(vj_is_string(second_title));
        ASSERT_EQ(vj_as_string(second_title)->length, 4U);
        ASSERT_EQ(std::memcmp(vj_as_string(second_title)->chars, "beta", 4), 0);

        VjValue stringify_args[] = {collection};
        VjValue const json = stringify->function(1, stringify_args);
        ASSERT_TRUE(vj_is_string(json));
        const char expected[] =
            "[{\"id\":\"7\",\"title\":\"alpha\"},"
            "{\"id\":\"8\",\"title\":\"beta\"}]";
        ASSERT_EQ(vj_as_string(json)->length, sizeof(expected) - 1);
        ASSERT_EQ(std::memcmp(vj_as_string(json)->chars, expected,
                              sizeof(expected) - 1), 0);

        VjValue const first_row = vj_array_get(array, 0);
        ASSERT_TRUE(vj_is_object(first_row));
        ASSERT_FALSE(vj::vm::vj_vm_array_has_typed_db_rows_impl(array));
        VjValue first_title = vj_value_null();
        ASSERT_TRUE(vj::vm::vj_vm_get_object_field_impl(
            vm, first_row, 1, &first_title));
        ASSERT_TRUE(vj_is_string(first_title));
        ASSERT_EQ(vj_as_string(first_title)->length, 5U);
        ASSERT_EQ(std::memcmp(vj_as_string(first_title)->chars, "alpha", 5), 0);

        size_t site_count = 0;
        const VjAllocSiteStats* const sites =
            vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t sidecar_allocations = 0;
        size_t sidecar_frees = 0;
        for (size_t index = 0; index < site_count; ++index) {
            const VjAllocSiteStats& site = sites[index];
            if (std::strcmp(site.site.file, "<vj-typed-db-sidecar>") != 0) continue;
            sidecar_allocations += site.total_allocs;
            sidecar_frees += site.total_frees;
        }
        ASSERT_TRUE(sidecar_allocations >= 4U);
        ASSERT_TRUE(sidecar_frees >= 4U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;
        vj::vm::vj_vm_native_leave_impl(previous_owner);
    }

    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(value_bool) {
    VjValue const t = vj_value_bool(true);
    VjValue const f = vj_value_bool(false);

    ASSERT_TRUE(vj_is_bool(t));
    ASSERT_TRUE(vj_is_bool(f));
    ASSERT_TRUE(vj_as_bool(t));
    ASSERT_FALSE(vj_as_bool(f));

    ASSERT_TRUE(vj_value_truthy(t));
    ASSERT_FALSE(vj_value_truthy(f));
}

TEST(value_int) {
    VjValue const v1 = vj_value_int(42);
    VjValue const v2 = vj_value_int(-100);
    VjValue const v3 = vj_value_int(0);

    ASSERT_TRUE(vj_is_int(v1));
    ASSERT_TRUE(vj_is_int(v2));
    ASSERT_TRUE(vj_is_int(v3));

    ASSERT_EQ(vj_as_int(v1), 42);
    ASSERT_EQ(vj_as_int(v2), -100);
    ASSERT_EQ(vj_as_int(v3), 0);

    ASSERT_TRUE(vj_value_truthy(v1));
    ASSERT_TRUE(vj_value_truthy(v2));
    ASSERT_FALSE(vj_value_truthy(v3));
}

TEST(value_int_full_signed_range) {
    VjValue const minimum = vj_value_int(std::numeric_limits<int64_t>::min());
    VjValue const maximum = vj_value_int(std::numeric_limits<int64_t>::max());

    ASSERT_TRUE(vj_is_int(minimum));
    ASSERT_TRUE(vj_is_int(maximum));
    ASSERT_FALSE(vj_is_double(minimum));
    ASSERT_FALSE(vj_is_double(maximum));
    ASSERT_EQ(vj_as_int(minimum), std::numeric_limits<int64_t>::min());
    ASSERT_EQ(vj_as_int(maximum), std::numeric_limits<int64_t>::max());
    ASSERT_TRUE(vj_value_equal(minimum, vj_value_int(std::numeric_limits<int64_t>::min())));
    ASSERT_TRUE(vj_value_equal(maximum, vj_value_int(std::numeric_limits<int64_t>::max())));
    ASSERT_FALSE(vj_value_equal(minimum, maximum));
}

TEST(value_double) {
    VjValue const v1 = vj_value_double(3.14);
    VjValue const v2 = vj_value_double(-2.5);
    VjValue const v3 = vj_value_double(0.0);

    ASSERT_TRUE(vj_is_double(v1));
    ASSERT_TRUE(vj_is_double(v2));
    ASSERT_TRUE(vj_is_double(v3));

    ASSERT_TRUE(vj_as_double(v1) > 3.13 && vj_as_double(v1) < 3.15);
    ASSERT_TRUE(vj_as_double(v2) < -2.4);
    ASSERT_TRUE(vj_as_double(v3) == 0.0);
}

TEST(value_quiet_nan_remains_numeric) {
    for (double const number : {std::numeric_limits<double>::quiet_NaN(),
                                -std::numeric_limits<double>::quiet_NaN(),
                                std::numeric_limits<double>::signaling_NaN()}) {
        VjValue const value = vj_value_double(number);
        ASSERT_TRUE(vj_is_double(value));
        ASSERT_TRUE(vj_is_number(value));
        ASSERT_TRUE(std::isnan(vj_as_number(value)));
        ASSERT_FALSE(vj_is_null(value));
        ASSERT_FALSE(vj_is_bool(value));
        ASSERT_FALSE(vj_is_int(value));
        ASSERT_FALSE(vj_is_obj(value));
        ASSERT_FALSE(vj_is_string(value));
        ASSERT_FALSE(vj_is_array(value));
        ASSERT_FALSE(vj_is_function(value));
        ASSERT_FALSE(vj_is_closure(value));
    }
}

TEST(value_string) {
    VjString* str = vj_string_new("hello", 5);
    ASSERT_NE(str, nullptr);
    ASSERT_EQ(str->length, 5);
    ASSERT_EQ(strcmp(str->chars, "hello"), 0);

    VjValue const v = vj_value_string(str);
    ASSERT_TRUE(vj_is_string(v));
    ASSERT_EQ(vj_as_string(v), str);
}

TEST(value_string_concat) {
    VjString* s1 = vj_string_new("hello", 5);
    VjString* s2 = vj_string_new(" world", 6);
    VjString* result = vj_string_concat(s1, s2);

    ASSERT_NE(result, nullptr);
    ASSERT_EQ(result->length, 11);
    ASSERT_EQ(strcmp(result->chars, "hello world"), 0);
}

TEST(value_array) {
    VjArray* arr = vj_array_new(4);
    ASSERT_NE(arr, nullptr);
    ASSERT_EQ(arr->count, 0);
    ASSERT_TRUE(arr->capacity >= 4);

    vj_array_push(arr, vj_value_int(1));
    vj_array_push(arr, vj_value_int(2));
    vj_array_push(arr, vj_value_int(3));

    ASSERT_EQ(arr->count, 3);
    ASSERT_TRUE(vj_is_int(arr->elements[0]));
    ASSERT_EQ(vj_as_int(arr->elements[0]), 1);
    ASSERT_EQ(vj_as_int(arr->elements[1]), 2);
    ASSERT_EQ(vj_as_int(arr->elements[2]), 3);

    VjValue const popped = vj_array_pop(arr);
    ASSERT_EQ(vj_as_int(popped), 3);
    ASSERT_EQ(arr->count, 2);
}

TEST(value_equality) {
    // Same types
    ASSERT_TRUE(vj_value_equal(vj_value_null(), vj_value_null()));
    ASSERT_TRUE(vj_value_equal(vj_value_bool(true), vj_value_bool(true)));
    ASSERT_FALSE(vj_value_equal(vj_value_bool(true), vj_value_bool(false)));
    ASSERT_TRUE(vj_value_equal(vj_value_int(42), vj_value_int(42)));
    ASSERT_FALSE(vj_value_equal(vj_value_int(42), vj_value_int(43)));

    // Different types
    ASSERT_FALSE(vj_value_equal(vj_value_null(), vj_value_int(0)));
    ASSERT_FALSE(vj_value_equal(vj_value_bool(false), vj_value_int(0)));

    // Strings
    VjString* s1 = vj_string_new("test", 4);
    VjString* s2 = vj_string_new("test", 4);
    VjString* s3 = vj_string_new("other", 5);

    ASSERT_TRUE(vj_value_equal(vj_value_string(s1), vj_value_string(s2)));
    ASSERT_FALSE(vj_value_equal(vj_value_string(s1), vj_value_string(s3)));
}

// ============================================================================
// Stack Tests
// ============================================================================

TEST(stack_basic) {
    VjStack stack = {};
    ASSERT_TRUE(vj_stack_init(&stack));
    ASSERT_EQ(stack.call_stack.max_depth, static_cast<size_t>(VJ_FRAMES_MAX));

    // Push and pop
    ASSERT_TRUE(vj_stack_push(&stack, vj_value_int(1)));
    ASSERT_TRUE(vj_stack_push(&stack, vj_value_int(2)));
    ASSERT_TRUE(vj_stack_push(&stack, vj_value_int(3)));

    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 0)), 3);
    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 1)), 2);
    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 2)), 1);

    ASSERT_EQ(vj_as_int(vj_stack_pop(&stack)), 3);
    ASSERT_EQ(vj_as_int(vj_stack_pop(&stack)), 2);
    ASSERT_EQ(vj_as_int(vj_stack_pop(&stack)), 1);

    vj_stack_destroy(&stack);
}

TEST(stack_slots) {
    VjStack stack = {};
    ASSERT_TRUE(vj_stack_init(&stack));

    // Push some locals
    vj_stack_push(&stack, vj_value_int(10));
    vj_stack_push(&stack, vj_value_int(20));
    vj_stack_push(&stack, vj_value_int(30));

    // Access by peek (distance from top)
    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 2)), 10);
    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 1)), 20);
    ASSERT_EQ(vj_as_int(vj_stack_peek(&stack, 0)), 30);

    // Test stack depth
    ASSERT_EQ(vj_stack_depth(&stack), 3);

    vj_stack_destroy(&stack);
}

TEST(stack_reset) {
    VjStack stack = {};
    ASSERT_TRUE(vj_stack_init(&stack));

    vj_stack_push(&stack, vj_value_int(1));
    vj_stack_push(&stack, vj_value_int(2));

    vj_stack_reset(&stack);

    // After reset, stack should be empty
    ASSERT_TRUE(vj_is_null(vj_stack_peek(&stack, 0)));

    vj_stack_destroy(&stack);
}

// ============================================================================
// VM Tests
// ============================================================================

TEST(vm_create) {
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_BASELINE_CALL_FEEDBACK");
    unsetenv("VJ_VM_BASELINE_CHILD_PLANS");
    unsetenv("VJ_VM_BASELINE_FUNCTION_VALUE_BRIDGE");
    unsetenv("VJ_VM_BASELINE_NATIVE_FORWARDING");
    unsetenv("VJ_VM_BASELINE_WIDE_CALLS");
    unsetenv("VJ_VM_MID_TIER");
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_EQ(vm->stack.call_stack.max_depth, static_cast<size_t>(VJ_FRAMES_MAX));
    ASSERT_TRUE(vm->baseline_tier_enabled);
    ASSERT_TRUE(vm->baseline_call_feedback_enabled);
    ASSERT_TRUE(vm->baseline_child_plans_enabled);
    ASSERT_TRUE(vm->baseline_function_value_bridge_enabled);
    ASSERT_TRUE(vm->baseline_native_forwarding_enabled);
    ASSERT_TRUE(vm->baseline_wide_calls_enabled);
    ASSERT_TRUE(vm->mid_tier_enabled);

    vj_vm_destroy(vm);

    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_tier_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");

    ASSERT_EQ(setenv("VJ_VM_BASELINE_CALL_FEEDBACK", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_call_feedback_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_CALL_FEEDBACK");

    ASSERT_EQ(setenv("VJ_VM_BASELINE_CHILD_PLANS", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_child_plans_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_CHILD_PLANS");

    ASSERT_EQ(setenv("VJ_VM_BASELINE_FUNCTION_VALUE_BRIDGE", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_function_value_bridge_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_FUNCTION_VALUE_BRIDGE");

    ASSERT_EQ(setenv("VJ_VM_BASELINE_NATIVE_FORWARDING", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_native_forwarding_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_NATIVE_FORWARDING");

    ASSERT_EQ(setenv("VJ_VM_BASELINE_WIDE_CALLS", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->baseline_wide_calls_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_WIDE_CALLS");

    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_FALSE(vm->mid_tier_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");

    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vm->mid_tier_enabled);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
}

TEST(vm_request_window_tier_admission) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_admit_request_window_tier_up(vm));

    vj_vm_begin_request_window(vm, 2);
    ASSERT_TRUE(vj_vm_admit_request_window_tier_up(vm));
    ASSERT_TRUE(vj_vm_admit_request_window_tier_up(vm));
    ASSERT_FALSE(vj_vm_admit_request_window_tier_up(vm));
    ASSERT_EQ(vm->mid_tier_request_window_remaining, 0U);
    ASSERT_EQ(vm->mid_tier_request_window_admissions, 2U);

    vj_vm_end_request_window(vm);
    ASSERT_FALSE(vm->mid_tier_request_window_active);
    ASSERT_TRUE(vj_vm_admit_request_window_tier_up(vm));
    vj_vm_set_request_scoped_tiering(vm, true);
    ASSERT_TRUE(vm->mid_tier_request_scoped);
    vj_vm_set_request_scoped_tiering(vm, false);
    ASSERT_FALSE(vm->mid_tier_request_scoped);
    vj_vm_destroy(vm);
}

TEST(vm_records_request_dispatch_target_feedback_only_in_owner_window) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("request-dispatch-feedback");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "handler", 7);
    const BCFuncDef function = {
        .name_idx = name, .code_offset = 0, .code_size = 1,
        .max_stack = 2, .max_locals = 2, .param_count = 2,
        .return_type = 0, .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjClosure* closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    ASSERT_EQ(closure->function->request_dispatch_count, 0U);

    vj_vm_set_request_scoped_tiering(vm, true);
    vj_vm_record_request_dispatch(vm, closure);
    ASSERT_EQ(closure->function->request_dispatch_count, 0U);
    vj_vm_begin_request_window(vm, 1);
    ASSERT_FALSE(vm->request_handler_target_recorded);
    ASSERT_EQ(vm->request_handler_target_function, nullptr);
    ASSERT_EQ(vm->mid_tier_request_window_handler_reservation, 1U);
    vj_vm_record_request_dispatch(vm, closure);
    ASSERT_EQ(closure->function->request_dispatch_count, 0U);
    vj_vm_begin_request_handler_scope(vm);
    vj_vm_record_request_dispatch(vm, closure);
    ASSERT_EQ(closure->function->request_dispatch_count, 1U);
    ASSERT_EQ(vm->request_handler_target_function, closure->function);
    vj_vm_record_request_dispatch(vm, closure);
    ASSERT_EQ(closure->function->request_dispatch_count, 1U);
    vj_vm_end_request_handler_scope(vm);
    ASSERT_TRUE(vm->request_handler_target_recorded);
    ASSERT_EQ(vm->request_handler_target_function, closure->function);
    vj_vm_end_request_window(vm);
    ASSERT_FALSE(vm->request_handler_target_recorded);
    ASSERT_EQ(vm->request_handler_target_function, nullptr);
    ASSERT_EQ(vm->mid_tier_request_window_handler_reservation, 0U);
    vj_vm_record_request_dispatch(vm, closure);
    ASSERT_EQ(closure->function->request_dispatch_count, 1U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_continuation_handler_closes_ordinary_request_admission) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("continuation-request-admission");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "asyncHandler$asyncBody", 22);
    const BCFuncDef function = {
        .name_idx = name, .code_offset = 0, .code_size = 1,
        .max_stack = 2, .max_locals = 2, .param_count = 2,
        .return_type = 0, .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjClosure* closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    ASSERT_NE(closure->function, nullptr);

    ASSERT_TRUE(closure->function->is_async);
    ASSERT_TRUE(closure->function->requires_continuation);
    vj_vm_set_request_scoped_tiering(vm, true);
    vj_vm_begin_request_window(vm, 2);
    vj_vm_begin_request_handler_scope(vm);
    vj_vm_record_request_dispatch(vm, closure);

    ASSERT_TRUE(vm->request_handler_target_recorded);
    ASSERT_EQ(vm->request_handler_target_function, closure->function);
    ASSERT_EQ(vm->mid_tier_request_window_remaining, 0U);
    ASSERT_EQ(vm->mid_tier_request_window_handler_reservation, 0U);
    ASSERT_FALSE(vj_vm_admit_request_window_tier_up(vm));

    vj_vm_end_request_handler_scope(vm);
    vj_vm_end_request_window(vm);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_async_wrapper_keeps_ordinary_request_admission) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("async-wrapper-request-admission");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "asyncHandler", 12);
    const BCFuncDef function = {
        .name_idx = name, .code_offset = 0, .code_size = 1,
        .max_stack = 2, .max_locals = 2, .param_count = 2,
        .return_type = 0,
        .flags = static_cast<uint8_t>(BC_FUNC_FLAG_EXPORTED |
                                      BC_FUNC_FLAG_ASYNC_WRAPPER),
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjClosure* closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    ASSERT_NE(closure->function, nullptr);
    ASSERT_TRUE(closure->function->is_async_wrapper);
    ASSERT_FALSE(closure->function->is_async);
    ASSERT_FALSE(closure->function->requires_continuation);

    vj_vm_set_request_scoped_tiering(vm, true);
    vj_vm_begin_request_window(vm, 2);
    vj_vm_begin_request_handler_scope(vm);
    vj_vm_record_request_dispatch(vm, closure);

    ASSERT_TRUE(vm->request_handler_target_recorded);
    ASSERT_EQ(vm->mid_tier_request_window_remaining, 2U);
    ASSERT_EQ(vm->mid_tier_request_window_handler_reservation, 1U);

    vj_vm_end_request_handler_scope(vm);
    vj_vm_end_request_window(vm);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_request_selected_handler_bypasses_leaf_profitability_gate) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("request-selected-handler-tier-up");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "shortHandler", 12);
    const BCFuncDef definition = {
        .name_idx = name,
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const function = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(function, nullptr);

    vj_vm_set_request_scoped_tiering(vm, true);
    for (unsigned iteration = 0; iteration < 256; ++iteration) {
        vj_vm_begin_request_window(vm, 1);
        vj_vm_begin_request_handler_scope(vm);
        vj_vm_record_request_dispatch(vm, vm->constant_caches[0].functions[0]);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "shortHandler", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), 7);
        vj_vm_end_request_handler_scope(vm);
        vj_vm_end_request_window(vm);
    }

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while ((function->mid_tier_code == nullptr ||
            function->mid_tier_execution_count == 0U) &&
           std::chrono::steady_clock::now() < deadline) {
        vj_vm_begin_request_window(vm, 1);
        vj_vm_begin_request_handler_scope(vm);
        vj_vm_record_request_dispatch(vm, vm->constant_caches[0].functions[0]);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "shortHandler", nullptr, 0, &result),
                  VJ_RESULT_OK);
        vj_vm_end_request_handler_scope(vm);
        vj_vm_end_request_window(vm);
        std::this_thread::yield();
    }
    ASSERT_NE(function->mid_tier_code, nullptr);
    ASSERT_TRUE(function->mid_tier_execution_count > 0U);

    vj_vm_set_request_scoped_tiering(vm, false);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(vm_request_graph_promotes_direct_feedback_callee) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("request-graph-callee-tier-up");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "requestLeaf", 11);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t handler_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t handler_name = bc_const_add_string(mod, "requestRoot", 11);
    const BCFuncDef handler = {
        .name_idx = handler_name,
        .code_offset = handler_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - handler_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &handler), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const root_closure =
        vj::vm::vj_vm_get_module_function_impl(vm, mod, 1);
    VjClosure* const leaf_closure =
        vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    ASSERT_NE(root_closure, nullptr);
    ASSERT_NE(leaf_closure, nullptr);
    VjFunction* const root_function = root_closure->function;
    VjFunction* const leaf_function = leaf_closure->function;
    ASSERT_NE(root_function, nullptr);
    ASSERT_NE(leaf_function, nullptr);

    vj_vm_set_request_scoped_tiering(vm, true);
    const auto invoke = [&] {
        vj_vm_begin_request_window(vm, 2);
        vj_vm_begin_request_handler_scope(vm);
        vj_vm_record_request_dispatch(vm, root_closure);
        // The route-selected callable remains the handler owner after its
        // baseline body has collected child-call feedback. A hot descendant
        // must not steal the reserved request tier-up slot.
        ASSERT_EQ(vm->request_handler_target_function, root_function);
        VjValue argument = vj_value_int(41);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "requestRoot", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), 42);
        vj_vm_end_request_handler_scope(vm);
        vj_vm_end_request_window(vm);
    };
    for (unsigned iteration = 0; iteration < 256; ++iteration) invoke();

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (leaf_function->mid_tier_code == nullptr &&
           std::chrono::steady_clock::now() < deadline) {
        invoke();
        std::this_thread::yield();
    }
    ASSERT_NE(leaf_function->mid_tier_code, nullptr);
    ASSERT_TRUE(leaf_function->mid_tier_execution_count > 0U);
    ASSERT_TRUE(root_function->baseline_execution_count > 0U);

    vj_vm_set_request_scoped_tiering(vm, false);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(bytecode_modules_have_distinct_runtime_identities) {
    BCModule* first = bc_module_create("runtime-identity-first");
    BCModule* second = bc_module_create("runtime-identity-second");
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(first->runtime_identity, 0U);
    ASSERT_NE(second->runtime_identity, 0U);
    ASSERT_NE(first->runtime_identity, second->runtime_identity);
    bc_module_destroy(second);
    bc_module_destroy(first);
}

TEST(vm_retains_loaded_module_until_destroy) {
    VjVM* const vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = false;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    BCModule* const module = bc_module_create("vm-module-lease");
    ASSERT_NE(module, nullptr);
    const uint32_t name_index = bc_const_add_string(
        module, "leasedEntry", std::strlen("leasedEntry"));
    const uint32_t code_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CONST_I8, 37);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = static_cast<uint16_t>(name_index);
    definition.code_offset = code_offset;
    definition.code_size = static_cast<uint32_t>(module->code_size) - code_offset;
    definition.max_stack = 1;
    definition.max_locals = 0;
    definition.param_count = 0;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(module, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    // Release the host reference early. The VM lease must keep bytecode,
    // function metadata, and the relocation callback context alive.
    bc_module_destroy(module);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "leasedEntry", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 37);
    vj_vm_destroy(vm);
}

TEST(vm_config) {
    VjVMConfig config = vj_vm_default_config();
    config.enable_debug = true;
    config.enable_gc = false;

    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vm->debug_mode);
    ASSERT_FALSE(vm->gc_enabled);

    vj_vm_destroy(vm);
}

TEST(vm_lazy_function_body_materializes_at_public_call_entry) {
    VjVMConfig config = vj_vm_default_config();
    LazyBytecodeTestState state{};
    config.lazy_bytecode_provider = test_lazy_bytecode_provider;
    config.lazy_bytecode_provider_context = &state;

    VjVM* const vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = false;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    BCModule* const module = bc_module_create("lazy-call-entry");
    ASSERT_NE(module, nullptr);
    const uint32_t name_index = bc_const_add_string(
        module, "lazyCallEntry", std::strlen("lazyCallEntry"));
    const uint32_t code_offset = static_cast<uint32_t>(module->code_size);
    bc_emit_op_u8(module, BC_CONST_I8, 42);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = static_cast<uint16_t>(name_index);
    definition.code_offset = code_offset;
    definition.code_size = static_cast<uint32_t>(module->code_size) - code_offset;
    definition.max_stack = 1;
    definition.max_locals = 0;
    definition.param_count = 0;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    const uint32_t function_index = bc_func_add(module, &definition);
    ASSERT_EQ(function_index, 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    VjClosure* const closure = vj::vm::vj_vm_get_module_function_impl(
        vm, module, function_index);
    ASSERT_NE(closure, nullptr);
    state.module = module;
    state.function_index = function_index;
    module->func_table.functions[function_index].reserved = BC_FUNC_BODY_LAZY;

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(closure), nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(state.provider_calls, 1U);
    ASSERT_EQ(module->func_table.functions[function_index].reserved,
              BC_FUNC_BODY_READY);

    result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(closure), nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(state.provider_calls, 1U);

    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(vm_public_call_rebases_stack_aliased_arguments_after_root_growth) {
    VjVM* const vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = false;
    vm->mid_tier_enabled = false;
    vm->native_tier_enabled = false;

    BCModule* const module = bc_module_create("stack-aliased-call-arguments");
    ASSERT_NE(module, nullptr);
    bc_emit_op(module, BC_LOAD_LOCAL_0);
    bc_emit_op(module, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(module, "identity", 8);
    definition.code_offset = 0;
    definition.code_size = static_cast<uint32_t>(module->code_size);
    definition.max_stack = 1;
    definition.max_locals = 1;
    definition.param_count = 1;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    const uint32_t function_index = bc_func_add(module, &definition);
    ASSERT_EQ(function_index, 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
    VjClosure* const closure = vj::vm::vj_vm_get_module_function_impl(
        vm, module, function_index);
    ASSERT_NE(closure, nullptr);

    // Install a deliberately full, small VM value stack followed by a live
    // allocation. The call's root push must grow and relocate this stack while
    // its borrowed argument pointer still names the original backing array.
    constexpr size_t kStackCapacity = 4;
    VjValue* const replacement = static_cast<VjValue*>(
        vj_heap_alloc(kStackCapacity * sizeof(VjValue)));
    ASSERT_NE(replacement, nullptr);
    void* const relocation_blocker = vj_heap_alloc(sizeof(VjValue));
    ASSERT_NE(relocation_blocker, nullptr);
    vj_heap_free(vm->stack.value_stack.values);
    vm->stack.value_stack.values = replacement;
    vm->stack.value_stack.capacity = kStackCapacity;
    vm->stack.value_stack.top = replacement + kStackCapacity;
    for (size_t index = 0; index < kStackCapacity; ++index) {
        replacement[index] = vj_value_int(static_cast<int64_t>(index));
    }
    replacement[kStackCapacity - 1U] = vj_value_int(42);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(closure),
                               replacement + kStackCapacity - 1U, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_TRUE(vm->stack.value_stack.capacity > kStackCapacity);

    vj_heap_free(relocation_blocker);
    vj_vm_destroy(vm);
    bc_module_destroy(module);
}

TEST(vm_globals) {
    VjVM* vm = vj_vm_create();

    // Define globals
    ASSERT_TRUE(vj_vm_define_global(vm, "x", vj_value_int(42)));
    ASSERT_TRUE(vj_vm_define_global(vm, "y", vj_value_double(3.14)));
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        ASSERT_TRUE(vj_vm_define_global(
            vm, "name", vj_value_string(vj_string_new("test", 4))));
    }

    // Get globals
    VjValue val;
    ASSERT_TRUE(vj_vm_get_global(vm, "x", &val));
    ASSERT_EQ(vj_as_int(val), 42);

    ASSERT_TRUE(vj_vm_get_global(vm, "y", &val));
    ASSERT_TRUE(vj_is_double(val));

    ASSERT_TRUE(vj_vm_get_global(vm, "name", &val));
    ASSERT_TRUE(vj_is_string(val));

    // Non-existent global
    ASSERT_FALSE(vj_vm_get_global(vm, "undefined", &val));

    // Set global
    ASSERT_TRUE(vj_vm_set_global(vm, "x", vj_value_int(100)));
    ASSERT_TRUE(vj_vm_get_global(vm, "x", &val));
    ASSERT_EQ(vj_as_int(val), 100);

    vj_vm_destroy(vm);
}

TEST(vm_natives) {
    VjVM* vm = vj_vm_create();

    // Standard library should be registered
    VjValue val;
    ASSERT_TRUE(vj_vm_get_global(vm, "print", &val));
    ASSERT_TRUE(vj_vm_get_global(vm, "clock", &val));
    ASSERT_TRUE(vj_vm_get_global(vm, "type", &val));
    ASSERT_TRUE(vj_vm_get_global(vm, "len", &val));

    ASSERT_TRUE(vj_vm_get_global(vm, "clock", &val));
    ASSERT_TRUE(vj_is_obj(val));
    VjNative* const clock_native = reinterpret_cast<VjNative*>(vj_as_obj(val));
    ASSERT_EQ(clock_native->obj.type, VJ_OBJ_NATIVE);
    VjString* const clock_name = clock_native->name;
    ASSERT_NE(clock_name, nullptr);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(clock_name), VJ_OBJ_STRING));
    ASSERT_EQ(clock_name->length, std::strlen("clock"));
    ASSERT_EQ(std::memcmp(clock_name->chars, "clock", std::strlen("clock")), 0);

    auto assert_native_suspend_capability = [vm](const char* name,
                                                  bool expected) {
        VjValue native_value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, name, &native_value));
        ASSERT_TRUE(vj_is_obj(native_value));
        VjObj* object = vj_as_obj(native_value);
        ASSERT_NE(object, nullptr);
        ASSERT_EQ(object->type, VJ_OBJ_NATIVE);
        ASSERT_EQ(reinterpret_cast<VjNative*>(object)->may_suspend, expected);
    };

    assert_native_suspend_capability("clock", false);
    assert_native_suspend_capability("_task_wait_for", true);
    assert_native_suspend_capability("_promise_await_value", true);

    auto assert_native_scalar_contract = [vm](const char* name) {
        VjValue native_value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, name, &native_value));
        ASSERT_TRUE(vj_is_obj(native_value));
        VjObj* const object = vj_as_obj(native_value);
        ASSERT_NE(object, nullptr);
        ASSERT_EQ(object->type, VJ_OBJ_NATIVE);
        VjNative* const native = reinterpret_cast<VjNative*>(object);
        ASSERT_EQ(native->scalar_signature, VJ_NATIVE_SCALAR_I64_TO_BOOL);
        ASSERT_NE(native->scalar_function, nullptr);
        ASSERT_EQ(native->scalar_boxed_function, native->function);
    };

    assert_native_scalar_contract("_db_close");
    assert_native_scalar_contract("_db_next");
    assert_native_scalar_contract("_db_result_free");

    VjValue direct_dispatch_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_call_fn2_direct", &direct_dispatch_value));
    ASSERT_TRUE(vj_is_obj(direct_dispatch_value));
    VjNative* const direct_dispatch =
        reinterpret_cast<VjNative*>(vj_as_obj(direct_dispatch_value));
    ASSERT_EQ(direct_dispatch->obj.type, VJ_OBJ_NATIVE);
    ASSERT_EQ(direct_dispatch->scalar_signature,
              VJ_NATIVE_SCALAR_TAGGED3_TO_BOOL);
    ASSERT_NE(direct_dispatch->scalar_tagged3_bool_function, nullptr);
    ASSERT_EQ(direct_dispatch->scalar_boxed_function, direct_dispatch->function);

    VjNative* probe = nullptr;
    {
        VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
        probe = vj_native_new("directDispatchProbe", 2,
                              direct_dispatch_probe);
        ASSERT_NE(probe, nullptr);
        ASSERT_TRUE(vj_vm_define_global(
            vm, "directDispatchProbe",
            vj_value_obj(reinterpret_cast<VjObj*>(probe))));
        vj::vm::vj_vm_native_leave_impl(previous_owner);
    }
    VjValue probe_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "directDispatchProbe", &probe_value));
    g_direct_dispatch_probe_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(direct_dispatch->scalar_tagged3_bool_function(
        vm, probe_value, vj_value_int(7), vj_value_int(42)));
    ASSERT_EQ(g_direct_dispatch_probe_calls.load(std::memory_order_relaxed), 1);

    VjValue direct_middleware_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_call_fn3_direct", &direct_middleware_value));
    ASSERT_TRUE(vj_is_obj(direct_middleware_value));
    auto* const direct_middleware =
        reinterpret_cast<VjNative*>(vj_as_obj(direct_middleware_value));
    ASSERT_EQ(direct_middleware->obj.type, VJ_OBJ_NATIVE);
    VjNative* middleware_probe = nullptr;
    {
        VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
        middleware_probe = vj_native_new(
            "directMiddlewareProbe", 3, direct_middleware_probe);
        vj::vm::vj_vm_native_leave_impl(previous_owner);
    }
    ASSERT_NE(middleware_probe, nullptr);
    VjValue middleware_args[] = {
        vj_value_obj(reinterpret_cast<VjObj*>(middleware_probe)),
        vj_value_int(7), vj_value_int(42), vj_value_int(99)};
    g_direct_middleware_probe_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_as_bool(direct_middleware->function(4, middleware_args)));
    ASSERT_EQ(g_direct_middleware_probe_calls.load(std::memory_order_relaxed), 1);

    ASSERT_TRUE(vj_vm_register_native_ex(vm, "suspendingNative",
                                         baseline_counting_native, 1, true));
    assert_native_suspend_capability("suspendingNative", true);

    vj_vm_destroy(vm);
}

TEST(vm_net_http_contract_natives) {
    VjVM* vm = vj_vm_create();

    for (size_t i = 0; i < vj_net_http_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_net_http_builtin_contracts[i];
        const VjNativeEntry* entry = find_native_entry(vm, spec->name);
        ASSERT_NE(entry, nullptr);
        ASSERT_EQ(entry->arity, spec->param_count);
        ASSERT_NE(entry->function, nullptr);

        VjValue global;
        ASSERT_TRUE(vj_vm_get_global(vm, spec->name, &global));
    }

    vj_vm_destroy(vm);
}

TEST(vm_json_contract_natives) {
    VjVM* vm = vj_vm_create();

    for (size_t i = 0; i < vj_json_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_json_builtin_contracts[i];
        const VjNativeEntry* entry = find_native_entry(vm, spec->name);
        ASSERT_NE(entry, nullptr);
        ASSERT_EQ(entry->arity, spec->param_count);
        ASSERT_NE(entry->function, nullptr);

        VjValue global;
        ASSERT_TRUE(vj_vm_get_global(vm, spec->name, &global));
    }

    for (const char* name : {"_json_static_object_set",
                             "_json_static_object_set_string",
                             "_json_static_object_set_array"}) {
        VjValue global = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, name, &global));
        ASSERT_TRUE(vj_is_obj(global));
        VjNative* const native = reinterpret_cast<VjNative*>(vj_as_obj(global));
        ASSERT_EQ(native->obj.type, VJ_OBJ_NATIVE);
        ASSERT_EQ(native->scalar_signature, VJ_NATIVE_SCALAR_TAGGED3_TO_BOOL);
        ASSERT_NE(native->scalar_tagged3_bool_function, nullptr);
        ASSERT_EQ(native->scalar_boxed_function, native->function);
    }

    vj_vm_destroy(vm);
}

TEST(vm_json_object_natives_accept_vm_objects) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    {
        const VjNativeEntry* node_type = find_native_entry(vm, "_json_node_type");
        const VjNativeEntry* has_field = find_native_entry(vm, "_json_object_has_value");
        const VjNativeEntry* get_int = find_native_entry(vm, "_json_object_get_int");
        ASSERT_NE(node_type, nullptr);
        ASSERT_NE(has_field, nullptr);
        ASSERT_NE(get_int, nullptr);

        VjObject* object = vj_object_new(0, 2);
        ASSERT_NE(object, nullptr);
        vj_object_set_field_name(object, 0, vj_string_new("originalUrl", 11));
        vj_object_set_field_name(object, 1, vj_string_new("serverId", 8));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(object, 0,
                                                     vj_value_string(vj_string_new("/health", 7))));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(object, 1, vj_value_int(0)));

        VjValue object_value = vj_value_obj(reinterpret_cast<VjObj*>(object));
        VjValue node_type_result = node_type->function(1, &object_value);
        ASSERT_TRUE(vj_is_string(node_type_result));
        ASSERT_EQ(std::strcmp(vj_as_string(node_type_result)->chars, "object"), 0);

        VjValue key = vj_value_string(vj_string_new("originalUrl", 11));
        VjValue has_field_args[] = {object_value, key};
        ASSERT_TRUE(vj_is_bool(has_field->function(2, has_field_args)));
        ASSERT_TRUE(vj_as_bool(has_field->function(2, has_field_args)));

        VjValue int_key = vj_value_string(vj_string_new("serverId", 8));
        VjValue get_int_args[] = {object_value, int_key};
        ASSERT_EQ(vj_as_int(get_int->function(2, get_int_args)), 0);
    }
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_json_stringify_value_preserves_object_scalars_without_child_wrappers) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    {
        const VjNativeEntry* entry = find_native_entry(vm, "_json_stringify_value");
        ASSERT_NE(entry, nullptr);

        VjObject* object = vj_object_new(0, 5);
        ASSERT_NE(object, nullptr);
        const char* const names[] = {"text", "empty", "count", "enabled", "nested"};
        for (size_t index = 0; index < 5; ++index) {
            vj_object_set_field_name(object, index,
                                      vj_string_new(names[index], std::strlen(names[index])));
        }
        VjArray* nested = vj_array_new(2);
        ASSERT_NE(nested, nullptr);
        vj_array_push(nested, vj_value_int(7));
        vj_array_push(nested, vj_value_string(vj_string_new("tail", 4)));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
            object, 0, vj_value_string(vj_string_new("alpha", 5))));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
            object, 1, vj_value_string(vj_string_new("", 0))));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(object, 2, vj_value_int(42)));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(object, 3, vj_value_bool(true)));
        ASSERT_TRUE(vj::vm::vj_object_set_field_impl(object, 4, vj_value_array(nested)));

        VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(object));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        VjValue result = entry->function(1, &input);
        ASSERT_TRUE(vj_is_string(result));
        const char expected[] =
            "{\"text\":\"alpha\",\"empty\":\"\",\"count\":42,"
            "\"enabled\":true,\"nested\":[7,\"tail\"]}";
        ASSERT_EQ(vj_as_string(result)->length, sizeof(expected) - 1);
        ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, expected, sizeof(expected) - 1), 0);
        vj_stack_pop(&vm->stack);
    }
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_json_stringify_value_materializes_lazy_object_fields) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    {
        struct LazyState {
            unsigned loads = 0;
        } state;
        VjObject* const object = vj_object_new(0, 1);
        ASSERT_NE(object, nullptr);
        vj_object_set_field_name(object, 0, vj_string_new("value", 5));
        ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
            object,
            [](void* opaque, size_t index) {
                auto* state = static_cast<LazyState*>(opaque);
                ASSERT_EQ(index, 0U);
                ++state->loads;
                return vj_value_int(42);
            },
            nullptr, &state));

        VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(object));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        char* serialized = nullptr;
        size_t serialized_length = 0;
        ASSERT_TRUE(vj::vm::vj_vm_json_stringify_value_owned_impl(
            input, &serialized, &serialized_length));
        const char expected[] = "{\"value\":42}";
        ASSERT_EQ(serialized_length, sizeof(expected) - 1);
        ASSERT_EQ(std::memcmp(serialized, expected, sizeof(expected) - 1), 0);
        ASSERT_EQ(state.loads, 1U);
        ASSERT_EQ(object->lazy_loaded[0], 1U);
        vj_heap_free(serialized);
        vj_stack_pop(&vm->stack);
    }
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_json_stringify_value_streams_dynamic_wrapper_overrides) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    {
        auto parsed = vj_json_parse("{\"stable\":1,\"replaced\":2}");
        ASSERT_NE(parsed.value, nullptr);
        VjJsonObject* const wrapper = vj_json_wrap_value(parsed.value);
        ASSERT_NE(wrapper, nullptr);

        wrapper->dynamic_capacity = 2;
        wrapper->dynamic_count = 2;
        wrapper->dynamic_keys = static_cast<VjString**>(
            vj_heap_alloc(wrapper->dynamic_capacity * sizeof(VjString*)));
        wrapper->dynamic_values = static_cast<VjValue*>(
            vj_heap_alloc(wrapper->dynamic_capacity * sizeof(VjValue)));
        ASSERT_NE(wrapper->dynamic_keys, nullptr);
        ASSERT_NE(wrapper->dynamic_values, nullptr);
        wrapper->dynamic_keys[0] = vj_string_new("replaced", 8);
        wrapper->dynamic_values[0] = vj_value_int(9);
        wrapper->dynamic_keys[1] = vj_string_new("appended", 8);
        wrapper->dynamic_values[1] = vj_value_string(vj_string_new("tail", 4));
        ASSERT_NE(wrapper->dynamic_keys[0], nullptr);
        ASSERT_NE(wrapper->dynamic_keys[1], nullptr);
        ASSERT_TRUE(vj_stack_push(&vm->stack,
                                  vj_value_obj(reinterpret_cast<VjObj*>(wrapper))));

        char* serialized = nullptr;
        size_t serialized_length = 0;
        ASSERT_TRUE(vj::vm::vj_vm_json_stringify_value_owned_impl(
            vj_value_obj(reinterpret_cast<VjObj*>(wrapper)),
            &serialized, &serialized_length));
        const char expected[] =
            "{\"stable\":1,\"replaced\":9,\"appended\":\"tail\"}";
        ASSERT_EQ(serialized_length, sizeof(expected) - 1);
        ASSERT_EQ(std::memcmp(serialized, expected, sizeof(expected) - 1), 0);
        VjJsonValue* const replaced = vj_json_object_get(wrapper->json, "replaced");
        ASSERT_NE(replaced, nullptr);
        ASSERT_EQ(vj_json_get_number(replaced), 2.0);
        vj_json_free(replaced);
        ASSERT_FALSE(vj_json_object_has(wrapper->json, "appended"));
        vj_heap_free(serialized);
        vj_stack_pop(&vm->stack);
    }
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_json_stringify_value_serializes_deferred_static_fields) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    {
        const VjNativeEntry* create = find_native_entry(vm, "_json_static_object_new");
        const VjNativeEntry* set = find_native_entry(vm, "_json_static_object_set");
        const VjNativeEntry* set_string = find_native_entry(
            vm, "_json_static_object_set_string");
        const VjNativeEntry* set_array = find_native_entry(
            vm, "_json_static_object_set_array");
        ASSERT_NE(create, nullptr);
        ASSERT_NE(set, nullptr);
        ASSERT_NE(set_string, nullptr);
        ASSERT_NE(set_array, nullptr);
        const VjNativeEntry* node_type = find_native_entry(vm, "_json_node_type");
        ASSERT_NE(node_type, nullptr);

        VjValue wrapper = create->function(0, nullptr);
        ASSERT_TRUE(vj_is_json(wrapper));
        ASSERT_TRUE(vj_as_json(wrapper)->deferred_static);
        ASSERT_EQ(vj_as_json(wrapper)->json, nullptr);
        ASSERT_TRUE(vj_stack_push(&vm->stack, wrapper));

        VjValue message_args[] = {
            wrapper,
            vj_value_string(vj_string_new("message", 7)),
            vj_value_string(vj_string_new("quoted\nvalue", 12)),
        };
        ASSERT_TRUE(vj_as_bool(set_string->function(3, message_args)));

        VjValue invalid_string_args[] = {
            wrapper,
            vj_value_string(vj_string_new("invalid", 7)),
            vj_value_int(9),
        };
        ASSERT_FALSE(vj_as_bool(set_string->function(3, invalid_string_args)));
        ASSERT_TRUE(vj_as_json(wrapper)->deferred_static);
        ASSERT_EQ(vj_as_json(wrapper)->json, nullptr);

        VjValue count_args[] = {
            wrapper,
            vj_value_string(vj_string_new("count", 5)),
            vj_value_int(42),
        };
        ASSERT_TRUE(vj_as_bool(set->function(3, count_args)));

        VjArray* const items = vj_array_new(2);
        ASSERT_NE(items, nullptr);
        vj_array_push(items, vj_value_int(7));
        vj_array_push(items, vj_value_string(vj_string_new("tail", 4)));
        VjValue items_args[] = {
            wrapper,
            vj_value_string(vj_string_new("items", 5)),
            vj_value_array(items),
        };
        ASSERT_TRUE(vj_as_bool(set_array->function(3, items_args)));

        const VjNativeEntry* get = find_native_entry(vm, "_json_object_get_value");
        ASSERT_NE(get, nullptr);
        VjValue get_args[] = {
            wrapper,
            vj_value_string(vj_string_new("count", 5)),
        };
        VjValue const count = get->function(2, get_args);
        ASSERT_TRUE(vj_is_int(count));
        ASSERT_EQ(vj_as_int(count), 42);
        ASSERT_TRUE(vj_as_json(wrapper)->deferred_static);
        ASSERT_EQ(vj_as_json(wrapper)->json, nullptr);

        VjValue node_type_args[] = {wrapper};
        VjValue const node_type_value = node_type->function(1, node_type_args);
        ASSERT_TRUE(vj_is_string(node_type_value));
        ASSERT_EQ(std::memcmp(vj_as_string(node_type_value)->chars, "object", 6), 0);
        ASSERT_TRUE(vj_as_json(wrapper)->deferred_static);
        ASSERT_EQ(vj_as_json(wrapper)->json, nullptr);

        // Deferred slots, including their strings, are GC roots while the
        // wrapper is live on the VM stack. Serialization is a direct text
        // boundary; tree-only public operations remain the materialization
        // boundary.
        vj_vm_collect_garbage(vm);

        char* serialized = nullptr;
        size_t serialized_length = 0;
        ASSERT_TRUE(vj::vm::vj_vm_json_stringify_value_owned_impl(
            wrapper, &serialized, &serialized_length));
        ASSERT_NE(serialized, nullptr);
        const char expected[] =
            "{\"message\":\"quoted\\nvalue\",\"count\":42,"
            "\"items\":[7,\"tail\"]}";
        ASSERT_EQ(serialized_length, sizeof(expected) - 1);
        ASSERT_EQ(std::memcmp(serialized, expected,
                              sizeof(expected) - 1), 0);
        ASSERT_TRUE(vj_as_json(wrapper)->deferred_static);
        ASSERT_EQ(vj_as_json(wrapper)->json, nullptr);
        vj_heap_free(serialized);

        const VjNativeEntry* insensitive = find_native_entry(
            vm, "_json_object_get_text_insensitive");
        ASSERT_NE(insensitive, nullptr);
        VjValue insensitive_args[] = {
            wrapper,
            vj_value_string(vj_string_new("MESSAGE", 7)),
        };
        VjValue const recovered = insensitive->function(2, insensitive_args);
        ASSERT_TRUE(vj_is_string(recovered));
        ASSERT_EQ(vj_as_string(recovered)->length, 12);
        ASSERT_EQ(std::memcmp(vj_as_string(recovered)->chars,
                              "quoted\nvalue", 12), 0);
        ASSERT_FALSE(vj_as_json(wrapper)->deferred_static);
        ASSERT_NE(vj_as_json(wrapper)->json, nullptr);
        vj_stack_pop(&vm->stack);
    }
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_fs_contract_natives) {
    VjVM* vm = vj_vm_create();

    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_fs_builtin_contracts[i];
        const VjNativeEntry* entry = find_native_entry(vm, spec->name);
        ASSERT_NE(entry, nullptr);
        ASSERT_EQ(entry->arity, spec->param_count);
        ASSERT_NE(entry->function, nullptr);

        VjValue global;
        ASSERT_TRUE(vj_vm_get_global(vm, spec->name, &global));
    }

    vj_vm_destroy(vm);
}

TEST(vm_push_pop) {
    VjVM* vm = vj_vm_create();

    ASSERT_TRUE(vj_vm_push(vm, vj_value_int(1)));
    ASSERT_TRUE(vj_vm_push(vm, vj_value_int(2)));
    ASSERT_TRUE(vj_vm_push(vm, vj_value_int(3)));

    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 3);
    ASSERT_EQ(vj_as_int(vj_vm_pop(vm)), 3);
    ASSERT_EQ(vj_as_int(vj_vm_pop(vm)), 2);
    ASSERT_EQ(vj_as_int(vj_vm_pop(vm)), 1);

    vj_vm_destroy(vm);
}

TEST(vm_reset) {
    VjVM* vm = vj_vm_create();

    vj_vm_push(vm, vj_value_int(1));
    vj_vm_push(vm, vj_value_int(2));

    vj_vm_reset(vm);

    // Stack should be empty
    ASSERT_TRUE(vj_is_null(vj_vm_peek(vm, 0)));

    vj_vm_destroy(vm);
}

TEST(vm_error) {
    VjVM* vm = vj_vm_create();

    vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR, "Test error %d", 42);

    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_TYPE_ERROR);
    ASSERT_NE(vj_vm_get_error_message(vm), nullptr);

    vj_vm_clear_error(vm);
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);

    vj_vm_destroy(vm);
}

TEST(vm_error_reports_lightweight_baseline_chain) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    FILE* output = std::tmpfile();
    ASSERT_NE(output, nullptr);
    vm->config.error_output = output;

    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    VjFunction* outer_function = vj_function_new();
    VjFunction* inner_function = vj_function_new();
    ASSERT_NE(outer_function, nullptr);
    ASSERT_NE(inner_function, nullptr);
    outer_function->name = vj_string_new("outerCompiled", 13);
    inner_function->name = vj_string_new("innerCompiled", 13);
    ASSERT_NE(outer_function->name, nullptr);
    ASSERT_NE(inner_function->name, nullptr);

    VjClosure* outer_closure = vj_closure_new(outer_function);
    VjClosure* inner_closure = vj_closure_new(inner_function);
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    ASSERT_NE(outer_closure, nullptr);
    ASSERT_NE(inner_closure, nullptr);

    VjBaselineFrame outer{};
    outer.vm = vm;
    outer.closure = outer_closure;
    VjBaselineFrame inner{};
    inner.vm = vm;
    inner.closure = inner_closure;
    inner.parent = &outer;
    vm->active_baseline_frame = &inner;

    vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR, "nested compiled failure");
    vm->active_baseline_frame = nullptr;

    ASSERT_EQ(std::fflush(output), 0);
    ASSERT_EQ(std::fseek(output, 0, SEEK_SET), 0);
    char trace[512] = {};
    const std::size_t size = std::fread(trace, 1, sizeof(trace) - 1, output);
    trace[size] = '\0';
    const char* inner_name = std::strstr(trace, "[0] innerCompiled");
    const char* outer_name = std::strstr(trace, "[1] outerCompiled");
    ASSERT_NE(inner_name, nullptr);
    ASSERT_NE(outer_name, nullptr);
    ASSERT_TRUE(inner_name < outer_name);

    vm->config.error_output = stderr;
    std::fclose(output);
    vj_vm_destroy(vm);
}

static VjArray* create_nested_array_root(int64_t value, VjArray** inner_out) {
    VjArray* inner = vj_array_new(1);
    ASSERT_NE(inner, nullptr);
    vj_array_push(inner, vj_value_int(value));
    VjArray* outer = vj_array_new(1);
    ASSERT_NE(outer, nullptr);
    vj_array_push(outer, vj_value_array(inner));
    *inner_out = inner;
    return outer;
}

static void assert_nested_array_root(VjValue value, int64_t expected) {
    ASSERT_TRUE(vj_is_array(value));
    VjArray const* outer = vj_as_array(value);
    ASSERT_EQ(outer->count, 1);
    ASSERT_TRUE(vj_is_array(outer->elements[0]));
    VjArray const* inner = vj_as_array(outer->elements[0]);
    ASSERT_EQ(inner->count, 1);
    ASSERT_EQ(vj_as_int(inner->elements[0]), expected);
}

class VMAllocationScope {
   public:
    explicit VMAllocationScope(VjVM* vm) : previous_(vj::vm::vj_vm_native_enter_impl(vm)) {}
    ~VMAllocationScope() { vj::vm::vj_vm_native_leave_impl(previous_); }

    VMAllocationScope(const VMAllocationScope&) = delete;
    VMAllocationScope& operator=(const VMAllocationScope&) = delete;

   private:
    VjVM* previous_;
};

TEST(vm_string_concat_parts_flatten_cost_and_lifetime) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_concat_parts");
        ASSERT_NE(entry, nullptr);
        const char fragment[] = {'A', '\0', static_cast<char>(0xff),
                                 static_cast<char>(0xe4), static_cast<char>(0xb8),
                                 static_cast<char>(0xad), 'Z'};
        for (size_t count : {0U, 1U, 16U, 64U, 256U}) {
            VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(vj_array_new(count)));
            ASSERT_TRUE(vj_stack_push(&vm->stack, input));
            auto* parts = vj_as_array(input);
            for (size_t i = 0; i < count; ++i)
                vj_array_push(parts, vj_value_string(vj_string_new(fragment, sizeof(fragment))));
            vj_vm_collect_garbage(vm);
            vm->allocation_profiler = vj_mem_profiler_create();
            ASSERT_NE(vm->allocation_profiler, nullptr);
            const auto result = entry->function(1, &input);
            ASSERT_TRUE(vj_is_string(result));
            size_t site_count = 0, allocations = 0, bytes = 0;
            const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
            for (size_t i = 0; i < site_count; ++i) {
                allocations += sites[i].total_allocs;
                bytes += sites[i].total_bytes;
            }
            ASSERT_EQ(allocations, 1U);
            ASSERT_EQ(bytes, sizeof(VjString) + count * sizeof(fragment) + 1);
            vj_mem_profiler_destroy(vm->allocation_profiler);
            vm->allocation_profiler = nullptr;
            ASSERT_TRUE(vj_stack_push(&vm->stack, result));
            for (size_t i = 0; i < count; ++i) {
                auto* original = vj_as_string(parts->elements[i]);
                ASSERT_EQ(original->length, sizeof(fragment));
                ASSERT_EQ(std::memcmp(original->chars, fragment, sizeof(fragment)), 0);
                parts->elements[i] = vj_value_null();
            }
            vj_vm_collect_garbage(vm);
            auto* text = vj_as_string(result);
            ASSERT_TRUE(vj_gc_is_registered_object(&text->obj, VJ_OBJ_STRING));
            ASSERT_EQ(text->length, count * sizeof(fragment));
            ASSERT_EQ(text->chars[text->length], '\0');
            ASSERT_EQ(text->hash, vj_string_hash(text->chars, text->length));
            for (size_t i = 0; i < count; ++i)
                ASSERT_EQ(std::memcmp(text->chars + i * sizeof(fragment), fragment, sizeof(fragment)), 0);
            vj_stack_pop(&vm->stack);
            vj_stack_pop(&vm->stack);
            vj_vm_collect_garbage(vm);
        }
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_concat_parts_rejects_invalid_and_overflow) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_concat_parts");
        ASSERT_NE(entry, nullptr);
        ASSERT_TRUE(vj_is_null(entry->function(0, nullptr)));
        VjValue invalid = vj_value_int(7);
        ASSERT_TRUE(vj_is_null(entry->function(1, &invalid)));
        VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(vj_array_new(2)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        auto* parts = vj_as_array(input);
        auto* first = vj_string_new("a", 1);
        vj_array_push(parts, vj_value_string(first));
        vj_array_push(parts, invalid);
        auto before = vj_get_bytes_allocated();
        ASSERT_TRUE(vj_is_null(entry->function(1, &input)));
        ASSERT_EQ(vj_get_bytes_allocated(), before);
        parts->elements[1] = vj_value_string(vj_string_new("b", 1));
        before = vj_get_bytes_allocated();
        // Synthetic oversized metadata must be rejected before reading bytes.
        first->length = UINT32_MAX;
        const auto oversized = entry->function(1, &input);
        first->length = 1;
        ASSERT_TRUE(vj_is_null(oversized));
        ASSERT_EQ(vj_get_bytes_allocated(), before);
        const auto result = entry->function(1, &input);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(vj_as_string(result)->length, 2U);
        ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, "ab", 2), 0);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_trim_reuses_unchanged_values) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_trim");
        ASSERT_NE(entry, nullptr);
        struct Case { const char* bytes; size_t length; } cases[] = {
            {"content-type", 12}, {"", 0}, {"a b", 3}, {"a\0z", 3},
            {"中文", 6}, {"\xff", 1}
        };
        for (const auto& item : cases) {
            VjValue input = vj_value_string(vj_string_new(item.bytes, item.length));
            const auto before = vj_get_bytes_allocated();
            VjValue result = vj_value_null();
            for (int i = 0; i < 100; ++i) {
                result = entry->function(1, &input);
                ASSERT_TRUE(vj_is_string(result));
                ASSERT_EQ(vj_as_string(result)->length, item.length);
                ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.bytes, item.length), 0);
            }
            ASSERT_EQ(vj_get_bytes_allocated(), before);
            ASSERT_TRUE(vj_stack_push(&vm->stack, result));
            input = vj_value_null();
            vj_vm_collect_garbage(vm);
            ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.bytes, item.length), 0);
            vj_stack_pop(&vm->stack);
            vj_vm_collect_garbage(vm);
        }
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_trim_value_results_reuse_bounded_bytes) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    ASSERT_NE(owners[0], nullptr);
    ASSERT_NE(owners[1], nullptr);
    VjString* cached_results[2]{};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_trim");
        ASSERT_NE(entry, nullptr);

        VjValue first_input = vj_value_string(vj_string_new("  alpha  ", 9));
        VjValue second_input = vj_value_string(vj_string_new("\talpha\n", 7));
        ASSERT_TRUE(vj_stack_push(&vm->stack, first_input));
        ASSERT_TRUE(vj_stack_push(&vm->stack, second_input));
        VjValue first_result = entry->function(1, &first_input);
        VjValue second_result = entry->function(1, &second_input);
        ASSERT_TRUE(vj_is_string(first_result));
        ASSERT_TRUE(vj_is_string(second_result));
        ASSERT_EQ(vj_as_string(first_result)->length, 5U);
        ASSERT_EQ(std::memcmp(vj_as_string(first_result)->chars, "alpha", 5), 0);
        ASSERT_EQ(vj_as_string(second_result), vj_as_string(first_result));
        cached_results[owner] = vj_as_string(second_result);

        const char binary_one[] = {' ', 'A', 'B', '\0', 'C', ' '};
        const char binary_two[] = {'\t', 'A', 'B', '\0', 'C', '\n'};
        VjValue binary_inputs[] = {
            vj_value_string(vj_string_new(binary_one, sizeof(binary_one))),
            vj_value_string(vj_string_new(binary_two, sizeof(binary_two)))
        };
        ASSERT_TRUE(vj_stack_push(&vm->stack, binary_inputs[0]));
        ASSERT_TRUE(vj_stack_push(&vm->stack, binary_inputs[1]));
        VjValue binary_result = entry->function(1, &binary_inputs[0]);
        VjValue binary_again = entry->function(1, &binary_inputs[1]);
        ASSERT_TRUE(vj_is_string(binary_result));
        ASSERT_EQ(vj_as_string(binary_result)->length, 4U);
        ASSERT_EQ(std::memcmp(vj_as_string(binary_result)->chars, binary_one + 1, 4), 0);
        ASSERT_EQ(vj_as_string(binary_again), vj_as_string(binary_result));
        ASSERT_NE(vj_as_string(binary_result), cached_results[owner]);

        const auto before = vj_get_bytes_allocated();
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        void* previous_meter = vj_value_allocation_meter_enter(&meter);
        for (unsigned round = 0; round < 2000; ++round) {
            VjValue repeated = entry->function(1, &first_input);
            ASSERT_EQ(vj_as_string(repeated), cached_results[owner]);
            repeated = entry->function(1, &binary_inputs[0]);
            ASSERT_EQ(vj_as_string(repeated), vj_as_string(binary_result));
        }
        vj_value_allocation_meter_leave(previous_meter);
        ASSERT_EQ(meter.allocation_count, 0U);
        ASSERT_EQ(vj_get_bytes_allocated(), before);

        char long_input[131];
        long_input[0] = ' ';
        std::fill(std::begin(long_input) + 1, std::end(long_input) - 1, 'A');
        long_input[130] = ' ';
        VjValue long_value = vj_value_string(vj_string_new(long_input, sizeof(long_input)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, long_value));
        VjValue long_result = entry->function(1, &long_value);
        VjValue long_again = entry->function(1, &long_value);
        ASSERT_TRUE(vj_is_string(long_result));
        ASSERT_EQ(vj_as_string(long_result)->length, 129U);
        ASSERT_NE(vj_as_string(long_again), vj_as_string(long_result));

        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        ASSERT_EQ(std::memcmp(cached_results[owner]->chars, "alpha", 5), 0);
    }
    ASSERT_NE(cached_results[0], cached_results[1]);
    vj_vm_destroy(owners[0]);
    ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[1]->obj, VJ_OBJ_STRING));
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_integer_cache_preserves_owner_lifetimes) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    VjString* cached_results[2][6]{};
    const int64_t cached_values[] = {-128, -1, 0, 1, 42, 127};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        const auto* string_entry = find_native_entry(vm, "_string_str");
        const auto* global_entry = find_native_entry(vm, "str");
        ASSERT_NE(string_entry, nullptr);
        ASSERT_NE(global_entry, nullptr);

        for (size_t i = 0; i < 6; ++i) {
            VjValue argument = vj_value_int(cached_values[i]);
            VjValue result = string_entry->function(1, &argument);
            ASSERT_TRUE(vj_is_string(result));
            char expected[32];
            const int length = std::snprintf(expected, sizeof(expected), "%lld",
                                             static_cast<long long>(cached_values[i]));
            ASSERT_TRUE(length > 0);
            ASSERT_EQ(vj_as_string(result)->length, static_cast<size_t>(length));
            ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, expected,
                                  static_cast<size_t>(length)), 0);
            cached_results[owner][i] = vj_as_string(result);

            result = string_entry->function(1, &argument);
            ASSERT_EQ(vj_as_string(result), cached_results[owner][i]);
            result = global_entry->function(1, &argument);
            ASSERT_EQ(vj_as_string(result), cached_results[owner][i]);
        }

        VjValue uncached_argument = vj_value_int(128);
        VjValue uncached_result = string_entry->function(1, &uncached_argument);
        ASSERT_TRUE(vj_is_string(uncached_result));
        ASSERT_EQ(std::strcmp(vj_as_string(uncached_result)->chars, "128"), 0);
        uncached_argument = vj_value_int(std::numeric_limits<int64_t>::min());
        uncached_result = string_entry->function(1, &uncached_argument);
        ASSERT_TRUE(vj_is_string(uncached_result));
        ASSERT_EQ(std::strcmp(vj_as_string(uncached_result)->chars,
                             "-9223372036854775808"), 0);
        uncached_argument = vj_value_int(std::numeric_limits<int64_t>::max());
        uncached_result = string_entry->function(1, &uncached_argument);
        ASSERT_TRUE(vj_is_string(uncached_result));
        ASSERT_EQ(std::strcmp(vj_as_string(uncached_result)->chars,
                             "9223372036854775807"), 0);

        vj_vm_collect_garbage(vm);
        for (VjString* result : cached_results[owner]) {
            ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
        }

        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        for (unsigned round = 0; round < 1000; ++round) {
            for (size_t i = 0; i < 6; ++i) {
                VjValue argument = vj_value_int(cached_values[i]);
                VjValue result = string_entry->function(1, &argument);
                ASSERT_EQ(vj_as_string(result), cached_results[owner][i]);
            }
        }
        size_t site_count = 0;
        const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t allocations = 0;
        for (size_t i = 0; i < site_count; ++i) {
            allocations += sites[i].total_allocs;
        }
        std::printf("    cached integer string allocations=%zu for 6000 calls\n", allocations);
        const char* gate = std::getenv("VJ_VM_INTEGER_STRING_ALLOCATION_GATE");
        if (gate && std::strcmp(gate, "1") == 0) ASSERT_EQ(allocations, 0U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;

        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        for (VjString* result : cached_results[owner]) {
            ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
        }
    }
    vj_vm_destroy(owners[0]);
    for (VjString* result : cached_results[1]) {
        ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
    }
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_integer_adaptive_cache_reuses_repeated_values) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_str");
        ASSERT_NE(entry, nullptr);
        const int64_t values[] = {128, 9001, -9001, 1400000000000LL};
        VjString* cached[std::size(values)]{};
        for (size_t i = 0; i < std::size(values); ++i) {
            VjValue argument = vj_value_int(values[i]);
            VjValue first = entry->function(1, &argument);
            VjValue second = entry->function(1, &argument);
            ASSERT_TRUE(vj_is_string(first));
            ASSERT_EQ(vj_as_string(second), vj_as_string(first));
            cached[i] = vj_as_string(first);
        }

        vj_vm_collect_garbage(vm);
        for (VjString* result : cached) {
            ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
        }

        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        for (unsigned round = 0; round < 1000; ++round) {
            for (size_t i = 0; i < std::size(values); ++i) {
                VjValue argument = vj_value_int(values[i]);
                VjValue result = entry->function(1, &argument);
                ASSERT_EQ(vj_as_string(result), cached[i]);
            }
        }
        size_t site_count = 0;
        const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t allocations = 0;
        for (size_t i = 0; i < site_count; ++i) allocations += sites[i].total_allocs;
        ASSERT_EQ(allocations, 0U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;

        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        for (VjString* result : cached) {
            ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
        }
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_substring_preserves_byte_ranges_and_short_result_cost) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_substring");
        ASSERT_NE(entry, nullptr);
        const char bytes[] = {'A', ':', '\0', static_cast<char>(0x80), static_cast<char>(0xff), 'Z'};
        VjValue input = vj_value_string(vj_string_new(bytes, sizeof(bytes)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        auto slice = [&](int64_t start, int64_t end) {
            VjValue args[] = {input, vj_value_int(start), vj_value_int(end)};
            return entry->function(3, args);
        };
        for (size_t i = 0; i < sizeof(bytes); ++i) {
            VjValue value = slice(i, i + 1);
            ASSERT_TRUE(vj_is_string(value));
            ASSERT_EQ(vj_as_string(value)->length, 1U);
            ASSERT_EQ(vj_as_string(value)->chars[0], bytes[i]);
        }
        for (const auto range : {std::pair<int64_t, int64_t>{-9, 99}, {0, 6}}) {
            const auto value = slice(range.first, range.second);
            ASSERT_EQ(vj_as_string(value)->length, sizeof(bytes));
            ASSERT_EQ(std::memcmp(vj_as_string(value)->chars, bytes, sizeof(bytes)), 0);
        }
        for (const auto range : {std::pair<int64_t, int64_t>{4, 2}, {99, 100}, {0, -1}, {6, 6}})
            ASSERT_EQ(vj_as_string(slice(range.first, range.second))->length, 0U);
        VjValue defaults[] = {input, vj_value_null(), vj_value_null()};
        ASSERT_EQ(vj_as_string(entry->function(3, defaults))->length, sizeof(bytes));
        ASSERT_EQ(vj_as_string(entry->function(0, nullptr))->length, 0U);
        // Drop all warmup results. Any future shared short result must remain
        // valid through collection without relying on a caller-held result.
        vj_vm_collect_garbage(vm);
        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        for (unsigned round = 0; round < 1000; ++round) {
            for (size_t i = 0; i < sizeof(bytes); ++i) {
                const auto value = slice(i, i + 1);
                ASSERT_TRUE(vj_gc_is_registered_object(&vj_as_string(value)->obj, VJ_OBJ_STRING));
                ASSERT_EQ(vj_as_string(value)->length, 1U);
                ASSERT_EQ(vj_as_string(value)->chars[0], bytes[i]);
            }
        }
        size_t site_count = 0;
        const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t allocations = 0;
        for (size_t i = 0; i < site_count; ++i) allocations += sites[i].total_allocs;
        std::printf("    warmed short substring allocations=%zu for 6000 calls\n", allocations);
        const char* gate = std::getenv("VJ_VM_SUBSTRING_ALLOCATION_GATE");
        if (gate && std::strcmp(gate, "1") == 0) ASSERT_EQ(allocations, 0U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;
        ASSERT_EQ(std::memcmp(vj_as_string(input)->chars, bytes, sizeof(bytes)), 0);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_substring_short_results_preserve_owner_lifetimes) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    VjString* results[2][257]{};
    char bytes[256];
    for (unsigned i = 0; i < 256; ++i) bytes[i] = static_cast<char>(i);
    for (unsigned owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_substring");
        ASSERT_NE(entry, nullptr);
        VjValue input = vj_value_string(vj_string_new(bytes, sizeof(bytes)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        for (unsigned i = 0; i < 257; ++i) {
            VjValue args[] = {input, vj_value_int(i == 256 ? 0 : i),
                vj_value_int(i == 256 ? 0 : i + 1)};
            results[owner][i] = vj_as_string(entry->function(3, args));
            ASSERT_EQ(results[owner][i], vm->substring_short_results[i]);
        }
        vj_stack_pop(&vm->stack);
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        for (unsigned i = 0; i < 257; ++i) {
            auto* result = results[owner][i];
            ASSERT_TRUE(vj_gc_is_registered_object(&result->obj, VJ_OBJ_STRING));
            ASSERT_EQ(result->length, i == 256 ? 0U : 1U);
            if (i < 256) ASSERT_EQ(static_cast<unsigned char>(result->chars[0]), i);
            if (owner) ASSERT_NE(result, results[0][i]);
        }
    }
    vj_vm_destroy(owners[0]);
    for (unsigned i = 0; i < 257; ++i) {
        ASSERT_FALSE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(results[0][i]), VJ_OBJ_STRING));
        ASSERT_TRUE(vj_gc_is_registered_object(&results[1][i]->obj, VJ_OBJ_STRING));
    }
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_substring_value_results_reuse_bounded_bytes) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    ASSERT_NE(owners[0], nullptr);
    ASSERT_NE(owners[1], nullptr);
    VjString* cached_results[2]{};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_substring");
        ASSERT_NE(entry, nullptr);

        VjValue first_source = vj_value_string(vj_string_new("prefix/alpha", 12));
        VjValue second_source = vj_value_string(vj_string_new("prefix/alpha", 12));
        ASSERT_NE(vj_as_string(first_source), vj_as_string(second_source));
        ASSERT_TRUE(vj_stack_push(&vm->stack, first_source));
        ASSERT_TRUE(vj_stack_push(&vm->stack, second_source));

        VjValue first_args[] = {first_source, vj_value_int(7), vj_value_int(12)};
        VjValue second_args[] = {second_source, vj_value_int(7), vj_value_int(12)};
        VjValue first_result = entry->function(3, first_args);
        VjValue second_result = entry->function(3, second_args);
        ASSERT_TRUE(vj_is_string(first_result));
        ASSERT_TRUE(vj_is_string(second_result));
        ASSERT_EQ(vj_as_string(first_result)->length, 5U);
        ASSERT_EQ(std::memcmp(vj_as_string(first_result)->chars, "alpha", 5), 0);
        ASSERT_EQ(vj_as_string(second_result), vj_as_string(first_result));
        cached_results[owner] = vj_as_string(second_result);

        const char binary[] = {'x', 'x', 'A', 'B', '\0', static_cast<char>(0x80), 'Z'};
        VjValue binary_source = vj_value_string(vj_string_new(binary, sizeof(binary)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, binary_source));
        VjValue binary_args[] = {binary_source, vj_value_int(2), vj_value_int(7)};
        VjValue binary_result = entry->function(3, binary_args);
        VjValue binary_again = entry->function(3, binary_args);
        ASSERT_TRUE(vj_is_string(binary_result));
        ASSERT_EQ(vj_as_string(binary_result)->length, 5U);
        ASSERT_EQ(std::memcmp(vj_as_string(binary_result)->chars, binary + 2, 5), 0);
        ASSERT_EQ(vj_as_string(binary_again), vj_as_string(binary_result));
        ASSERT_NE(vj_as_string(binary_result), cached_results[owner]);

        const auto before = vj_get_bytes_allocated();
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        void* previous_meter = vj_value_allocation_meter_enter(&meter);
        for (unsigned round = 0; round < 2000; ++round) {
            VjValue repeated = entry->function(3, second_args);
            ASSERT_EQ(vj_as_string(repeated), cached_results[owner]);
            repeated = entry->function(3, binary_args);
            ASSERT_EQ(vj_as_string(repeated), vj_as_string(binary_result));
        }
        vj_value_allocation_meter_leave(previous_meter);
        ASSERT_EQ(meter.allocation_count, 0U);
        ASSERT_EQ(vj_get_bytes_allocated(), before);

        char long_bytes[130];
        std::fill(std::begin(long_bytes), std::end(long_bytes), 'A');
        VjValue long_source = vj_value_string(vj_string_new(long_bytes, sizeof(long_bytes)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, long_source));
        VjValue long_args[] = {long_source, vj_value_int(0), vj_value_int(129)};
        VjValue long_result = entry->function(3, long_args);
        VjValue long_again = entry->function(3, long_args);
        ASSERT_TRUE(vj_is_string(long_result));
        ASSERT_EQ(vj_as_string(long_result)->length, 129U);
        ASSERT_NE(vj_as_string(long_again), vj_as_string(long_result));

        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        ASSERT_EQ(std::memcmp(cached_results[owner]->chars, "alpha", 5), 0);
    }
    ASSERT_NE(cached_results[0], cached_results[1]);
    vj_vm_destroy(owners[0]);
    ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[1]->obj, VJ_OBJ_STRING));
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_trim_preserves_byte_boundaries) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_trim");
        ASSERT_NE(entry, nullptr);
        struct Case { const char* input; size_t length; const char* expected; size_t size; } cases[] = {
            {" \t\r\n\v\f", 6, "", 0},
            {" \tvalue\r\n", 9, "value", 5},
            {" \0 \t", 4, "\0", 1},
            {" a b ", 5, "a b", 3},
            {" 中文 ", 8, "中文", 6},
            {" \xff ", 3, "\xff", 1},
        };
        for (const auto& item : cases) {
            VjValue input = vj_value_string(vj_string_new(item.input, item.length));
            VjValue result = entry->function(1, &input);
            ASSERT_TRUE(vj_is_string(result));
            ASSERT_EQ(vj_as_string(result)->length, item.size);
            ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.expected, item.size), 0);
            ASSERT_EQ(std::memcmp(vj_as_string(input)->chars, item.input, item.length), 0);
        }
        VjValue wrong = vj_value_int(42);
        ASSERT_EQ(vj_as_string(entry->function(1, &wrong))->length, 0U);
        ASSERT_EQ(vj_as_string(entry->function(0, nullptr))->length, 0U);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_lowercase_compare_primitive_checks_identity_and_allocates_nothing) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        VjValue binding = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "_string_to_lower", &binding));
        auto* native = reinterpret_cast<VjNative*>(vj_as_obj(binding));
        ASSERT_EQ(native->obj.type, VJ_OBJ_NATIVE);
        struct Case { const char* left; size_t left_size; const char* right; size_t right_size; bool equal; } cases[] = {
            {"Content-TYPE", 12, "CONTENT-type", 12, true},
            {"X-ID", 4, "X-IX", 4, false}, {"", 0, "", 0, true},
            {"A", 1, "AA", 2, false}, {"A\0B", 3, "a\0b", 3, true},
            {"A\0B", 3, "a\0c", 3, false}, {"[", 1, "{", 1, false}
        };
        for (const auto& item : cases) {
            const auto left = vj_value_string(vj_string_new(item.left, item.left_size));
            const auto right = vj_value_string(vj_string_new(item.right, item.right_size));
            const auto before = vj_get_bytes_allocated();
            VjValue result = vj_value_null();
            VjValueAllocationMeter meter;
            vj_value_allocation_meter_init(&meter);
            void* previous_meter = vj_value_allocation_meter_enter(&meter);
            ASSERT_TRUE(vj::vm::vj_vm_try_lowercase_equal_impl(native, native, left, right, &result));
            vj_value_allocation_meter_leave(previous_meter);
            ASSERT_EQ(meter.allocation_count, 0U);
            ASSERT_TRUE(vj_is_bool(result));
            ASSERT_EQ(vj_as_bool(result), item.equal);
            ASSERT_EQ(vj_get_bytes_allocated(), before);
            ASSERT_EQ(std::memcmp(vj_as_string(left)->chars, item.left, item.left_size), 0);
            ASSERT_EQ(std::memcmp(vj_as_string(right)->chars, item.right, item.right_size), 0);
        }
        const auto ascii = vj_value_string(vj_string_new("A", 1));
        const auto unicode = vj_value_string(vj_string_new("Ä", 2));
        VjValue result = vj_value_int(123);
        const auto before = vj_get_bytes_allocated();
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, native, unicode, ascii, &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, native, ascii, unicode, &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, native, ascii, vj_value_int(1), &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, native, vj_value_int(1), ascii, &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, native, ascii, ascii, nullptr));
        VjNative rebound = *native;
        rebound.function = find_native_entry(vm, "_string_to_upper")->function;
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(&rebound, native, ascii, ascii, &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(native, &rebound, ascii, ascii, &result));
        rebound = *native;
        rebound.arity = 2;
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(&rebound, native, ascii, ascii, &result));
        ASSERT_TRUE(!vj::vm::vj_vm_try_lowercase_equal_impl(nullptr, native, ascii, ascii, &result));
        ASSERT_EQ(vj_as_int(result), 123);
        ASSERT_EQ(vj_get_bytes_allocated(), before);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_lower_unchanged_ascii_avoids_allocation) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_to_lower");
        ASSERT_NE(entry, nullptr);
        struct Case { const char* bytes; size_t length; } cases[] = {
            {"content-type", 12}, {"", 0}, {"123-_: /", 8}, {"a\0z", 3}
        };
        for (const auto& item : cases) {
            VjValue input = vj_value_string(vj_string_new(item.bytes, item.length));
            const auto before = vj_get_bytes_allocated();
            VjValue result = vj_value_null();
            for (int i = 0; i < 100; ++i) {
                result = entry->function(1, &input);
                ASSERT_TRUE(vj_is_string(result));
                ASSERT_EQ(vj_as_string(result)->length, item.length);
                ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.bytes, item.length), 0);
            }
            ASSERT_EQ(vj_get_bytes_allocated(), before);
            ASSERT_TRUE(vj_stack_push(&vm->stack, result));
            input = vj_value_null();
            vj_vm_collect_garbage(vm);
            ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.bytes, item.length), 0);
            vj_stack_pop(&vm->stack);
            vj_vm_collect_garbage(vm);
        }
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_lower_preserves_conversion_boundaries) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_to_lower");
        ASSERT_NE(entry, nullptr);
        struct Case { const char* input; size_t length; const char* expected; size_t size; } cases[] = {
            {"Content-TYPE", 12, "content-type", 12},
            {"a\0Z", 3, "a\0z", 3},
            {"A\0Z", 3, "a\0z", 3},
#ifdef VJ_USE_UTF8PROC
            {"AÄΣ", 5, "aäσ", 5},
            {"ÄΣ中文", 10, "äσ中文", 10},
            {"äσ中文", 10, "äσ中文", 10},
            {"\xff", 1, "", 0},
#else
            {"AÄΣ", 5, "aÄΣ", 5},
            // The monolithic VM test target uses the byte-wise C-locale fallback.
            {"ÄΣ中文", 10, "ÄΣ中文", 10},
            {"\xff", 1, "\xff", 1},
#endif
        };
        for (const auto& item : cases) {
            VjValue input = vj_value_string(vj_string_new(item.input, item.length));
            VjValue result = entry->function(1, &input);
            ASSERT_TRUE(vj_is_string(result));
            ASSERT_EQ(vj_as_string(result)->length, item.size);
            if (std::memcmp(vj_as_string(result)->chars, item.expected, item.size) != 0) {
                std::fprintf(stderr, "lower conversion mismatch: input=%s result=%s expected=%s\n",
                             item.input, vj_as_string(result)->chars, item.expected);
            }
            ASSERT_EQ(std::memcmp(vj_as_string(result)->chars, item.expected, item.size), 0);
            ASSERT_EQ(std::memcmp(vj_as_string(input)->chars, item.input, item.length), 0);
            ASSERT_EQ(vj_as_string(result)->hash, vj_string_hash(item.expected, item.size));
        }
        VjValue wrong = vj_value_int(42);
        ASSERT_EQ(vj_as_string(entry->function(1, &wrong))->length, 0U);
        ASSERT_EQ(vj_as_string(entry->function(0, nullptr))->length, 0U);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_string_lower_changed_ascii_reuses_value_results) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    ASSERT_NE(owners[0], nullptr);
    ASSERT_NE(owners[1], nullptr);
    VjString* cached_results[2]{};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_string_to_lower");
        ASSERT_NE(entry, nullptr);

        VjValue first_input = vj_value_string(vj_string_new("Content-TYPE", 12));
        VjValue second_input = vj_value_string(vj_string_new("Content-TYPE", 12));
        ASSERT_NE(vj_as_string(first_input), vj_as_string(second_input));
        ASSERT_TRUE(vj_stack_push(&vm->stack, first_input));
        ASSERT_TRUE(vj_stack_push(&vm->stack, second_input));

        VjValue first_result = entry->function(1, &first_input);
        ASSERT_TRUE(vj_is_string(first_result));
        ASSERT_EQ(std::memcmp(vj_as_string(first_result)->chars, "content-type", 12), 0);
        VjValue second_result = entry->function(1, &second_input);
        ASSERT_TRUE(vj_is_string(second_result));
        ASSERT_EQ(std::memcmp(vj_as_string(second_result)->chars, "content-type", 12), 0);
        ASSERT_EQ(vj_as_string(second_result), vj_as_string(first_result));
        cached_results[owner] = vj_as_string(second_result);

        const auto before = vj_get_bytes_allocated();
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        void* previous_meter = vj_value_allocation_meter_enter(&meter);
        for (unsigned round = 0; round < 2000; ++round) {
            VjValue repeated_result = entry->function(1, &second_input);
            ASSERT_TRUE(vj_is_string(repeated_result));
            ASSERT_EQ(vj_as_string(repeated_result), cached_results[owner]);
        }
        vj_value_allocation_meter_leave(previous_meter);
        ASSERT_EQ(meter.allocation_count, 0U);
        ASSERT_EQ(vj_get_bytes_allocated(), before);

        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[owner]->obj, VJ_OBJ_STRING));
        ASSERT_EQ(std::memcmp(cached_results[owner]->chars, "content-type", 12), 0);
    }
    ASSERT_NE(cached_results[0], cached_results[1]);
    vj_vm_destroy(owners[0]);
    ASSERT_TRUE(vj_gc_is_registered_object(&cached_results[1]->obj, VJ_OBJ_STRING));
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_virtual_key_reads_preserve_identity_bytes_and_allocate_nothing) {
    using vj::vm::vj_vm_try_json_keys_count_impl;
    using vj::vm::vj_vm_try_json_key_bytes_impl;
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        auto parsed = vj_json_parse("{\"a\\u0000b\":1,\"\":2,\"中文\":3}");
        ASSERT_NE(parsed.value, nullptr);
        VjValue source = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, source));
        VjValue binding = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "_json_object_keys_value", &binding));
        auto* target = reinterpret_cast<VjNative*>(vj_as_obj(binding));
        const char* expected[] = {"a\0b", "", "中文"};
        const size_t lengths[] = {3, 0, 6};
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        auto* previous = vj_value_allocation_meter_enter(&meter);
        const auto bytes_before = vj_get_bytes_allocated();
        size_t count = 99;
        ASSERT_TRUE(vj_vm_try_json_keys_count_impl(target, source, &count));
        ASSERT_EQ(count, 3U);
        for (size_t i = 0; i < 3; ++i) {
            const char* bytes = nullptr;
            size_t length = 99;
            ASSERT_TRUE(vj_vm_try_json_key_bytes_impl(target, source, i, &bytes, &length));
            ASSERT_EQ(length, lengths[i]);
            ASSERT_EQ(std::memcmp(bytes, expected[i], length), 0);
        }
        const char* sentinel = "untouched";
        const char* bytes = sentinel;
        size_t length = 99;
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 3, &bytes, &length));
        ASSERT_EQ(bytes, sentinel);
        ASSERT_EQ(length, 99U);
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 0, nullptr, &length));
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 0, &bytes, nullptr));
        count = 99;
        ASSERT_FALSE(vj_vm_try_json_keys_count_impl(target, vj_value_null(), &count));
        ASSERT_FALSE(vj_vm_try_json_keys_count_impl(nullptr, source, &count));
        ASSERT_FALSE(vj_vm_try_json_keys_count_impl(target, source, nullptr));
        auto* original = target->function;
        target->function = [](int, VjValue*) -> VjValue { return vj_value_null(); };
        ASSERT_FALSE(vj_vm_try_json_keys_count_impl(target, source, &count));
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 0, &bytes, &length));
        target->function = original;
        const auto arity = target->arity;
        target->arity = 2;
        ASSERT_FALSE(vj_vm_try_json_keys_count_impl(target, source, &count));
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 0, &bytes, &length));
        target->arity = arity;
        ASSERT_EQ(count, 99U);
        ASSERT_EQ(bytes, sentinel);
        ASSERT_EQ(length, 99U);
        ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);
        ASSERT_EQ(vj_get_bytes_allocated(), bytes_before);
        vj_value_allocation_meter_leave(previous);
        ASSERT_EQ(meter.allocation_count, 0U);
        // No cached view survives a mutation: a new read sees the new object.
        ASSERT_TRUE(vj_json_object_remove(vj_as_json(source)->json, "中文"));
        ASSERT_TRUE(vj_vm_try_json_keys_count_impl(target, source, &count));
        ASSERT_EQ(count, 2U);
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, source, 2, &bytes, &length));
        auto empty = vj_json_parse("{}");
        VjValue empty_source = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(empty.value)));
        ASSERT_TRUE(vj_vm_try_json_keys_count_impl(target, empty_source, &count));
        ASSERT_EQ(count, 0U);
        ASSERT_FALSE(vj_vm_try_json_key_bytes_impl(target, empty_source, 0, &bytes, &length));
        ASSERT_EQ(bytes, sentinel);
        ASSERT_EQ(length, 99U);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_virtual_key_lowercase_compare_allocates_nothing) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        auto parsed = vj_json_parse("{\"X-Custom\":1,\"a\\u0000b\":2}");
        ASSERT_NE(parsed.value, nullptr);
        VjValue source = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, source));
        VjValue keys_binding = vj_value_null();
        VjValue lower_binding = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "_json_object_keys_value", &keys_binding));
        ASSERT_TRUE(vj_vm_get_global(vm, "_string_to_lower", &lower_binding));
        auto* keys = reinterpret_cast<VjNative*>(vj_as_obj(keys_binding));
        auto* lower = reinterpret_cast<VjNative*>(vj_as_obj(lower_binding));
        VjValue match = vj_value_string(vj_string_new("x-custom", 8));
        VjValue upper = vj_value_string(vj_string_new("X-CUSTOM", 8));
        VjValue non_match = vj_value_string(vj_string_new("x-other", 7));
        VjValue unicode = vj_value_string(vj_string_new("中文", 6));
        const auto before = vj_get_bytes_allocated();
        for (VjValue rhs : {match, upper}) {
            VjValue result = vj_value_null();
            ASSERT_TRUE(vj::vm::vj_vm_try_json_key_lowercase_equal_impl(
                keys, lower, source, 0, rhs, &result));
            ASSERT_TRUE(vj_is_bool(result));
            ASSERT_TRUE(vj_as_bool(result));
        }
        VjValue result = vj_value_null();
        ASSERT_TRUE(vj::vm::vj_vm_try_json_key_lowercase_equal_impl(
            keys, lower, source, 0, non_match, &result));
        ASSERT_FALSE(vj_as_bool(result));
        ASSERT_FALSE(vj::vm::vj_vm_try_json_key_lowercase_equal_impl(
            keys, lower, source, 0, unicode, &result));
        ASSERT_EQ(vj_get_bytes_allocated(), before);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_key_snapshot_reports_materialization_oom_without_partial_result) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const std::string key(65536, 'k');
        const std::string text = "{\"first\":1,\"" + key + "\":2}";
        auto parsed = vj_json_parse(text.c_str());
        ASSERT_NE(parsed.value, nullptr);
        VjValue source = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, source));
        const auto* entry = find_native_entry(vm, "_json_object_keys_value");
        ASSERT_NE(entry, nullptr);
        for (bool internal : {false, true}) for (bool buffer : {false, true}) {
            TestHeapFailure failure{0, 1, buffer ? 2 * sizeof(VjValue) : sizeof(VjString) + key.size() + 1};
            VjValue result = vj_value_bool(true);
            {
                TestHeapFailureScope fail(failure);
                if (internal) ASSERT_FALSE(vj::vm::vj_vm_materialize_json_keys_impl(source, &result));
                else result = entry->function(1, &source);
            }
            ASSERT_EQ(failure.hits, 1U);
            if (internal) ASSERT_EQ(result.bits, vj_value_bool(true).bits);
            else ASSERT_TRUE(vj_is_null(result));
            ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OUT_OF_MEMORY);
            vj_vm_clear_error(vm);
            vj_vm_collect_garbage(vm);
            result = entry->function(1, &source);
            ASSERT_TRUE(vj_is_array(result));
            ASSERT_EQ(vj_as_array(result)->count, 2U);
            ASSERT_EQ(vj_as_string(vj_as_array(result)->elements[1])->length, key.size());
            ASSERT_EQ(std::memcmp(vj_as_string(vj_as_array(result)->elements[1])->chars,
                                  key.data(), key.size()), 0);
        }
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_key_snapshot_preserves_binary_names_after_source_collection) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        auto parsed = vj_json_parse("{\"a\\u0000b\":1,\"\":2,\"中文\":3}");
        ASSERT_NE(parsed.value, nullptr);
        VjJsonObject* wrapper = vj_json_wrap_value(parsed.value);
        ASSERT_NE(wrapper, nullptr);
        VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(wrapper));
        const auto* entry = find_native_entry(vm, "_json_object_keys_value");
        ASSERT_NE(entry, nullptr);
        VjValue result = entry->function(1, &input);
        ASSERT_TRUE(vj_is_array(result));
        VjArray* keys = vj_as_array(result);
        ASSERT_EQ(keys->count, 3U);
        ASSERT_EQ(vj_as_string(keys->elements[0])->length, 3U);
        ASSERT_EQ(std::memcmp(vj_as_string(keys->elements[0])->chars, "a\0b", 3), 0);
        ASSERT_EQ(vj_as_string(keys->elements[1])->length, 0U);
        ASSERT_EQ(vj_as_string(keys->elements[2])->length, 6U);
        ASSERT_TRUE(vj_json_object_remove(wrapper->json, "中文"));
        ASSERT_TRUE(vj_stack_push(&vm->stack, result));
        VjValue updated = entry->function(1, &input);
        ASSERT_EQ(vj_as_array(updated)->count, 2U);
        ASSERT_EQ(vj_as_string(vj_as_array(updated)->elements[0])->length, 3U);
        ASSERT_EQ(std::memcmp(vj_as_string(vj_as_array(updated)->elements[0])->chars, "a\0b", 3), 0);
        ASSERT_EQ(vj_as_string(vj_as_array(updated)->elements[1])->length, 0U);
        input = vj_value_null();
        const auto collections = vm->gc_collections;
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vm->gc_collections > collections);
        ASSERT_EQ(std::memcmp(vj_as_string(keys->elements[0])->chars, "a\0b", 3), 0);
        ASSERT_EQ(std::memcmp(vj_as_string(keys->elements[2])->chars, "中文", 6), 0);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_key_snapshot_repeated_text_allocation_cost) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_json_object_keys_value");
        ASSERT_NE(entry, nullptr);
        auto parsed = vj_json_parse("{\"alpha\":1,\"beta\":2,\"gamma\":3,\"delta\":4,\"epsilon\":5,\"a\\u0000b\":6,\"\":7,\"中文\":8}");
        ASSERT_NE(parsed.value, nullptr);
        VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, input));
        const char* expected[] = {"alpha", "beta", "gamma", "delta", "epsilon", "a\0b", "", "中文"};
        const size_t lengths[] = {5, 4, 5, 5, 7, 3, 0, 6};
        VjValue first = entry->function(1, &input);
        ASSERT_TRUE(vj_stack_push(&vm->stack, first));
        // Mutating one returned array must not contaminate later snapshots.
        vj_as_array(first)->elements[0] = vj_value_null();
        vj_vm_collect_garbage(vm);
        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        for (unsigned round = 0; round < 1000; ++round) {
            VjValue value = entry->function(1, &input);
            ASSERT_TRUE(vj_is_array(value));
            VjArray* keys = vj_as_array(value);
            ASSERT_NE(keys, vj_as_array(first));
            ASSERT_EQ(keys->count, 8U);
            for (size_t i = 0; i < 8; ++i) {
                ASSERT_TRUE(vj_is_string(keys->elements[i]));
                auto* key = vj_as_string(keys->elements[i]);
                ASSERT_TRUE(vj_gc_is_registered_object(&key->obj, VJ_OBJ_STRING));
                ASSERT_EQ(key->length, lengths[i]);
                ASSERT_EQ(std::memcmp(key->chars, expected[i], lengths[i]), 0);
            }
        }
        size_t site_count = 0;
        const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t allocations = 0;
        for (size_t i = 0; i < site_count; ++i) allocations += sites[i].total_allocs;
        std::printf("    warmed objectKeys allocations=%zu for 1000 eight-key snapshots\n", allocations);
        const char* gate = std::getenv("VJ_VM_KEY_SNAPSHOT_ALLOCATION_GATE");
        if (gate && std::strcmp(gate, "1") == 0) ASSERT_EQ(allocations, 2000U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;
        ASSERT_TRUE(vj_is_null(vj_as_array(first)->elements[0]));
        vj_stack_pop(&vm->stack);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_key_text_reuse_preserves_bounded_owner_lifetimes) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    VjString* retained[2]{};
    for (unsigned owner = 0; owner < 2; ++owner) {
        auto* vm = owners[owner];
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_json_object_keys_value");
        ASSERT_NE(entry, nullptr);
        auto snapshot = [&](const std::string& key) {
            const std::string json = "{\"" + key + "\":1}";
            auto parsed = vj_json_parse(json.c_str());
            ASSERT_NE(parsed.value, nullptr);
            VjValue input = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
            ASSERT_TRUE(vj_stack_push(&vm->stack, input));
            auto value = entry->function(1, &input);
            vj_stack_pop(&vm->stack);
            ASSERT_TRUE(vj_is_array(value));
            ASSERT_EQ(vj_as_array(value)->count, 1U);
            auto* text = vj_as_string(vj_as_array(value)->elements[0]);
            ASSERT_EQ(text->length, key.size());
            ASSERT_EQ(std::memcmp(text->chars, key.data(), key.size()), 0);
            return value;
        };
        // Deliberately collide two distinct names in the bounded table.
        const std::string first_key = "persistentKey";
        std::string collision;
        for (unsigned i = 0; i < 10000; ++i) {
            auto candidate = "collision" + std::to_string(i);
            if (candidate.size() == first_key.size() &&
                vj_string_hash(candidate.data(), candidate.size()) % 256 ==
                vj_string_hash(first_key.data(), first_key.size()) % 256) {
                collision = candidate;
                break;
            }
        }
        ASSERT_FALSE(collision.empty());
        auto first = snapshot(first_key);
        ASSERT_TRUE(vj_stack_push(&vm->stack, first));
        auto second = snapshot(collision);
        ASSERT_TRUE(vj_stack_push(&vm->stack, second));
        vj_vm_collect_garbage(vm);
        auto* first_text = vj_as_string(vj_as_array(first)->elements[0]);
        ASSERT_TRUE(vj_gc_is_registered_object(&first_text->obj, VJ_OBJ_STRING));
        ASSERT_EQ(std::memcmp(first_text->chars, first_key.data(), first_key.size()), 0);
        ASSERT_EQ(std::strcmp(vj_as_string(vj_as_array(second)->elements[0])->chars, collision.c_str()), 0);
        vj_stack_pop(&vm->stack);
        vj_stack_pop(&vm->stack);
        vj_vm_collect_garbage(vm);
        const auto before_churn = vj_get_bytes_allocated();
        for (unsigned i = 0; i < 4096; ++i) {
            snapshot("unique" + std::to_string(i));
            // Large, attacker-controlled names must not be retained in a pool.
            if (i % 64 == 0) {
                snapshot(std::string(8192, 'x') + std::to_string(i));
                vj_vm_collect_garbage(vm);
            }
        }
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_get_bytes_allocated() <= before_churn + 256 * (sizeof(VjString) + 129));
        auto last = snapshot(first_key);
        retained[owner] = vj_as_string(vj_as_array(last)->elements[0]);
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(retained[owner]), VJ_OBJ_STRING));
        ASSERT_EQ(std::strcmp(retained[owner]->chars, "persistentKey"), 0);
        if (owner) ASSERT_NE(retained[0], retained[1]);
    }
    vj_vm_destroy(owners[0]);
    ASSERT_FALSE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(retained[0]), VJ_OBJ_STRING));
    ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(retained[1]), VJ_OBJ_STRING));
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_node_type_preserves_wrapped_and_tagged_semantics) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_json_node_type");
        ASSERT_NE(entry, nullptr);
        struct Case { VjValue input; const char* expected; } cases[] = {
            {vj_value_null(), "null"},
            {vj_value_bool(false), "boolean"},
            {vj_value_int(42), "number"},
            {vj_value_double(1.25), "number"},
            {vj_value_string(vj_string_new("test", 4)), "string"},
            {vj_value_array(vj_array_new(0)), "array"},
            {vj_value_obj(reinterpret_cast<VjObj*>(vj_object_new(0, 0))), "object"}
        };
        auto check = [&](VjValue input, const char* expected) {
            VjValue first = entry->function(1, &input);
            ASSERT_TRUE(vj_is_string(first));
            ASSERT_EQ(std::strcmp(vj_as_string(first)->chars, expected), 0);
            const auto bytes = vj_get_bytes_allocated();
            VjValue repeated = entry->function(1, &input);
            ASSERT_TRUE(vj_is_string(repeated));
            ASSERT_EQ(std::strcmp(vj_as_string(repeated)->chars, expected), 0);
            ASSERT_EQ(vj_get_bytes_allocated(), bytes);
        };
        for (const auto& item : cases) check(item.input, item.expected);
        const char* texts[] = {"null", "false", "42", "\"text\"", "[]", "{}"};
        const char* expected[] = {"null", "boolean", "number", "string", "array", "object"};
        for (size_t i = 0; i < 6; ++i) {
            VjJsonResult parsed = vj_json_parse(texts[i]);
            ASSERT_NE(parsed.value, nullptr);
            VjJsonObject* wrapped = vj_json_wrap_value(parsed.value);
            ASSERT_NE(wrapped, nullptr);
            check(vj_value_obj(reinterpret_cast<VjObj*>(wrapped)), expected[i]);
        }
        VjValue missing = entry->function(0, nullptr);
        ASSERT_TRUE(vj_is_string(missing));
        ASSERT_EQ(std::strcmp(vj_as_string(missing)->chars, "invalid"), 0);
        vj_vm_collect_garbage(vm);
        // Exercise every cached label after its first result has left the stack.
        for (size_t i = 0; i < 6; ++i) {
            VjJsonResult parsed = vj_json_parse(texts[i]);
            ASSERT_NE(parsed.value, nullptr);
            VjJsonObject* wrapped = vj_json_wrap_value(parsed.value);
            ASSERT_NE(wrapped, nullptr);
            check(vj_value_obj(reinterpret_cast<VjObj*>(wrapped)), expected[i]);
        }
        missing = entry->function(0, nullptr);
        ASSERT_EQ(std::strcmp(vj_as_string(missing)->chars, "invalid"), 0);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_value_type_reuses_owner_root_across_gc_and_reset) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create()};
    VjString* retained[2]{};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        ASSERT_NE(vm, nullptr);
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_json_value_type");
        ASSERT_NE(entry, nullptr);
        VjValue json_wrapper = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(
            vj_json_parse("{\"name\":\"vj\"}").value)));
        VjValue values[] = {
            vj_value_null(), vj_value_bool(true), vj_value_int(42),
            vj_value_double(1.25), vj_value_string(vj_string_new("text", 4)),
            vj_value_array(vj_array_new(0)), json_wrapper
        };
        const char* expected[] = {"null", "bool", "int", "float", "string", "array", "json"};
        for (size_t index = 0; index < 7; ++index) {
            VjValue first = entry->function(1, &values[index]);
            ASSERT_TRUE(vj_is_string(first));
            ASSERT_EQ(std::strcmp(vj_as_string(first)->chars, expected[index]), 0);
            retained[owner] = vj_as_string(first);
            const auto before = vj_get_bytes_allocated();
            for (unsigned repeat = 0; repeat < 100; ++repeat) {
                VjValue repeated = entry->function(1, &values[index]);
                ASSERT_EQ(vj_as_string(repeated), retained[owner]);
            }
            ASSERT_EQ(vj_get_bytes_allocated(), before);
        }
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&retained[owner]->obj, VJ_OBJ_STRING));
        vj_vm_reset(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(&retained[owner]->obj, VJ_OBJ_STRING));
        VjValue result = entry->function(1, &values[0]);
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "null"), 0);
        retained[owner] = vj_as_string(result);
    }
    ASSERT_NE(retained[0], retained[1]);
    vj_vm_destroy(owners[0]);
    ASSERT_TRUE(vj_gc_is_registered_object(&retained[1]->obj, VJ_OBJ_STRING));
    vj_vm_destroy(owners[1]);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_node_type_reuses_owner_root_across_gc_and_reset) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* first = vj_vm_create();
    VjVM* second = vj_vm_create();
    VjString* names[2] = {};
    VjVM* owners[] = {first, second};
    for (size_t i = 0; i < 2; ++i) {
        ASSERT_NE(owners[i], nullptr);
        VMAllocationScope scope(owners[i]);
        const auto* entry = find_native_entry(owners[i], "_json_node_type");
        ASSERT_NE(entry, nullptr);
        VjValue argument = vj_value_null();
        VjValue result = entry->function(1, &argument);
        ASSERT_TRUE(vj_is_string(result));
        names[i] = vj_as_string(result);
        ASSERT_EQ(std::strcmp(names[i]->chars, "null"), 0);
        const auto warmed_bytes = vj_get_bytes_allocated();
        for (int repetition = 0; repetition < 100; ++repetition) {
            result = entry->function(1, &argument);
            ASSERT_TRUE(vj_is_string(result));
            ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "null"), 0);
        }
        ASSERT_EQ(vj_get_bytes_allocated(), warmed_bytes);
        vj_vm_collect_garbage(owners[i]);
        ASSERT_TRUE(vj_gc_is_registered_object(&names[i]->obj, VJ_OBJ_STRING));
        vj_vm_reset(owners[i]);
        vj_vm_collect_garbage(owners[i]);
        ASSERT_TRUE(vj_gc_is_registered_object(&names[i]->obj, VJ_OBJ_STRING));
        result = entry->function(1, &argument);
        ASSERT_EQ(vj_as_string(result), names[i]);
    }
    ASSERT_NE(names[0], names[1]);
    vj_vm_destroy(first);
    ASSERT_TRUE(vj_gc_is_registered_object(&names[1]->obj, VJ_OBJ_STRING));
    ASSERT_EQ(std::strcmp(names[1]->chars, "null"), 0);
    vj_vm_destroy(second);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_string_empty_result_reuses_owner_root) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* first = vj_vm_create();
    VjVM* second = vj_vm_create();
    VjString* empty_results[2] = {};
    VjVM* owners[] = {first, second};
    for (size_t owner = 0; owner < 2; ++owner) {
        VjVM* vm = owners[owner];
        ASSERT_NE(vm, nullptr);
        {
            VMAllocationScope scope(vm);
            const auto* entry = find_native_entry(vm, "_json_object_get_string");
            ASSERT_NE(entry, nullptr);
            std::string long_text(160, 'x');
            std::string document = "{\"name\":\"VJ\",\"count\":42,\"long\":\"" +
                long_text + "\"}";
            VjJsonResult parsed = vj_json_parse(document.c_str());
            ASSERT_NE(parsed.value, nullptr);
            VjValue source = vj_value_obj(
                reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
            ASSERT_TRUE(vj_stack_push(&vm->stack, source));
            VjValue missing_key = vj_value_string(vj_string_new("missing", 7));
            VjValue count_key = vj_value_string(vj_string_new("count", 5));
            VjValue name_key = vj_value_string(vj_string_new("name", 4));
            VjValue long_key = vj_value_string(vj_string_new("long", 4));
            ASSERT_TRUE(vj_stack_push(&vm->stack, missing_key));
            ASSERT_TRUE(vj_stack_push(&vm->stack, count_key));
            ASSERT_TRUE(vj_stack_push(&vm->stack, name_key));
            ASSERT_TRUE(vj_stack_push(&vm->stack, long_key));

            VjValue missing_args[] = {source, missing_key};
            VjValue first_empty = entry->function(2, missing_args);
            ASSERT_TRUE(vj_is_string(first_empty));
            ASSERT_EQ(vj_as_string(first_empty)->length, 0U);
            empty_results[owner] = vj_as_string(first_empty);

            VjValue count_args[] = {source, count_key};
            VjValue count_result = entry->function(2, count_args);
            ASSERT_EQ(vj_as_string(count_result), empty_results[owner]);

            vm->allocation_profiler = vj_mem_profiler_create();
            ASSERT_NE(vm->allocation_profiler, nullptr);
            for (unsigned round = 0; round < 1000; ++round) {
                ASSERT_EQ(vj_as_string(entry->function(2, missing_args)),
                          empty_results[owner]);
                ASSERT_EQ(vj_as_string(entry->function(2, count_args)),
                          empty_results[owner]);
            }
            size_t site_count = 0;
            const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
            size_t allocations = 0;
            for (size_t i = 0; i < site_count; ++i) allocations += sites[i].total_allocs;
            ASSERT_EQ(allocations, 0U);
            vj_mem_profiler_destroy(vm->allocation_profiler);
            vm->allocation_profiler = nullptr;

            VjValue present_args[] = {source, name_key};
            VjValue first_present = entry->function(2, present_args);
            ASSERT_TRUE(vj_is_string(first_present));
            ASSERT_EQ(std::strcmp(vj_as_string(first_present)->chars, "VJ"), 0);
            VjString* present_result = vj_as_string(first_present);
            ASSERT_TRUE(vj_stack_push(&vm->stack, first_present));
            VjValue second_present = entry->function(2, present_args);
            ASSERT_TRUE(vj_is_string(second_present));
            ASSERT_EQ(std::strcmp(vj_as_string(second_present)->chars, "VJ"), 0);
            ASSERT_EQ(vj_as_string(first_present), vj_as_string(second_present));

            vm->allocation_profiler = vj_mem_profiler_create();
            ASSERT_NE(vm->allocation_profiler, nullptr);
            for (unsigned round = 0; round < 1000; ++round) {
                ASSERT_EQ(vj_as_string(entry->function(2, present_args)),
                          vj_as_string(first_present));
            }
            size_t present_site_count = 0;
            const auto* present_sites = vj_mem_profiler_sites(
                vm->allocation_profiler, &present_site_count);
            size_t present_allocations = 0;
            for (size_t i = 0; i < present_site_count; ++i) {
                present_allocations += present_sites[i].total_allocs;
            }
            ASSERT_EQ(present_allocations, 0U);
            vj_mem_profiler_destroy(vm->allocation_profiler);
            vm->allocation_profiler = nullptr;

            VjValue long_args[] = {source, long_key};
            VjValue long_result = entry->function(2, long_args);
            ASSERT_TRUE(vj_is_string(long_result));
            ASSERT_EQ(vj_as_string(long_result)->length, long_text.size());
            ASSERT_EQ(std::memcmp(vj_as_string(long_result)->chars,
                                  long_text.data(), long_text.size()), 0);
            ASSERT_NE(vj_as_string(long_result), nullptr);

            vj_vm_collect_garbage(vm);
            ASSERT_TRUE(vj_gc_is_registered_object(&empty_results[owner]->obj, VJ_OBJ_STRING));
            ASSERT_TRUE(vj_gc_is_registered_object(&present_result->obj, VJ_OBJ_STRING));
            vj_vm_reset(vm);
            vj_vm_collect_garbage(vm);
            ASSERT_TRUE(vj_gc_is_registered_object(&empty_results[owner]->obj, VJ_OBJ_STRING));
            ASSERT_TRUE(vj_gc_is_registered_object(&present_result->obj, VJ_OBJ_STRING));

            VjValue invalid_args[] = {vj_value_null(), vj_value_null()};
            VjValue after_reset = entry->function(2, invalid_args);
            ASSERT_EQ(vj_as_string(after_reset), empty_results[owner]);
        }
    }
    ASSERT_NE(empty_results[0], empty_results[1]);
    vj_vm_destroy(first);
    ASSERT_FALSE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(empty_results[0]),
                                             VJ_OBJ_STRING));
    ASSERT_TRUE(vj_gc_is_registered_object(&empty_results[1]->obj, VJ_OBJ_STRING));
    vj_vm_destroy(second);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_json_text_insensitive_lookup_avoids_key_snapshot) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        const auto* entry = find_native_entry(vm, "_json_object_get_text_insensitive");
        ASSERT_NE(entry, nullptr);
        VjJsonResult parsed = vj_json_parse(
            "{\"Host\":\"example.test:3000\",\"X-Empty\":\"first\","
            "\"x-EMPTY\":\"\",\"Count\":42}");
        ASSERT_NE(parsed.value, nullptr);
        VjValue source = vj_value_obj(
            reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        VjValue host_key = vj_value_string(vj_string_new("host", 4));
        VjValue empty_key = vj_value_string(vj_string_new("x-empty", 7));
        VjValue count_key = vj_value_string(vj_string_new("count", 5));
        ASSERT_TRUE(vj_stack_push(&vm->stack, source));
        ASSERT_TRUE(vj_stack_push(&vm->stack, host_key));
        ASSERT_TRUE(vj_stack_push(&vm->stack, empty_key));
        ASSERT_TRUE(vj_stack_push(&vm->stack, count_key));

        VjValue host_args[] = {source, host_key};
        VjValue host = entry->function(2, host_args);
        ASSERT_TRUE(vj_is_string(host));
        ASSERT_EQ(std::strcmp(vj_as_string(host)->chars, "example.test:3000"), 0);

        VjValue empty_args[] = {source, empty_key};
        VjValue empty = entry->function(2, empty_args);
        ASSERT_TRUE(vj_is_string(empty));
        ASSERT_EQ(vj_as_string(empty)->length, 0U);

        VjValue count_args[] = {source, count_key};
        VjValue count = entry->function(2, count_args);
        ASSERT_TRUE(vj_is_string(count));
        ASSERT_EQ(std::strcmp(vj_as_string(count)->chars, "42"), 0);

        vm->allocation_profiler = vj_mem_profiler_create();
        ASSERT_NE(vm->allocation_profiler, nullptr);
        for (unsigned round = 0; round < 1000; ++round) {
            VjValue repeated = entry->function(2, host_args);
            ASSERT_TRUE(vj_is_string(repeated));
            ASSERT_EQ(std::strcmp(vj_as_string(repeated)->chars,
                                  "example.test:3000"), 0);
        }
        size_t site_count = 0;
        const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
        size_t allocations = 0;
        for (size_t index = 0; index < site_count; ++index) {
            allocations += sites[index].total_allocs;
        }
        ASSERT_EQ(allocations, 0U);
        vj_mem_profiler_destroy(vm->allocation_profiler);
        vm->allocation_profiler = nullptr;
    }
    vj_vm_destroy(vm);
}

static void assert_tag_only_variant_result(VjVM* vm, VjClosure* callee) {
    ASSERT_NE(callee, nullptr);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(callee), nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_object(result));
    VjObject const* const variant = vj_as_object(result);
    ASSERT_EQ(variant->field_count, 2U);
    ASSERT_TRUE(vj_is_int(variant->fields[0]));
    ASSERT_EQ(vj_as_int(variant->fields[0]), 0);
    ASSERT_TRUE(vj_is_null(variant->fields[1]));
}

static void assert_objects_present(const VjObj* const* expected, size_t count) {
    bool found[4] = {};
    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        for (size_t i = 0; i < count; ++i) {
            if (obj == expected[i]) found[i] = true;
        }
    }
    for (size_t i = 0; i < count; ++i) ASSERT_TRUE(found[i]);
}

static void assert_objects_absent(const VjObj* const* expected, size_t count) {
    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        for (size_t i = 0; i < count; ++i) ASSERT_NE(obj, expected[i]);
    }
}

static size_t count_value_objects() {
    size_t count = 0;
    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ++count;
    }
    return count;
}

TEST(vm_destroy_releases_unrooted_value_graph) {
    size_t const baseline_bytes = vj_get_bytes_allocated();
    size_t const baseline_objects = count_value_objects();

    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    VjVM* const previous = vj::vm::vj_vm_native_enter_impl(vm);
    VjString* text = vj_string_new("owned by value graph", 20);
    VjArray* inner = vj_array_new(1);
    VjArray* outer = vj_array_new(2);
    ASSERT_NE(text, nullptr);
    ASSERT_NE(inner, nullptr);
    ASSERT_NE(outer, nullptr);
    vj_array_push(inner, vj_value_string(text));
    vj_array_push(outer, vj_value_array(inner));
    vj_array_push(outer, vj_value_int(42));
    ASSERT_TRUE(vj_get_bytes_allocated() > baseline_bytes);
    ASSERT_TRUE(count_value_objects() > baseline_objects);
    vj::vm::vj_vm_native_leave_impl(previous);

    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), baseline_bytes);
    ASSERT_EQ(count_value_objects(), baseline_objects);
}

TEST(vm_destroy_preserves_objects_owned_by_another_vm) {
    VjVM* first = vj_vm_create();
    VjVM* second = vj_vm_create();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);

    VjVMStats first_before{};
    VjVMStats second_before{};
    vj_vm_get_stats(first, &first_before);
    vj_vm_get_stats(second, &second_before);

    VjVM* const previous = vj::vm::vj_vm_native_enter_impl(second);
    VjString* const second_value =
        vj_string_new("second-vm-owned", 15);
    vj::vm::vj_vm_native_leave_impl(previous);
    ASSERT_NE(second_value, nullptr);
    ASSERT_TRUE(vj_vm_push(second, vj_value_string(second_value)));

    VjVMStats first_after_allocation{};
    VjVMStats second_after_allocation{};
    vj_vm_get_stats(first, &first_after_allocation);
    vj_vm_get_stats(second, &second_after_allocation);
    ASSERT_EQ(first_after_allocation.bytes_allocated,
              first_before.bytes_allocated);
    ASSERT_TRUE(second_after_allocation.bytes_allocated >
                second_before.bytes_allocated);

    vj_vm_destroy(first);
    const bool survived_first_destroy = vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(second_value), VJ_OBJ_STRING);
    VjVMStats second_after_first_destroy{};
    vj_vm_get_stats(second, &second_after_first_destroy);

    vj_vm_destroy(second);
    ASSERT_TRUE(survived_first_destroy);
    ASSERT_EQ(second_after_first_destroy.bytes_allocated,
              second_after_allocation.bytes_allocated);
}

struct ClosureAggregateFixture {
    VjArray* captured;
    VjFunction* function;
    VjClosure* closure;
    VjUpvalue* upvalue;
};

static ClosureAggregateFixture create_closure_aggregate_fixture(int64_t value) {
    ClosureAggregateFixture fixture{};
    fixture.captured = vj_array_new(1);
    ASSERT_NE(fixture.captured, nullptr);
    vj_array_push(fixture.captured, vj_value_int(value));
    fixture.function = vj_function_new();
    ASSERT_NE(fixture.function, nullptr);
    fixture.function->upvalue_count = 1;
    fixture.closure = vj_closure_new(fixture.function);
    ASSERT_NE(fixture.closure, nullptr);
    fixture.upvalue = vj_upvalue_new(nullptr);
    ASSERT_NE(fixture.upvalue, nullptr);
    fixture.upvalue->closed = vj_value_array(fixture.captured);
    fixture.upvalue->is_closed = true;
    fixture.closure->upvalues[0] = fixture.upvalue;
    return fixture;
}

static void assert_json_items_root(VjVM* vm) {
    VjValue const retained = vj_vm_peek(vm, 0);
    ASSERT_TRUE(vj_is_json(retained));
    VjJsonObject const* json = vj_as_json(retained);
    char* serialized = vj_json_stringify(json->json);
    ASSERT_NE(serialized, nullptr);
    ASSERT_EQ(strcmp(serialized, "{\"items\":[11]}"), 0);
    vj_heap_free(serialized);
}

static VjFuture* submit_cancelled_task(VjVM* vm, VjValue callee,
                                       VjVMTaskFailurePoint point,
                                       const VjValue* args, size_t arg_count,
                                       bool pump) {
    vj_vm_task_fail_next(vm, point);
    VjFuture* future = vj_vm_task_submit(vm, callee, args, (int)arg_count);
    ASSERT_NE(future, nullptr);
    ASSERT_EQ(vj_future_state(future), VJ_FUTURE_CANCELLED);
    if (pump) ASSERT_EQ(vj_vm_task_pump(vm, 0), 0);
    ASSERT_EQ(vm->returned_root_count, 0);
    return future;
}

static void assert_resolved_scalar(VjVM* vm, VjFuture* future) {
    ASSERT_EQ(vj_vm_task_pump(vm, 1), 1);
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT_EQ(vj_future_wait_for(future, 0, &value_bits, &error),
              VJ_FUTURE_WAIT_RESOLVED);
    ASSERT_EQ(error, nullptr);
    ASSERT_EQ(vj_as_int(VjValue{.bits = value_bits}), 42);
}

static void exercise_task_failure_allocations(VjVM* vm, VjValue callee) {
    VjFuture* future = submit_cancelled_task(
        vm, callee, VJ_VM_TASK_FAILURE_CALL_RECORD, nullptr, 0, true);
    vj_future_release(future);
    future = submit_cancelled_task(
        vm, callee, VJ_VM_TASK_FAILURE_CALLEE_ROOT, nullptr, 0, false);
    vj_future_release(future);

    vj::vm::VmExecutionScope allocation_scope(vm);
    ASSERT_TRUE(allocation_scope);
    VjArray* argument_array = vj_array_new(1);
    ASSERT_NE(argument_array, nullptr);
    VjValue const argument = vj_value_array(argument_array);
    future = submit_cancelled_task(
        vm, callee, VJ_VM_TASK_FAILURE_ARGUMENT_ROOT, &argument, 1, false);
    vj_future_release(future);
    future = submit_cancelled_task(
        vm, callee, VJ_VM_TASK_FAILURE_TRANSPORT, nullptr, 0, true);
    vj_future_release(future);
}

static void exercise_task_handle_failure(VjVM* vm) {
    BCModule* task_module = create_named_function_module("taskFailure", "taskWork");
    ASSERT_NE(task_module, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, task_module), VJ_RESULT_OK);
    VjValue task_work = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "taskWork", &task_work));
    ASSERT_TRUE(vj_is_callable(task_work));

    vj_vm_task_fail_next(vm, VJ_VM_TASK_FAILURE_HANDLE);
    VjValue spawn_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "_task_spawn", &task_work, 1, &spawn_result),
              VJ_RESULT_OUT_OF_MEMORY);
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OUT_OF_MEMORY);
    vj_vm_clear_error(vm);
    ASSERT_EQ(vj_vm_task_pump(vm, 1), 1);
    ASSERT_EQ(g_vm_task_scalar_calls.load(std::memory_order_relaxed), 0);
    ASSERT_EQ(vm->returned_root_count, 0);
    bc_module_destroy(task_module);
}

static void assert_cancelled_task_state(VjVM* vm, VjNative* native) {
    VjFuture* cancelled = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT_NE(cancelled, nullptr);
    ASSERT_TRUE(vj_future_cancel(cancelled));
    ASSERT_FALSE(vj_future_cancel(cancelled));
    ASSERT_EQ(vj_vm_task_pump(vm, 1), 1);
    ASSERT_EQ(vj_future_state(cancelled), VJ_FUTURE_CANCELLED);
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT_EQ(vj_future_wait_for(cancelled, 0, &value_bits, &error),
              VJ_FUTURE_WAIT_CANCELLED);
    ASSERT_EQ(vj_future_wait_for(cancelled, 0, &value_bits, &error),
              VJ_FUTURE_WAIT_CANCELLED);
    ASSERT_EQ(g_vm_task_scalar_calls.load(std::memory_order_relaxed), 0);
    vj_future_release(cancelled);
}

static void assert_resolved_task_state(VjVM* vm, VjNative* native) {
    VjFuture* resolved = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT_NE(resolved, nullptr);
    ASSERT_EQ(vj_vm_task_pump(vm, 1), 1);
    ASSERT_FALSE(vj_future_cancel(resolved));
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT_EQ(vj_future_wait_for(resolved, 0, &value_bits, &error),
              VJ_FUTURE_WAIT_RESOLVED);
    ASSERT_EQ(vj_as_int(VjValue{.bits = value_bits}), 42);
    ASSERT_EQ(vj_future_wait_for(resolved, 0, &value_bits, &error),
              VJ_FUTURE_WAIT_RESOLVED);
    ASSERT_EQ(vj_as_int(VjValue{.bits = value_bits}), 42);
    vj_future_release(resolved);
}

TEST(vm_stats) {
    VjVM* vm = vj_vm_create();

    VjVMStats stats;
    vj_vm_get_stats(vm, &stats);

    // Check that stats are initialized
    ASSERT_EQ(stats.instructions_executed, 0);
    ASSERT_TRUE(stats.natives_registered > 0);  // stdlib registered

    vj_vm_destroy(vm);
}

TEST(vm_gc_jit_spills_supplement_unproven_physical_roots) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        VjArray* inner = nullptr;
        VjArray* live = create_nested_array_root(73, &inner);
        VjString* physical = vj_string_new("physical-only", 13);
        ASSERT_NE(live, nullptr);
        ASSERT_NE(physical, nullptr);
        VjObj* const physical_object = reinterpret_cast<VjObj*>(physical);
        VjObj* const live_object = reinterpret_cast<VjObj*>(live);
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(physical)));
        VjValue roots[] = {vj_value_array(live)};
        VjBaselineFrame frame{};
        frame.vm = vm;
        frame.slots = vm->stack.value_stack.values;
        frame.local_count = 1;
        frame.slot_capacity = 1;
        frame.stack_top = 1;
        frame.jit_roots = roots;
        frame.jit_root_count = 1;
        vm->active_baseline_frame = &frame;

        const auto collections = vm->gc_collections;
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vm->gc_collections > collections);
        ASSERT_TRUE(vj_gc_is_registered_object(physical_object, VJ_OBJ_STRING));
        assert_nested_array_root(roots[0], 73);

        // Count zero is not an assertion of precise root authority. A physical
        // value must survive even while the old spill pointer remains present.
        frame.jit_root_count = 0;
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(physical_object, VJ_OBJ_STRING));
        ASSERT_FALSE(vj_gc_is_registered_object(live_object, VJ_OBJ_ARRAY));

        // Removing the actual physical root, not merely publishing a spill
        // list, makes the first object collectible under the current contract.
        frame.slots[0] = vj_value_null();
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(physical_object, VJ_OBJ_STRING));
        frame.jit_roots = nullptr;
        vm->active_baseline_frame = nullptr;
        vj_vm_pop(vm);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_precise_jit_locals_release_dead_values_and_preserve_neighbors) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        VjArray* inner = nullptr;
        VjArray* live = create_nested_array_root(91, &inner);
        VjObj* const live_object = reinterpret_cast<VjObj*>(live);
        VjString* before = vj_string_new("before", 6);
        VjString* dead = vj_string_new("dead", 4);
        VjString* after = vj_string_new("after", 5);
        VjObj* const dead_object = reinterpret_cast<VjObj*>(dead);
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(before)));
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(dead)));
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(after)));
        VjValue roots[] = {vj_value_array(live)};
        VjBaselineFrame frame{};
        frame.vm = vm;
        frame.slots = vm->stack.value_stack.values + 1;
        frame.local_count = 1;
        frame.slot_capacity = 2;
        frame.stack_top = 2;
        frame.jit_roots = roots;
        frame.jit_root_count = 1;
        frame.jit_roots_authoritative = 1;
        vm->active_baseline_frame = &frame;
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(dead_object, VJ_OBJ_STRING));
        assert_nested_array_root(roots[0], 91);
        ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(before), VJ_OBJ_STRING));
        ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(after), VJ_OBJ_STRING));

        // An explicitly published empty set differs from an unpublished set.
        frame.jit_root_count = 0;
        frame.jit_roots = nullptr;
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(live_object, VJ_OBJ_ARRAY));
        ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(after), VJ_OBJ_STRING));
        frame.slots[0] = vj_value_string(after);
        frame.jit_roots_authoritative = 0;
        vj_vm_pop(vm);
        vj_vm_collect_garbage(vm);
        ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(after), VJ_OBJ_STRING));
        vm->active_baseline_frame = nullptr;
        vj_vm_pop(vm);
        vj_vm_pop(vm);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_precise_jit_windows_fail_closed) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    VjVM* other_vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_NE(other_vm, nullptr);
    {
        VMAllocationScope scope(vm);
        for (int scenario = 0; scenario < 6; ++scenario) {
            VjString* value = vj_string_new("protected", 9);
            VjObj* const object = reinterpret_cast<VjObj*>(value);
            ASSERT_TRUE(vj_vm_push(vm, vj_value_string(value)));
            VjBaselineFrame frame{};
            frame.vm = vm;
            frame.slots = vm->stack.value_stack.values;
            frame.local_count = 1;
            frame.slot_capacity = 2;
            frame.stack_top = 1;
            frame.jit_roots_authoritative = 1;
            VjBaselineFrame child{};
            vm->active_baseline_frame = &frame;
            if (scenario == 0) frame.jit_roots_authoritative = 0;
            if (scenario == 1) frame.jit_roots_authoritative = 2;
            if (scenario == 2) frame.vm = other_vm;
            if (scenario == 3) frame.local_count = 2; // Beyond actual stack top.
            if (scenario == 4) frame.slots = reinterpret_cast<VjValue*>(
                reinterpret_cast<char*>(frame.slots) + 1);
            if (scenario == 5) {
                child.vm = vm;
                child.slots = frame.slots;
                child.local_count = 1;
                child.slot_capacity = 1;
                child.stack_top = 1;
                child.parent = &frame;
                vm->active_baseline_frame = &child;
            }
            vj_vm_collect_garbage(vm);
            ASSERT_TRUE(vj_gc_is_registered_object(object, VJ_OBJ_STRING));
            ASSERT_EQ(std::memcmp(value->chars, "protected", 9), 0);
            vm->active_baseline_frame = nullptr;
            vj_vm_pop(vm);
            vj_vm_collect_garbage(vm);
            ASSERT_FALSE(vj_gc_is_registered_object(object, VJ_OBJ_STRING));
        }
    }
    vj_vm_destroy(other_vm);
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_nested_precise_windows_preserve_interpreter_overlap) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    {
        VMAllocationScope scope(vm);
        auto* first = vj_string_new("outer-dead", 10);
        auto* second = vj_string_new("inner-live", 10);
        auto* first_object = reinterpret_cast<VjObj*>(first);
        auto* second_object = reinterpret_cast<VjObj*>(second);
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(first)));
        ASSERT_TRUE(vj_vm_push(vm, vj_value_string(second)));
        VjBaselineFrame outer{};
        outer.vm = vm;
        outer.slots = vm->stack.value_stack.values;
        outer.local_count = 1;
        outer.slot_capacity = 2;
        outer.stack_top = 2;
        outer.jit_roots_authoritative = 1;
        VjBaselineFrame inner{};
        inner.vm = vm;
        inner.slots = outer.slots + 1;
        inner.local_count = 1;
        inner.slot_capacity = 1;
        inner.stack_top = 1;
        inner.jit_roots_authoritative = 1;
        inner.parent = &outer;
        vm->active_baseline_frame = &inner;
        auto* closure = vj_closure_new(vj_function_new());
        ASSERT_NE(closure, nullptr);
        ASSERT_NE(vj_callstack_push(&vm->stack.call_stack, closure, inner.slots), nullptr);
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(first_object, VJ_OBJ_STRING));
        ASSERT_TRUE(vj_gc_is_registered_object(second_object, VJ_OBJ_STRING));
        ASSERT_EQ(std::memcmp(second->chars, "inner-live", 10), 0);
        vj_callstack_pop(&vm->stack.call_stack);
        vj_vm_collect_garbage(vm);
        ASSERT_FALSE(vj_gc_is_registered_object(second_object, VJ_OBJ_STRING));
        vm->active_baseline_frame = nullptr;
        vj_vm_pop(vm);
        vj_vm_pop(vm);
    }
    vj_vm_destroy(vm);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_preserves_nested_aggregate_roots) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* inner = nullptr;
    VjArray* outer = create_nested_array_root(7, &inner);
    ASSERT_TRUE(vj_vm_push(vm, vj_value_array(outer)));

    vj_vm_collect_garbage(vm);

    assert_nested_array_root(vj_vm_peek(vm, 0), 7);

    VjJsonValue* json_root = vj_json_object();
    VjJsonValue* json_items = vj_json_array();
    ASSERT_NE(json_root, nullptr);
    ASSERT_NE(json_items, nullptr);
    ASSERT_TRUE(vj_json_array_push(json_items, vj_json_integer(11)));
    ASSERT_TRUE(vj_json_object_set(json_root, "items", json_items));
    VjJsonObject* json_handle = vj_json_wrap_value(json_root);
    ASSERT_NE(json_handle, nullptr);
    ASSERT_TRUE(vj_vm_push(vm, vj_value_obj((VjObj*)json_handle)));

    vj_vm_collect_garbage(vm);

    assert_json_items_root(vm);

    vj_vm_pop(vm);
    vj_vm_pop(vm);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(vm_gc_preserves_iterator_collection_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* source = vj_array_new(1);
    ASSERT_NE(source, nullptr);
    vj_array_push(source, vj_value_int(29));

    VjIterator* iter = vj_iterator_new(vj_value_array(source));
    ASSERT_NE(iter, nullptr);
    ASSERT_TRUE(vj_vm_push(vm, vj_value_obj((VjObj*)iter)));

    vj_vm_collect_garbage(vm);

    VjValue const iter_value = vj_vm_peek(vm, 0);
    ASSERT_TRUE(vj_is_obj(iter_value));
    VjIterator* retained_iter = (VjIterator*)vj_as_obj(iter_value);
    VjValue next_value = vj_value_null();
    ASSERT_TRUE(vj_iterator_next(retained_iter, &next_value));
    ASSERT_TRUE(vj_is_int(next_value));
    ASSERT_EQ(vj_as_int(next_value), 29);

    vj_vm_pop(vm);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(vm_reset_releases_iterator_collection_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* source = vj_array_new(1);
    ASSERT_NE(source, nullptr);
    vj_array_push(source, vj_value_int(31));

    VjIterator* iter = vj_iterator_new(vj_value_array(source));
    ASSERT_NE(iter, nullptr);
    VjObj const* source_obj = (VjObj*)source;
    VjObj* iterator_obj = (VjObj*)iter;
    ASSERT_TRUE(vj_vm_push(vm, vj_value_obj(iterator_obj)));

    vj_vm_reset(vm);
    vj_vm_collect_garbage(vm);

    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ASSERT_NE(obj, source_obj);
        ASSERT_NE(obj, iterator_obj);
    }

    vj_vm_destroy(vm);
}

TEST(vm_reset_releases_closure_upvalue_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* captured = vj_array_new(1);
    ASSERT_NE(captured, nullptr);
    vj_array_push(captured, vj_value_int(37));

    VjFunction* function = vj_function_new();
    ASSERT_NE(function, nullptr);
    function->upvalue_count = 1;
    VjClosure* closure = vj_closure_new(function);
    ASSERT_NE(closure, nullptr);
    VjUpvalue* upvalue = vj_upvalue_new(nullptr);
    ASSERT_NE(upvalue, nullptr);
    upvalue->closed = vj_value_array(captured);
    upvalue->is_closed = true;
    closure->upvalues[0] = upvalue;

    VjObj const* captured_obj = (VjObj*)captured;
    VjObj const* function_obj = (VjObj*)function;
    VjObj const* closure_obj = (VjObj*)closure;
    VjObj const* upvalue_obj = (VjObj*)upvalue;
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(closure)));

    vj_vm_reset(vm);
    vj_vm_collect_garbage(vm);

    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ASSERT_NE(obj, captured_obj);
        ASSERT_NE(obj, function_obj);
        ASSERT_NE(obj, closure_obj);
        ASSERT_NE(obj, upvalue_obj);
    }

    vj_vm_destroy(vm);
}

TEST(vm_reset_releases_object_field_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* inner = vj_array_new(1);
    ASSERT_NE(inner, nullptr);
    vj_array_push(inner, vj_value_int(43));
    VjArray* outer = vj_array_new(1);
    ASSERT_NE(outer, nullptr);
    vj_array_push(outer, vj_value_array(inner));

    VjObject* object = vj_object_new(1005, 1);
    ASSERT_NE(object, nullptr);
    object->fields[0] = vj_value_array(outer);

    VjObj const* inner_obj = (VjObj*)inner;
    VjObj const* outer_obj = (VjObj*)outer;
    VjObj const* object_obj = (VjObj*)object;
    ASSERT_TRUE(vj_vm_push(vm, vj_value_obj((VjObj*)object)));

    vj_vm_reset(vm);
    vj_vm_collect_garbage(vm);

    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ASSERT_NE(obj, inner_obj);
        ASSERT_NE(obj, outer_obj);
        ASSERT_NE(obj, object_obj);
    }

    vj_vm_destroy(vm);
}

TEST(vm_reset_releases_interface_concrete_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* payload = vj_array_new(1);
    ASSERT_NE(payload, nullptr);
    vj_array_push(payload, vj_value_int(47));
    VjObject* data = vj_object_new(1006, 1);
    ASSERT_NE(data, nullptr);
    data->fields[0] = vj_value_array(payload);

    VjVTable* table = vj_vtable_new(1006, 1006, 0);
    ASSERT_NE(table, nullptr);
    VjInterface* interface_value = vj_interface_new(data, table, 1006);
    ASSERT_NE(interface_value, nullptr);

    VjObj const* payload_obj = (VjObj*)payload;
    VjObj const* data_obj = (VjObj*)data;
    VjObj const* interface_obj = (VjObj*)interface_value;
    ASSERT_TRUE(vj_vm_push(vm, vj_value_interface(interface_value)));

    vj_vm_reset(vm);
    vj_vm_collect_garbage(vm);

    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ASSERT_NE(obj, payload_obj);
        ASSERT_NE(obj, data_obj);
        ASSERT_NE(obj, interface_obj);
    }

    vj_vm_destroy(vm);
}

TEST(vm_gc_preserves_call_frame_closure_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    ClosureAggregateFixture const fixture = create_closure_aggregate_fixture(53);
    VjObj const* expected[] = {
        (VjObj*)fixture.captured,
        (VjObj*)fixture.function,
        (VjObj*)fixture.closure,
        (VjObj*)fixture.upvalue,
    };
    ASSERT_TRUE(vj_stack_push_frame(&vm->stack, fixture.closure, 0));

    vj_vm_collect_garbage(vm);
    assert_objects_present(expected, 4);

    vj_stack_pop_frame(&vm->stack);
    vj_vm_collect_garbage(vm);
    assert_objects_absent(expected, 4);

    vj_vm_destroy(vm);
}

TEST(vm_gc_preserves_global_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* inner = nullptr;
    VjArray* outer = create_nested_array_root(59, &inner);

    VjObj const* inner_obj = (VjObj*)inner;
    VjObj const* outer_obj = (VjObj*)outer;
    ASSERT_TRUE(vj_vm_define_global(vm, "aggregateRoot", vj_value_array(outer)));

    vj_vm_collect_garbage(vm);

    VjValue retained;
    ASSERT_TRUE(vj_vm_get_global(vm, "aggregateRoot", &retained));
    assert_nested_array_root(retained, 59);
    const VjObj* expected[] = {inner_obj, outer_obj};
    assert_objects_present(expected, 2);

    ASSERT_TRUE(vj_vm_set_global(vm, "aggregateRoot", vj_value_null()));
    vj_vm_collect_garbage(vm);

    assert_objects_absent(expected, 2);

    vj_vm_destroy(vm);
}

TEST(vm_caches_string_constants_across_gc) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    BCModule* mod = bc_module_create("constant-cache");
    ASSERT_NE(mod, nullptr);
    const uint32_t index = bc_const_add_string(mod, "constant-cache", 14);
    ASSERT_TRUE(index < mod->const_pool.count);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue const first = read_constant_long(vm, (uint16_t)index);
    VjValue const second = read_constant_long(vm, (uint16_t)index);
    ASSERT_TRUE(vj_is_string(first));
    ASSERT_TRUE(vj_is_string(second));
    ASSERT_EQ(vj_as_string(first), vj_as_string(second));

    vj_vm_collect_garbage(vm);

    VjValue const retained = read_constant_long(vm, (uint16_t)index);
    ASSERT_TRUE(vj_is_string(retained));
    ASSERT_EQ(vj_as_string(first), vj_as_string(retained));
    ASSERT_EQ(strcmp(vj_as_string(retained)->chars, "constant-cache"), 0);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}


TEST(vm_gc_threshold_triggers_collection) {
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* root = vj_array_new(1);
    ASSERT_NE(root, nullptr);
    vj_array_push(root, vj_value_int(23));
    ASSERT_TRUE(vj_vm_push(vm, vj_value_array(root)));

    size_t const before = vm->gc_collections;
    vj_vm_maybe_collect_garbage(vm);
    ASSERT_TRUE(vm->gc_collections > before);

    VjValue const retained = vj_vm_peek(vm, 0);
    ASSERT_TRUE(vj_is_array(retained));
    ASSERT_EQ(vj_as_int(vj_as_array(retained)->elements[0]), 23);

    vj_vm_pop(vm);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(vm_registered_object_index_survives_growth_and_collection) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    std::vector<VjString*> strings;
    strings.reserve(2048);
    for (size_t index = 0; index < 2048; ++index) {
        char text[32] = {};
        const int length = std::snprintf(text, sizeof(text), "registry-%zu", index);
        ASSERT_TRUE(length > 0);
        VjString* const string =
            vj_string_new(text, static_cast<size_t>(length));
        ASSERT_NE(string, nullptr);
        ASSERT_TRUE(vj_gc_is_registered_object(
            reinterpret_cast<VjObj*>(string), VJ_OBJ_STRING));
        strings.push_back(string);
    }

    vj_vm_collect_garbage(vm);
    for (VjString* string : strings) {
        ASSERT_FALSE(vj_gc_is_registered_object(
            reinterpret_cast<VjObj*>(string), VJ_OBJ_STRING));
    }

    vj_vm_destroy(vm);
}

TEST(vm_gc_mixed_storage_retirement_preserves_other_owner) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* first = vj_vm_create();
    auto* second = vj_vm_create();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    VjString* retained = nullptr;
    {
        VMAllocationScope scope(second);
        retained = vj_string_new("retained", 8);
        ASSERT_NE(retained, nullptr);
        ASSERT_TRUE(vj_vm_push(second, vj_value_string(retained)));
    }
    VjVMStats second_before{};
    vj_vm_get_stats(second, &second_before);
    vj::vm::VjGCHeapStats before{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(first, &before));
    std::vector<VjString*> retired;
    const std::string large(100000, 'x');
    {
        VMAllocationScope scope(first);
        for (int index = 0; index < 300; ++index) {
            auto* value = index % 20 == 0
                ? vj_string_new(large.data(), large.size())
                : vj_string_new("small", 5);
            ASSERT_NE(value, nullptr);
            ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&value->obj, first));
            ASSERT_FALSE(vj::vm::vj_gc_object_owned_by_impl(&value->obj, second));
            ASSERT_FALSE(vj_gc_is_registered_object(
                reinterpret_cast<VjObj*>(reinterpret_cast<char*>(value) + 1), VJ_OBJ_STRING));
            retired.push_back(value);
        }
    }
    vj::vm::VjGCHeapStats allocated{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(first, &allocated));
    ASSERT_TRUE(allocated.bump_allocations >= before.bump_allocations + 285);
    ASSERT_TRUE(allocated.direct_allocations >= before.direct_allocations + 15);
    vj_vm_collect_garbage(first);
    for (auto* value : retired) {
        ASSERT_FALSE(vj_gc_is_registered_object(&value->obj, VJ_OBJ_STRING));
        ASSERT_FALSE(vj::vm::vj_gc_object_owned_by_impl(&value->obj, first));
    }
    ASSERT_TRUE(vj_gc_is_registered_object(&retained->obj, VJ_OBJ_STRING));
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&retained->obj, second));
    VjVMStats second_after{};
    vj_vm_get_stats(second, &second_after);
    ASSERT_EQ(second_after.bytes_allocated, second_before.bytes_allocated);
    ASSERT_EQ(retained->length, 8U);
    ASSERT_EQ(std::memcmp(retained->chars, "retained", 8), 0);
    vj_vm_destroy(first);
    vj_vm_destroy(second);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_private_owner_head_selects_unowned_list) {
    ASSERT_EQ(vj_vm_current(), nullptr);
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* unowned = vj_string_new("unowned", 7);
    ASSERT_NE(unowned, nullptr);
    auto* owner = vj_vm_create();
    ASSERT_NE(owner, nullptr);
    VjString* owned = nullptr;
    {
        VMAllocationScope scope(owner);
        owned = vj_string_new("owned", 5);
        ASSERT_NE(owned, nullptr);
        ASSERT_EQ(*vj::vm::vj_get_all_objects_ref_impl(), &owned->obj);
        ASSERT_TRUE(vj_vm_push(owner, vj_value_string(owned)));
    }
    // With no current VM, traversal stays within the null-owner heap.
    VjObj** unowned_head = vj::vm::vj_get_all_objects_ref_impl();
    ASSERT_EQ(*unowned_head, &unowned->obj);
    *unowned_head = unowned->obj.next;
    vj_free_object(&unowned->obj);
    ASSERT_FALSE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(unowned), VJ_OBJ_STRING));
    ASSERT_TRUE(vj_gc_is_registered_object(&owned->obj, VJ_OBJ_STRING));
    {
        VMAllocationScope scope(owner);
        ASSERT_EQ(vj_get_all_objects(), &owned->obj);
    }
    vj_vm_collect_garbage(owner);
    ASSERT_TRUE(vj_gc_is_registered_object(&owned->obj, VJ_OBJ_STRING));
    ASSERT_EQ(owned->length, 5U);
    ASSERT_EQ(std::memcmp(owned->chars, "owned", 5), 0);
    vj_vm_destroy(owner);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_sweep_trusts_owner_private_heap_list) {
    ASSERT_EQ(vj_vm_current(), nullptr);
    ASSERT_FALSE(vj::vm::vj_gc_heap_matches_owner_impl(nullptr));
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owner = vj_vm_create();
    VjVM* other = vj_vm_create();
    ASSERT_NE(owner, nullptr);
    ASSERT_NE(other, nullptr);
    void* const heap = owner->gc_heap;
    owner->gc_heap = nullptr;
    ASSERT_FALSE(vj::vm::vj_gc_heap_matches_owner_impl(owner));
    const auto collections = owner->gc_collections;
    vj_vm_collect_garbage(owner);
    ASSERT_EQ(owner->gc_collections, collections);
    owner->gc_heap = other->gc_heap;
    ASSERT_FALSE(vj::vm::vj_gc_heap_matches_owner_impl(owner));
    vj_vm_collect_garbage(owner);
    ASSERT_EQ(owner->gc_collections, collections);
    owner->gc_heap = heap;

    VjString* unowned = vj_string_new("unowned", 7);
    VjString* foreign = nullptr;
    VjString* retained = nullptr;
    VjString* dead = nullptr;
    VjArray* external = nullptr;
    ASSERT_NE(unowned, nullptr);
    {
        VMAllocationScope scope(other);
        foreign = vj_string_new("foreign", 7);
    }
    {
        VMAllocationScope scope(owner);
        retained = vj_string_new("retained", 8);
        dead = vj_string_new("dead", 4);
        external = static_cast<VjArray*>(vj_heap_calloc(1, sizeof(VjArray)));
        ASSERT_NE(external, nullptr);
        external->obj.type = VJ_OBJ_ARRAY;
        vj::vm::vj_gc_register_allocated_object_impl(&external->obj, sizeof(VjArray));
    }
    ASSERT_NE(foreign, nullptr);
    ASSERT_NE(retained, nullptr);
    ASSERT_NE(dead, nullptr);
    ASSERT_TRUE(vj_vm_push(owner, vj_value_string(retained)));
    VjObj* const dead_address = &dead->obj;
    VjObj* const external_address = &external->obj;
    vj_vm_collect_garbage(owner);
    ASSERT_EQ(owner->gc_collections, collections + 1U);
    ASSERT_TRUE(vj_gc_is_registered_object(&foreign->obj, VJ_OBJ_STRING));
    ASSERT_TRUE(vj_gc_is_registered_object(&unowned->obj, VJ_OBJ_STRING));
    ASSERT_EQ(foreign->length, 7U);
    ASSERT_EQ(std::memcmp(foreign->chars, "foreign", 7), 0);
    ASSERT_EQ(unowned->length, 7U);
    ASSERT_EQ(std::memcmp(unowned->chars, "unowned", 7), 0);
    ASSERT_TRUE(vj_gc_is_registered_object(&retained->obj, VJ_OBJ_STRING));
    ASSERT_FALSE(vj_gc_is_registered_object(dead_address, VJ_OBJ_STRING));
    ASSERT_FALSE(vj_gc_is_registered_object(external_address, VJ_OBJ_ARRAY));
    vj_vm_destroy(owner);
    vj_vm_destroy(other);
    VjObj** unowned_head = vj::vm::vj_get_all_objects_ref_impl();
    while (*unowned_head && *unowned_head != &unowned->obj) {
        unowned_head = &(*unowned_head)->next;
    }
    ASSERT_EQ(*unowned_head, &unowned->obj);
    *unowned_head = unowned->obj.next;
    vj_free_object(&unowned->obj);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_sweep_destructors_preserve_order_and_release_registry_lock) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owner = vj_vm_create();
    VjVM* other = vj_vm_create();
    ASSERT_NE(owner, nullptr);
    ASSERT_NE(other, nullptr);
    VjString* foreign = nullptr;
    {
        VMAllocationScope scope(other);
        foreign = vj_string_new("foreign", 7);
    }
    ASSERT_NE(foreign, nullptr);
    int next = 128;
    struct Context { int index; int* next; VjString* foreign; } contexts[129];
    {
        VMAllocationScope scope(owner);
        for (int index = 0; index < 129; ++index) {
            VjObject* object = nullptr;
            if (index == 64) {
                object = static_cast<VjObject*>(vj_heap_calloc(1, sizeof(VjObject)));
                ASSERT_NE(object, nullptr);
                object->obj.type = VJ_OBJ_OBJECT;
                vj::vm::vj_gc_register_allocated_object_impl(&object->obj, sizeof(VjObject));
            } else {
                object = vj_object_new(0, 0);
            }
            ASSERT_NE(object, nullptr);
            contexts[index] = {index, &next, foreign};
            object->lazy_context = &contexts[index];
            object->lazy_destroyer = [](void* opaque) {
                auto* context = static_cast<Context*>(opaque);
                ASSERT_EQ(*context->next, context->index);
                --*context->next;
                if (context->index % 64 == 0) {
                    // A recursive mutex would hide a same-thread lock leak.
                    // A second thread must be able to query the registry here.
                    std::thread query([&] {
                        ASSERT_TRUE(vj_gc_is_registered_object(
                            &context->foreign->obj, VJ_OBJ_STRING));
                    });
                    query.join();
                }
            };
        }
    }
    vj_vm_collect_garbage(owner);
    ASSERT_EQ(next, -1);
    ASSERT_TRUE(vj_gc_is_registered_object(&foreign->obj, VJ_OBJ_STRING));
    vj_vm_destroy(owner);
    vj_vm_destroy(other);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_owner_lists_are_isolated_without_global_observation_chain) {
    ASSERT_EQ(vj_vm_current(), nullptr);
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* owners[] = {vj_vm_create(), vj_vm_create(), vj_vm_create()};
    for (auto* owner : owners) ASSERT_NE(owner, nullptr);
    const VjObj* initial_null_owner_head = nullptr;
    {
        VMAllocationScope scope(nullptr);
        initial_null_owner_head = vj_get_all_objects();
    }
    const VjObj* initial_owner_heads[3] = {};
    for (int owner_index = 0; owner_index < 3; ++owner_index) {
        VMAllocationScope scope(owners[owner_index]);
        initial_owner_heads[owner_index] = vj_get_all_objects();
    }
    VjGcDiagnosticSnapshot diagnostics_before{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &diagnostics_before);
    VjObj* objects[6] = {};
    for (int index = 0; index < 6; ++index) {
        VMAllocationScope scope(owners[index % 3]);
        if (index == 2) {
            // Exercise the external registration path as well as page bumps.
            auto* array = static_cast<VjArray*>(vj_heap_calloc(1, sizeof(VjArray)));
            ASSERT_NE(array, nullptr);
            array->obj.type = VJ_OBJ_ARRAY;
            vj::vm::vj_gc_register_allocated_object_impl(&array->obj, sizeof(VjArray));
            objects[index] = &array->obj;
        } else {
            auto* value = vj_string_new("observation", 11);
            ASSERT_NE(value, nullptr);
            objects[index] = &value->obj;
        }
    }
    VjGcDiagnosticSnapshot diagnostics_after_alloc{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &diagnostics_after_alloc);
    ASSERT_EQ(diagnostics_after_alloc.live_objects,
              diagnostics_before.live_objects + 6U);
    bool removed[6] = {};
    // Remove objects in an order that crosses all three independent heaps.
    for (int index : {2, 5, 0, 4, 1, 3}) {
        {
            VMAllocationScope scope(owners[index % 3]);
            VjObj** link = vj::vm::vj_get_all_objects_ref_impl();
            while (*link && *link != objects[index]) link = &(*link)->next;
            ASSERT_EQ(*link, objects[index]);
            *link = objects[index]->next;
            vj_free_object(objects[index]);
            removed[index] = true;
        }
        ASSERT_FALSE(vj_gc_is_registered_object(
            objects[index], index == 2 ? VJ_OBJ_ARRAY : VJ_OBJ_STRING));
        for (int owner_index = 0; owner_index < 3; ++owner_index) {
            VMAllocationScope scope(owners[owner_index]);
            auto* observed = vj_get_all_objects();
            for (int remaining = 5; remaining >= 0; --remaining) {
                if (removed[remaining] || remaining % 3 != owner_index) continue;
                ASSERT_EQ(observed, objects[remaining]);
                ASSERT_TRUE(vj_gc_is_registered_object(observed,
                    remaining == 2 ? VJ_OBJ_ARRAY : VJ_OBJ_STRING));
                observed = observed->next;
            }
            ASSERT_EQ(observed, initial_owner_heads[owner_index]);
        }
    }
    VjGcDiagnosticSnapshot diagnostics_after_free{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &diagnostics_after_free);
    ASSERT_EQ(diagnostics_after_free.live_objects, diagnostics_before.live_objects);
    for (auto* owner : owners) vj_vm_destroy(owner);
    {
        VMAllocationScope scope(nullptr);
        ASSERT_EQ(vj_get_all_objects(), initial_null_owner_head);
    }
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_diagnostics_count_embedded_array_storage_once) {
    ASSERT_EQ(vj_vm_current(), nullptr);
    VjGcDiagnosticSnapshot before{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &before);

    VjArray* const array = vj_array_new(8);
    ASSERT_NE(array, nullptr);
    const size_t allocation_bytes = array->obj.allocation_bytes;
    ASSERT_TRUE(allocation_bytes > sizeof(VjArray));

    VjGcDiagnosticSnapshot allocated{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &allocated);
    ASSERT_EQ(allocated.total_allocated_bytes - before.total_allocated_bytes,
              allocation_bytes);

    VjObj** object = vj::vm::vj_get_all_objects_ref_impl();
    while (*object && *object != &array->obj) object = &(*object)->next;
    ASSERT_EQ(*object, &array->obj);
    *object = array->obj.next;
    vj_free_object(&array->obj);

    VjGcDiagnosticSnapshot freed{};
    vj_gc_diagnostics_fill_from_vm(nullptr, &freed);
    ASSERT_EQ(freed.total_freed_bytes - before.total_freed_bytes,
              allocation_bytes);
    ASSERT_EQ(vj_get_bytes_allocated(), before.heap_bytes);
}

TEST(vm_gc_registry_retirement_across_parallel_heaps) {
    const auto initial_bytes = vj_get_bytes_allocated();
    std::barrier phases(2);
    auto worker = [&]() {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        const std::string large(100000, 'x');
        for (int round = 0; round < 12; ++round) {
            std::vector<VjString*> values;
            {
                VMAllocationScope scope(vm);
                for (int index = 0; index < 129; ++index) {
                    auto* value = index == 128
                        ? vj_string_new(large.data(), large.size())
                        : vj_string_new("parallel", 8);
                    ASSERT_NE(value, nullptr);
                    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&value->obj, vm));
                    values.push_back(value);
                }
            }
            phases.arrive_and_wait();
            vj_vm_collect_garbage(vm);
            for (auto* value : values) {
                ASSERT_FALSE(vj_gc_is_registered_object(
                    reinterpret_cast<VjObj*>(value), VJ_OBJ_STRING));
            }
            // Do not allow the next allocation wave to reuse retired addresses
            // before both threads finish their negative registry checks.
            phases.arrive_and_wait();
        }
        vj_vm_destroy(vm);
    };
    std::thread first(worker);
    std::thread second(worker);
    first.join();
    second.join();
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_gc_heap_batches_small_object_allocations_into_pages) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    vj::vm::VjGCHeapStats before{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &before));

    std::vector<VjString*> strings;
    strings.reserve(2048);
    for (size_t index = 0; index < 2048; ++index) {
        char text[32] = {};
        const int length = std::snprintf(text, sizeof(text), "page-%zu", index);
        ASSERT_TRUE(length > 0);
        VjString* const string =
            vj_string_new(text, static_cast<size_t>(length));
        ASSERT_NE(string, nullptr);
        strings.push_back(string);
    }

    vj::vm::VjGCHeapStats allocated{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &allocated));
    ASSERT_TRUE(allocated.bump_allocations >= before.bump_allocations + 2048);
    ASSERT_EQ(allocated.hash_registrations, before.hash_registrations);
    ASSERT_TRUE(allocated.page_acquisitions <
                before.page_acquisitions + 32);
    ASSERT_TRUE(allocated.page_count > before.page_count);

    vj_vm_collect_garbage(vm);
    for (VjString* string : strings) {
        ASSERT_FALSE(vj_gc_is_registered_object(
            reinterpret_cast<VjObj*>(string), VJ_OBJ_STRING));
    }

    vj::vm::VjGCHeapStats collected{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &collected));
    ASSERT_EQ(collected.last_sweep_objects_examined, allocated.live_objects);
    ASSERT_EQ(collected.last_sweep_objects_reclaimed,
              allocated.live_objects - collected.live_objects);
    ASSERT_EQ(collected.last_sweep_bytes_reclaimed,
              allocated.live_object_bytes - collected.live_object_bytes);
    ASSERT_EQ(collected.sweep_objects_examined_total -
                  allocated.sweep_objects_examined_total,
              allocated.live_objects);
    ASSERT_TRUE(collected.page_count < allocated.page_count);
    vj_vm_destroy(vm);
}

TEST(vm_gc_heap_reuses_swept_slots_while_survivors_pin_pages) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    vj::vm::VjGCHeapStats before{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &before));
    std::vector<VjString*> survivors;
    std::vector<VjString*> first_wave;
    constexpr size_t kFirstWave = 20000;
    constexpr size_t kKeepEvery = 256;
    first_wave.reserve(kFirstWave);
    for (size_t index = 0; index < kFirstWave; ++index) {
        VjString* const value = vj_string_new("sparse-page-survivor", 20);
        ASSERT_NE(value, nullptr);
        first_wave.push_back(value);
        if (index % kKeepEvery == 0) {
            survivors.push_back(value);
            ASSERT_TRUE(vj_vm_push(vm, vj_value_string(value)));
        }
    }

    vj_vm_collect_garbage(vm);
    vj::vm::VjGCHeapStats swept{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &swept));
    ASSERT_TRUE(swept.page_count > before.page_count);
    for (size_t index = 0; index < first_wave.size(); ++index) {
        const bool should_survive = index % kKeepEvery == 0;
        ASSERT_EQ(vj_gc_is_registered_object(
                      reinterpret_cast<VjObj*>(first_wave[index]), VJ_OBJ_STRING),
                  should_survive);
    }

    constexpr size_t kSecondWave = 10000;
    const size_t secondWaveBytes = kSecondWave * sizeof(VjString);
    ASSERT_TRUE(secondWaveBytes > swept.reserved_bytes - swept.used_page_bytes);
    for (size_t index = 0; index < kSecondWave; ++index) {
        VjString* const value = vj_string_new("reused-page-slot", 16);
        ASSERT_NE(value, nullptr);
    }
    vj::vm::VjGCHeapStats reused{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &reused));
    ASSERT_EQ(reused.page_acquisitions, swept.page_acquisitions);

    vj_vm_collect_garbage(vm);
    for (VjString* const survivor : survivors) {
        ASSERT_TRUE(vj_gc_is_registered_object(
            reinterpret_cast<VjObj*>(survivor), VJ_OBJ_STRING));
        ASSERT_EQ(survivor->length, 20U);
        ASSERT_EQ(std::memcmp(survivor->chars, "sparse-page-survivor", 20), 0);
    }
    for (size_t index = survivors.size(); index > 0; --index) {
        VjValue const root = vj_vm_pop(vm);
        ASSERT_TRUE(vj_is_string(root));
        ASSERT_EQ(vj_as_string(root), survivors[index - 1]);
    }
    vj_vm_collect_garbage(vm);
    vj::vm::VjGCHeapStats released{};
    ASSERT_TRUE(vj::vm::vj_gc_heap_stats_impl(vm, &released));
    ASSERT_EQ(released.page_count, before.page_count);
    vj_vm_destroy(vm);
}

// ============================================================================
// Bytecode Execution Tests
// ============================================================================

// Helper to create a simple bytecode module
static BCModule* create_simple_module(uint8_t* code, size_t size) {
    BCModule* mod = bc_module_create("test");
    if (!mod) return nullptr;

    // Copy code
    mod->code = static_cast<decltype(mod->code)>(malloc(size));
    if (!mod->code) {
        bc_module_destroy(mod);
        return nullptr;
    }
    memcpy(mod->code, code, size);
    mod->code_size = size;

    return mod;
}

static BCModule* create_named_function_module(const char* module_name, const char* function_name) {
    BCModule* mod = bc_module_create(module_name);
    if (!mod) return nullptr;

    uint32_t const name_idx = bc_const_add_string(mod, function_name, strlen(function_name));
    bc_emit_op(mod, BC_RETURN_VOID);
    BCFuncDef const func = {
        .name_idx = name_idx,
        .code_offset = 0,
        .code_size = 1,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    if (bc_func_add(mod, &func) == UINT32_MAX) {
        bc_module_destroy(mod);
        return nullptr;
    }
    return mod;
}

static VjValue interface_native_speak(int arg_count, VjValue* args) {
    if (arg_count != 1 || !args || !vj_is_object(args[0])) {
        return vj_value_null();
    }
    return vj_value_string(vj_string_new("woof", 4));
}

static VjValue vm_native_return_aggregate(int arg_count, VjValue* args) {
    (void)args;
    if (arg_count != 0) return vj_value_null();

    VjArray* inner = vj_array_new(1);
    VjArray* outer = vj_array_new(1);
    if (!inner || !outer) return vj_value_null();
    vj_array_push(inner, vj_value_int(42));
    vj_array_push(outer, vj_value_array(inner));
    return vj_value_array(outer);
}

static VjValue vm_native_make_managed_array(int arg_count, VjValue* args) {
    (void)args;
    if (arg_count != 0) return vj_value_null();
    VjArray* const array = vj_array_new(0);
    return array ? vj_value_array(array) : vj_value_null();
}

static VjValue vm_native_reentrant_array_call(int arg_count, VjValue* args) {
    (void)args;
    VjVM* const vm = vj_vm_current();
    if (!vm || arg_count != 0) return vj_value_null();
    VjValue callable = vj_value_null();
    if (!vj_vm_get_global(vm, "makeManagedArray", &callable)) {
        return vj_value_null();
    }
    VjValue result = vj_value_null();
    if (vj_vm_call_value(vm, callable, nullptr, 0, &result) != VJ_RESULT_OK) {
        return vj_value_null();
    }
    return result;
}

static VjValue vm_task_return_scalar(int arg_count, VjValue* args) {
    (void)arg_count;
    (void)args;
    g_vm_task_scalar_calls.fetch_add(1, std::memory_order_relaxed);
    return vj_value_int(42);
}

static VjValue vm_task_return_heap_result(int arg_count, VjValue* args) {
    (void)arg_count;
    (void)args;
    return vj_value_array(vj_array_new(0));
}

static VjValue vm_task_return_int_arg(int arg_count, VjValue* args) {
    if (arg_count != 1 || !vj_is_int(args[0])) return vj_value_null();
    return args[0];
}

static VjValue vm_task_throw_heap_value(int arg_count, VjValue* args) {
    (void)arg_count;
    (void)args;
    VjVM* vm = vj_vm_current();
    VjArray* payload = vj_array_new(1);
    ASSERT(vm != nullptr);
    ASSERT(payload != nullptr);
    vj_array_push(payload, vj_value_int(99));
    vj_vm_throw_value(vm, VJ_RESULT_UNCAUGHT_EXCEPTION, "task source failure",
                      vj_value_array(payload));
    vj_vm_runtime_error(vm, VJ_RESULT_UNCAUGHT_EXCEPTION, "task source failure");
    return vj_value_null();
}

static VjValue vm_task_accept_file(int arg_count, VjValue* args) {
    if (arg_count != 1 || !vj_is_obj(args[0]) ||
        vj_as_obj(args[0])->type != VJ_OBJ_FILE) {
        return vj_value_bool(false);
    }
    VjFileObject const* file = vj_as_file(args[0]);
    return vj_value_bool((file != nullptr) && (file->file != nullptr) && file->file->is_open);
}

static VjValue vm_task_accept_captured_closure(int arg_count, VjValue* args) {
    if (arg_count != 1 || !args || !vj_is_array(args[0])) {
        return vj_value_bool(false);
    }
    VjArray* container = vj_as_array(args[0]);
    if (!container || container->count != 1 ||
        !vj_is_closure(vj_array_get(container, 0))) {
        return vj_value_bool(false);
    }
    VjClosure const* closure = vj_as_closure(vj_array_get(container, 0));
    if (!closure || closure->upvalue_count != 1 || !closure->upvalues[0] ||
        !closure->upvalues[0]->is_closed ||
        !vj_is_array(closure->upvalues[0]->closed)) {
        return vj_value_bool(false);
    }
    VjArray* captured = vj_as_array(closure->upvalues[0]->closed);
    return vj_value_bool((captured != nullptr) && captured->count == 1 &&
                         vj_is_int(vj_array_get(captured, 0)) &&
                         vj_as_int(vj_array_get(captured, 0)) == 37);
}

static VjNative* new_native_owned_by_vm(VjVM* vm, const char* name, int arity,
                                        VjNativeFn* function) {
    vj::vm::VmExecutionScope owner_scope(vm);
    if (!owner_scope) return nullptr;
    VjNative* const native = vj_native_new(name, arity, function);
    return native;
}

TEST(vm_task_owner_bridge) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    ASSERT(vj_vm_task_is_owner_thread(vm));
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);

    VjNative* native = new_native_owned_by_vm(vm, "taskScalar", 0,
                                               vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 1);
    ASSERT(vj_vm_task_pump(vm, 1) == 0);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_int(VjValue{.bits = value_bits}) == 42);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_owner_activation_queue_identity_does_not_retain_future) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);

    VjNative* native = new_native_owned_by_vm(
        vm, "ownerActivationIdentity", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjVMTaskSubmitOptions const options{
        .close_on_cancel = false,
        .owner_activation = true,
        .response_sink = nullptr,
    };
    VjFuture* future = vj_vm_task_submit_opts(
        vm, vj_value_obj(reinterpret_cast<VjObj*>(native)), nullptr, 0, &options);
    ASSERT(future != nullptr);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);

    ASSERT(vj_vm_task_start_owner_activation(vm, future));
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 1);
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr && vj_as_int(VjValue{.bits = value_bits}) == 42);
    ASSERT(vj_atomic_int32_load(&future->ref_count, VJ_MO_ACQUIRE) == 1);

    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_owner_bridge_roots_survive_gc) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(vm, "taskGc", 0,
                                               vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    vj_vm_collect_garbage(vm);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr && vj_as_int(VjValue{.bits = value_bits}) == 42);
    ASSERT(vm->returned_root_count == 0);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_cancels_before_owner_pump) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskCancelled", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);
    ASSERT(vj_future_cancel(future));
    ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED);

    vj_vm_task_pump(vm, 0);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);
    ASSERT(vm->returned_root_count == 0);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

static void validate_task_cancel_completion_race(VjFuture* future,
                                                 bool const cancel_won) {
    const VjFutureState state = vj_future_state(future);
    uint64_t value_bits = 0;
    void* error = nullptr;
    if (state == VJ_FUTURE_CANCELLED) {
        ASSERT(cancel_won);
        ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
               VJ_FUTURE_WAIT_CANCELLED);
        ASSERT(error == nullptr);
        ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);
        return;
    }

    ASSERT(state == VJ_FUTURE_RESOLVED);
    ASSERT(!cancel_won);
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_int(VjValue{.bits = value_bits}) == 42);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 1);
}

TEST(vm_task_bridge_cancel_completion_race_has_one_winner) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);

    for (int attempt = 0; attempt < 100; ++attempt) {
        g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);
        VjNative* native = new_native_owned_by_vm(
            vm, "taskRace", 0, vm_task_return_scalar);
        ASSERT(native != nullptr);
        VjFuture* future = vj_vm_task_submit(
            vm, vj_value_obj((VjObj*)native), nullptr, 0);
        ASSERT(future != nullptr);

        std::atomic<bool> cancel_won{false};
        std::thread canceller([future, &cancel_won]() {
            cancel_won.store(vj_future_cancel(future), std::memory_order_release);
        });
        ASSERT(vj_vm_task_pump(vm, 1) == 1);
        canceller.join();

        validate_task_cancel_completion_race(
            future, cancel_won.load(std::memory_order_acquire));
        vj_future_release(future);
    }

    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_timeout_then_owner_completion) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskTimeout", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 1, &value_bits, &error) == VJ_FUTURE_WAIT_TIMED_OUT);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);
    ASSERT(error == nullptr);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);

    ASSERT(vj_vm_task_pump(vm, 1) == 1);
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_int(VjValue{.bits = value_bits}) == 42);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 1);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_shutdown_cancels_pending_work) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskShutdown", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);

    vj_vm_destroy(vm);
    ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);
    vj_future_release(future);
}

TEST(vm_task_bridge_rejects_non_callable_callee) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_int(7), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_REJECTED);
    ASSERT(vj_future_state(future) == VJ_FUTURE_REJECTED);
    ASSERT(error != nullptr);
    ASSERT(vj_vm_task_error_result(error) == VJ_RESULT_TYPE_ERROR);
    ASSERT(strstr(vj_vm_task_error_message(error), "functions and closures") != nullptr);
    ASSERT(vm->returned_root_count == 0);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_rejects_native_arity_mismatch) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskArity", 1, vm_task_accept_file);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_REJECTED);
    ASSERT(vj_vm_task_error_result(error) == VJ_RESULT_ARITY_ERROR);
    ASSERT(strstr(vj_vm_task_error_message(error), "Expected 1 arguments but got 0") != nullptr);
    ASSERT(vm->returned_root_count == 0);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_does_not_reinterpret_raw_integer_handles) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskRawInteger", 1, vm_task_return_int_arg);
    ASSERT(native != nullptr);
    VjValue const arg = vj_value_int(123);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), &arg, 1);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_int(VjValue{.bits = value_bits}) == 123);
    ASSERT(vm->returned_root_count == 0);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_releases_duplicate_returned_roots) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskDuplicateRoots", 1, vm_task_accept_file);
    ASSERT(native != nullptr);
    VjValue const same_object = vj_value_obj((VjObj*)native);
    VjFuture* future = vj_vm_task_submit(vm, same_object, &same_object, 1);
    ASSERT(future != nullptr);
    ASSERT(vm->returned_root_count == 2);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);
    ASSERT(vm->returned_root_count == 0);
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(!vj_as_bool(VjValue{.bits = value_bits}));
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_defers_heap_result_release_to_owner) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskHeap", 0, vm_task_return_heap_result);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_is_array(VjValue{.bits = value_bits}));
    ASSERT(vm->returned_root_count == 1);

    std::thread releaser([future]() { vj_future_release(future); });
    releaser.join();
    ASSERT(vm->returned_root_count == 1);
    ASSERT(vj_vm_task_pump(vm, 0) == 0);
    ASSERT(vm->returned_root_count == 0);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_heap_result_survives_gc_until_future_release) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskHeapGc", 0, vm_task_return_heap_result);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    VjValue const result{.bits = value_bits};
    ASSERT(vj_is_array(result));
    ASSERT(vj_as_array(result)->count == 0);

    vj_vm_collect_garbage(vm);
    ASSERT(vj_is_array(result));
    ASSERT(vj_as_array(result)->count == 0);
    ASSERT(vm->returned_root_count == 1);

    std::thread releaser([future]() { vj_future_release(future); });
    releaser.join();
    ASSERT(vm->returned_root_count == 1);
    ASSERT(vj_vm_task_pump(vm, 0) == 0);
    ASSERT(vm->returned_root_count == 0);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

static void validate_queued_closure_graph_result(VjVM* vm, VjFuture* future) {
    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_bool(VjValue{.bits = value_bits}));
    ASSERT(vm->returned_root_count == 0);
}

TEST(vm_task_bridge_queued_closure_graph_survives_gc) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);

    VjArray* container = nullptr;
    {
        VMAllocationScope allocation_scope(vm);
        VjArray* const captured = vj_array_new(1);
        ASSERT(captured != nullptr);
        vj_array_push(captured, vj_value_int(37));

        VjFunction* const function = vj_function_new();
        ASSERT(function != nullptr);
        function->upvalue_count = 1;
        VjClosure* const closure = vj_closure_new(function);
        ASSERT(closure != nullptr);
        VjUpvalue* const upvalue = vj_upvalue_new(nullptr);
        ASSERT(upvalue != nullptr);
        upvalue->closed = vj_value_array(captured);
        upvalue->is_closed = true;
        closure->upvalues[0] = upvalue;

        container = vj_array_new(1);
        ASSERT(container != nullptr);
        vj_array_push(container, vj_value_closure(closure));
    }

    VjNative* native = new_native_owned_by_vm(
        vm, "taskCapturedClosure", 1, vm_task_accept_captured_closure);
    ASSERT(native != nullptr);
    VjValue const argument = vj_value_array(container);
    vj::FutureGuard submitted(vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), &argument, 1));
    ASSERT(submitted);
    ASSERT(vm->returned_root_count == 2);

    vj::FutureGuard future(std::move(submitted));
    ASSERT(!submitted && future);

    vj_vm_collect_garbage(vm);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    validate_queued_closure_graph_result(vm, future.raw());
    vj_vm_destroy(vm);
}

TEST(vm_task_handle_gc_preserves_executor_lifetime) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskHandleGc", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);

    // Keep one observation reference while transferring the submission's
    // original reference into the opaque task object.
    vj_future_retain(future);
    VjTaskObject* task = nullptr;
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        task = vj_task_wrap_future(future);
    }
    ASSERT(task != nullptr);
    VjValue const task_value = vj_value_obj((VjObj*)task);
    ASSERT(vj_vm_push(vm, task_value));
    vj_vm_collect_garbage(vm);
    ASSERT(vj_is_task(vj_vm_peek(vm, 0)));
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);

    ASSERT(vj_vm_pop(vm).bits == task_value.bits);
    vj_vm_collect_garbage(vm);
    ASSERT(vj_future_state(future) == VJ_FUTURE_PENDING);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) ==
           VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_int(VjValue{.bits = value_bits}) == 42);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_failure_injection_fails_closed) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskFailureInjection", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    VjValue const callee = vj_value_obj((VjObj*)native);
    ASSERT_TRUE(vj_vm_define_global(vm, "taskFailureCallee", callee));

    vj_vm_task_fail_next(vm, VJ_VM_TASK_FAILURE_PROMISE);
    ASSERT(vj_vm_task_submit(vm, callee, nullptr, 0) == nullptr);

    exercise_task_failure_allocations(vm, callee);
    exercise_task_handle_failure(vm);

    // The one-shot hook must not affect the following healthy submission.
    VjFuture* future = vj_vm_task_submit(vm, callee, nullptr, 0);
    ASSERT(future != nullptr);
    assert_resolved_scalar(vm, future);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_failure_injection_callable_failure) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskInjectedFailure", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);

    vj_vm_task_fail_next(vm, VJ_VM_TASK_FAILURE_CALLABLE);
    VjFuture* future = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);

    uint64_t ignored = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &ignored, &error) ==
           VJ_FUTURE_WAIT_REJECTED);
    ASSERT(error != nullptr);
    ASSERT(vj_vm_task_error_result(error) == VJ_RESULT_RUNTIME_ERROR);
    ASSERT(strstr(vj_vm_task_error_message(error),
                  "Injected VJ task callable failure") != nullptr);
    ASSERT(!vj_vm_task_error_has_value(error));
    ASSERT(vm->returned_root_count == 0);

    void* error_again = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &ignored, &error_again) ==
           VJ_FUTURE_WAIT_REJECTED);
    ASSERT(error_again == error);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_failure_injection_executor_closure) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskExecutorClosed", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);

    vj_vm_task_fail_next(vm, VJ_VM_TASK_FAILURE_EXECUTOR_CLOSED);
    VjFuture* future = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_future_state(future) == VJ_FUTURE_CANCELLED);
    ASSERT(vj_vm_task_pump(vm, 0) == 0);
    ASSERT(g_vm_task_scalar_calls.load(std::memory_order_relaxed) == 0);
    ASSERT(vm->returned_root_count == 0);

    uint64_t ignored = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &ignored, &error) ==
           VJ_FUTURE_WAIT_CANCELLED);
    ASSERT(error == nullptr);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(vm_task_invalid_state_transitions_are_stable) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskInvalidState", 0, vm_task_return_scalar);
    ASSERT(native != nullptr);
    g_vm_task_scalar_calls.store(0, std::memory_order_relaxed);

    assert_cancelled_task_state(vm, native);
    assert_resolved_task_state(vm, native);

    VjValue invalid_wait_args[2] = {vj_value_int(7), vj_value_int(0)};
    VjValue ignored_result = vj_value_null();
    ASSERT(vj_vm_call(vm, "_task_wait_for", invalid_wait_args, 2,
                      &ignored_result) == VJ_RESULT_TYPE_ERROR);
    ASSERT(vj_vm_get_error(vm) == VJ_RESULT_TYPE_ERROR);
    vj_vm_clear_error(vm);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_records_file_handle_capture) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjFileObject* file = nullptr;
    {
        VMAllocationScope allocation_scope(vm);
        VjFile* const native_file = vj_file_open(
            "/tmp/vj-task-captured-handle.tmp",
            (VjFileMode)(VJ_FILE_WRITE | VJ_FILE_CREATE | VJ_FILE_TRUNCATE));
        ASSERT(native_file != nullptr);
        file = vj_file_wrap_handle(native_file);
        ASSERT(file != nullptr);
    }
    VjNative* native = new_native_owned_by_vm(vm, "taskFile", 1,
                                               vm_task_accept_file);
    ASSERT(native != nullptr);

    VjValue const arg = vj_value_obj((VjObj*)file);
    VjFuture* future = vj_vm_task_submit(
        vm, vj_value_obj((VjObj*)native), &arg, 1);
    ASSERT(future != nullptr);
    vj_vm_collect_garbage(vm);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t value_bits = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &value_bits, &error) == VJ_FUTURE_WAIT_RESOLVED);
    ASSERT(error == nullptr);
    ASSERT(vj_as_bool(VjValue{.bits = value_bits}));
    vj_future_release(future);
    vj_vm_destroy(vm);
}

static void validate_original_task_error_value(VjVM* vm, VjFuture* future,
                                               void* error) {
    ASSERT(vj_vm_task_error_result(error) == VJ_RESULT_UNCAUGHT_EXCEPTION);
    ASSERT(vj_vm_task_error_has_value(error));
    vj_vm_collect_garbage(vm);
    VjValue original = vj_value_null();
    ASSERT(vj_vm_task_error_value(error, &original));
    ASSERT(vj_is_array(original));
    ASSERT(vm->returned_root_count == 1);

    uint64_t ignored_again = 0;
    void* error_again = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &ignored_again, &error_again) ==
           VJ_FUTURE_WAIT_REJECTED);
    ASSERT(error_again == error);
    VjValue original_again = vj_value_null();
    ASSERT(vj_vm_task_error_value(error_again, &original_again));
    ASSERT(original_again.bits == original.bits);
}

TEST(vm_task_bridge_preserves_original_error_value) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "taskError", 0, vm_task_throw_heap_value);
    ASSERT(native != nullptr);
    VjFuture* future = vj_vm_task_submit(vm, vj_value_obj((VjObj*)native), nullptr, 0);
    ASSERT(future != nullptr);
    ASSERT(vj_vm_task_pump(vm, 1) == 1);

    uint64_t ignored = 0;
    void* error = nullptr;
    ASSERT(vj_future_wait_for(future, 0, &ignored, &error) == VJ_FUTURE_WAIT_REJECTED);
    ASSERT(vj_future_state(future) == VJ_FUTURE_REJECTED);
    validate_original_task_error_value(vm, future, error);

    std::thread releaser([future]() { vj_future_release(future); });
    releaser.join();
    ASSERT(vj_vm_task_pump(vm, 0) == 0);
    ASSERT(vm->returned_root_count == 0);
    vj_vm_destroy(vm);
}

TEST(vm_task_bridge_rejects_non_owner_submission) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    VjFuture* future = nullptr;
    std::thread submitter([&]() {
        future = vj_vm_task_submit(vm, vj_value_null(), nullptr, 0);
    });
    submitter.join();
    ASSERT(future != nullptr);
    void* error = nullptr;
    uint64_t ignored = 0;
    ASSERT(vj_future_wait_for(future, 0, &ignored, &error) == VJ_FUTURE_WAIT_REJECTED);
    ASSERT(vj_vm_task_error_result(error) == VJ_RESULT_RUNTIME_ERROR);
    ASSERT(strstr(vj_vm_task_error_message(error), "owner thread") != nullptr);
    vj_future_release(future);
    vj_vm_destroy(vm);
}

TEST(exec_interface_native_dispatch) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    BCModule* mod = bc_module_create("interface-dispatch");
    ASSERT_NE(mod, nullptr);

    uint32_t const global_name = bc_const_add_string(mod, "speaker", 7);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, (uint16_t)global_name);
    bc_emit_op(mod, BC_CALL_INTERFACE);
    bc_emit_u16_raw(mod, 42);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_HALT);

    uint32_t const main_name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {
        .name_idx = main_name,
        .code_offset = 0,
        .code_size = (uint32_t)mod->code_size,
        .max_stack = 4,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_NULL,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_NE(bc_func_add(mod, &func), UINT32_MAX);

    VjInterface* interface_value = nullptr;
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        VjObject* data = vj_object_new(7, 0);
        VjNative* method = vj_native_new("Speaker::speak", 1, interface_native_speak);
        VjVTable* table = vj_vtable_new(42, 7, 1);
        VjVTableEntry entry = {};
        entry.native = method;
        ASSERT_TRUE(vj_vtable_set_method(table, 0, entry));
        interface_value = vj_interface_new(data, table, 42);
    }

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_define_global(vm, "speaker", vj_value_interface(interface_value)));
    ASSERT_EQ(vj_vm_run(vm), VJ_RESULT_HALTED);
    ASSERT_TRUE(vj_is_string(vj_vm_peek(vm, 0)));
    ASSERT_EQ(std::strcmp(vj_as_string(vj_vm_peek(vm, 0))->chars, "woof"), 0);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_loads_module_graph_without_replacing_entry) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    BCModule* entry = create_named_function_module("entry", "__vj_init");
    BCModule* dependency = create_named_function_module("dependency", "dependencyFn");
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(dependency, nullptr);

    ASSERT_EQ(vj_vm_load_module(vm, entry), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, dependency), VJ_RESULT_OK);
    ASSERT_EQ(vm->current_module, entry);

    VjValue dependency_fn;
    ASSERT_TRUE(vj_vm_get_global(vm, "dependencyFn", &dependency_fn));
    ASSERT_TRUE(vj_is_closure(dependency_fn));

    bc_module_destroy(dependency);
    bc_module_destroy(entry);
    vj_vm_destroy(vm);
}

TEST(vm_selects_explicit_entry_after_dependency_first_load) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    BCModule* dependency = create_named_function_module("dependency", "dependencyFn");
    BCModule* entry = create_named_function_module("entry", "__vj_init");
    BCModule* unloaded = create_named_function_module("unloaded", "unloadedFn");
    ASSERT_NE(dependency, nullptr);
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(unloaded, nullptr);

    ASSERT_EQ(vj_vm_load_module(vm, dependency), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, entry), VJ_RESULT_OK);
    ASSERT_EQ(vm->current_module, dependency);
    ASSERT_EQ(vj_vm_select_entry_module(vm, unloaded), VJ_RESULT_RUNTIME_ERROR);
    ASSERT_EQ(vj_vm_select_entry_module(vm, entry), VJ_RESULT_OK);
    ASSERT_EQ(vm->current_module, entry);

    bc_module_destroy(unloaded);
    bc_module_destroy(entry);
    bc_module_destroy(dependency);
    vj_vm_destroy(vm);
}

TEST(exec_halt) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = { OP_HALT };
    BCModule* mod = create_simple_module(code, sizeof(code));

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_direct_function_call) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("direct-call");
    ASSERT_NE(mod, nullptr);

    uint32_t const callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    uint32_t const callee_name = bc_const_add_string(mod, "answer", 6);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    uint32_t const main_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 41);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_HALT);
    uint32_t const main_name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const main_fn = {
        .name_idx = main_name,
        .code_offset = main_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - main_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &main_fn), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_run(vm), VJ_RESULT_HALTED);
    ASSERT_TRUE(vj_is_int(vj_vm_peek(vm, 0)));
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 42);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(baseline_compiler_executes_linear_bytecode_without_ir) {
    BCModule* mod = bc_module_create("baseline-linear");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "increment", 9);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };

    const char* rejection = nullptr;
    VjBaselineCode* code = vj_baseline_compile(mod, &function, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    ASSERT_TRUE(vj_baseline_machine_code_size(code) > 0);
    ASSERT_EQ(vj_baseline_slot_count(code), 3U);
    ASSERT_EQ(vj_baseline_shared_builtin_count(code), 0U);

    VjValue slots[3] = {vj_value_int(41), vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 3,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = 0,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);

    slots[0] = vj_value_bool(true);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    result = vj_value_int(99);
    frame.stack_top = 1;
    ASSERT_FALSE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_bool(slots[0]));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 99);

    slots[0] = vj_value_int((INT64_C(1) << 47) - 1);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    frame.stack_top = 1;
    ASSERT_FALSE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(slots[0]));
    ASSERT_EQ(vj_as_int(slots[0]), (INT64_C(1) << 47) - 1);

    vj_baseline_destroy(code);
    bc_module_destroy(mod);
}

TEST(baseline_compiler_executes_direct_integer_subtraction) {
    BCModule* mod = bc_module_create("baseline-integer-subtraction");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "subtract", 8);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };

    const char* rejection = nullptr;
    VjBaselineCode* code = vj_baseline_compile(mod, &function, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    ASSERT_EQ(vj_baseline_shared_builtin_count(code), 0U);

    VjValue slots[4] = {vj_value_int(50), vj_value_int(8),
                        vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 2,
        .slot_capacity = 4,
        .stack_top = 2,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);

    slots[0] = vj_value_int(-(INT64_C(1) << 47));
    slots[1] = vj_value_int(1);
    slots[2] = vj_value_null();
    slots[3] = vj_value_null();
    frame.stack_top = 2;
    result = vj_value_int(99);
    ASSERT_FALSE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(slots[0]));
    ASSERT_EQ(vj_as_int(slots[0]), -(INT64_C(1) << 47));
    ASSERT_TRUE(vj_is_int(slots[1]));
    ASSERT_EQ(vj_as_int(slots[1]), 1);
    ASSERT_EQ(vj_as_int(result), 99);

    vj_baseline_destroy(code);
    bc_module_destroy(mod);
}

TEST(baseline_compiler_records_resumable_guard_state) {
    BCModule* mod = bc_module_create("baseline-resumable-guard");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t failing_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "resumeGuard", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };

    const char* rejection = nullptr;
    VjBaselineCode* code = vj_baseline_compile(mod, &function, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);

    VjValue slots[5] = {vj_value_int(41), vj_value_bool(false), vj_value_null(),
                        vj_value_null(), vj_value_null()};
    VjValue result = vj_value_int(99);
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 3,
        .slot_capacity = 5,
        .stack_top = 3,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_FALSE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(slots[2]));
    ASSERT_EQ(vj_as_int(slots[2]), 42);
    ASSERT_EQ(frame.bytecode_offset, failing_offset);
    ASSERT_EQ(frame.stack_top, 5U);
    ASSERT_TRUE(vj_is_int(slots[3]));
    ASSERT_EQ(vj_as_int(slots[3]), 42);
    ASSERT_TRUE(vj_is_bool(slots[4]));
    ASSERT_EQ(vj_as_bool(slots[4]), false);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 99);

    vj_baseline_destroy(code);
    bc_module_destroy(mod);
}

TEST(baseline_compiler_executes_control_flow_loop) {
    BCModule* mod = bc_module_create("baseline-control-flow-loop");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);

    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_2);

    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);

    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_1);

    const uint32_t jump_opcode = static_cast<uint32_t>(mod->code_size);
    const int32_t backedge = static_cast<int32_t>(loop_offset) -
                             static_cast<int32_t>(jump_opcode + 3);
    ASSERT_TRUE(backedge >= INT16_MIN && backedge <= INT16_MAX);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(backedge));

    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t exit_relative = static_cast<int32_t>(exit_offset) -
                                  static_cast<int32_t>(exit_patch + 2);
    ASSERT_TRUE(exit_relative >= INT16_MIN && exit_relative <= INT16_MAX);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(static_cast<int16_t>(exit_relative)));
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_RETURN);

    const uint32_t name = bc_const_add_string(mod, "sumTo", 5);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    const char* rejection = nullptr;
    VjBaselineCode* code = vj_baseline_compile(mod, &function, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);

    VjValue slots[5] = {vj_value_int(5), vj_value_null(), vj_value_null(),
                        vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 3,
        .slot_capacity = 5,
        .stack_top = 3,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    // The single backedge polls the VM's GC/debug safepoint. Missing VM
    // ownership must stop there with a resumable checkpoint, not skip it.
    ASSERT_EQ(vj_baseline_shared_builtin_count(code), 2U);
    ASSERT_FALSE(vj_baseline_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, jump_opcode);
    ASSERT_EQ(frame.stack_top, 3U);
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_EQ(vj_as_int(slots[1]), 1);
    ASSERT_EQ(vj_as_int(slots[2]), 0);

    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    frame.vm = vm;
    ASSERT_TRUE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 10);

    slots[0] = vj_value_int(0);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    frame.stack_top = 3;
    result = vj_value_null();
    ASSERT_TRUE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 0);

    vj_vm_destroy(vm);
    vj_baseline_destroy(code);
    bc_module_destroy(mod);
}

TEST(baseline_compiler_rejects_invalid_control_flow_graph) {
    BCModule* invalid_target = bc_module_create("baseline-invalid-target");
    ASSERT_NE(invalid_target, nullptr);
    bc_emit_op_i16(invalid_target, BC_JUMP, 1);
    bc_emit_op(invalid_target, BC_RETURN_VOID);
    BCFuncDef const invalid_target_function = {
        .name_idx = 0,
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(invalid_target->code_size),
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    const char* rejection = nullptr;
    ASSERT_EQ(vj_baseline_compile(invalid_target, &invalid_target_function, &rejection), nullptr);
    ASSERT_NE(rejection, nullptr);
    ASSERT_EQ(std::strcmp(rejection, "invalid_control_flow_target"), 0);
    bc_module_destroy(invalid_target);

    BCModule* inconsistent_stack = bc_module_create("baseline-inconsistent-stack");
    ASSERT_NE(inconsistent_stack, nullptr);
    bc_emit_op(inconsistent_stack, BC_CONST_TRUE);
    bc_emit_op_i16(inconsistent_stack, BC_JUMP_IF_FALSE, 2);
    bc_emit_op_u8(inconsistent_stack, BC_CONST_I8, 1);
    bc_emit_op(inconsistent_stack, BC_RETURN_VOID);
    BCFuncDef const inconsistent_stack_function = {
        .name_idx = 0,
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(inconsistent_stack->code_size),
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    rejection = nullptr;
    ASSERT_EQ(vj_baseline_compile(inconsistent_stack, &inconsistent_stack_function, &rejection),
              nullptr);
    ASSERT_NE(rejection, nullptr);
    ASSERT_EQ(std::strcmp(rejection, "inconsistent_control_flow_stack_depth"), 0);
    bc_module_destroy(inconsistent_stack);
}

TEST(vm_tiers_hot_linear_function_to_baseline_machine_code) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-tier");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "increment", 9);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "increment", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }
    ASSERT_EQ(vm->constant_cache_count, 1U);
    ASSERT_NE(vm->constant_caches[0].functions, nullptr);
    ASSERT_NE(vm->constant_caches[0].functions[0], nullptr);
    ASSERT_NE(vm->constant_caches[0].functions[0]->function->baseline_code, nullptr);
    ASSERT_TRUE(vm->constant_caches[0].functions[0]->function->baseline_invocation_count >= 32);
    ASSERT_TRUE(vm->constant_caches[0].functions[0]->function->baseline_execution_count > 0);
    ASSERT_EQ(vm->constant_caches[0].functions[0]->function->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_deserialized_artifact_stays_source_free_without_native_provider) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_NATIVE_TIER", "1", 1), 0);
    g_feedback_checkpoint_calls.store(0, std::memory_order_relaxed);

    BCModule* source_module = bc_module_create("source-free-artifact");
    ASSERT_NE(source_module, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(source_module->code_size);
    bc_emit_op(source_module, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(source_module, BC_CONST_I8, 1);
    bc_emit_op(source_module, BC_I_ADD);
    bc_emit_op(source_module, BC_RETURN);
    const uint32_t name = bc_const_add_string(source_module, "increment", 9);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(source_module->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(source_module, &function), 0U);

    static constexpr char artifact_manifest[] =
        "schema\tvj.application-artifact.v1\n"
        "entry\t/tmp/source-free-artifact.vj\n";
    source_module->artifact_manifest = static_cast<uint8_t*>(
        vj_heap_alloc(sizeof(artifact_manifest) - 1));
    ASSERT_NE(source_module->artifact_manifest, nullptr);
    std::memcpy(source_module->artifact_manifest, artifact_manifest,
                sizeof(artifact_manifest) - 1);
    source_module->artifact_manifest_size = sizeof(artifact_manifest) - 1;

    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize(source_module, &serialized_size);
    ASSERT_NE(serialized, nullptr);
    ASSERT_TRUE(serialized_size > 0);
    bc_module_destroy(source_module);

    BCModule* restored_module = bc_deserialize(serialized, serialized_size);
    vj_heap_free(serialized);
    ASSERT_NE(restored_module, nullptr);
    ASSERT_EQ(restored_module->retained_ir, nullptr);
    ASSERT_NE(restored_module->source_file, nullptr);
    ASSERT_EQ(std::strcmp(restored_module->source_file,
                          "/tmp/source-free-artifact.vj"), 0);

    VjVMConfig config = vj_vm_default_config();
    config.feedback_checkpoint = test_feedback_checkpoint;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, restored_module), VJ_RESULT_OK);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "increment", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction* materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    ASSERT_EQ(materialized->native_promotion_attempted, false);
    ASSERT_NE(materialized->baseline_code, nullptr);
    ASSERT_TRUE(materialized->baseline_execution_count > 0);
    ASSERT_TRUE(g_feedback_checkpoint_calls.load(std::memory_order_relaxed) >= 1);

    vj_vm_destroy(vm);
    unsetenv("VJ_VM_NATIVE_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_collects_runtime_operation_feedback_before_baseline_compilation) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("runtime-operation-feedback");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const uint32_t add_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "feedbackAdd", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = 0; value < 7; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "feedbackAdd", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }
    ASSERT_EQ(vm->runtime_profile_manager, nullptr);

    for (int value = 7; value < 31; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "feedbackAdd", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction* materialized =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_EQ(materialized->baseline_code, nullptr);
    ASSERT_NE(vm->runtime_profile_manager, nullptr);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    VjRuntimeOperationFeedback const* operation =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          add_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->observation_count, 24U);
    ASSERT_EQ(operation->site_kind, VJ_RUNTIME_FEEDBACK_SITE_BINARY);
    ASSERT_EQ(operation->deopt_bytecode_offset, add_offset);
    ASSERT_EQ(operation->miss_count, 0U);
    ASSERT_EQ(operation->lhs_types.state, VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(operation->rhs_types.state, VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(operation->result_types.state, VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(operation->lhs_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);
    ASSERT_EQ(operation->rhs_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);
    ASSERT_EQ(operation->result_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, materialized->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_block_count(graph), 1U);

    VjMidTierNodeView const* check = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CHECK_INT64);
    VjMidTierNodeView const* add = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_INT64_ADD);
    VjMidTierNodeView const* box = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_BOX_INT64);
    ASSERT_NE(check, nullptr);
    ASSERT_NE(add, nullptr);
    ASSERT_NE(box, nullptr);
    ASSERT_EQ(check->deopt_kind, VJ_MID_TIER_DEOPT_EAGER);
    ASSERT_EQ(check->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_NE(check->frame_state, nullptr);
    ASSERT_EQ(check->frame_state->bytecode_offset, add_offset);
    ASSERT_EQ(check->frame_state->resume_bytecode_offset, add_offset);
    ASSERT_EQ(check->frame_state->result_stack_index, UINT32_MAX);
    ASSERT_EQ(check->frame_state->result_count, 0U);
    ASSERT_EQ(check->frame_state->stack_count, 2U);
    ASSERT_EQ(add->deopt_kind, VJ_MID_TIER_DEOPT_EAGER);
    ASSERT_EQ(add->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(add->bytecode_offset, add_offset);
    ASSERT_EQ(add->input_count, 2U);
    ASSERT_EQ(add->inputs[0], check->id);
    ASSERT_EQ(box->input_count, 1U);
    ASSERT_EQ(box->inputs[0], add->id);

    ASSERT_NE(add->frame_state, nullptr);
    ASSERT_EQ(add->frame_state->bytecode_offset, add_offset);
    ASSERT_EQ(add->frame_state->local_count, 2U);
    ASSERT_EQ(add->frame_state->stack_count, 2U);
    ASSERT_EQ(add->frame_state->locals[0].kind,
              VJ_MID_TIER_FRAME_VALUE_NODE);
    ASSERT_EQ(add->frame_state->locals[0].representation,
              VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(add->frame_state->locals[1].kind,
              VJ_MID_TIER_FRAME_VALUE_NULL);
    ASSERT_EQ(add->frame_state->locals[1].node_id, UINT32_MAX);
    ASSERT_EQ(add->frame_state->stack[0].node_id,
              add->frame_state->locals[0].node_id);
    ASSERT_EQ(add->frame_state->stack[0].representation,
              VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(add->frame_state->stack[1].representation,
              VJ_MID_TIER_REP_INT64);
    vj_mid_tier_graph_destroy(graph);

    VjRuntimeFeedbackManager* cold_manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(cold_manager, nullptr);
    VjRuntimeFunctionFeedback* cold_profile =
        vj_runtime_feedback_get_or_create_function(cold_manager, mod, 0);
    ASSERT_NE(cold_profile, nullptr);
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, cold_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* tagged = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_TAGGED_ADD);
    ASSERT_NE(tagged, nullptr);
    ASSERT_EQ(tagged->deopt_kind, VJ_MID_TIER_DEOPT_LAZY);
    ASSERT_NE(tagged->frame_state, nullptr);
    ASSERT_EQ(tagged->frame_state->bytecode_offset, add_offset);
    ASSERT_EQ(tagged->frame_state->resume_bytecode_offset, add_offset + 1);
    ASSERT_EQ(tagged->frame_state->local_count, 2U);
    ASSERT_EQ(tagged->frame_state->stack_count, 2U);
    ASSERT_EQ(tagged->frame_state->result_stack_index, 0U);
    ASSERT_EQ(tagged->frame_state->result_count, 1U);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph,
                                                VJ_MID_TIER_CHECK_INT64),
              nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph,
                                                VJ_MID_TIER_INT64_ADD),
              nullptr);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(cold_manager);

    VjValue argument = vj_value_int(31);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "feedbackAdd", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 32);
    ASSERT_NE(materialized->baseline_code, nullptr);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(runtime_feedback_wide_calls_preserve_bounded_type_evidence) {
    BCModule* mod = bc_module_create("wide-call-feedback");
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(mod, nullptr);
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    VjFunction callee{};
    callee.module = mod;
    const auto target = vj_runtime_feedback_observe_call_target(
        vj_value_function(&callee));
    VjValue arguments[29];
    for (auto& argument : arguments) argument = vj_value_int(7);
    for (int sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(profile, 10, 29, arguments, target);
    }
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    const auto* operation = vj_runtime_feedback_get_operation(profile, 10);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->argument_count, 29U);
    ASSERT_EQ(operation->argument_type_count, VJ_RUNTIME_FEEDBACK_MAX_ARGUMENTS);
    for (unsigned index = 0; index < operation->argument_type_count; ++index) {
        ASSERT_EQ(operation->argument_types[index].observation_count, 16U);
        ASSERT_EQ(operation->argument_types[index].types[0].type,
                  VJ_RUNTIME_FEEDBACK_INT);
    }
    // The unprofiled tail must not be presented as an observed integer type.
    // It remains tagged in call lowering, even when values change there.
    arguments[28] = vj_value_bool(true);
    vj_runtime_feedback_record_call(profile, 10, 29, arguments, target);
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    auto* changed_arity = vj_runtime_feedback_clone(profile);
    ASSERT_NE(changed_arity, nullptr);
    vj_runtime_feedback_record_call(changed_arity, 10, 28, arguments, target);
    ASSERT_FALSE(vj_runtime_feedback_is_stable(changed_arity));
    const auto* changed_arity_operation =
        vj_runtime_feedback_get_operation(changed_arity, 10);
    ASSERT_NE(changed_arity_operation, nullptr);
    ASSERT_TRUE(changed_arity_operation->argument_arity_mismatch);
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    vj_runtime_feedback_destroy_clone(changed_arity);
    auto* late_target_profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(late_target_profile, nullptr);
    vj_runtime_feedback_record_call(late_target_profile, 10, 29, arguments, {});
    for (unsigned sample = 0; sample < 4; ++sample) {
        vj_runtime_feedback_record_call(late_target_profile, 10, 29, arguments,
                                         target);
    }
    ASSERT_TRUE(vj_runtime_feedback_is_stable(late_target_profile));
    const auto* late_operation =
        vj_runtime_feedback_get_operation(late_target_profile, 10);
    ASSERT_NE(late_operation, nullptr);
    ASSERT_EQ(late_operation->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(late_operation->call_targets.target_count, 1U);
    // Call arguments remain tagged at the call boundary, so mixed argument
    // types do not make an otherwise target/arity-stable call unstable.
    for (int sample = 0; sample < 17; ++sample) {
        arguments[0] = vj_value_bool(true);
        vj_runtime_feedback_record_call(profile, 10, 29, arguments, target);
    }
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    VjFunction megamorphic_targets[VJ_RUNTIME_FEEDBACK_MAX_CALL_TARGETS + 1]{};
    auto* megamorphic = vj_runtime_feedback_clone(profile);
    ASSERT_NE(megamorphic, nullptr);
    for (auto& target_function : megamorphic_targets) {
        target_function.module = mod;
        const auto target_value = vj_value_function(&target_function);
        vj_runtime_feedback_record_call(
            megamorphic, 10, 29, arguments,
            vj_runtime_feedback_observe_call_target(target_value));
    }
    ASSERT_TRUE(vj_runtime_feedback_is_stable(megamorphic));
    const auto* megamorphic_operation =
        vj_runtime_feedback_get_operation(megamorphic, 10);
    ASSERT_NE(megamorphic_operation, nullptr);
    ASSERT_EQ(megamorphic_operation->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MEGAMORPHIC);
    vj_runtime_feedback_destroy_clone(megamorphic);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_shape_identity_includes_type_and_field_layout) {
    BCModule* mod = bc_module_create("shape-feedback-identity");
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(mod, nullptr);
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);

    const VjRuntimeShapeObservation first = {
        .shape_id = 17,
        .type_id = 101,
        .field_count = 2,
        .lazy = false,
        .valid = true,
    };
    const VjRuntimeShapeObservation different_type = {
        .shape_id = 17,
        .type_id = 102,
        .field_count = 2,
        .lazy = false,
        .valid = true,
    };
    const VjRuntimeShapeObservation different_layout = {
        .shape_id = 17,
        .type_id = 101,
        .field_count = 3,
        .lazy = false,
        .valid = true,
    };
    const VjRuntimeShapeObservation different_lazy_state = {
        .shape_id = 17,
        .type_id = 101,
        .field_count = 2,
        .lazy = true,
        .valid = true,
    };

    vj_runtime_feedback_record_object_load(
        profile, 24, 0, first, vj_value_int(1));
    vj_runtime_feedback_record_object_load(
        profile, 24, 0, different_type, vj_value_int(1));
    const VjRuntimeOperationFeedback* operation =
        vj_runtime_feedback_get_operation(profile, 24);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_POLYMORPHIC);
    ASSERT_EQ(operation->receiver_shapes.shape_count, 2U);

    vj_runtime_feedback_record_object_load(
        profile, 24, 0, different_layout, vj_value_int(1));
    ASSERT_EQ(operation->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_POLYMORPHIC);
    ASSERT_EQ(operation->receiver_shapes.shape_count, 3U);
    vj_runtime_feedback_record_object_load(
        profile, 24, 0, different_lazy_state, vj_value_int(1));
    ASSERT_EQ(operation->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_POLYMORPHIC);
    ASSERT_EQ(operation->receiver_shapes.shape_count, 4U);
    vj_runtime_feedback_record_object_load(
        profile, 24, 0,
        VjRuntimeShapeObservation{17, 103, 2, false, true},
        vj_value_int(1));
    ASSERT_EQ(operation->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_MEGAMORPHIC);
    ASSERT_EQ(operation->receiver_shapes.shape_count, 4U);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_reports_first_admission_instability) {
    BCModule* mod = bc_module_create("feedback-instability-diagnostic");
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(mod, nullptr);
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);

    for (unsigned sample = 0; sample < 2; ++sample) {
        vj_runtime_feedback_record_binary(profile, 17, vj_value_int(1),
                                          vj_value_int(2), vj_value_int(3));
    }
    vj_runtime_feedback_record_binary(profile, 17, vj_value_int(1),
                                      vj_value_int(2), vj_value_bool(true));
    ASSERT_FALSE(vj_runtime_feedback_is_stable(profile));

    VjRuntimeFeedbackInstability instability{};
    ASSERT_TRUE(vj_runtime_feedback_find_instability(profile, &instability));
    ASSERT_EQ(instability.bytecode_offset, 17U);
    ASSERT_EQ(instability.site_kind, VJ_RUNTIME_FEEDBACK_SITE_BINARY);
    ASSERT_EQ(instability.role, VJ_RUNTIME_FEEDBACK_INSTABILITY_RESULT_TYPE);
    ASSERT_EQ(instability.argument_index, UINT8_MAX);
    ASSERT_EQ(instability.observation_count, 3U);
    ASSERT_EQ(instability.miss_count, 0U);
    ASSERT_EQ(instability.state, VJ_RUNTIME_FEEDBACK_POLYMORPHIC);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_wide_call_keeps_unprofiled_tail_tagged_and_target_guarded) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("wide-call-tagged-tail");
    ASSERT_NE(mod, nullptr);
    for (unsigned index = 0; index < 30; ++index) {
        bc_emit_op_u8(mod, BC_LOAD_LOCAL, static_cast<uint8_t>(index));
    }
    const uint32_t call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 29);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef caller = {
        .name_idx = bc_const_add_string(mod, "wideCall", 8),
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 30, .max_locals = 30, .param_count = 30,
        .return_type = 0, .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 0U);
    auto return_tail = +[](int count, VjValue* args) -> VjValue {
        return count == 29 ? args[28] : vj_value_null();
    };
    VjNative* native = vj_native_new("returnTail", 29, return_tail);
    VjNative* other = vj_native_new("otherTail", 29, return_tail);
    ASSERT_NE(native, nullptr);
    ASSERT_NE(other, nullptr);
    VjValue slots[60];
    for (auto& slot : slots) slot = vj_value_int(7);
    slots[0] = vj_value_obj(reinterpret_cast<VjObj*>(native));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    const auto target = vj_runtime_feedback_observe_call_target(slots[0]);
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(profile, call_offset, 29, slots + 1, target);
    }
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph), VJ_MID_TIER_BUILD_OK);
    const auto* call = vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CALL_KNOWN_TARGET);
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->argument_count, 29U);
    ASSERT_EQ(call->input_count, 30U);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_CALL_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_INT64), nullptr);
    vj_mid_tier_graph_destroy(graph);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    g_expected_mid_tier_root = reinterpret_cast<VjObj*>(native);
    g_expected_mid_tier_root_seen = false;
    vj_mid_tier_visit_embedded_roots(code, collect_expected_mid_tier_root);
    ASSERT_TRUE(g_expected_mid_tier_root_seen);
    g_expected_mid_tier_root = nullptr;
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod, .slots = slots, .local_count = 30, .slot_capacity = 60,
        .stack_top = 30, .result = &result, .bytecode_offset = 0, .vm = vm,
        .call_error = false, .closure = nullptr, .parent = nullptr, .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 7);
    slots[29] = vj_value_bool(true);
    frame.stack_top = 30;
    frame.bytecode_offset = 0;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    slots[0] = vj_value_obj(reinterpret_cast<VjObj*>(other));
    frame.stack_top = 30;
    frame.bytecode_offset = 0;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, call_offset);
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(runtime_feedback_keeps_nested_dispatch_target_separate) {
    VjVM* const vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    BCModule* const mod = bc_module_create("nested-dispatch-target-feedback");
    ASSERT_NE(mod, nullptr);
    const uint32_t function_name = bc_const_add_string(mod, "handler", 7);
    bc_emit_op(mod, BC_HALT);
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = 0,
        .code_size = 1,
        .max_stack = 0,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const handler = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    ASSERT_NE(handler, nullptr);
    VjNative* const wrapper = vj_native_new(
        "_call_fn2_direct", 3, direct_dispatch_probe);
    ASSERT_NE(wrapper, nullptr);

    VjRuntimeFeedbackManager* const manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* const profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    const VjRuntimeCallTargetObservation wrapper_target =
        vj_runtime_feedback_observe_call_target(
            vj_value_obj(reinterpret_cast<VjObj*>(wrapper)));
    const VjRuntimeCallTargetObservation handler_target =
        vj_runtime_feedback_observe_call_target(vj_value_closure(handler));

    vj_runtime_feedback_record_call(profile, 17, 3, nullptr, wrapper_target);
    vj_runtime_feedback_record_dispatch_target(profile, 17, handler_target);

    const VjRuntimeOperationFeedback* const operation =
        vj_runtime_feedback_get_operation(profile, 17);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->call_targets.state, VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(operation->call_targets.targets[0].identity, wrapper);
    ASSERT_EQ(operation->dispatch_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(operation->dispatch_targets.targets[0].identity, handler);
    ASSERT_EQ(operation->dispatch_targets.targets[0].function,
              handler->function);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(runtime_feedback_records_branch_outcomes_and_loop_backedges) {
    BCModule* mod = bc_module_create("control-flow-feedback");
    ASSERT_NE(mod, nullptr);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* function =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(function, nullptr);

    vj_runtime_feedback_record_branch(function, 10, true, false);
    vj_runtime_feedback_record_branch(function, 10, false, false);
    vj_runtime_feedback_record_branch(function, 10, true, false);
    vj_runtime_feedback_record_branch(function, 20, true, true);
    vj_runtime_feedback_record_branch(function, 20, true, true);
    vj_runtime_feedback_record_branch(function, 20, true, true);
    vj_runtime_feedback_record_allocation(function, 30, 4);
    vj_runtime_feedback_record_allocation(function, 30, 6);

    VjRuntimeOperationFeedback const* branch =
        vj_runtime_feedback_get_operation(function, 10);
    ASSERT_NE(branch, nullptr);
    ASSERT_EQ(branch->site_kind, VJ_RUNTIME_FEEDBACK_SITE_BRANCH);
    ASSERT_EQ(branch->observation_count, 3U);
    ASSERT_EQ(branch->taken_count, 2U);
    ASSERT_EQ(branch->not_taken_count, 1U);
    ASSERT_EQ(branch->backedge_count, 0U);

    VjRuntimeOperationFeedback const* loop =
        vj_runtime_feedback_get_operation(function, 20);
    ASSERT_NE(loop, nullptr);
    ASSERT_EQ(loop->site_kind, VJ_RUNTIME_FEEDBACK_SITE_LOOP_BACKEDGE);
    ASSERT_EQ(loop->observation_count, 3U);
    ASSERT_EQ(loop->taken_count, 3U);
    ASSERT_EQ(loop->not_taken_count, 0U);
    ASSERT_EQ(loop->backedge_count, 3U);

    VjRuntimeOperationFeedback const* allocation =
        vj_runtime_feedback_get_operation(function, 30);
    ASSERT_NE(allocation, nullptr);
    ASSERT_EQ(allocation->site_kind, VJ_RUNTIME_FEEDBACK_SITE_ALLOCATION);
    ASSERT_EQ(allocation->observation_count, 2U);
    ASSERT_EQ(allocation->allocation_count, 2U);
    ASSERT_EQ(allocation->allocation_slots, 10U);

    vj_runtime_feedback_record_async_suspend(function);
    vj_runtime_feedback_record_async_resume(function, false);
    vj_runtime_feedback_record_async_resume(function, true);
    ASSERT_EQ(vj_runtime_feedback_async_suspend_count(function), 1U);
    ASSERT_EQ(vj_runtime_feedback_async_resume_count(function), 2U);
    ASSERT_EQ(vj_runtime_feedback_async_failed_resume_count(function), 1U);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_native_allocation_scope_aggregates_function_totals) {
    BCModule* mod = bc_module_create("native-allocation-total-feedback");
    ASSERT_NE(mod, nullptr);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* function =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(function, nullptr);

    vj_runtime_feedback_record_allocation(function, 10, 2);
    vj_runtime_feedback_record_allocation(function, 10, 3);
    vj_runtime_feedback_record_allocation(function, 20, 7);
    ASSERT_EQ(vj_runtime_feedback_allocation_count(function), 3U);
    ASSERT_EQ(vj_runtime_feedback_allocation_slots(function), 12U);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_native_allocation_scope_preserves_nested_calls) {
    BCModule* mod = bc_module_create("native-allocation-feedback");
    ASSERT_NE(mod, nullptr);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* function =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(function, nullptr);

    VjRuntimeNativeAllocationScope outer;
    vj_runtime_feedback_native_allocation_begin(&outer, function, 40);
    vj_runtime_feedback_record_native_allocation(3);

    VjRuntimeNativeAllocationScope nested;
    vj_runtime_feedback_native_allocation_begin(&nested, function, 80);
    vj_runtime_feedback_record_native_allocation(5);
    vj_runtime_feedback_native_allocation_end(&nested);
    vj_runtime_feedback_record_native_allocation(2);
    vj_runtime_feedback_native_allocation_end(&outer);
    vj_runtime_feedback_record_native_allocation(7);

    VjRuntimeOperationFeedback const* outer_operation =
        vj_runtime_feedback_get_operation(function, 40);
    ASSERT_NE(outer_operation, nullptr);
    ASSERT_EQ(outer_operation->site_kind, VJ_RUNTIME_FEEDBACK_SITE_ALLOCATION);
    ASSERT_EQ(outer_operation->allocation_count, 2U);
    ASSERT_EQ(outer_operation->allocation_slots, 5U);

    VjRuntimeOperationFeedback const* nested_operation =
        vj_runtime_feedback_get_operation(function, 80);
    ASSERT_NE(nested_operation, nullptr);
    ASSERT_EQ(nested_operation->allocation_count, 1U);
    ASSERT_EQ(nested_operation->allocation_slots, 5U);
    ASSERT_EQ(vj_runtime_feedback_get_operation(function, 7), nullptr);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(vm_collects_branch_feedback_from_interpreter_control_flow) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("interpreter-control-flow-feedback");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t branch_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t false_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t false_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t false_relative = static_cast<int32_t>(false_offset) -
                                   static_cast<int32_t>(false_patch + 2);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(false_relative)));
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "branchValue", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    for (int index = 0; index < 7; ++index) {
        VjValue argument = vj_value_bool(index % 2 == 0);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "branchValue", &argument, 1, &result),
                  VJ_RESULT_OK);
    }
    VjFunction* materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_EQ(materialized->runtime_profile, nullptr);
    ASSERT_EQ(materialized->baseline_invocation_count, 7U);
    VjRuntimeOperationFeedback const* operation =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          branch_offset);
    ASSERT_EQ(operation, nullptr);
    for (int index = 0; index < 16; ++index) {
        VjValue argument = vj_value_bool(index % 2 == 0);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "branchValue", &argument, 1, &result),
                  VJ_RESULT_OK);
    }
    operation = vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                                   branch_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->observation_count, 16U);
    ASSERT_EQ(operation->taken_count, 8U);
    ASSERT_EQ(operation->not_taken_count, 8U);
    ASSERT_EQ(operation->backedge_count, 0U);
    // Stay interpreted beyond the normal compilation threshold as well.
    for (int index = 0; index < 16; ++index) {
        VjValue argument = vj_value_bool(index % 2 == 0);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "branchValue", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), index % 2 == 0 ? 1 : 0);
    }
    operation = vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                                   branch_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->observation_count, 32U);
    ASSERT_EQ(operation->taken_count, 16U);
    ASSERT_EQ(operation->not_taken_count, 16U);
    ASSERT_EQ(materialized->baseline_code, nullptr);
    ASSERT_FALSE(materialized->baseline_compile_attempted);
    ASSERT_EQ(materialized->baseline_invocation_count, 39U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_collects_allocation_feedback_from_interpreter_array_creation) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("interpreter-allocation-feedback");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 3);
    const uint32_t allocation_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "makeArray", 9);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    for (int index = 0; index < 7; ++index) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeArray", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(result));
    }
    VjFunction* materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_EQ(materialized->runtime_profile, nullptr);
    ASSERT_EQ(materialized->baseline_invocation_count, 7U);
    for (int index = 0; index < 16; ++index) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeArray", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(result));
    }
    ASSERT_NE(materialized->runtime_profile, nullptr);
    VjRuntimeOperationFeedback const* operation =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          allocation_offset);
    ASSERT_NE(operation, nullptr);
    ASSERT_EQ(operation->site_kind, VJ_RUNTIME_FEEDBACK_SITE_ALLOCATION);
    ASSERT_EQ(operation->observation_count, 16U);
    ASSERT_EQ(operation->allocation_count, 16U);
    ASSERT_EQ(operation->allocation_slots, 48U);
    ASSERT_EQ(materialized->baseline_code, nullptr);
    ASSERT_FALSE(materialized->baseline_compile_attempted);
    ASSERT_EQ(materialized->baseline_invocation_count, 23U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_nullable_field_profile_preserves_tagged_mutation_and_guards) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("nullable-field-profile");
    ASSERT_NE(mod, nullptr);
    const char* descriptor = "test:NullableHolder:struct_1_id_891:value";
    const char* other_descriptor = "test:OtherHolder:struct_1_id_892:value";
    auto type = bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    auto other_type = bc_const_add_string(mod, other_descriptor, std::strlen(other_descriptor));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef definition = {
        .name_idx = bc_const_add_string(mod, "replaceValue", 12), .code_offset = 0,
        .code_size = static_cast<uint32_t>(mod->code_size), .max_stack = 2,
        .max_locals = 2, .param_count = 2, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* holder = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type);
    auto* payload = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type);
    auto* other = vj::vm::vj_vm_new_typed_object_impl(vm, mod, other_type);
    ASSERT_NE(holder, nullptr);
    ASSERT_NE(payload, nullptr);
    ASSERT_NE(other, nullptr);
    vj_vm_set_global(vm, "holderRoot", vj_value_object(holder));
    vj_vm_set_global(vm, "otherRoot", vj_value_object(other));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    const auto shape = vj_runtime_feedback_observe_object_shape(vj_value_object(holder));
    for (unsigned sample = 0; sample < 24; ++sample) {
        const auto value = sample % 3 ? vj_value_null() : vj_value_object(payload);
        vj_runtime_feedback_record_object_store(profile, store_offset, 0, shape, value, shape);
        vj_runtime_feedback_record_object_load(profile, load_offset, 0, shape, value);
    }
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph), VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_STORE_FIELD), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_INT64), nullptr);
    vj_mid_tier_graph_destroy(graph);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    VjValue slots[4] = {vj_value_object(holder), vj_value_object(payload), vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {.module = mod, .slots = slots, .local_count = 2,
        .slot_capacity = 4, .stack_top = 2, .result = &result, .bytecode_offset = 0,
        .vm = vm, .call_error = false, .closure = nullptr, .parent = nullptr, .code = nullptr};
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(vj_as_object(result), payload);
    ASSERT_EQ(vj_as_object(holder->fields[0]), payload);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(payload), VJ_OBJ_OBJECT));
    slots[1] = vj_value_null();
    frame.stack_top = 2;
    frame.bytecode_offset = 0;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_null(result));
    ASSERT_TRUE(vj_is_null(holder->fields[0]));
    slots[0] = vj_value_object(other);
    frame.stack_top = 2;
    frame.bytecode_offset = 0;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, store_offset);
    // Admission must accept the representation just exercised, without
    // weakening arithmetic specialization or true megamorphic controls.
    ASSERT_TRUE(vj_runtime_feedback_is_stable(profile));
    auto* arithmetic_profile = vj_runtime_feedback_clone(profile);
    ASSERT_NE(arithmetic_profile, nullptr);
    for (unsigned sample = 0; sample < 24; ++sample) {
        const auto value = sample % 2 ? vj_value_int(1) : vj_value_double(1.5);
        vj_runtime_feedback_record_binary(arithmetic_profile, 999, value, value, value);
    }
    ASSERT_FALSE(vj_runtime_feedback_is_stable(arithmetic_profile));
    vj_runtime_feedback_destroy_clone(arithmetic_profile);
    for (const auto value : {vj_value_int(1), vj_value_bool(true), vj_value_double(1.5)}) {
        vj_runtime_feedback_record_object_load(profile, load_offset, 0, shape, value);
    }
    ASSERT_FALSE(vj_runtime_feedback_is_stable(profile));
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_integer_field_deopt_replays_receiver) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("mid-tier-integer-field-replay");
    ASSERT_NE(mod, nullptr);
    const char* const descriptor = "test:IntegerField:struct_1_id_893:value";
    const std::uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t load_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef definition = {
        .name_idx = bc_const_add_string(mod, "readIntegerField", 16),
        .code_offset = 0,
        .code_size = static_cast<std::uint32_t>(mod->code_size),
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* object = nullptr;
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        object = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    }
    ASSERT_NE(object, nullptr);
    object->fields[0] = vj_value_int(7);
    VjRuntimeFeedbackManager* const manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* const profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    const VjRuntimeShapeObservation shape =
        vj_runtime_feedback_observe_object_shape(
        vj_value_object(object));
    for (unsigned sample = 0; sample < 24; ++sample) {
        vj_runtime_feedback_record_object_load(
            profile, load_offset, 0, shape, vj_value_int(7));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    const VjMidTierNodeView* const integer_guard =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_INT64);
    ASSERT_NE(integer_guard, nullptr);
    ASSERT_NE(integer_guard->frame_state, nullptr);
    ASSERT_EQ(integer_guard->frame_state->bytecode_offset, load_offset);
    ASSERT_EQ(integer_guard->frame_state->stack_count, 1U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* const code = vj_mid_tier_compile(
        mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    VjValue slots[2] = {vj_value_object(object), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 2,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = 0,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 7);

    // Preserve the observed shape while violating only the integer result
    // feedback. The CHECK_INT64 eager exit must replay BC_O_GET with its
    // receiver still on the operand stack.
    object->fields[0] = vj_value_object(object);
    slots[0] = vj_value_object(object);
    slots[1] = vj_value_null();
    frame.stack_top = 1;
    frame.bytecode_offset = 0;
    frame.deopt_state = nullptr;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_NE(frame.deopt_state, nullptr);
    ASSERT_EQ(frame.deopt_state->bytecode_offset, load_offset);
    ASSERT_EQ(frame.deopt_state->stack_count, 1U);
    ASSERT_EQ(frame.stack_top, 2U);
    ASSERT_TRUE(vj_is_object(slots[1]));
    ASSERT_EQ(vj_as_object(slots[1]), object);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_fuses_typed_constructor_with_specialized_stores) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("mid-tier-typed-constructor-fusion");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:ConstructedValue:struct_2_id_3901:first,second";
    const uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    const uint32_t first_store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    const uint32_t second_store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t first_load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t second_load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(
        mod, "constructTypedValue", std::strlen("constructTypedValue"));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 0,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* shape_object = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(shape_object, nullptr);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0U);
    ASSERT_NE(profile, nullptr);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(shape_object));
    vj_runtime_feedback_record_object_store(
        profile, first_store_offset, 0U, shape, vj_value_int(7), shape);
    vj_runtime_feedback_record_object_store(
        profile, second_store_offset, 1U, shape, vj_value_int(9), shape);
    vj_runtime_feedback_record_object_load(
        profile, first_load_offset, 0U, shape, vj_value_int(7));
    vj_runtime_feedback_record_object_load(
        profile, second_load_offset, 1U, shape, vj_value_int(9));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0U, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_TRUE(vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS) != nullptr ||
                vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED) != nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_OBJECT_NEW), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_STORE_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    vj_mid_tier_graph_destroy(graph);

    auto* closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0U);
    ASSERT_NE(closure, nullptr);
    closure->function->baseline_code = vj_baseline_compile(mod, &function, nullptr);
    ASSERT_NE(closure->function->baseline_code, nullptr);
    closure->function->mid_tier_code = vj_mid_tier_compile(
        mod, 0U, profile, nullptr);
    ASSERT_NE(closure->function->mid_tier_code, nullptr);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "constructTypedValue", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 16);
    vj_vm_release_returned_value(vm, result);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_materializes_scalar_replaced_typed_object_on_deopt) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("mid-tier-virtual-typed-object-deopt");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:VirtualValue:struct_2_id_3902:first,second";
    const uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    const uint32_t first_store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    const uint32_t second_store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t first_load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t add_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t second_load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "virtualObjectDeopt";
    const uint32_t name = bc_const_add_string(
        mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjObject* const shape_object =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(shape_object, nullptr);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0U);
    ASSERT_NE(profile, nullptr);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(shape_object));
    vj_runtime_feedback_record_object_store(
        profile, first_store_offset, 0U, shape, vj_value_int(7), shape);
    vj_runtime_feedback_record_object_store(
        profile, second_store_offset, 1U, shape, vj_value_int(9), shape);
    vj_runtime_feedback_record_object_load(
        profile, first_load_offset, 0U, shape, vj_value_int(7));
    vj_runtime_feedback_record_object_load(
        profile, second_load_offset, 1U, shape, vj_value_int(9));
    for (int sample = 0; sample < 24; ++sample) {
        vj_runtime_feedback_record_binary(
            profile, add_offset, vj_value_int(7), vj_value_int(sample),
            vj_value_int(7 + sample));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0U, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* fused = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS);
    if (!fused) {
        fused = vj_mid_tier_graph_find_first_node(
            graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED);
    }
    ASSERT_NE(fused, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_OBJECT_NEW), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    const VjMidTierNodeView* add = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_INT64_ADD);
    ASSERT_NE(add, nullptr);
    ASSERT_NE(add->frame_state, nullptr);
    ASSERT_EQ(add->frame_state->locals[1].kind,
              VJ_MID_TIER_FRAME_VALUE_VIRTUAL_TYPED_OBJECT);
    ASSERT_EQ(add->frame_state->virtual_typed_object_count, 1U);
    ASSERT_EQ(add->frame_state->virtual_typed_objects[0].constant_index,
              type_index);
    ASSERT_EQ(add->frame_state->virtual_typed_objects[0].field_count, 2U);
    vj_mid_tier_graph_destroy(graph);

    auto* closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0U);
    ASSERT_NE(closure, nullptr);
    closure->function->baseline_code = vj_baseline_compile(mod, &function, nullptr);
    ASSERT_NE(closure->function->baseline_code, nullptr);
    closure->function->mid_tier_code = vj_mid_tier_compile(
        mod, 0U, profile, nullptr);
    ASSERT_NE(closure->function->mid_tier_code, nullptr);

    VjValue good_argument = vj_value_int(5);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, &good_argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 9);
    vj_vm_release_returned_value(vm, result);
    const auto optimized_executions = closure->function->mid_tier_execution_count;
    const auto deopts_before_mismatch = closure->function->mid_tier_deopt_count;

    VjValue bad_argument = vj_value_double(2.5);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, &bad_argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 9);
    ASSERT_EQ(closure->function->mid_tier_execution_count,
              optimized_executions);
    ASSERT_EQ(closure->function->mid_tier_deopt_count,
              deopts_before_mismatch + 1U);
    vj_vm_release_returned_value(vm, result);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_collects_object_shape_feedback_for_mid_tier_field_access) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-object-shape-feedback");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:FeedbackThing:struct_2_id_321:first,second";
    const uint32_t type_index =
        bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    const char* const other_descriptor =
        "test:OtherFeedbackThing:struct_2_id_322:first,second";
    const uint32_t other_type_index = bc_const_add_string(
        mod, other_descriptor, std::strlen(other_descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "updateSecond", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* object = nullptr;
    VjObject* same_shape = nullptr;
    VjObject* different_shape = nullptr;
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        object = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
        same_shape = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
        different_shape =
            vj::vm::vj_vm_new_typed_object_impl(vm, mod, other_type_index);
    }
    ASSERT_NE(object, nullptr);
    ASSERT_NE(same_shape, nullptr);
    ASSERT_NE(different_shape, nullptr);
    ASSERT_NE(object->shape, nullptr);
    ASSERT_EQ(object->shape, same_shape->shape);
    ASSERT_NE(object->shape->id, 0U);
    ASSERT_NE(object->shape, different_shape->shape);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue arguments[] = {
            vj_value_object(object),
            vj_value_int(invocation),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "updateSecond", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation);
    }

    VjFunction* materialized =
        vm->constant_caches[0].functions[0]->function;
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue arguments[] = {vj_value_object(object), vj_value_int(41)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "updateSecond", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 41);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    VjRuntimeOperationFeedback const* store =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          store_offset);
    VjRuntimeOperationFeedback const* load =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          load_offset);
    ASSERT_NE(store, nullptr);
    ASSERT_NE(load, nullptr);
    ASSERT_EQ(store->field_index, 1U);
    ASSERT_EQ(load->field_index, 1U);
    ASSERT_EQ(store->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(load->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(store->receiver_shapes.shapes[0].shape_id, object->shape->id);
    ASSERT_EQ(load->receiver_shapes.shapes[0].shape_id, object->shape->id);
    ASSERT_EQ(store->post_store_shapes.shapes[0].shape_id,
              object->shape->id);
    ASSERT_EQ(load->result_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, materialized->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* shape_check =
        vj_mid_tier_graph_find_first_node(graph,
                                          VJ_MID_TIER_CHECK_OBJECT_SHAPE);
    VjMidTierNodeView const* store_field =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_STORE_FIELD);
    VjMidTierNodeView const* load_field =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_LOAD_FIELD);
    ASSERT_NE(shape_check, nullptr);
    ASSERT_NE(store_field, nullptr);
    ASSERT_NE(load_field, nullptr);
    ASSERT_EQ(shape_check->shape_id, object->shape->id);
    ASSERT_EQ(shape_check->deopt_kind, VJ_MID_TIER_DEOPT_EAGER);
    ASSERT_NE(shape_check->frame_state, nullptr);
    ASSERT_EQ(shape_check->frame_state->bytecode_offset, store_offset);
    ASSERT_EQ(shape_check->frame_state->stack_count, 2U);
    ASSERT_EQ(store_field->field_index, 1U);
    ASSERT_EQ(store_field->input_count, 2U);
    ASSERT_EQ(store_field->inputs[0], shape_check->id);
    ASSERT_EQ(load_field->field_index, 1U);
    ASSERT_EQ(load_field->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(load_field->input_count, 1U);
    VjMidTierNodeView const* typed_load_result =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_INT64);
    ASSERT_NE(typed_load_result, nullptr);
    ASSERT_EQ(typed_load_result->representation, VJ_MID_TIER_REP_INT64);

    vj_mid_tier_graph_destroy(graph);
    graph = nullptr;

    vj_runtime_feedback_record_object_load(
        materialized->runtime_profile, load_offset, 1,
        vj_runtime_feedback_observe_object_shape(
            vj_value_object(different_shape)),
        vj_value_int(99));
    ASSERT_EQ(load->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_POLYMORPHIC);
    ASSERT_EQ(load->receiver_shapes.shape_count, 2U);
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, materialized->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* generic_load =
        vj_mid_tier_graph_find_first_node(graph,
                                          VJ_MID_TIER_GENERIC_LOAD_FIELD);
    ASSERT_NE(generic_load, nullptr);
    ASSERT_EQ(generic_load->field_index, 1U);
    ASSERT_EQ(generic_load->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(generic_load->input_count, 1U);
    ASSERT_EQ(generic_load->deopt_kind, VJ_MID_TIER_DEOPT_NONE);
    ASSERT_NE(generic_load->frame_state, nullptr);
    ASSERT_EQ(generic_load->frame_state->bytecode_offset, load_offset);
    vj_mid_tier_graph_destroy(graph);
    graph = nullptr;

    const char* rejection = nullptr;
    VjMidTierCode* generic_code = vj_mid_tier_compile(
        mod, 0, materialized->runtime_profile, &rejection);
    ASSERT_NE(generic_code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    vj_mid_tier_destroy(generic_code);

    // The installed monomorphic code must accept a distinct object with the
    // same shape, but recover the actual store/load for a different shape.
    const auto executions = materialized->mid_tier_execution_count;
    VjValue same_arguments[] = {vj_value_object(same_shape), vj_value_int(73)};
    VjValue actual = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "updateSecond", same_arguments, 2, &actual),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(actual));
    ASSERT_EQ(vj_as_int(actual), 73);
    ASSERT_EQ(vj_as_int(same_shape->fields[1]), 73);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    VjValue different_arguments[] = {
        vj_value_object(different_shape), vj_value_int(99)};
    ASSERT_EQ(vj_vm_call(vm, "updateSecond", different_arguments, 2, &actual),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(actual));
    ASSERT_EQ(vj_as_int(actual), 99);
    ASSERT_EQ(vj_as_int(different_shape->fields[1]), 99);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 1U);

    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        same_shape, 2, vj_value_int(7)));
    ASSERT_EQ(same_shape->shape, nullptr);
    ASSERT_FALSE(vj_runtime_feedback_observe_object_shape(
                     vj_value_object(same_shape)).valid);
    same_arguments[1] = vj_value_int(88);
    ASSERT_EQ(vj_vm_call(vm, "updateSecond", same_arguments, 2, &actual),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(actual));
    ASSERT_EQ(vj_as_int(actual), 88);
    ASSERT_EQ(vj_as_int(same_shape->fields[1]), 88);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 2U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_async_continuation_deopts_on_object_shape_miss) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("async-continuation-shape-deopt");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:ContinuationPoint:struct_1_id_1201:value";
    const char* const other_descriptor =
        "test:OtherContinuationPoint:struct_1_id_1202:value";
    const uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const uint32_t other_type_index = bc_const_add_string(
        mod, other_descriptor, std::strlen(other_descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef definition = {
        .name_idx = bc_const_add_string(mod, "resumePoint", 11),
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_ASYNC,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* expected =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    VjObject* mismatched =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, other_type_index);
    ASSERT_NE(expected, nullptr);
    ASSERT_NE(mismatched, nullptr);
    expected->fields[0] = vj_value_int(37);
    mismatched->fields[0] = vj_value_int(41);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    const auto expected_shape =
        vj_runtime_feedback_observe_object_shape(vj_value_object(expected));
    ASSERT_TRUE(expected_shape.valid);
    for (unsigned sample = 0; sample < 32; ++sample) {
        vj_runtime_feedback_record_object_load(
            profile, load_offset, 0, expected_shape, vj_value_int(37));
    }

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile_continuation_with_runtime_module(
        mod, 0, profile, mod, mod->runtime_identity, code_offset, 0,
        &rejection);
    if (!code) {
        std::fprintf(stderr, "async continuation shape deopt: %s\n",
                     rejection ? rejection : "unknown");
    }
    ASSERT_NE(code, nullptr);

    VjValue slots[3] = {
        vj_value_object(expected), vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 1;
    frame.slot_capacity = 3;
    frame.stack_top = 1;
    frame.result = &result;
    frame.vm = vm;
    frame.bytecode_offset = code_offset;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 37);

    slots[0] = vj_value_object(mismatched);
    result = vj_value_null();
    frame.stack_top = 1;
    frame.bytecode_offset = code_offset;
    frame.deopt_state = nullptr;
    frame.call_error = false;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_FALSE(frame.call_error);
    ASSERT_EQ(frame.bytecode_offset, load_offset);
    ASSERT_NE(frame.deopt_state, nullptr);
    ASSERT_EQ(frame.deopt_state->bytecode_offset, load_offset);
    ASSERT_EQ(frame.deopt_state->resume_bytecode_offset, load_offset);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_baseline_records_object_shape_feedback_for_field_access) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-object-shape-feedback");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:BaselineFeedbackThing:struct_2_id_841:first,second";
    const uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t store_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t load_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "baselineFieldAccess", 19);
    const BCFuncDef definition = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* object = nullptr;
    {
        vj::vm::VmExecutionScope allocation_scope(vm);
        ASSERT_TRUE(allocation_scope);
        object = vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    }
    ASSERT_NE(object, nullptr);
    ASSERT_NE(object->shape, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&object->obj, vm));
    ASSERT_TRUE(vj_is_object(vj_value_object(object)));

    for (unsigned invocation = 0; invocation < 31; ++invocation) {
        VjValue arguments[] = {
            vj_value_object(object), vj_value_int(invocation)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "baselineFieldAccess", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation);
    }

    VjFunction* const function = vm->constant_caches[0].functions[0]->function;
    const VjRuntimeOperationFeedback* const store_before =
        function->runtime_profile
            ? vj_runtime_feedback_get_operation(function->runtime_profile,
                                                store_offset)
            : nullptr;
    const VjRuntimeOperationFeedback* const load_before =
        function->runtime_profile
            ? vj_runtime_feedback_get_operation(function->runtime_profile,
                                                load_offset)
            : nullptr;
    const std::uint64_t store_observations_before =
        store_before ? store_before->observation_count : 0U;
    const std::uint64_t load_observations_before =
        load_before ? load_before->observation_count : 0U;
    for (unsigned invocation = 31; invocation < 40; ++invocation) {
        VjValue arguments[] = {
            vj_value_object(object), vj_value_int(invocation)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "baselineFieldAccess", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation);
    }

    ASSERT_NE(function->baseline_code, nullptr);
    ASSERT_TRUE(function->baseline_execution_count > 0U);
    ASSERT_EQ(function->baseline_deopt_count, 0U);
    ASSERT_NE(function->runtime_profile, nullptr);
    const VjRuntimeOperationFeedback* const store =
        vj_runtime_feedback_get_operation(function->runtime_profile,
                                          store_offset);
    const VjRuntimeOperationFeedback* const load =
        vj_runtime_feedback_get_operation(function->runtime_profile,
                                          load_offset);
    ASSERT_NE(store, nullptr);
    ASSERT_NE(load, nullptr);
    ASSERT_EQ(store->site_kind, VJ_RUNTIME_FEEDBACK_SITE_FIELD_STORE);
    ASSERT_EQ(load->site_kind, VJ_RUNTIME_FEEDBACK_SITE_FIELD_LOAD);
    ASSERT_EQ(store->field_index, 1U);
    ASSERT_EQ(load->field_index, 1U);
    ASSERT_TRUE(store->observation_count > store_observations_before);
    ASSERT_TRUE(load->observation_count > load_observations_before);
    ASSERT_EQ(store->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(load->receiver_shapes.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(store->receiver_shapes.shapes[0].shape_id, object->shape->id);
    ASSERT_EQ(load->receiver_shapes.shapes[0].shape_id, object->shape->id);
    ASSERT_EQ(store->post_store_shapes.shapes[0].shape_id, object->shape->id);
    ASSERT_EQ(load->result_types.types[0].type, VJ_RUNTIME_FEEDBACK_INT);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, function->runtime_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_STORE_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_LOAD_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_STORE_FIELD), nullptr);
    vj_mid_tier_graph_destroy(graph);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_lazy_shape_uses_owner_field_load) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    auto* mod = bc_module_create("mid-tier-lazy-shape-field-load");
    ASSERT_NE(mod, nullptr);
    const char* descriptor =
        "test:LazyShapeThing:struct_1_id_733:value";
    const std::uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t load_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(mod, "readLazyShape", 13);
    const BCFuncDef definition = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    struct LazyState {
        unsigned loads = 0;
    } state;
    VjObject* const receiver =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(receiver, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        receiver,
        [](void* opaque, size_t index) {
            auto* state = static_cast<LazyState*>(opaque);
            ASSERT_EQ(index, 0U);
            ++state->loads;
            return vj_value_int(42);
        },
        nullptr, &state));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    const VjRuntimeShapeObservation shape =
        vj_runtime_feedback_observe_object_shape(vj_value_object(receiver));
    ASSERT_TRUE(shape.valid);
    ASSERT_TRUE(shape.lazy);
    for (unsigned sample = 0; sample < 24; ++sample) {
        vj_runtime_feedback_record_object_load(
            profile, load_offset, 0, shape, vj_value_int(42));
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* const owner_load =
        vj_mid_tier_graph_find_first_node(graph,
                                          VJ_MID_TIER_GENERIC_LOAD_FIELD);
    ASSERT_NE(owner_load, nullptr);
    ASSERT_EQ(owner_load->field_index, 0U);
    ASSERT_EQ(owner_load->shape_id, shape.shape_id);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* const code = vj_mid_tier_compile(
        mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[3] = {
        vj_value_object(receiver), vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 3,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(state.loads, 1U);
    ASSERT_EQ(receiver->lazy_loaded[0], 1U);

    slots[0] = vj_value_object(receiver);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    frame.stack_top = 1;
    frame.result = &result;
    frame.bytecode_offset = code_offset;
    result = vj_value_null();
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_EQ(state.loads, 1U);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

static VjValue cold_child_collect_and_reenter(int count, VjValue* args) {
    ASSERT_EQ(count, 1);
    auto* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    auto* parent = vm->active_baseline_frame;
    ASSERT_NE(parent, nullptr);
    ASSERT_TRUE(parent->jit_root_count > 0);
    ASSERT_EQ(parent->jit_roots_authoritative, 1U);
    const size_t before = vm->gc_collections;
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vm->gc_collections > before);
    VjValue nested = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "coldReentry", nullptr, 0, &nested), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(nested));
    ASSERT_EQ(vj_as_int(nested), 7);
    ASSERT_EQ(vm->active_baseline_frame, parent);
    return args[0];
}

TEST(mid_tier_hot_caller_keeps_cold_callee_transition_local) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    auto* collector = vj_native_new("coldCollect", 1, cold_child_collect_and_reenter);
    ASSERT_NE(collector, nullptr);
    ASSERT_TRUE(vj_vm_set_global(vm, "coldCollect", vj_value_obj(&collector->obj)));
    auto* mod = bc_module_create("mid-tier-cold-callee");
    ASSERT_NE(mod, nullptr);
    const auto counter = static_cast<uint16_t>(bc_const_add_string(mod, "coldEffects", 11));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, counter);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, counter);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(
        bc_const_add_string(mod, "coldCollect", 11)));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef callee{};
    callee.name_idx = bc_const_add_string(mod, "coldChild", 9);
    callee.code_size = static_cast<uint32_t>(mod->code_size);
    callee.max_stack = 2; callee.max_locals = 1; callee.param_count = 1;
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);
    const auto start = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const auto call_pc = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(
        bc_const_add_string(mod, "coldValue", 9)));
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = bc_const_add_string(mod, "hotParent", 9);
    caller.code_offset = start;
    caller.code_size = static_cast<uint32_t>(mod->code_size) - start;
    caller.max_stack = 2; caller.max_locals = 3; caller.param_count = 3;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    BCFuncDef reentry{};
    reentry.name_idx = bc_const_add_string(mod, "coldReentry", 11);
    reentry.code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    reentry.code_size = static_cast<uint32_t>(mod->code_size) - reentry.code_offset;
    reentry.max_stack = 1;
    reentry.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &reentry), 2U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_set_global(vm, "coldEffects", vj_value_int(0)));
    auto* cold = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
    auto* hot = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    VjValue args[] = {vj_value_closure(cold), vj_value_int(42),
                     vj_value_string(vj_string_new("parent-root", 11))};
    auto* nested = vj::vm::vj_vm_get_module_function_impl(vm, mod, 2)->function;
    auto* nested_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 2);
    nested->mid_tier_code = vj_mid_tier_compile(mod, 2, nested_profile, nullptr);
    ASSERT_NE(nested->mid_tier_code, nullptr);
    for (int i = 0; i < 16; ++i)
        vj_runtime_feedback_record_call(profile, call_pc, 1, args + 1,
            vj_runtime_feedback_observe_call_target(args[0]));
    hot->mid_tier_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
    ASSERT_NE(hot->mid_tier_code, nullptr);
    ASSERT_EQ(cold->function->baseline_code, nullptr);
    VjValue result = vj_value_null();
    const size_t original_depth = vj_stack_depth(&vm->stack);
    VjBaselineFrame rejected_entry{};
    rejected_entry.vm = vm;
    cold->function->is_async = true;
    ASSERT_EQ(vj::vm::vj_vm_invoke_interpreter_child_values_impl(
        &rejected_entry, cold, 1, args + 1, &result),
        vj::vm::VjTierInvokeResult::NotHandled);
    cold->function->is_async = false;
    ASSERT_EQ(vj_stack_depth(&vm->stack), original_depth);
    ASSERT_EQ(vj_vm_call(vm, "hotParent", args, 3, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "parent-root"), 0);
    VjValue effects = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "coldValue", &effects));
    ASSERT_EQ(vj_as_int(effects), 41);
    ASSERT_TRUE(vj_vm_get_global(vm, "coldEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 1);
    ASSERT_EQ(hot->mid_tier_execution_count, 1U);
    ASSERT_EQ(hot->mid_tier_deopt_count, 0U);
    ASSERT_EQ(cold->function->baseline_code, nullptr);
    ASSERT_EQ(cold->function->baseline_interpreter_bridge_count, 1U);
    args[1] = vj_value_bool(true);
    ASSERT_EQ(vj_vm_call(vm, "hotParent", args, 3, &result), VJ_RESULT_TYPE_ERROR);
    ASSERT_TRUE(vj_vm_get_global(vm, "coldEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 2);
    ASSERT_EQ(hot->mid_tier_deopt_count, 0U);
    ASSERT_EQ(vm->stack.open_upvalues, nullptr);
    ASSERT_EQ(vj_stack_depth(&vm->stack), original_depth);
    ASSERT_EQ(nested->mid_tier_execution_count, 2U);
    ASSERT_EQ(nested->mid_tier_deopt_count, 0U);
    vj_vm_release_returned_value(vm, args[2]);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

static void check_recovery_frame_budget(uint8_t locals) {
    auto* mod = bc_module_create("equivalent-exit-snapshots");
    ASSERT_NE(mod, nullptr);
    const int operations = locals == 128 ? 104 : 208;
    for (int i = 0; i < operations; ++i) {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_I_SUB);
        bc_emit_op(mod, i == operations - 1 ? BC_RETURN : BC_POP);
    }
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "subtractRepeatedly", 18);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = locals;
    definition.param_count = locals;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(mod, 0, profile, &rejection);
    if (!code) std::fprintf(stderr, "equivalent exits: %s\n", rejection);
    ASSERT_NE(code, nullptr);
    std::printf("    equivalent snapshot code bytes: %zu\n", vj_mid_tier_machine_code_size(code));
    std::vector<VjValue> slots(locals + 2, vj_value_int(456));
    slots[0] = vj_value_int(64);
    slots[1] = vj_value_int(12);
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots.data();
    frame.local_count = locals;
    frame.slot_capacity = locals + 2;
    frame.stack_top = locals;
    frame.result = &result;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 52);
    // Both operand guards and arithmetic overflow must restore the same
    // pre-operation state, including every untouched argument.
    for (int failure = 0; failure < 3; ++failure) {
        slots[0] = failure == 0 ? vj_value_bool(true)
            : vj_value_int(failure == 2 ? -(INT64_C(1) << 47) : 64);
        slots[1] = failure == 1 ? vj_value_bool(false) : vj_value_int(1);
        const auto left = slots[0];
        const auto right = slots[1];
        frame.stack_top = locals;
        ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
        ASSERT_FALSE(frame.call_error);
        ASSERT_EQ(frame.bytecode_offset, 2U);
        ASSERT_EQ(frame.stack_top, static_cast<size_t>(locals + 2));
        ASSERT_EQ(slots[locals].bits, left.bits);
        ASSERT_EQ(slots[locals + 1].bits, right.bits);
        ASSERT_EQ(slots[0].bits, left.bits);
        ASSERT_EQ(slots[1].bits, right.bits);
        for (size_t local = 2; local < locals; ++local)
            ASSERT_EQ(vj_as_int(slots[local]), 456);
    }
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_equivalent_snapshots_fit_existing_code_budget) {
    check_recovery_frame_budget(128);
}

TEST(mid_tier_large_recovery_frames_fit_existing_code_budget) {
    check_recovery_frame_budget(248);
}

TEST(mid_tier_recovery_keeps_distinct_branch_pcs_after_feedback_destroy) {
    auto* mod = bc_module_create("distinct-recovery-pcs");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 4);
    for (int branch = 0; branch < 2; ++branch) {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_I_SUB);
        bc_emit_op(mod, BC_RETURN);
    }
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "chooseSubtract", 14);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 3;
    definition.param_count = 3;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(code, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    VjValue slots[5];
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 3;
    frame.slot_capacity = 5;
    frame.result = &result;
    for (bool first : {true, false, true}) {
        slots[0] = vj_value_int(64);
        slots[1] = vj_value_int(12);
        slots[2] = vj_value_bool(first);
        frame.stack_top = 3;
        ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
        ASSERT_EQ(vj_as_int(result), 52);
        slots[0] = vj_value_bool(true);
        frame.stack_top = 3;
        ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
        ASSERT_FALSE(frame.call_error);
        ASSERT_EQ(frame.bytecode_offset, first ? 6U : 10U);
        ASSERT_NE(frame.deopt_state, nullptr);
        ASSERT_EQ(frame.deopt_state->resume_bytecode_offset, first ? 6U : 10U);
        ASSERT_EQ(frame.stack_top, 5U);
        ASSERT_EQ(slots[3].bits, vj_value_bool(true).bits);
        ASSERT_EQ(slots[4].bits, vj_value_int(12).bits);
        ASSERT_EQ(slots[2].bits, vj_value_bool(first).bits);
    }
    vj_mid_tier_destroy(code);
    bc_module_destroy(mod);
}

TEST(mid_tier_shared_guard_exits_fit_existing_code_budget) {
    auto* mod = bc_module_create("mid-tier-shared-guard-exits");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    for (int index = 0; index < 52; ++index) {
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_SUB);
    }
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "countDown", 9);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 128;
    definition.param_count = 1;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(mod, 0, profile, &rejection);
    if (!code) std::fprintf(stderr, "shared guard exits: %s\n", rejection);
    ASSERT_NE(code, nullptr);
    std::printf("    shared guard code bytes: %zu\n", vj_mid_tier_machine_code_size(code));
    VjValue slots[130];
    std::fill_n(slots, 130, vj_value_null());
    slots[0] = vj_value_int(64);
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 128;
    frame.slot_capacity = 130;
    frame.stack_top = 128;
    frame.result = &result;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 12);
    for (int completed : {0, 10}) {
        std::fill_n(slots, 130, vj_value_int(456));
        const auto minimum = -(INT64_C(1) << 47);
        slots[0] = vj_value_int(minimum + completed);
        frame.stack_top = 128;
        frame.bytecode_offset = 0;
        ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
        ASSERT_FALSE(frame.call_error);
        ASSERT_EQ(frame.bytecode_offset, static_cast<uint32_t>(3 + 3 * completed));
        ASSERT_EQ(frame.stack_top, 130U);
        ASSERT_TRUE(vj_is_int(slots[128]));
        ASSERT_EQ(vj_as_int(slots[128]), minimum);
        ASSERT_TRUE(vj_is_int(slots[129]));
        ASSERT_EQ(vj_as_int(slots[129]), 1);
        ASSERT_EQ(vj_as_int(slots[0]), minimum + completed);
        for (size_t local = 1; local < 128; ++local) ASSERT_TRUE(vj_is_null(slots[local]));
    }
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_executes_feedback_specialized_integer_graph_and_deopts_exactly) {
    BCModule* mod = bc_module_create("midTierExecutable");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const std::uint32_t add_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(mod, "optimizedAdd", 12);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    for (std::int64_t value = 0; value < 24; ++value) {
        vj_runtime_feedback_record_binary(
            profile, add_offset, vj_value_int(value), vj_value_int(1),
            vj_value_int(value + 1));
    }

    const char* rejection = nullptr;
    VjMidTierCode* code =
        vj_mid_tier_compile(mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    ASSERT_TRUE(vj_mid_tier_machine_code_size(code) > 0U);

    VjValue slots[4] = {vj_value_int(41), vj_value_null(), vj_value_null(),
                        vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 2,
        .slot_capacity = 4,
        .stack_top = 2,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);

    slots[0] = vj_value_double(2.5);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    slots[3] = vj_value_null();
    result = vj_value_null();
    frame.stack_top = frame.local_count;
    frame.bytecode_offset = code_offset;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, add_offset);
    ASSERT_EQ(frame.stack_top, 4U);
    ASSERT_TRUE(vj_is_double(slots[2]));
    ASSERT_EQ(vj_as_double(slots[2]), 2.5);
    ASSERT_TRUE(vj_is_int(slots[3]));
    ASSERT_EQ(vj_as_int(slots[3]), 1);

    slots[0] = vj_value_int((INT64_C(1) << 47) - 1);
    slots[1] = vj_value_null();
    slots[2] = vj_value_null();
    slots[3] = vj_value_null();
    frame.stack_top = frame.local_count;
    frame.bytecode_offset = code_offset;
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, add_offset);
    ASSERT_EQ(frame.stack_top, 4U);
    ASSERT_TRUE(vj_is_int(slots[2]));
    ASSERT_EQ(vj_as_int(slots[2]), (INT64_C(1) << 47) - 1);
    ASSERT_TRUE(vj_is_int(slots[3]));
    ASSERT_EQ(vj_as_int(slots[3]), 1);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(vm_installs_and_executes_feedback_mid_tier_with_interpreter_deopt) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("midTierRuntime");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(mod, "runtimeAdd", 10);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (std::int64_t value = 0; value < 32; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction* materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    // Baseline installation is not proof that this function is hot. Tier-up
    // must wait for sustained completed baseline execution heat instead of
    // filling the background queue with functions that have only entered
    // baseline once.
    ASSERT_EQ(materialized->baseline_execution_count, 1U);
    for (std::int64_t value = 0; value < 1023; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }
    ASSERT_TRUE(materialized->mid_tier_compile_attempted);
    ASSERT_EQ(materialized->baseline_execution_count, 1024U);
    // Ordinary calls must install completed background code without an
    // unrelated task pump or a second function's compilation. Allow worker
    // scheduling time, but keep every call on the actual public entry path.
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue argument = vj_value_int(41);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    // Compilation may finish during the preceding baseline loop, so the
    // ordinary public-entry calls above can already have executed this code.
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    ASSERT_TRUE(vm->mid_tier_dependency_generation >= 2U);
    ASSERT_EQ(materialized->mid_tier_dependency_generation,
              vm->mid_tier_dependency_generation);

    // A stale optimized body remains executable during an explicitly
    // requested replacement. A callee tier-up alone does not make a residual
    // parent call stale: the residual bridge selects the callee's current
    // published tier without rebuilding the parent graph.
    VjMidTierCode* const stale_code = materialized->mid_tier_code;
    const auto optimized_before_stale_refresh = materialized->mid_tier_execution_count;
    materialized->mid_tier_code_stale = true;
    materialized->mid_tier_compile_attempted = false;
    VjValue stale_refresh_argument = vj_value_int(41);
    VjValue stale_refresh_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &stale_refresh_argument, 1,
                         &stale_refresh_result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(stale_refresh_result));
    ASSERT_EQ(vj_as_int(stale_refresh_result), 42);
    ASSERT_EQ(materialized->mid_tier_code, stale_code);
    ASSERT_TRUE(materialized->mid_tier_code_stale);
    ASSERT_EQ(materialized->mid_tier_execution_count,
              optimized_before_stale_refresh + 1U);

    VjValue float_argument = vj_value_double(2.5);
    VjValue float_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &float_argument, 1, &float_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_double(float_result));
    ASSERT_EQ(vj_as_double(float_result), 3.5);
    ASSERT_EQ(materialized->mid_tier_execution_count,
              optimized_before_stale_refresh + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 1U);

    VjValue wide_argument = vj_value_int((INT64_C(1) << 47) - 1);
    VjValue wide_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "runtimeAdd", &wide_argument, 1, &wide_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(wide_result));
    ASSERT_EQ(vj_as_int(wide_result), INT64_C(1) << 47);
    ASSERT_EQ(materialized->mid_tier_execution_count,
              optimized_before_stale_refresh + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 2U);

    vj_vm_destroy(vm);
    // The stale refresh above may still be compiling on a worker. The VM
    // joins the mid-tier workers during destruction, so release the external
    // bytecode module only after that compiler input is no longer borrowed.
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_cached_global_load) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "midTierGlobal", vj_value_int(73)));

    BCModule* mod = bc_module_create("mid-tier-global-load");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t global_name =
        bc_const_add_string(mod, "midTierGlobal", 13);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(mod, "loadMidTierGlobal", 17);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "loadMidTierGlobal", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 73);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "loadMidTierGlobal", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 73);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    ASSERT_TRUE(vj_vm_set_global(vm, "midTierGlobal", vj_value_int(91)));
    VjValue updated = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "loadMidTierGlobal", nullptr, 0, &updated),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(updated));
    ASSERT_EQ(vj_as_int(updated), 91);
    const auto executions = materialized->mid_tier_execution_count;
    ASSERT_TRUE(vj_vm_set_global(vm, "midTierGlobal", vj_value_null()));
    ASSERT_EQ(vj_vm_call(vm, "loadMidTierGlobal", nullptr, 0, &updated),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_null(updated));
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_stores_global_binding) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "midTierStoredGlobal", vj_value_int(0)));
    BCModule* mod = bc_module_create("mid-tier-global-store");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t global_name =
        bc_const_add_string(mod, "midTierStoredGlobal", 19);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "storeMidTierGlobal";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2, .max_locals = 0, .param_count = 0, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation + 1);
    }
    VjValue stored = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "midTierStoredGlobal", &stored));
    ASSERT_TRUE(vj_is_int(stored));
    ASSERT_EQ(vj_as_int(stored), 32);
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    std::int64_t expected = 32;
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ++expected;
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), expected);
        ASSERT_TRUE(vj_vm_get_global(vm, "midTierStoredGlobal", &stored));
        ASSERT_TRUE(vj_is_int(stored));
        ASSERT_EQ(vj_as_int(stored), expected);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    // Exercise both directions of visibility after optimized installation.
    ASSERT_TRUE(vj_vm_set_global(vm, "midTierStoredGlobal", vj_value_int(100)));
    const auto executions = materialized->mid_tier_execution_count;
    for (int step = 0; step < 3; ++step) {
        vm->baseline_tier_enabled = step != 1;
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 101 + step);
        ASSERT_TRUE(vj_vm_get_global(vm, "midTierStoredGlobal", &stored));
        ASSERT_TRUE(vj_is_int(stored));
        ASSERT_EQ(vj_as_int(stored), 101 + step);
        ASSERT_EQ(materialized->mid_tier_execution_count,
                  executions + (step == 2 ? 2U : 1U));
        ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    }
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

static void assert_mid_tier_guarded_dynamic_call(bool inline_leaf) {
    const auto initial_bytes = vj_get_bytes_allocated();
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    BCModule* mod = bc_module_create("mid-tier-dynamic-call");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    const auto effect_name = bc_const_add_string(mod, "lastDynamicSum", 14);
    if (!inline_leaf) {
        bc_emit_op(mod, BC_DUP);
        bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(effect_name));
    }
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t callee_name = bc_const_add_string(mod, "midTierCallee", 13);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(callee_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const std::uint32_t dynamic_call_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t caller_name =
        bc_const_add_string(mod, "callMidTierGlobal", 17);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    const char* frame_rejection = nullptr;
    VjBaselineCode* callee_code = vj_baseline_compile(mod, &callee, &frame_rejection);
    ASSERT_NE(callee_code, nullptr);
    ASSERT_EQ(frame_rejection, nullptr);
    vj_baseline_destroy(callee_code);

    BCFuncDef replacement = callee;
    replacement.name_idx = bc_const_add_string(mod, "replacementCallee", 17);
    replacement.code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_RETURN);
    replacement.code_size = static_cast<std::uint32_t>(mod->code_size) -
                            replacement.code_offset;
    ASSERT_EQ(bc_func_add(mod, &replacement), 2U);

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_define_global(vm, "lastDynamicSum", vj_value_null()));
    ASSERT_TRUE(vj_vm_define_global(
        vm, "midTierCallee", vj_value_closure(vm->constant_caches[0].functions[0])));

    for (std::int64_t value = 0; value < 32; ++value) {
        VjValue arguments[] = {vj_value_int(value), vj_value_int(value + 1)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callMidTierGlobal", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + value + 1);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue arguments[] = {vj_value_int(21), vj_value_int(4)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callMidTierGlobal", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 25);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    VjMidTierGraph* optimized_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(
                  mod, 1, materialized->runtime_profile, &optimized_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(optimized_graph, nullptr);
    if (inline_leaf) {
        ASSERT_NE(vj_mid_tier_graph_find_first_node(
                      optimized_graph, VJ_MID_TIER_INT64_ADD), nullptr);
        ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                      optimized_graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    } else {
        ASSERT_NE(vj_mid_tier_graph_find_first_node(
                      optimized_graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    }
    VjMidTierNodeView const* const dynamic_target_check =
        vj_mid_tier_graph_find_first_node(
            optimized_graph, VJ_MID_TIER_CHECK_CALL_TARGET);
    ASSERT_NE(dynamic_target_check, nullptr);
    ASSERT_EQ(dynamic_target_check->bytecode_offset, dynamic_call_offset);
    vj_mid_tier_graph_destroy(optimized_graph);

    if (!inline_leaf) {
        auto* child = vm->constant_caches[0].functions[0]->function;
        const auto child_before = child->baseline_child_execution_count;
        const auto parent_before = materialized->mid_tier_execution_count;
        const auto generic_before = vm->baseline_generic_child_frame_count;
        const char* probe = std::getenv("VJ_VM_GENERATED_VALUES_ENTRY_PROBE");
        const unsigned calls = probe && std::strcmp(probe, "1") == 0 ? 100000 : 100;
        const auto start = std::chrono::steady_clock::now();
        for (unsigned call = 0; call < calls; ++call) {
            VjValue args[] = {vj_value_int(call), vj_value_int(4)};
            VjValue value = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "callMidTierGlobal", args, 2, &value), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(value));
            ASSERT_EQ(vj_as_int(value), call + 4);
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            ASSERT_EQ(vm->active_baseline_frame, nullptr);
            ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        }
        const double elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count();
        ASSERT_EQ(child->baseline_child_execution_count - child_before, calls);
        ASSERT_EQ(materialized->mid_tier_execution_count - parent_before, calls);
        ASSERT_EQ(vm->baseline_generic_child_frame_count, generic_before);
        ASSERT_EQ(child->baseline_deopt_count, 0U);
        ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
        VjValue last = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "lastDynamicSum", &last));
        ASSERT_EQ(vj_as_int(last), calls + 3);
        if (probe) std::printf("    generated-values-entry calls=%u elapsed_ms=%.3f\n", calls, elapsed);
    }

    // Rebinding must invalidate the guarded target, whether inlined or called.
    const auto executions = materialized->mid_tier_execution_count;
    ASSERT_TRUE(vj_vm_set_global(vm, "midTierCallee",
        vj_value_closure(vm->constant_caches[0].functions[2])));
    VjValue arguments[] = {vj_value_int(21), vj_value_int(4)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callMidTierGlobal", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 17);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 1U);

    ASSERT_TRUE(vj_vm_set_global(vm, "midTierCallee",
        vj_value_closure(vm->constant_caches[0].functions[0])));
    ASSERT_EQ(vj_vm_call(vm, "callMidTierGlobal", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 25);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 1U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_mid_tier_executes_guarded_dynamic_call) {
    assert_mid_tier_guarded_dynamic_call(true);
    assert_mid_tier_guarded_dynamic_call(false);
}

static void await_mid_tier_integer_call(VjVM* vm, const char* name,
                                        VjFunction* function,
                                        std::int64_t input,
                                        std::int64_t expected) {
    ASSERT_NE(function, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (function->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue argument = vj_value_int(input);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, name, &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), expected);
        std::this_thread::yield();
    }
    ASSERT_TRUE(function->mid_tier_execution_count > 0U);
}

TEST(vm_mid_tier_executes_direct_function_call) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-direct-call");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "midTierDirectCallee";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t direct_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callMidTierDirect";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_INT64_ADD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    // The exported caller is available immediately, while its unqualified
    // direct target remains a descriptor until the first call reaches it.
    ASSERT_EQ(vm->constant_caches[0].functions[0], nullptr);
    ASSERT_NE(vm->constant_caches[0].functions[1], nullptr);

    for (std::int64_t value = 0; value < 32; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    await_mid_tier_integer_call(vm, caller_label, materialized, 41, 42);
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(vm->constant_caches[0].functions[0], nullptr);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    VjRuntimeOperationFeedback const* direct_call =
        vj_runtime_feedback_get_operation(materialized->runtime_profile,
                                          direct_call_offset);
    ASSERT_NE(direct_call, nullptr);
    ASSERT_EQ(direct_call->site_kind, VJ_RUNTIME_FEEDBACK_SITE_CALL);
    ASSERT_EQ(direct_call->call_targets.state,
              VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(direct_call->call_targets.target_count, 1U);
    ASSERT_EQ(direct_call->call_targets.targets[0].function_index, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_request_query_positive_int) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-query-positive-int");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/request.vj::getQueryPositiveInt";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 3);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callQueryPositiveInt";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_REQUEST_QUERY_POSITIVE_INT),
              nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code =
        vj_mid_tier_compile(mod, 1, profile, nullptr);
    ASSERT_NE(caller_code, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_NE(vm->constant_caches[0].functions[1], nullptr);
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);
    caller_function->mid_tier_code = caller_code;

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* owner_request = vj_object_new(0, 3);
    ASSERT_NE(owner_request, nullptr);
    std::uint32_t owner_query_calls = 0;
    owner_request->lazy_context = &owner_query_calls;
    owner_request->lazy_query_positive_int =
        [](void* opaque, const VjString*, int64_t) -> int64_t {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return 13;
        };
    VjValue owner_arguments[] = {
        vj_value_object(owner_request),
        vj_value_string(vj_string_new("page", 4)),
        vj_value_int(10),
    };
    VjValue owner_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, owner_arguments, 3, &owner_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(owner_result));
    ASSERT_EQ(vj_as_int(owner_result), 13);
    ASSERT_EQ(owner_query_calls, 1U);
    ASSERT_TRUE(vj_is_null(owner_request->fields[2]));
    vj_vm_release_returned_value(vm, owner_result);

    VjObject* request = vj_object_new(0, 3);
    ASSERT_NE(request, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        request, 2, vj_value_string(
            vj_string_new(
                "limit=2&limit=%20%37%20&page=0&empty=&bad=12x&huge=9223372036854775808",
                std::strlen(
                    "limit=2&limit=%20%37%20&page=0&empty=&bad=12x&huge=9223372036854775808")))));
    VjValue arguments[] = {
        vj_value_object(request),
        vj_value_string(vj_string_new("limit", 5)),
        vj_value_int(10),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 3, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 7);
    vj_vm_release_returned_value(vm, result);

    arguments[1] = vj_value_string(vj_string_new("page", 4));
    arguments[2] = vj_value_int(1);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 3, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 1);
    vj_vm_release_returned_value(vm, result);

    const char* const invalid_names[] = {"empty", "bad", "huge"};
    for (const char* invalid_name : invalid_names) {
        arguments[1] = vj_value_string(
            vj_string_new(invalid_name, std::strlen(invalid_name)));
        arguments[2] = vj_value_int(10);
        result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 3, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 10);
        vj_vm_release_returned_value(vm, result);
    }

    vj_vm_destroy(vm);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_keeps_query_positive_int_fallback_typed) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-query-positive-int-i64");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/request.vj::getQueryPositiveInt";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 10);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 3);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callQueryPositiveIntTypedFallback";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* query = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_HTTP_REQUEST_QUERY_POSITIVE_INT_I64_FALLBACK);
    ASSERT_NE(query, nullptr);
    ASSERT_EQ(query->input_count, 3U);
    ASSERT_TRUE(query->inputs[2] < vj_mid_tier_graph_node_count(graph));
    const auto* fallback_node =
        vj_mid_tier_graph_node(graph, query->inputs[2]);
    ASSERT_NE(fallback_node, nullptr);
    ASSERT_EQ(fallback_node->opcode, VJ_MID_TIER_INT64_CONSTANT);
    ASSERT_EQ(fallback_node->representation, VJ_MID_TIER_REP_INT64);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code =
        vj_mid_tier_compile(mod, 1, snapshot, nullptr);
    ASSERT_NE(caller_code, nullptr);
    ASSERT_NE(vm->constant_caches[0].functions[1], nullptr);
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);
    caller_function->mid_tier_code = caller_code;

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* request = vj_object_new(0, 3);
    ASSERT_NE(request, nullptr);
    std::uint32_t query_calls = 0;
    request->lazy_context = &query_calls;
    request->lazy_query_positive_int =
        [](void* opaque, const VjString*, int64_t fallback) -> int64_t {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return fallback + 3;
        };
    VjValue arguments[] = {
        vj_value_object(request),
        vj_value_string(vj_string_new("page", 4)),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 13);
    ASSERT_EQ(query_calls, 1U);
    vj_vm_release_returned_value(vm, result);

    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_query_positive_int_preserves_raw_integer_abi) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-query-positive-int-raw-abi");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/request.vj::getQueryPositiveInt";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 10);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 3);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 50);
    bc_emit_op(mod, BC_CMP_GT);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label =
        "queryPositiveIntRawAbiComparison";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const caller_function = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* warm_request = vj_object_new(0, 3);
    ASSERT_NE(warm_request, nullptr);
    VjValue warm_arguments[] = {
        vj_value_object(warm_request),
        vj_value_string(vj_string_new("limit", 5)),
    };
    for (std::uint32_t index = 0; index < 32; ++index) {
        VjValue warm_result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, warm_arguments, 2, &warm_result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(warm_result));
        ASSERT_FALSE(vj_as_bool(warm_result));
        vj_vm_release_returned_value(vm, warm_result);
    }
    ASSERT_NE(caller_function->runtime_profile, nullptr);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, caller_function->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* query = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_HTTP_REQUEST_QUERY_POSITIVE_INT_I64_FALLBACK);
    ASSERT_NE(query, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_INT64_COMPARE), nullptr);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code =
        vj_mid_tier_compile(mod, 1, caller_function->runtime_profile, nullptr);
    ASSERT_NE(caller_code, nullptr);
    caller_function->mid_tier_code = caller_code;

    VjObject* request = vj_object_new(0, 3);
    ASSERT_NE(request, nullptr);
    std::uint32_t query_calls = 0;
    request->lazy_context = &query_calls;
    request->lazy_query_positive_int =
        [](void* opaque, const VjString*, int64_t fallback) -> int64_t {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return fallback + 3;
        };
    VjValue arguments[] = {
        vj_value_object(request),
        vj_value_string(vj_string_new("limit", 5)),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_FALSE(vj_as_bool(result));
    ASSERT_EQ(query_calls, 1U);
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_request_header) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-request-header");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t empty_index = bc_const_add_string(mod, "", 0);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST);
    bc_emit_u8_raw(mod, static_cast<std::uint8_t>(empty_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "stdlib/express/request.vj::getHeader";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callRequestHeader";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_REQUEST_HEADER), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
    ASSERT_NE(caller_code, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const caller_function = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);
    caller_function->mid_tier_code = caller_code;

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* owner_request = vj_object_new(0, 1);
    ASSERT_NE(owner_request, nullptr);
    std::uint32_t owner_header_calls = 0;
    owner_request->lazy_context = &owner_header_calls;
    owner_request->lazy_header =
        [](void* opaque, const VjString*) -> VjValue {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return vj_value_string(vj_string_new("owner-value", 11));
        };
    VjValue arguments[] = {
        vj_value_object(owner_request),
        vj_value_string(vj_string_new("Origin", 6)),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::string(vj_as_string(result)->chars), "owner-value");
    ASSERT_EQ(owner_header_calls, 1U);
    vj_vm_release_returned_value(vm, result);

    VjObject* request = vj_object_new(0, 7);
    ASSERT_NE(request, nullptr);
    VjJsonResult parsed = vj_json_parse("{\"Origin\":\"json-value\"}");
    ASSERT_NE(parsed.value, nullptr);
    VjJsonObject* headers = vj_json_wrap_value(parsed.value);
    ASSERT_NE(headers, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        request, 6, vj_value_obj(reinterpret_cast<VjObj*>(headers))));
    arguments[0] = vj_value_object(request);
    arguments[1] = vj_value_string(vj_string_new("oRiGiN", 6));
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::string(vj_as_string(result)->chars), "json-value");
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_request_header_has_trimmed_text) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-request-header-presence");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t false_index = bc_const_add_int(mod, 0);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST);
    bc_emit_u8_raw(mod, static_cast<std::uint8_t>(false_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/request.vj::hasHeaderText";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callRequestHeaderPresence";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_REQUEST_HEADER_HAS_TRIMMED_TEXT), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
    ASSERT_NE(caller_code, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const caller_function = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);
    caller_function->mid_tier_code = caller_code;

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* owner_request = vj_object_new(0, 1);
    ASSERT_NE(owner_request, nullptr);
    std::uint32_t owner_predicate_calls = 0;
    owner_request->lazy_context = &owner_predicate_calls;
    owner_request->lazy_header_has_trimmed_text =
        [](void* opaque, const VjString*) -> bool {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return true;
        };
    VjValue arguments[] = {
        vj_value_object(owner_request),
        vj_value_string(vj_string_new("Origin", 6)),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(owner_predicate_calls, 1U);
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_request_id) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-request-id");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t empty_index = bc_const_add_string(mod, "", 0);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST);
    bc_emit_u8_raw(mod, static_cast<std::uint8_t>(empty_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "stdlib/express/request.vj::getRequestId";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callRequestId";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_REQUEST_ID), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    VjMidTierCode* const caller_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
    ASSERT_NE(caller_code, nullptr);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const caller_function = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function, nullptr);
    caller_function->mid_tier_code = caller_code;

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* owner_request = vj_object_new(0, 1);
    ASSERT_NE(owner_request, nullptr);
    std::uint32_t owner_id_calls = 0;
    owner_request->lazy_context = &owner_id_calls;
    owner_request->lazy_request_id =
        [](void* opaque) -> VjValue {
            auto* const calls = static_cast<std::uint32_t*>(opaque);
            ++(*calls);
            return vj_value_string(vj_string_new("owner-request-id", 16));
        };
    VjValue owner_result = vj_value_null();
    VjValue owner_argument = vj_value_object(owner_request);
    ASSERT_EQ(vj_vm_call(vm, caller_label, &owner_argument, 1, &owner_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(owner_result));
    ASSERT_EQ(std::string(vj_as_string(owner_result)->chars), "owner-request-id");
    ASSERT_EQ(owner_id_calls, 1U);
    vj_vm_release_returned_value(vm, owner_result);

    VjObject* request = vj_object_new(0, 9);
    ASSERT_NE(request, nullptr);
    VjJsonResult parsed = vj_json_parse("{\"X-Correlation-ID\":\"correlation-id\"}");
    ASSERT_NE(parsed.value, nullptr);
    VjJsonObject* headers = vj_json_wrap_value(parsed.value);
    ASSERT_NE(headers, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        request, 6, vj_value_obj(reinterpret_cast<VjObj*>(headers))));
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(request, 7, vj_value_int(42)));
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(request, 8, vj_value_int(9)));
    VjValue result = vj_value_null();
    VjValue argument = vj_value_object(request);
    ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::string(vj_as_string(result)->chars), "correlation-id");
    vj_vm_release_returned_value(vm, result);

    VjObject* fallback_request = vj_object_new(0, 9);
    ASSERT_NE(fallback_request, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        fallback_request, 7, vj_value_int(42)));
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        fallback_request, 8, vj_value_int(9)));
    argument = vj_value_object(fallback_request);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::string(vj_as_string(result)->chars), "req-42-9");
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_response_headers_sent) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    BCModule* mod = bc_module_create("mid-tier-response-headers-sent");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t false_index = bc_const_add_int(mod, 0);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST);
    bc_emit_u8_raw(mod, static_cast<std::uint8_t>(false_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/responseModelCore.vj::headersSent";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callResponseHeadersSent";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_RESPONSE_HEADERS_SENT), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_response_is_head_request) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    BCModule* mod = bc_module_create("mid-tier-response-is-head-request");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t false_index = bc_const_add_int(mod, 0);
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST);
    bc_emit_u8_raw(mod, static_cast<std::uint8_t>(false_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label =
        "stdlib/express/responseCore.vj::responseIsHeadRequest";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callResponseIsHeadRequest";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_HTTP_RESPONSE_IS_HEAD_REQUEST), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_direct_integer_negation) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-direct-negation");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_I_NEG);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "midTierNegationCallee";
    const std::uint32_t callee_name =
        bc_const_add_string(mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callMidTierNegation";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (std::int64_t value = -16; value < 16; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), -value);
    }
    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    await_mid_tier_integer_call(vm, caller_label, materialized, 41, -41);
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);

    const auto executions = materialized->mid_tier_execution_count;
    for (const std::int64_t value : {-41, 0, 41}) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), -value);
    }
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 3U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_direct_field_load_leaf) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-direct-field-load");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:DirectFieldThing:struct_2_id_731:first,second";
    const std::uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "directFieldLoadCallee";
    const std::uint32_t callee_name = bc_const_add_string(
        mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callDirectFieldLoad";
    const std::uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* object =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(object, nullptr);
    object->fields[1] = vj_value_int(42);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* load = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_GENERIC_LOAD_FIELD);
    ASSERT_NE(load, nullptr);
    ASSERT_EQ(load->field_index, 1U);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);

    for (int invocation = 0; invocation < 1055; ++invocation) {
        VjValue argument = vj_value_object(object);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    for (int attempt = 0;
         attempt < 1000 && (!materialized || !materialized->mid_tier_code);
         ++attempt) {
        VjValue argument = vj_value_object(object);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
        std::this_thread::yield();
        vj_vm_task_pump(vm, 0);
    }
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    VjMidTierGraph* specialized_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(
                  mod, 1, materialized->runtime_profile, &specialized_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(specialized_graph, nullptr);
    VjMidTierNodeView const* shape_check =
        vj_mid_tier_graph_find_first_node(
            specialized_graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE);
    VjMidTierNodeView const* specialized_load =
        vj_mid_tier_graph_find_first_node(
            specialized_graph, VJ_MID_TIER_LOAD_FIELD);
    ASSERT_NE(shape_check, nullptr);
    ASSERT_EQ(shape_check->shape_id, object->shape->id);
    ASSERT_NE(specialized_load, nullptr);
    ASSERT_EQ(specialized_load->field_index, 1U);
    VjMidTierNodeView const* unboxed_field =
        vj_mid_tier_graph_find_first_node(
            specialized_graph, VJ_MID_TIER_CHECK_INT64);
    ASSERT_NE(unboxed_field, nullptr);
    ASSERT_EQ(unboxed_field->representation, VJ_MID_TIER_REP_INT64);
    vj_mid_tier_graph_destroy(specialized_graph);

    // Adding a field changes the object's shape. The installed specialized
    // caller must reject the old shape and resume the original call exactly.
    ASSERT_TRUE(vj::vm::vj_object_set_field_impl(
        object, 2, vj_value_int(99)));
    ASSERT_EQ(object->shape, nullptr);
    VjValue changed_shape_argument = vj_value_object(object);
    VjValue changed_shape_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &changed_shape_argument, 1,
                         &changed_shape_result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(changed_shape_result));
    ASSERT_EQ(vj_as_int(changed_shape_result), 42);
    ASSERT_TRUE(materialized->mid_tier_deopt_count > 0U);

    struct LazyFieldState {
        unsigned loads = 0;
    } lazy_state;
    VjObject* lazy_object =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(lazy_object, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        lazy_object,
        [](void* opaque, size_t index) {
            auto* state = static_cast<LazyFieldState*>(opaque);
            ASSERT_EQ(index, 1U);
            ++state->loads;
            return vj_value_int(84);
        },
        nullptr, &lazy_state));
    const auto deopts_before_lazy_load = materialized->mid_tier_deopt_count;
    VjValue lazy_argument = vj_value_object(lazy_object);
    VjValue lazy_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &lazy_argument, 1, &lazy_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(lazy_result));
    ASSERT_EQ(vj_as_int(lazy_result), 84);
    ASSERT_EQ(lazy_state.loads, 1U);
    ASSERT_EQ(vj_as_int(lazy_object->fields[1]), 84);
    ASSERT_TRUE(materialized->mid_tier_deopt_count > deopts_before_lazy_load);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_frame_value_field) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-http-frame-value-field");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:HttpFrameThing:struct_19_id_751:method,path,query,queryParams,body,bodyValue,headers,connId,serverId,params,cookies,ip,hostname,protocol,secure,baseUrl,routePath,route,originalUrl";
    const std::uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const char* const wrong_descriptor =
        "test:WrongHttpFrameThing:struct_19_id_752:method,path,query,queryParams,body,bodyValue,headers,connId,serverId,params,cookies,ip,hostname,protocol,secure,baseUrl,routePath,route,originalUrl";
    const std::uint32_t wrong_type_index = bc_const_add_string(
        mod, wrong_descriptor, std::strlen(wrong_descriptor));
    const std::uint32_t callee_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "httpFrameValueFieldCallee";
    const std::uint32_t callee_name = bc_const_add_string(
        mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callHttpFrameValueField";
    const std::uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    struct FrameState {
        unsigned lazy_loads = 0;
        unsigned value_loads = 0;
    } state;
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* const request =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(request, nullptr);
    vm->http_request_type_id = request->type_id;
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        request,
        [](void* opaque, size_t index) {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 0U) return vj_value_null();
            ++state->lazy_loads;
            return vj_value_string(vj_string_new("GET", 3));
        },
        nullptr, &state));
    request->lazy_value_field =
        [](void* opaque, size_t index, VjValue* result) -> bool {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 0U || !result) return false;
            ++state->value_loads;
            *result = vj_value_string(vj_string_new("GET", 3));
            return true;
        };

    for (int invocation = 0; invocation < 1055; ++invocation) {
        VjValue argument = vj_value_object(request);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "GET"), 0);
    }

    VjFunction* const materialized =
        vm->constant_caches[0].functions[1]->function;
    for (int attempt = 0;
         attempt < 1000 && (!materialized || !materialized->mid_tier_code);
         ++attempt) {
        VjValue argument = vj_value_object(request);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "GET"), 0);
        std::this_thread::yield();
        vj_vm_task_pump(vm, 0);
    }
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    ASSERT_NE(materialized->mid_tier_code, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(
                  mod, 1, materialized->runtime_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* const value_field =
        vj_mid_tier_graph_find_first_node(
            graph, VJ_MID_TIER_HTTP_FRAME_VALUE_FIELD);
    ASSERT_NE(value_field, nullptr);
    ASSERT_EQ(value_field->field_index, 0U);
    ASSERT_EQ(value_field->shape_id, request->shape->id);
    ASSERT_EQ(value_field->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(value_field->input_count, 1U);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_LOAD_FIELD), nullptr);

    // Force a lazy miss after publication so the specialized owner callback,
    // rather than the warmed generic loader, is exercised by machine code.
    request->lazy_loaded[0] = 0;
    request->fields[0] = vj_value_null();
    state.value_loads = 0;
    VjValue argument = vj_value_object(request);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "GET"), 0);
    ASSERT_EQ(state.value_loads, 1U);
    argument = vj_value_object(request);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(state.value_loads, 1U);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);

    FrameState wrong_state;
    VjObject* const wrong_request =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, wrong_type_index);
    ASSERT_NE(wrong_request, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        wrong_request,
        [](void* opaque, size_t index) {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 0U) return vj_value_null();
            ++state->lazy_loads;
            return vj_value_string(vj_string_new("POST", 4));
        },
        nullptr, &wrong_state));
    const auto deopts_before_wrong_type = materialized->mid_tier_deopt_count;
    argument = vj_value_object(wrong_request);
    result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "POST"), 0);
    ASSERT_EQ(wrong_state.lazy_loads, 1U);
    ASSERT_TRUE(materialized->mid_tier_deopt_count > deopts_before_wrong_type);
    vj_mid_tier_graph_destroy(graph);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_http_frame_i64_field) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-http-frame-i64-field");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:HttpFrameThing:struct_19_id_741:zero,one,two,three,four,five,six,connId,serverId,method,body,headers,query,params,requestId,remoteAddr,protocol,host,extras";
    const std::uint32_t type_index = bc_const_add_string(
        mod, descriptor, std::strlen(descriptor));
    const char* const wrong_descriptor =
        "test:WrongHttpFrameThing:struct_19_id_742:zero,one,two,three,four,five,six,connId,serverId,method,body,headers,query,params,requestId,remoteAddr,protocol,host,extras";
    const std::uint32_t wrong_type_index = bc_const_add_string(
        mod, wrong_descriptor, std::strlen(wrong_descriptor));
    const std::uint32_t callee_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 7);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "httpFrameI64FieldCallee";
    const std::uint32_t callee_name = bc_const_add_string(
        mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callHttpFrameI64Field";
    const std::uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    struct FrameState {
        unsigned lazy_loads = 0;
        unsigned scalar_loads = 0;
    } state;
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* const request =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(request, nullptr);
    vm->http_request_type_id = request->type_id;
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        request,
        [](void* opaque, size_t index) {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 7U) return vj_value_null();
            ++state->lazy_loads;
            return vj_value_int(42);
        },
        nullptr, &state));
    request->lazy_int64_field =
        [](void* opaque, size_t index, int64_t* result) -> bool {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 7U || !result) return false;
            ++state->scalar_loads;
            *result = 42;
            return true;
        };

    for (int invocation = 0; invocation < 1055; ++invocation) {
        VjValue argument = vj_value_object(request);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
    }

    VjFunction* const materialized =
        vm->constant_caches[0].functions[1]->function;
    for (int attempt = 0;
         attempt < 1000 && (!materialized || !materialized->mid_tier_code);
         ++attempt) {
        VjValue argument = vj_value_object(request);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
        std::this_thread::yield();
        vj_vm_task_pump(vm, 0);
    }
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(materialized->runtime_profile, nullptr);
    ASSERT_NE(materialized->mid_tier_code, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(
                  mod, 1, materialized->runtime_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* const scalar_field =
        vj_mid_tier_graph_find_first_node(
            graph, VJ_MID_TIER_HTTP_FRAME_I64_FIELD);
    ASSERT_NE(scalar_field, nullptr);
    ASSERT_EQ(scalar_field->field_index, 7U);
    ASSERT_EQ(scalar_field->shape_id, request->shape->id);
    ASSERT_EQ(scalar_field->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(scalar_field->input_count, 1U);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_LOAD_FIELD), nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_TRUE(state.scalar_loads > 0U);
    ASSERT_EQ(state.lazy_loads, 1U);

    FrameState wrong_state;
    VjObject* const wrong_request =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, wrong_type_index);
    ASSERT_NE(wrong_request, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        wrong_request,
        [](void* opaque, size_t index) {
            auto* const state = static_cast<FrameState*>(opaque);
            if (index != 7U) return vj_value_null();
            ++state->lazy_loads;
            return vj_value_int(84);
        },
        nullptr, &wrong_state));
    const auto deopts_before_wrong_type = materialized->mid_tier_deopt_count;
    VjValue wrong_argument = vj_value_object(wrong_request);
    VjValue wrong_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, &wrong_argument, 1, &wrong_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(wrong_result));
    ASSERT_EQ(vj_as_int(wrong_result), 84);
    ASSERT_EQ(wrong_state.lazy_loads, 1U);
    ASSERT_TRUE(materialized->mid_tier_deopt_count > deopts_before_wrong_type);
    vj_mid_tier_graph_destroy(graph);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_inlines_direct_integer_arithmetic_leaves) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);

    const struct {
        BCOpcode opcode;
        std::int64_t expected(std::int64_t value) const {
            switch (opcode) {
                case BC_I_ADD: return value + 3;
                case BC_I_SUB: return value - 3;
                case BC_I_MUL: return value * 3;
                default: return 0;
            }
        }
    } operations[] = {{BC_I_ADD}, {BC_I_SUB}, {BC_I_MUL}};

    for (const auto& operation : operations) {
        VjVM* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        BCModule* mod = bc_module_create("mid-tier-direct-arithmetic-leaf");
        ASSERT_NE(mod, nullptr);
        const std::uint32_t callee_offset =
            static_cast<std::uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_CONST_I8);
        bc_emit_u8_raw(mod, 3);
        bc_emit_op(mod, operation.opcode);
        bc_emit_op(mod, BC_RETURN);
        const char* const callee_label = "midTierArithmeticCallee";
        const std::uint32_t callee_name = bc_const_add_string(
            mod, callee_label, std::strlen(callee_label));
        const BCFuncDef callee = {
            .name_idx = callee_name,
            .code_offset = callee_offset,
            .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
            .max_stack = 2,
            .max_locals = 1,
            .param_count = 1,
            .return_type = 0,
            .flags = 0,
            .reserved = 0,
        };
        ASSERT_EQ(bc_func_add(mod, &callee), 0U);

        const std::uint32_t caller_offset =
            static_cast<std::uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 1);
        bc_emit_op(mod, BC_RETURN);
        const char* const caller_label = "callMidTierArithmetic";
        const std::uint32_t caller_name = bc_const_add_string(
            mod, caller_label, std::strlen(caller_label));
        const BCFuncDef caller = {
            .name_idx = caller_name,
            .code_offset = caller_offset,
            .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
            .max_stack = 1,
            .max_locals = 1,
            .param_count = 1,
            .return_type = 0,
            .flags = BC_FUNC_FLAG_EXPORTED,
            .reserved = 0,
        };
        ASSERT_EQ(bc_func_add(mod, &caller), 1U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

        for (int invocation = 0; invocation < 32; ++invocation) {
            const std::int64_t value = (invocation % 16) - 8;
            VjValue argument = vj_value_int(value);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                      VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), operation.expected(value));
        }
        VjFunction* const materialized =
            vm->constant_caches[0].functions[1]->function;
        await_mid_tier_integer_call(vm, caller_label, materialized, 7,
                                    operation.expected(7));
        ASSERT_NE(materialized, nullptr);
        ASSERT_NE(materialized->mid_tier_code, nullptr);
        ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
        const auto executions = materialized->mid_tier_execution_count;
        for (std::int64_t value = -8; value <= 8; ++value) {
            VjValue argument = vj_value_int(value);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, caller_label, &argument, 1, &result),
                      VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), operation.expected(value));
        }
        ASSERT_EQ(materialized->mid_tier_execution_count, executions + 17U);
        ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }

    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_preserves_typed_integer_through_direct_graph_return) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("typedDirectGraphReturn");
    ASSERT_NE(mod, nullptr);

    const auto callee_name = bc_const_add_string(
        mod, "typedIntegerRemainder", 21);
    const auto caller_name = bc_const_add_string(
        mod, "typedIntegerCaller", 19);
    const auto callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_MOD);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraints[] = {
        {0, VJ_TYPE_INT}, {1, VJ_TYPE_INT},
    };
    BCFuncDef callee{};
    callee.name_idx = callee_name;
    callee.code_offset = callee_offset;
    callee.code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset;
    callee.max_stack = 2;
    callee.max_locals = 2;
    callee.param_count = 2;
    callee.return_type = BC_TYPE_I64;
    callee.flags = BC_FUNC_FLAG_EXPORTED;
    callee.has_call_contract = true;
    callee.constraint_count = 2;
    callee.parameter_constraints = constraints;
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 17);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 5);
    const auto call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    const auto return_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 3;
    caller.max_locals = 0;
    caller.param_count = 0;
    caller.return_type = BC_TYPE_I64;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* remainder = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_INT64_MOD);
    ASSERT_NE(remainder, nullptr);
    ASSERT_EQ(remainder->representation, VJ_MID_TIER_REP_INT64);
    std::size_t box_count = 0;
    const VjMidTierNodeView* return_box = nullptr;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph);
         ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node->opcode != VJ_MID_TIER_BOX_INT64) continue;
        ++box_count;
        return_box = node;
    }
    ASSERT_EQ(box_count, 1U);
    ASSERT_NE(return_box, nullptr);
    ASSERT_EQ(return_box->bytecode_offset, return_offset);
    ASSERT_NE(return_box->bytecode_offset, call_offset);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_mid_tier_preserves_live_local_across_direct_call_gc) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-direct-call-live-local");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor = "test:CallResult:struct_1_id_611:value";
    const std::uint32_t type_index =
        bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t callee_name =
        bc_const_add_string(mod, "allocatesDuringDirectCall", 25);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "keepsLiveLocalAcrossDirectCall";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* holder = nullptr;
    {
        VMAllocationScope scope(vm);
        holder = vj_object_new(611, 0);
    }
    ASSERT_NE(holder, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&holder->obj, vm));
    VjValue arguments[] = {vj_value_object(holder)};
    const std::size_t collections_before = vm->gc_collections;
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_EQ(vj_as_object(result), holder);
        vj_vm_release_returned_value(vm, result);
    }
    ASSERT_TRUE(vm->gc_collections > collections_before);
    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_EQ(vj_as_object(result), holder);
        vj_vm_release_returned_value(vm, result);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    const auto optimized_executions = materialized->mid_tier_execution_count;
    const auto optimized_collections = vm->gc_collections;
    struct DirectRootObservation {
        VjVM* vm;
        VjFunction* function;
        VjObject* live;
        bool observed;
    } observation{vm, materialized, holder, false};
    {
        VMAllocationScope scope(vm);
        auto* dead = vj_object_new(0, 0);
        ASSERT_NE(dead, nullptr);
        dead->lazy_context = &observation;
        dead->lazy_destroyer = [](void* opaque) {
            auto* state = static_cast<DirectRootObservation*>(opaque);
            auto* active = state->vm->active_baseline_frame;
            while (active && (!active->closure || active->closure->function != state->function)) {
                active = active->parent;
            }
            ASSERT_NE(active, nullptr);
            ASSERT_EQ(active->jit_roots_authoritative, 1U);
            bool found = false;
            for (size_t index = 0; index < active->jit_root_count; ++index) {
                found |= vj_is_object(active->jit_roots[index]) &&
                    vj_as_object(active->jit_roots[index]) == state->live;
            }
            ASSERT_TRUE(found);
            state->observed = true;
        };
    }
    vm->gc_next_threshold = 0;
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_object(result));
    ASSERT_EQ(vj_as_object(result), holder);
    ASSERT_TRUE(vj_gc_is_registered_object(&holder->obj, VJ_OBJ_OBJECT));
    ASSERT_EQ(materialized->mid_tier_execution_count, optimized_executions + 1U);
    ASSERT_TRUE(vm->gc_collections > optimized_collections);
    ASSERT_TRUE(observation.observed);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_release_returned_value(vm, result);
    arguments[0] = vj_value_null();
    result = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(holder), VJ_OBJ_OBJECT));

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_zero_argument_direct_call) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-zero-argument-direct-call");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t callee_name = bc_const_add_string(mod, "constantSeven", 13);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const std::uint32_t caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "callConstantSeven";
    const std::uint32_t caller_name =
        bc_const_add_string(mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_reuses_gc_rooted_string_constant) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-string-constant");
    ASSERT_NE(mod, nullptr);

    const char* const literal_value = "mid-tier-value";
    const std::uint32_t literal =
        bc_const_add_string(mod, literal_value, std::strlen(literal_value));
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(literal));
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "midTierString";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjString* cached = nullptr;
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        if (!cached) cached = vj_as_string(result);
        ASSERT_EQ(vj_as_string(result), cached);
        vj_vm_release_returned_value(vm, result);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (materialized->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(vj_as_string(result), cached);
        vj_vm_release_returned_value(vm, result);
        std::this_thread::yield();
    }
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&cached->obj, vm));
    const auto executions = materialized->mid_tier_execution_count;
    const auto collections = vm->gc_collections;
    vj_vm_collect_garbage(vm);
    ASSERT_EQ(vm->gc_collections, collections + 1U);
    ASSERT_TRUE(vj_gc_is_registered_object(&cached->obj, VJ_OBJ_STRING));

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(vj_as_string(result), cached);
    ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, literal_value), 0);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_release_returned_value(vm, result);

    vj_vm_destroy(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(cached), VJ_OBJ_STRING));
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

template <typename CheckedCall>
static void await_mid_tier_execution(VjFunction* function, CheckedCall call) {
    ASSERT_NE(function, nullptr);
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(2);
    while (function->mid_tier_execution_count == 0 &&
           std::chrono::steady_clock::now() < deadline) {
        call();
        std::this_thread::yield();
    }
    ASSERT_TRUE(function->mid_tier_execution_count > 0U);
}

TEST(vm_mid_tier_executes_boolean_branch_with_phi_merge) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-boolean-branch");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const std::uint32_t false_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 10);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const std::uint32_t merge_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    const std::uint32_t false_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 20);
    const std::uint32_t merge_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);

    const std::int32_t false_relative = static_cast<std::int32_t>(false_offset) -
        static_cast<std::int32_t>(false_patch + 2U);
    const std::int32_t merge_relative = static_cast<std::int32_t>(merge_offset) -
        static_cast<std::int32_t>(merge_patch + 2U);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    ASSERT_TRUE(merge_relative >= INT16_MIN && merge_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(false_relative)));
    bc_patch_u16(mod, merge_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(merge_relative)));

    const char* const function_label = "chooseMidTierValue";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        const bool choose_true = (invocation & 1) == 0;
        VjValue argument = vj_value_bool(choose_true);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), choose_true ? 10 : 20);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_branch = [&](bool condition) {
        VjValue argument = vj_value_bool(condition);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), condition ? 10 : 20);
    };
    await_mid_tier_execution(materialized, [&] { checked_branch(true); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_branch(false);
    checked_branch(true);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 2U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_integer_truthiness_branch_avoids_boxing) {
    BCModule* mod = bc_module_create("mid-tier-int-truthiness");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const std::uint32_t false_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t false_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    bc_emit_op(mod, BC_RETURN);
    const std::int32_t false_relative = static_cast<std::int32_t>(false_offset) -
        static_cast<std::int32_t>(false_patch + 2U);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(false_relative)));

    const char* const label = "integerTruthiness";
    const std::uint32_t name = bc_const_add_string(mod, label, std::strlen(label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    auto* const manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* const profile = vj_runtime_feedback_get_or_create_function(
        manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    auto* const snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* branch = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_BRANCH);
    ASSERT_NE(branch, nullptr);
    ASSERT_EQ(branch->input_count, 1U);
    const auto* condition = vj_mid_tier_graph_node(graph, branch->inputs[0]);
    ASSERT_NE(condition, nullptr);
    ASSERT_EQ(condition->representation, VJ_MID_TIER_REP_INT64);
    for (std::size_t index = 0;
         index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node && node->opcode == VJ_MID_TIER_BOX_INT64) {
            ASSERT_NE(node->bytecode_offset, branch->bytecode_offset);
        }
    }
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_constant_integer_compare_avoids_boxing_without_feedback) {
    BCModule* mod = bc_module_create("mid-tier-constant-int-compare");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op(mod, BC_RETURN);
    const char* const label = "constantIntegerCompare";
    const std::uint32_t name = bc_const_add_string(mod, label, std::strlen(label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_BOOL,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    auto* const manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* const profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    auto* const snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_INT64_COMPARE), nullptr);
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node) ASSERT_NE(node->opcode, VJ_MID_TIER_BOX_INT64);
    }
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(vm_mid_tier_boxes_integer_on_mixed_representation_phi_merge) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-mixed-phi");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const std::uint32_t false_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 17);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const std::uint32_t merge_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    const std::uint32_t false_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_TRUE);
    const std::uint32_t merge_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);

    const std::int32_t false_relative = static_cast<std::int32_t>(false_offset) -
        static_cast<std::int32_t>(false_patch + 2U);
    const std::int32_t merge_relative = static_cast<std::int32_t>(merge_offset) -
        static_cast<std::int32_t>(merge_patch + 2U);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    ASSERT_TRUE(merge_relative >= INT16_MIN && merge_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(false_relative)));
    bc_patch_u16(mod, merge_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(merge_relative)));

    const char* const function_label = "chooseMixedMidTierValue";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        const bool choose_integer = (invocation & 1) == 0;
        VjValue argument = vj_value_bool(choose_integer);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        if (choose_integer) {
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), 17);
        } else {
            ASSERT_TRUE(vj_is_bool(result));
            ASSERT_TRUE(vj_as_bool(result));
        }
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_branch = [&](bool condition) {
        VjValue argument = vj_value_bool(condition);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result), VJ_RESULT_OK);
        if (condition) {
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), 17);
        } else {
            ASSERT_TRUE(vj_is_bool(result));
            ASSERT_TRUE(vj_as_bool(result));
        }
    };
    await_mid_tier_execution(materialized, [&] { checked_branch(true); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_branch(false);
    checked_branch(true);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 2U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_boolean_literal) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-boolean-literal");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_TRUE);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "trueMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_TRUE(vj_as_bool(result));
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&] {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_TRUE(vj_as_bool(result));
    };
    await_mid_tier_execution(materialized, checked_call);
    const auto executions = materialized->mid_tier_execution_count;
    checked_call();
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_specialized_integer_comparison_branch) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-int-comparison");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 10);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const std::uint32_t false_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const std::uint32_t merge_patch = static_cast<std::uint32_t>(mod->code_size - 2);
    const std::uint32_t false_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    const std::uint32_t merge_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);

    const std::int32_t false_relative = static_cast<std::int32_t>(false_offset) -
        static_cast<std::int32_t>(false_patch + 2U);
    const std::int32_t merge_relative = static_cast<std::int32_t>(merge_offset) -
        static_cast<std::int32_t>(merge_patch + 2U);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    ASSERT_TRUE(merge_relative >= INT16_MIN && merge_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(false_relative)));
    bc_patch_u16(mod, merge_patch,
                 static_cast<std::uint16_t>(static_cast<std::int16_t>(merge_relative)));

    const char* const function_label = "isSmallMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (std::int64_t value = 0; value < 32; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value < 10 ? 1 : 0);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&](std::int64_t value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value < 10 ? 1 : 0);
    };
    await_mid_tier_execution(materialized, [&] { checked_call(9); });
    const auto executions = materialized->mid_tier_execution_count;
    for (const auto value : {-1, 9, 10, 11}) checked_call(value);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 4U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_specialized_integer_sub_mul_and_neg) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-int-sub-mul-neg");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_I_NEG);
    bc_emit_op_u8(mod, BC_CONST_I8, 3);
    bc_emit_op(mod, BC_I_MUL);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "scaledDifferenceMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (std::int64_t value = 0; value < 32; ++value) {
        VjValue arguments[2] = {vj_value_int(value + 7), vj_value_int(value)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), -21);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&](std::int64_t lhs, std::int64_t rhs, std::int64_t expected) {
        VjValue arguments[] = {vj_value_int(lhs), vj_value_int(rhs)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), expected);
    };
    await_mid_tier_execution(materialized, [&] { checked_call(7, 0, -21); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_call(0, 7, 21);
    checked_call(7, 7, 0);
    checked_call(-7, 0, 21);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 3U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_logical_not_with_interpreter_truthiness) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-logical-not");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOG_NOT);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "logicalNotMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue argument = vj_value_int(invocation == 0 ? 0 : 1);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), invocation == 0);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&](VjValue argument, bool expected) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), expected);
    };
    await_mid_tier_execution(materialized, [&] { checked_call(vj_value_int(1), false); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_call(vj_value_int(0), true);
    checked_call(vj_value_int(-1), false);
    checked_call(vj_value_bool(false), true);
    checked_call(vj_value_bool(true), false);
    checked_call(vj_value_null(), true);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 5U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_return_void_as_null) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-return-void");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN_VOID);
    const char* const function_label = "returnVoidMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_bool(true);
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_null(result));
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&] {
        VjValue result = vj_value_bool(true);
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_null(result));
    };
    await_mid_tier_execution(materialized, checked_call);
    const auto executions = materialized->mid_tier_execution_count;
    checked_call();
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

static VjValue direct_call_collect_dead_slots(int count, VjValue*) {
    ASSERT_EQ(count, 0);
    auto* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    ASSERT_NE(vm->active_baseline_frame, nullptr);
    vj_vm_collect_garbage(vm);
    VjValue calls = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "directEffects", &calls));
    ASSERT_TRUE(vj_vm_set_global(vm, "directEffects", vj_value_int(vj_as_int(calls) + 1)));
    VjValue fail = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "failDirect", &fail));
    if (vj_as_bool(fail)) {
        vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR, "forwarded direct-call failure");
        return vj_value_null();
    }
    return vj_value_int(42);
}

static void mid_tier_forwarded_call_reclaims_dead_physical_slots(bool dynamic,
                                                               bool bare_function = false) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("direct-call-dead-physical-slots");
    ASSERT_NE(mod, nullptr);
    const auto collector = bc_const_add_string(mod, "collectDeadSlots", 16);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(collector));
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "child", 5);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    child.max_stack = 1;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    const char* descriptor = "test:DirectLive:struct_1_id_408:value";
    const auto type = bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "parent", 6);
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type));
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    uint32_t parent_call_offset;
    if (dynamic) {
        const auto name = bc_const_add_string(mod, "dynamicCollector", 16);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(name));
        parent_call_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CALL, 0);
    } else {
        parent_call_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 0);
    }
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    parent.max_stack = 1;
    parent.max_locals = 8;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    {
        VMAllocationScope scope(vm);
        ASSERT_TRUE(vj_vm_register_native(vm, "collectDeadSlots", direct_call_collect_dead_slots, 0));
        ASSERT_TRUE(vj_vm_set_global(vm, "directEffects", vj_value_int(0)));
        ASSERT_TRUE(vj_vm_set_global(vm, "failDirect", vj_value_bool(false)));
        auto* child_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0);
        child_closure->function->baseline_code = vj_baseline_compile(mod, &child, nullptr);
        ASSERT_NE(child_closure->function->baseline_code, nullptr);
        // Establish real native-target feedback before asserting forwarding.
        VjValue warm_result = vj_value_null();
        ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_tier_impl(
            vm, child_closure, 0, nullptr, &warm_result), vj::vm::VjTierInvokeResult::Success);
        ASSERT_EQ(vj_as_int(warm_result), 42);
        auto* parent_closure = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1);
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
        if (dynamic) {
            const VjValue target = bare_function ? vj_value_function(child_closure->function)
                                                 : vj_value_closure(child_closure);
            ASSERT_TRUE(vj_vm_set_global(vm, "dynamicCollector", target));
            for (unsigned i = 0; i < 8; ++i) {
                vj_runtime_feedback_record_call(profile, parent_call_offset, 0, nullptr,
                    vj_runtime_feedback_observe_call_target(target));
            }
        }
        auto* code = vj_mid_tier_compile(mod, 1, profile, nullptr);
        ASSERT_NE(code, nullptr);
        auto* dead = vj_object_new(0, 0);
        ASSERT_NE(dead, nullptr);
        struct Observation {
            VjVM* vm;
            VjClosure* parent;
            VjObject* dead;
            bool reclaimed;
            bool dynamic;
        } observation{vm, parent_closure, dead, false, dynamic};
        dead->lazy_context = &observation;
        dead->lazy_destroyer = [](void* opaque) {
            auto* state = static_cast<Observation*>(opaque);
            auto* frame = state->vm->active_baseline_frame;
            while (frame && frame->closure != state->parent) frame = frame->parent;
            ASSERT_NE(frame, nullptr);
            ASSERT_EQ(frame, state->vm->active_baseline_frame);
            ASSERT_EQ(state->vm->stack.call_stack.frame_count, 0U);
            ASSERT_EQ(frame->jit_roots_authoritative, 1U);
            // The dead value is still physically present, not cleared as a
            // substitute for precise root ownership.
            ASSERT_TRUE(vj_is_object(frame->slots[1]));
            ASSERT_EQ(vj_as_object(frame->slots[1]), state->dead);
            ASSERT_EQ(frame->jit_root_count, state->dynamic ? 2U : 1U);
            bool live_object = false;
            for (size_t i = 0; i < frame->jit_root_count; ++i) {
                if (vj_is_object(frame->jit_roots[i])) {
                    ASSERT_NE(vj_as_object(frame->jit_roots[i]), state->dead);
                    live_object = true;
                }
            }
            ASSERT_TRUE(live_object);
            state->reclaimed = true;
        };
        const auto slots = vj_mid_tier_slot_count(code);
        for (size_t i = 0; i < slots; ++i) {
            ASSERT_TRUE(vj_vm_push(vm, i < 8 ? vj_value_object(dead) : vj_value_null()));
        }
        VjValue result = vj_value_null();
        VjBaselineFrame frame{};
        frame.module = mod;
        frame.vm = vm;
        frame.closure = parent_closure;
        frame.slots = vm->stack.value_stack.values;
        frame.local_count = 8;
        frame.slot_capacity = slots;
        frame.stack_top = 8;
        frame.result = &result;
        ASSERT_NE(vj_baseline_forwarding_native_target_impl(&frame, child_closure, 0), nullptr);
        const auto child_executions = child_closure->function->baseline_child_execution_count;
        vm->active_baseline_frame = &frame;
        vm->gc_next_threshold = std::numeric_limits<size_t>::max();
        const auto collections = vm->gc_collections;
        ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
        ASSERT_TRUE(vm->gc_collections > collections);
        ASSERT_TRUE(observation.reclaimed);
        ASSERT_EQ(child_closure->function->baseline_child_execution_count, child_executions);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_TRUE(vj_gc_is_registered_object(&vj_as_object(result)->obj, VJ_OBJ_OBJECT));
        ASSERT_FALSE(vj_gc_is_registered_object(reinterpret_cast<VjObj*>(dead), VJ_OBJ_OBJECT));
        ASSERT_EQ(frame.jit_roots_authoritative, 0U);
        ASSERT_EQ(frame.jit_root_count, 0U);
        // Reuse the real warmed forwarding target, now with a side effect
        // followed by a terminal native error. The call must not be replayed.
        ASSERT_TRUE(vj_vm_set_global(vm, "failDirect", vj_value_bool(true)));
        VjValue effects_before = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "directEffects", &effects_before));
        for (size_t index = 0; index < slots; ++index) frame.slots[index] = vj_value_null();
        frame.stack_top = frame.local_count;
        result = vj_value_null();
        vm->stack.value_stack.top = frame.slots + frame.stack_top;
        ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
        ASSERT_TRUE(frame.call_error);
        ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_TYPE_ERROR);
        VjValue effects_after = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "directEffects", &effects_after));
        ASSERT_EQ(vj_as_int(effects_after), vj_as_int(effects_before) + 1);
        ASSERT_EQ(child_closure->function->baseline_child_execution_count, child_executions);
        ASSERT_EQ(frame.jit_roots_authoritative, 0U);
        ASSERT_EQ(frame.jit_root_count, 0U);
        ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
        // Rebinding the wrapper's native global must reject the cached target.
        // The replacement is observed once through the ordinary child body;
        // the old failing native must not run again.
        vj_vm_clear_error(vm);
        frame.call_error = false;
        ASSERT_TRUE(vj_vm_set_global(vm, "reboundEffects", vj_value_int(0)));
        ASSERT_TRUE(vj_vm_register_native(vm, "collectDeadSlots",
            [](int count, VjValue*) -> VjValue {
                ASSERT_EQ(count, 0);
                auto* owner = vj_vm_current();
                VjValue calls = vj_value_null();
                ASSERT_TRUE(vj_vm_get_global(owner, "reboundEffects", &calls));
                ASSERT_TRUE(vj_vm_set_global(owner, "reboundEffects",
                    vj_value_int(vj_as_int(calls) + 1)));
                return vj_value_int(73);
            }, 0));
        ASSERT_EQ(vj_baseline_forwarding_native_target_impl(&frame, child_closure, 0), nullptr);
        frame.stack_top = frame.local_count;
        vm->stack.value_stack.top = frame.slots + frame.stack_top;
        ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
        ASSERT_FALSE(frame.call_error);
        ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_OK);
        VjValue rebound_effects = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "reboundEffects", &rebound_effects));
        ASSERT_EQ(vj_as_int(rebound_effects), 1);
        VjValue old_effects = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "directEffects", &old_effects));
        ASSERT_EQ(old_effects.bits, effects_after.bits);
        ASSERT_EQ(child_closure->function->baseline_child_execution_count, child_executions + 1U);
        vm->active_baseline_frame = nullptr;
        vm->stack.value_stack.top = vm->stack.value_stack.values;
        vj_mid_tier_destroy(code);
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(mid_tier_direct_call_reclaims_dead_physical_slots) {
    mid_tier_forwarded_call_reclaims_dead_physical_slots(false);
}

TEST(mid_tier_dynamic_forwarding_reclaims_dead_physical_slots) {
    mid_tier_forwarded_call_reclaims_dead_physical_slots(true);
}

TEST(mid_tier_function_forwarding_reclaims_dead_physical_slots) {
    mid_tier_forwarded_call_reclaims_dead_physical_slots(true, true);
}

TEST(mid_tier_empty_precise_publication_is_observed_during_gc) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    auto* mod = bc_module_create("empty-precise-publication");
    ASSERT_NE(mod, nullptr);
    const char* descriptor = "test:EmptyPrecise:struct_1_id_407:value";
    auto type = bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type));
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef function{};
    function.name_idx = bc_const_add_string(mod, "allocate", 8);
    function.code_size = static_cast<uint32_t>(mod->code_size);
    function.max_stack = 1;
    function.max_locals = 4;
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(code, nullptr);
    bool observed = false;
    struct Context { VjVM* vm; bool* observed; } context{vm, &observed};
    {
        VMAllocationScope scope(vm);
        auto* dead = vj_object_new(0, 0);
        ASSERT_NE(dead, nullptr);
        dead->lazy_context = &context;
        dead->lazy_destroyer = [](void* opaque) {
            auto* state = static_cast<Context*>(opaque);
            auto* active = state->vm->active_baseline_frame;
            ASSERT_NE(active, nullptr);
            ASSERT_EQ(active->jit_roots_authoritative, 1U);
            ASSERT_EQ(active->jit_root_count, 0U);
            *state->observed = true;
        };
        const auto slots = vj_mid_tier_slot_count(code);
        for (size_t i = 0; i < slots; ++i) {
            ASSERT_TRUE(vj_vm_push(vm, i < 4 ? vj_value_object(dead) : vj_value_null()));
        }
        VjValue result = vj_value_null();
        VjBaselineFrame frame{};
        frame.module = mod;
        frame.vm = vm;
        frame.slots = vm->stack.value_stack.values;
        frame.local_count = 4;
        frame.slot_capacity = slots;
        frame.stack_top = 4;
        frame.result = &result;
        vm->active_baseline_frame = &frame;
        vm->gc_next_threshold = 0;
        const auto collections = vm->gc_collections;
        ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
        ASSERT_TRUE(vm->gc_collections > collections);
        ASSERT_TRUE(observed);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_EQ(frame.jit_roots_authoritative, 0U);
        ASSERT_EQ(frame.jit_root_count, 0U);
        vm->active_baseline_frame = nullptr;
        vm->stack.value_stack.top = vm->stack.value_stack.values;
    }
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_mid_tier_allocates_typed_object_with_gc_visible_frame) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-object-new");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor = "test:MidTierObject:struct_1_id_405:value";
    const std::uint32_t type_index =
        bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "newObjectMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    const std::size_t collections_before = vm->gc_collections;
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_NE(vj_as_object(result)->shape, nullptr);
        vj_vm_release_returned_value(vm, result);
    }
    ASSERT_TRUE(vm->gc_collections > collections_before);

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_allocation = [&] {
        VjVM* previous = vj_vm_current();
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_vm_current(), previous);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_NE(vj_as_object(result)->shape, nullptr);
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&vj_as_object(result)->obj, vm));
        return result;
    };
    await_mid_tier_execution(materialized, [&] {
        vj_vm_release_returned_value(vm, checked_allocation());
    });
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    const auto executions = materialized->mid_tier_execution_count;
    const auto collections = vm->gc_collections;
    vm->gc_next_threshold = 0;
    VjVM* outer_vm = vj_vm_create();
    ASSERT_NE(outer_vm, nullptr);
    VjValue rooted = vj_value_null();
    {
        VMAllocationScope scope(outer_vm);
        rooted = checked_allocation();
        ASSERT_EQ(vj_vm_current(), outer_vm);
    }
    vj_vm_destroy(outer_vm);
    VjObj* allocated = &vj_as_object(rooted)->obj;
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(allocated, VJ_OBJ_OBJECT));
    vj_vm_release_returned_value(vm, rooted);
    rooted = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(allocated, VJ_OBJ_OBJECT));

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_compiles_typed_db_row_push) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-typed-db-row-push");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t type_index = bc_const_add_type(
        mod, BC_TYPE_OBJECT, "test:MidTierDbRow:struct_2_id_1901:id,title");
    const std::uint32_t spec_index = bc_const_add_string(mod, "0,1", 3);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_NULL);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_A_PUSH_DB_ROW);
    bc_emit_u16_raw(mod, static_cast<std::uint16_t>(type_index));
    bc_emit_u16_raw(mod, static_cast<std::uint16_t>(spec_index));
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(mod, "pushDbRow", 9);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_ARRAY,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    const char* baseline_rejection = nullptr;
    VjBaselineCode* baseline = vj_baseline_compile(
        mod, &function, &baseline_rejection);
    ASSERT_NE(baseline, nullptr);
    ASSERT_EQ(baseline_rejection, nullptr);
    vj_baseline_destroy(baseline);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* push = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_ARRAY_PUSH_DB_ROW);
    ASSERT_NE(push, nullptr);
    ASSERT_EQ(push->input_count, 2U);
    ASSERT_EQ(push->owner_module, mod);
    ASSERT_EQ(push->db_row_type_index, type_index);
    ASSERT_EQ(push->db_row_spec_index, spec_index);
    VjMidTierGraphProfile graph_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &graph_profile));
    ASSERT_EQ(graph_profile.aggregate_operation_count, 1U);
    ASSERT_EQ(graph_profile.boxed_value_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_fuses_typed_object_field_initialization) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-object-init-fields");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t type_index = bc_const_add_type(
        mod, BC_TYPE_OBJECT,
        "test:MidTierObjectInit:struct_2_id_1902:first,second");
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op_u16(mod, BC_O_SET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "makeInitializedObject";
    const std::uint32_t name = bc_const_add_string(
        mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_OBJECT,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* fused = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS);
    if (!fused) {
        fused = vj_mid_tier_graph_find_first_node(
            graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED);
    }
    ASSERT_NE(fused, nullptr);
    if (fused->opcode == VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED)
        ASSERT_EQ(fused->int64_value, 3);
    ASSERT_EQ(fused->input_count, 2U);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_OBJECT_NEW), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_STORE_FIELD), nullptr);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.aggregate_operation_count, 1U);
    ASSERT_TRUE(profile.node_count < vj_mid_tier_graph_node_count(graph));
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[16] = {};
    for (auto& slot : slots) slot = vj_value_null();
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 16,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_object(result));
    ASSERT_EQ(vj_as_object(result)->field_count, 2U);
    ASSERT_TRUE(vj_is_int(vj_as_object(result)->fields[0]));
    ASSERT_TRUE(vj_is_int(vj_as_object(result)->fields[1]));
    ASSERT_EQ(vj_as_int(vj_as_object(result)->fields[0]), 7);
    ASSERT_EQ(vj_as_int(vj_as_object(result)->fields[1]), 9);
    vj_vm_release_returned_value(vm, result);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_forwards_typed_object_field_load_to_value_slot) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-object-field-slot");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t type_index = bc_const_add_type(
        mod, BC_TYPE_OBJECT,
        "test:MidTierObjectFieldSlot:struct_2_id_1903:first,second");
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<std::uint16_t>(type_index));
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op_u16(mod, BC_O_SET, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t load_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name = bc_const_add_string(
        mod, "readInitializedField", 20);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjObject* const shape_object =
        vj::vm::vj_vm_new_typed_object_impl(vm, mod, type_index);
    ASSERT_NE(shape_object, nullptr);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    const auto shape = vj_runtime_feedback_observe_object_shape(
        vj_value_object(shape_object));
    vj_runtime_feedback_record_object_load(
        feedback, load_offset, 0, shape, vj_value_int(9));

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_TRUE(vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS) != nullptr ||
                vj_mid_tier_graph_find_first_node(
                    graph, VJ_MID_TIER_OBJECT_NEW_INIT_FIELDS_MIXED) != nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[16] = {};
    for (auto& slot : slots) slot = vj_value_null();
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 16,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    const bool executed = vj_mid_tier_execute(code, &frame);
    if (!executed) {
        std::printf("typed object field forwarding failed: call_error=%d vm_error=%d\\n",
                    frame.call_error, static_cast<int>(vj_vm_get_error(vm)));
    }
    ASSERT_TRUE(executed);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 9);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_fuses_db_query_params_i64_pair) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-db-query-params-pair");
    ASSERT_NE(mod, nullptr);

    VjValue native_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_db_query_params", &native_value));
    const auto native_target = vj_runtime_feedback_observe_call_target(native_value);
    ASSERT_TRUE(native_target.valid);
    ASSERT_EQ(native_target.kind, VJ_RUNTIME_CALL_TARGET_NATIVE);

    const auto native_name = bc_const_add_string(
        mod, "_db_query_params", std::strlen("_db_query_params"));
    const auto sql_constant = bc_const_add_string(
        mod, "SELECT 1", std::strlen("SELECT 1"));
    const auto size_constant = bc_const_add_int(mod, 2);
    const auto index_zero_constant = bc_const_add_int(mod, 0);
    const auto index_one_constant = bc_const_add_int(mod, 1);
    const auto code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(native_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(sql_constant));
    bc_emit_op_u16(mod, BC_CONST, static_cast<std::uint16_t>(size_constant));
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    for (const auto values : {
             std::pair<std::uint32_t, std::uint8_t>{index_zero_constant, 10},
             std::pair<std::uint32_t, std::uint8_t>{index_one_constant, 20}}) {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u16(mod, BC_CONST, static_cast<std::uint16_t>(values.first));
        bc_emit_op_u8(mod, BC_CONST_I8, values.second);
        bc_emit_op(mod, BC_A_SET);
    }
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_RETURN);

    const auto name = bc_const_add_string(mod, "dbQueryParamsPair", 17);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 6,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* feedback = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    VjValue arguments[] = {
        vj_value_int(1),
        vj_value_string(vj_string_new("SELECT 1", std::strlen("SELECT 1"))),
        vj_value_null(),
    };
    for (unsigned hit = 0; hit < 8; ++hit) {
        vj_runtime_feedback_record_call(feedback, call_offset, 3, arguments,
                                        native_target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* pair = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_DB_QUERY_PARAMS_I64_PAIR);
    ASSERT_NE(pair, nullptr);
    ASSERT_EQ(pair->input_count, 5U);
    ASSERT_NE(pair->db_params_fallback_array_node, UINT32_MAX);
    ASSERT_EQ(vj_mid_tier_graph_node(graph, pair->inputs[1])->representation,
              VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(vj_mid_tier_graph_node(graph, pair->inputs[3])->representation,
              VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(vj_mid_tier_graph_node(graph, pair->inputs[4])->representation,
              VJ_MID_TIER_REP_INT64);

    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.aggregate_operation_count, 0U);

    bool has_virtual_pair_frame = false;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        for (const auto* frame = node->frame_state; frame; frame = frame->parent) {
            for (std::size_t slot = 0; slot < frame->local_count; ++slot) {
                const auto& value = frame->locals[slot];
                if (value.kind != VJ_MID_TIER_FRAME_VALUE_VIRTUAL_DB_PARAMS_I64_PAIR)
                    continue;
                ASSERT_NE(value.aux_node_id, UINT32_MAX);
                ASSERT_NE(value.aux_node_id_2, UINT32_MAX);
                has_virtual_pair_frame = true;
            }
            for (std::size_t slot = 0; slot < frame->stack_count; ++slot) {
                const auto& value = frame->stack[slot];
                if (value.kind != VJ_MID_TIER_FRAME_VALUE_VIRTUAL_DB_PARAMS_I64_PAIR)
                    continue;
                ASSERT_NE(value.aux_node_id, UINT32_MAX);
                ASSERT_NE(value.aux_node_id_2, UINT32_MAX);
                has_virtual_pair_frame = true;
            }
        }
    }
    ASSERT_TRUE(has_virtual_pair_frame);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_fuses_canonical_db_field_reads) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);
    const VjNativeEntry* connect = find_native_entry(vm, "_db_connect");
    const VjNativeEntry* query = find_native_entry(vm, "_db_query");
    const VjNativeEntry* next = find_native_entry(vm, "_db_next");
    ASSERT_NE(connect, nullptr);
    ASSERT_NE(query, nullptr);
    ASSERT_NE(next, nullptr);

    VjValue connect_args[] = {
        vj_value_string(vj_string_new("sqlite::memory:", 15))};
    const VjValue connection = connect->function(1, connect_args);
    ASSERT_TRUE(vj_is_int(connection));
    VjValue query_args[] = {
        connection,
        vj_value_string(vj_string_new("SELECT 7, 'alpha'", 18))};
    const VjValue result_id = query->function(2, query_args);
    ASSERT_TRUE(vj_is_int(result_id));
    VjValue next_args[] = {result_id};
    ASSERT_TRUE(vj_as_bool(next->function(1, next_args)));

    BCModule* mod = bc_module_create("mid-tier-db-field-read");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t native_name = bc_const_add_string(
        mod, "_db_get_int", std::strlen("_db_get_int"));
    const std::uint32_t first_code_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(native_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    const std::uint32_t int_call_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t first_code_size =
        static_cast<std::uint32_t>(mod->code_size) - first_code_offset;

    const std::uint32_t string_native_name = bc_const_add_string(
        mod, "_db_get_str", std::strlen("_db_get_str"));
    const std::uint32_t second_code_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(string_native_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const std::uint32_t str_call_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t second_code_size =
        static_cast<std::uint32_t>(mod->code_size) - second_code_offset;

    const std::uint32_t int_name = bc_const_add_string(
        mod, "readDbInt", std::strlen("readDbInt"));
    const std::uint32_t str_name = bc_const_add_string(
        mod, "readDbString", std::strlen("readDbString"));
    BCCallParameterConstraint int_constraint{0, VJ_TYPE_INT};
    const BCFuncDef int_function = {
        .name_idx = int_name,
        .code_offset = first_code_offset,
        .code_size = first_code_size,
        .max_stack = 3,
        .max_locals = 1,
        .param_count = 1,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
        .parameter_constraints = &int_constraint,
        .constraint_count = 1,
        .has_call_contract = true,
    };
    const BCFuncDef str_function = {
        .name_idx = str_name,
        .code_offset = second_code_offset,
        .code_size = second_code_size,
        .max_stack = 3,
        .max_locals = 1,
        .param_count = 1,
        .return_type = BC_TYPE_STRING,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &int_function), 0U);
    ASSERT_EQ(bc_func_add(mod, &str_function), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue int_native_value = vj_value_null();
    VjValue str_native_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_db_get_int", &int_native_value));
    ASSERT_TRUE(vj_vm_get_global(vm, "_db_get_str", &str_native_value));
    const auto int_target =
        vj_runtime_feedback_observe_call_target(int_native_value);
    const auto str_target =
        vj_runtime_feedback_observe_call_target(str_native_value);
    ASSERT_TRUE(int_target.valid);
    ASSERT_TRUE(str_target.valid);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* int_feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    VjRuntimeFunctionFeedback* str_feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(int_feedback, nullptr);
    ASSERT_NE(str_feedback, nullptr);
    const VjValue observed_argument = result_id;
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(int_feedback, int_call_offset, 2,
                                        &observed_argument, int_target);
        vj_runtime_feedback_record_call(str_feedback, str_call_offset, 2,
                                        &observed_argument, str_target);
    }

    VjMidTierGraph* int_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, int_feedback, &int_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(int_graph, nullptr);
    const VjMidTierNodeView* int_read = vj_mid_tier_graph_find_first_node(
        int_graph, VJ_MID_TIER_DB_GET_FIELD_TAGGED_I64);
    ASSERT_NE(int_read, nullptr);
    ASSERT_EQ(int_read->field_index, 0U);
    ASSERT_EQ(int_read->int64_value, 0);
    ASSERT_EQ(int_read->input_count, 3U);
    VjMidTierGraphProfile int_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(int_graph, &int_profile));
    ASSERT_EQ(int_profile.db_field_read_operation_count, 1U);
    vj_mid_tier_graph_destroy(int_graph);

    VjMidTierGraph* str_graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, str_feedback, &str_graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(str_graph, nullptr);
    const VjMidTierNodeView* str_read = vj_mid_tier_graph_find_first_node(
        str_graph, VJ_MID_TIER_DB_GET_FIELD);
    ASSERT_NE(str_read, nullptr);
    ASSERT_EQ(str_read->field_index, 1U);
    ASSERT_EQ(str_read->int64_value, 1);
    ASSERT_EQ(str_read->input_count, 3U);
    VjMidTierGraphProfile str_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(str_graph, &str_profile));
    ASSERT_EQ(str_profile.db_field_read_operation_count, 1U);
    vj_mid_tier_graph_destroy(str_graph);

    const char* rejection = nullptr;
    VjMidTierCode* int_code =
        vj_mid_tier_compile(mod, 0, int_feedback, &rejection);
    ASSERT_NE(int_code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue int_slots[4] = {result_id, vj_value_null(),
                            vj_value_null(), vj_value_null()};
    VjValue int_result = vj_value_null();
    VjBaselineFrame int_frame = {
        .module = mod,
        .slots = int_slots,
        .local_count = 1,
        .slot_capacity = 4,
        .stack_top = 1,
        .result = &int_result,
        .bytecode_offset = first_code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(int_code, &int_frame));
    ASSERT_TRUE(vj_is_int(int_result));
    ASSERT_EQ(vj_as_int(int_result), 7);
    vj_mid_tier_destroy(int_code);

    rejection = nullptr;
    VjMidTierCode* str_code =
        vj_mid_tier_compile(mod, 1, str_feedback, &rejection);
    ASSERT_NE(str_code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue str_slots[4] = {result_id, vj_value_null(),
                            vj_value_null(), vj_value_null()};
    VjValue str_result = vj_value_null();
    VjBaselineFrame str_frame = {
        .module = mod,
        .slots = str_slots,
        .local_count = 1,
        .slot_capacity = 4,
        .stack_top = 1,
        .result = &str_result,
        .bytecode_offset = second_code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(str_code, &str_frame));
    ASSERT_TRUE(vj_is_string(str_result));
    ASSERT_EQ(std::string(vj_as_string(str_result)->chars), "alpha");
    vj_vm_release_returned_value(vm, str_result);
    vj_mid_tier_destroy(str_code);

    vj_runtime_feedback_manager_destroy(manager);
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_typed_native_scalar_call_skips_boxing) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjNative* native = nullptr;
    {
        VMAllocationScope allocation_scope(vm);
        native = vj_native_new("typedScalarProbe", 1,
                               baseline_counting_native);
    }
    ASSERT_NE(native, nullptr);
    VjNativeFn* const boxed_function = native->function;
    native->scalar_signature = VJ_NATIVE_SCALAR_I64_TO_BOOL;
    native->scalar_function = typed_scalar_bool_probe;
    native->scalar_boxed_function = boxed_function;
    ASSERT_TRUE(vj_vm_define_global(
        vm, "typedScalarProbe", vj_value_obj(reinterpret_cast<VjObj*>(native))));

    BCModule* mod = bc_module_create("mid-tier-typed-native-scalar");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t global_name =
        bc_const_add_string(mod, "typedScalarProbe", 16);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, "typedScalarCaller", 17),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = BC_TYPE_BOOL,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    const VjValue native_value =
        vj_value_obj(reinterpret_cast<VjObj*>(native));
    const auto target =
        vj_runtime_feedback_observe_call_target(native_value);
    ASSERT_TRUE(target.valid);
    ASSERT_EQ(target.kind, VJ_RUNTIME_CALL_TARGET_NATIVE);
    const VjValue argument = vj_value_int(42);
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(feedback, call_offset, 1, &argument, target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* call =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CALL_KNOWN_TARGET);
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->argument_count, 1U);
    ASSERT_EQ(call->input_count, 2U);
    const VjMidTierNodeView* check =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CHECK_INT64);
    ASSERT_NE(check, nullptr);
    ASSERT_EQ(call->inputs[1], check->id);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.boxed_value_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);

    VjValue slots[4] = {vj_value_int(42), vj_value_null(),
                        vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 4,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    g_typed_scalar_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(g_typed_scalar_calls.load(std::memory_order_relaxed), 1);

    native->function = typed_scalar_rebound;
    frame.stack_top = 1;
    frame.bytecode_offset = code_offset;
    result = vj_value_null();
    ASSERT_FALSE(vj_mid_tier_execute(code, &frame));
    ASSERT_EQ(frame.bytecode_offset, call_offset);
    ASSERT_EQ(g_typed_scalar_calls.load(std::memory_order_relaxed), 1);

    native->function = boxed_function;
    // The preceding speculative miss materializes the exact interpreter state
    // at BC_CALL.  The manual retry below starts a fresh mid-tier entry, so
    // restore its invocation argument just as the VM's caller would.
    slots[0] = vj_value_int(42);
    frame.stack_top = 1;
    frame.bytecode_offset = code_offset;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(g_typed_scalar_calls.load(std::memory_order_relaxed), 2);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_typed_tagged3_native_call_uses_direct_entry) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjNative* native = new_native_owned_by_vm(
        vm, "typedTagged3Probe", 3, baseline_counting_native);
    ASSERT_NE(native, nullptr);
    native->scalar_signature = VJ_NATIVE_SCALAR_TAGGED3_TO_BOOL;
    native->scalar_tagged3_bool_function = typed_tagged3_bool_probe;
    native->scalar_boxed_function = native->function;
    ASSERT_TRUE(vj_vm_define_global(
        vm, "typedTagged3Probe", vj_value_obj(reinterpret_cast<VjObj*>(native))));

    BCModule* mod = bc_module_create("mid-tier-typed-tagged3-native");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t global_name =
        bc_const_add_string(mod, "typedTagged3Probe", 17);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(global_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    const std::uint32_t call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, "typedTagged3Caller", 19),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 4,
        .max_locals = 3,
        .param_count = 3,
        .return_type = BC_TYPE_BOOL,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    const VjValue native_value =
        vj_value_obj(reinterpret_cast<VjObj*>(native));
    const auto target = vj_runtime_feedback_observe_call_target(native_value);
    ASSERT_TRUE(target.valid);
    ASSERT_EQ(target.kind, VJ_RUNTIME_CALL_TARGET_NATIVE);
    const VjValue arguments[] = {
        vj_value_int(7),
        vj_value_string(vj_string_new("key", 3)),
        vj_value_int(42),
    };
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(feedback, call_offset, 3,
                                        arguments, target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* call =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CALL_KNOWN_TARGET);
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->argument_count, 3U);
    ASSERT_EQ(call->input_count, 4U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);

    VjValue slots[8] = {arguments[0], arguments[1], arguments[2],
                         vj_value_null(), vj_value_null(), vj_value_null(),
                         vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 3,
        .slot_capacity = 8,
        .stack_top = 3,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    g_typed_tagged3_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_bool(result));
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(g_typed_tagged3_calls.load(std::memory_order_relaxed), 1);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_json_static_object_i64_set_keeps_raw_value) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-json-static-object-i64");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t new_name = bc_const_add_string(
        mod, "_json_static_object_new", std::strlen("_json_static_object_new"));
    const std::uint32_t set_name = bc_const_add_string(
        mod, "_json_static_object_set", std::strlen("_json_static_object_set"));
    const std::uint32_t count_key = bc_const_add_string(mod, "count", 5);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(new_name));
    const std::uint32_t new_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(set_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(count_key));
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    const std::uint32_t set_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, "makeStaticJson", 14),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 4,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_OBJECT,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue new_value = vj_value_null();
    VjValue set_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_new", &new_value));
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_set", &set_value));
    const auto new_target = vj_runtime_feedback_observe_call_target(new_value);
    const auto set_target = vj_runtime_feedback_observe_call_target(set_value);
    ASSERT_TRUE(new_target.valid);
    ASSERT_TRUE(set_target.valid);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(feedback, new_call_offset, 0, nullptr,
                                        new_target);
        const VjValue setter_arguments[] = {
            vj_value_null(), vj_value_string(vj_string_new("count", 5)), vj_value_int(42)};
        vj_runtime_feedback_record_call(feedback, set_call_offset, 3,
                                        setter_arguments, set_target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* set = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_JSON_STATIC_OBJECT_SET_I64);
    ASSERT_NE(set, nullptr);
    ASSERT_EQ(set->input_count, 4U);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.json_static_object_i64_operation_count, 1U);
    ASSERT_EQ(profile.json_static_object_new_init_operation_count, 0U);
    ASSERT_EQ(profile.boxed_value_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[8] = {};
    for (VjValue& slot : slots) slot = vj_value_null();
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 8,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_json(result));
    VjJsonObject* const wrapper = vj_as_json(result);
    ASSERT_NE(wrapper, nullptr);
    ASSERT_TRUE(wrapper->deferred_static);
    ASSERT_EQ(wrapper->static_count, 1U);
    ASSERT_TRUE(vj_is_int(wrapper->static_values[0]));
    ASSERT_EQ(vj_as_int(wrapper->static_values[0]), 42);
    vj_vm_release_returned_value(vm, result);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_json_static_object_string_set_uses_value_slot) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-json-static-object-string");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t new_name = bc_const_add_string(
        mod, "_json_static_object_new", std::strlen("_json_static_object_new"));
    const std::uint32_t set_name = bc_const_add_string(
        mod, "_json_static_object_set_string",
        std::strlen("_json_static_object_set_string"));
    const std::uint32_t page_key = bc_const_add_string(mod, "page", 4);
    const std::uint32_t page_value = bc_const_add_string(mod, "1", 1);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(new_name));
    const std::uint32_t new_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(set_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(page_key));
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(page_value));
    const std::uint32_t set_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, "makeStaticJsonString", 21),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 4,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_OBJECT,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue new_value = vj_value_null();
    VjValue set_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_new", &new_value));
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_set_string", &set_value));
    const auto new_target = vj_runtime_feedback_observe_call_target(new_value);
    const auto set_target = vj_runtime_feedback_observe_call_target(set_value);
    ASSERT_TRUE(new_target.valid);
    ASSERT_TRUE(set_target.valid);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    const VjValue setter_arguments[] = {
        vj_value_null(), vj_value_string(vj_string_new("page", 4)),
        vj_value_string(vj_string_new("1", 1))};
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(feedback, new_call_offset, 0, nullptr,
                                        new_target);
        vj_runtime_feedback_record_call(feedback, set_call_offset, 3,
                                        setter_arguments, set_target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* set = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_JSON_STATIC_OBJECT_SET_STRING);
    ASSERT_NE(set, nullptr);
    ASSERT_EQ(set->input_count, 4U);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.json_static_object_string_operation_count, 1U);
    ASSERT_EQ(profile.json_static_object_new_init_operation_count, 0U);
    ASSERT_EQ(profile.generic_call_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[8] = {};
    for (VjValue& slot : slots) slot = vj_value_null();
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 8,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_json(result));
    VjJsonObject* const wrapper = vj_as_json(result);
    ASSERT_NE(wrapper, nullptr);
    ASSERT_TRUE(wrapper->deferred_static);
    ASSERT_EQ(wrapper->static_count, 1U);
    ASSERT_TRUE(vj_is_string(wrapper->static_values[0]));
    ASSERT_EQ(std::strcmp(vj_as_string(wrapper->static_values[0])->chars, "1"), 0);
    vj_vm_release_returned_value(vm, result);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_keeps_integer_array_push_unboxed) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-array-push-i64");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const std::uint32_t new_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    const std::uint32_t push_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_A_PUSH);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "pushInteger";
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, function_label,
                                        std::strlen(function_label)),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_OBJECT,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* feedback = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    auto* snapshot = vj_runtime_feedback_clone(feedback);
    ASSERT_NE(snapshot, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* array = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_ARRAY_NEW);
    ASSERT_NE(array, nullptr);
    ASSERT_EQ(array->bytecode_offset, new_offset);
    ASSERT_EQ(array->input_count, 1U);
    const auto* size = vj_mid_tier_graph_node(graph, array->inputs[0]);
    ASSERT_NE(size, nullptr);
    ASSERT_EQ(size->representation, VJ_MID_TIER_REP_INT64);
    const auto* push = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_ARRAY_PUSH);
    ASSERT_NE(push, nullptr);
    ASSERT_EQ(push->bytecode_offset, push_offset);
    ASSERT_EQ(push->input_count, 2U);
    const auto* value = vj_mid_tier_graph_node(graph, push->inputs[1]);
    ASSERT_NE(value, nullptr);
    ASSERT_EQ(value->representation, VJ_MID_TIER_REP_INT64);
    for (std::size_t index = 0;
         index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        if (node && node->opcode == VJ_MID_TIER_BOX_INT64)
            ASSERT_TRUE(node->bytecode_offset != push_offset &&
                        node->bytecode_offset != new_offset);
    }
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_fuses_static_json_object_initialization) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-json-static-object-init");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t new_name = bc_const_add_string(
        mod, "_json_static_object_new", std::strlen("_json_static_object_new"));
    const std::uint32_t set_name = bc_const_add_string(
        mod, "_json_static_object_set", std::strlen("_json_static_object_set"));
    const std::uint32_t first_key = bc_const_add_string(mod, "first", 5);
    const std::uint32_t second_key = bc_const_add_string(mod, "second", 6);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(new_name));
    const std::uint32_t new_call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(set_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(first_key));
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const std::uint32_t first_set_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(set_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(second_key));
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    const std::uint32_t second_set_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 3);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "makeStaticJsonPair";
    const BCFuncDef function = {
        .name_idx = bc_const_add_string(mod, function_label,
                                        std::strlen(function_label)),
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 4,
        .max_locals = 1,
        .param_count = 0,
        .return_type = BC_TYPE_OBJECT,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue new_value = vj_value_null();
    VjValue set_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_new", &new_value));
    ASSERT_TRUE(vj_vm_get_global(vm, "_json_static_object_set", &set_value));
    const auto new_target = vj_runtime_feedback_observe_call_target(new_value);
    const auto set_target = vj_runtime_feedback_observe_call_target(set_value);
    ASSERT_TRUE(new_target.valid);
    ASSERT_TRUE(set_target.valid);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* feedback =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(feedback, nullptr);
    const VjValue first_arguments[] = {
        vj_value_null(), vj_value_string(vj_string_new("first", 5)),
        vj_value_int(1)};
    const VjValue second_arguments[] = {
        vj_value_null(), vj_value_string(vj_string_new("second", 6)),
        vj_value_int(2)};
    for (unsigned sample = 0; sample < 16; ++sample) {
        vj_runtime_feedback_record_call(feedback, new_call_offset, 0, nullptr,
                                        new_target);
        vj_runtime_feedback_record_call(feedback, first_set_offset, 3,
                                        first_arguments, set_target);
        vj_runtime_feedback_record_call(feedback, second_set_offset, 3,
                                        second_arguments, set_target);
    }

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, feedback, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierNodeView* fused = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_JSON_STATIC_OBJECT_NEW_INIT_FIELDS);
    ASSERT_NE(fused, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_JSON_STATIC_OBJECT_SET_STRING), nullptr);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &profile));
    ASSERT_EQ(profile.json_static_object_new_init_operation_count, 1U);
    ASSERT_EQ(profile.json_static_object_string_operation_count, 0U);
    ASSERT_EQ(profile.generic_call_count, 0U);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, feedback, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjValue slots[8] = {};
    for (VjValue& slot : slots) slot = vj_value_null();
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 8,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = vm,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_json(result));
    VjJsonObject* const wrapper = vj_as_json(result);
    ASSERT_NE(wrapper, nullptr);
    ASSERT_TRUE(wrapper->deferred_static);
    ASSERT_EQ(wrapper->static_count, 2U);
    ASSERT_NE(wrapper->static_keys[0], nullptr);
    ASSERT_NE(wrapper->static_keys[1], nullptr);
    ASSERT_EQ(std::strcmp(wrapper->static_keys[0]->chars, "first"), 0);
    ASSERT_EQ(std::strcmp(wrapper->static_keys[1]->chars, "second"), 0);
    ASSERT_TRUE(vj_is_int(wrapper->static_values[0]));
    ASSERT_TRUE(vj_is_int(wrapper->static_values[1]));
    ASSERT_EQ(vj_as_int(wrapper->static_values[0]), 1);
    ASSERT_EQ(vj_as_int(wrapper->static_values[1]), 2);
    vj_vm_release_returned_value(vm, result);

    vj_mid_tier_destroy(code);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_mid_tier_allocates_sized_array_with_gc_visible_frame) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-array-new");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 3);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "newArrayMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    const std::size_t collections_before = vm->gc_collections;
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(result));
        VjArray* const array = vj_as_array(result);
        ASSERT_NE(array, nullptr);
        ASSERT_EQ(array->count, 3U);
        ASSERT_NE(array->elements, nullptr);
        vj_vm_release_returned_value(vm, result);
    }
    ASSERT_TRUE(vm->gc_collections > collections_before);

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_allocation = [&] {
        VjVM* previous = vj_vm_current();
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_vm_current(), previous);
        ASSERT_TRUE(vj_is_array(result));
        VjArray* array = vj_as_array(result);
        ASSERT_EQ(array->count, 3U);
        ASSERT_NE(array->elements, nullptr);
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&array->obj, vm));
        return result;
    };
    await_mid_tier_execution(materialized, [&] {
        vj_vm_release_returned_value(vm, checked_allocation());
    });
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    const auto executions = materialized->mid_tier_execution_count;
    const auto collections = vm->gc_collections;
    vm->gc_next_threshold = 0;
    VjValue rooted = checked_allocation();
    VjObj* allocated = &vj_as_array(rooted)->obj;
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(allocated, VJ_OBJ_ARRAY));
    vj_vm_release_returned_value(vm, rooted);
    rooted = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(allocated, VJ_OBJ_ARRAY));

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_reads_array_with_interpreter_index_semantics) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-array-get");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "arrayGetMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjArray* array = nullptr;
    {
        VMAllocationScope scope(vm);
        array = vj_array_new(3);
    }
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&array->obj, vm));
    array->count = 3;
    array->elements[0] = vj_value_int(10);
    array->elements[1] = vj_value_int(20);
    array->elements[2] = vj_value_int(30);
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue arguments[2] = {vj_value_array(array), vj_value_int(-1)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 30);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_read = [&](std::int64_t index, std::int64_t expected) {
        VjValue arguments[] = {vj_value_array(array), vj_value_int(index)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), expected);
    };
    await_mid_tier_execution(materialized, [&] { checked_read(-1, 30); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_read(-3, 10);
    checked_read(0, 10);
    checked_read(1, 20);
    checked_read(2, 30);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 4U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    VjValue invalid_arguments[] = {vj_value_array(array), vj_value_int(3)};
    VjValue invalid_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, invalid_arguments, 2, &invalid_result),
              VJ_RESULT_INDEX_ERROR);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_reads_array_length_without_interpreter_bridge) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-array-length");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_A_LEN);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "arrayLengthMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(4);
    ASSERT_NE(array, nullptr);
    array->count = 4;
    VjValue arguments[] = {vj_value_array(array)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 4);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_read = [&] {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 4);
    };
    await_mid_tier_execution(materialized, checked_read);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    VjMidTierGraphProfile profile{};
    ASSERT_TRUE(vj_mid_tier_code_profile(materialized->mid_tier_code, &profile));
    ASSERT_EQ(profile.array_length_operation_count, 1U);
    const auto executions = materialized->mid_tier_execution_count;
    checked_read();
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);

    VjString* const text = vj_string_new("vj", 2);
    ASSERT_NE(text, nullptr);
    VjValue invalid_arguments[] = {vj_value_string(text)};
    VjValue ignored = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, invalid_arguments, 1, &ignored),
              VJ_RESULT_TYPE_ERROR);
    // A helper that reports a terminal runtime error sets call_error and does
    // not enter the guard-deoptimization/retry path.  The error is still
    // raised by the optimized array-length helper; only recoverable guard
    // failures increment the mid-tier deopt counter.
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_clear_error(vm);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_reads_array_length_without_interpreter_bridge) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-array-length");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_A_LEN);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "arrayLengthBaseline";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = BC_TYPE_I64,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(5);
    ASSERT_NE(array, nullptr);
    array->count = 5;
    VjValue arguments[] = {vj_value_array(array)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 5);
    }

    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    ASSERT_NE(materialized->baseline_code, nullptr);
    ASSERT_EQ(materialized->baseline_deopt_count, 0U);
    VjString* const text = vj_string_new("vj", 2);
    ASSERT_NE(text, nullptr);
    VjValue invalid_arguments[] = {vj_value_string(text)};
    VjValue ignored = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, invalid_arguments, 1, &ignored),
              VJ_RESULT_TYPE_ERROR);
    // The baseline helper reports this as a terminal runtime error, so it
    // does not enter the recoverable guard-deoptimization path.
    ASSERT_EQ(materialized->baseline_deopt_count, 0U);
    vj_vm_clear_error(vm);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_writes_array_with_interpreter_index_semantics) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-array-set");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_A_SET);
    bc_emit_op(mod, BC_RETURN_VOID);
    const char* const function_label = "arraySetMidTier";
    const std::uint32_t name = bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 3, .max_locals = 3, .param_count = 3, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjArray* array = nullptr;
    {
        VMAllocationScope scope(vm);
        array = vj_array_new(2);
    }
    ASSERT_NE(array, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&array->obj, vm));
    array->count = 2;
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue arguments[3] = {vj_value_array(array), vj_value_int(-1), vj_value_int(invocation)};
        VjValue result = vj_value_bool(true);
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 3, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_null(result));
        ASSERT_TRUE(vj_is_int(array->elements[1]));
        ASSERT_EQ(vj_as_int(array->elements[1]), invocation);
    }
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_write = [&](std::int64_t index, VjValue value, std::size_t slot) {
        VjValue arguments[] = {vj_value_array(array), vj_value_int(index), value};
        VjValue result = vj_value_bool(true);
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 3, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_null(result));
        ASSERT_EQ(array->elements[slot].bits, value.bits);
    };
    await_mid_tier_execution(materialized, [&] { checked_write(-1, vj_value_int(41), 1); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_write(-2, vj_value_int(73), 0);
    checked_write(1, vj_value_null(), 1);
    checked_write(0, vj_value_bool(true), 0);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 3U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    VjValue invalid_arguments[] = {
        vj_value_array(array), vj_value_int(-3), vj_value_int(99)};
    VjValue invalid_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, function_label, invalid_arguments, 3, &invalid_result),
              VJ_RESULT_INDEX_ERROR);
    ASSERT_TRUE(vj_is_bool(array->elements[0]));
    ASSERT_TRUE(vj_as_bool(array->elements[0]));
    ASSERT_TRUE(vj_is_null(array->elements[1]));
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

static unsigned lowercase_rebound_calls = 0;
static unsigned lowercase_rebound_fail_at = 0;
static VjValue lowercase_rebound_arguments[2];
static VjValue lowercase_rebound_identity(int count, VjValue* values) {
    if (lowercase_rebound_calls < 2 && count == 1)
        lowercase_rebound_arguments[lowercase_rebound_calls] = values[0];
    ++lowercase_rebound_calls;
    if (lowercase_rebound_fail_at == lowercase_rebound_calls) {
        vj_vm_runtime_error(vj_vm_current(), VJ_RESULT_TYPE_ERROR,
                            "lowercase replacement failed at call %u", lowercase_rebound_calls);
        return vj_value_null();
    }
    return count ? values[0] : vj_value_null();
}

static void check_lowercase_fusion_rebinding(bool forwarding, unsigned fail_at = 0) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    BCModule* mod = bc_module_create("lowercaseFusion");
    const auto native_name = bc_const_add_string(mod, "_string_to_lower", 16);
    const auto wrapper_name = bc_const_add_string(mod, "forwardLower", 12);
    const auto binding_name = forwarding ? wrapper_name : native_name;
    for (auto load : {BC_LOAD_LOCAL_0, BC_LOAD_LOCAL_1}) {
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(binding_name));
        bc_emit_op(mod, load);
        bc_emit_op_u8(mod, BC_CALL, 1);
    }
    bc_emit_op(mod, BC_CMP_EQ);
    bc_emit_op(mod, BC_RETURN);
    const char* label = "lowercaseFusion";
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, label, std::strlen(label));
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 3;
    definition.max_locals = 2;
    definition.param_count = 2;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    if (forwarding) {
        BCFuncDef wrapper{};
        wrapper.name_idx = wrapper_name;
        wrapper.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(native_name));
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CALL, 1);
        bc_emit_op(mod, BC_RETURN);
        wrapper.code_size = static_cast<uint32_t>(mod->code_size) - wrapper.code_offset;
        wrapper.max_stack = 2;
        wrapper.max_locals = 1;
        wrapper.param_count = 1;
        wrapper.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &wrapper), 1U);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    {
        VMAllocationScope scope(vm);
        VjValue args[] = {vj_value_string(vj_string_new("Ab", 2)),
                          vj_value_string(vj_string_new("aB", 2))};
        ASSERT_TRUE(vj_stack_push(&vm->stack, args[0]));
        ASSERT_TRUE(vj_stack_push(&vm->stack, args[1]));
        auto invoke = [&](bool expected) {
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, label, args, 2, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_bool(result));
            ASSERT_EQ(vj_as_bool(result), expected);
        };
        for (unsigned i = 0; i < 32; ++i) invoke(true);
        auto* function = vm->constant_caches[0].functions[0]->function;
        await_mid_tier_execution(function, [&] { invoke(true); });
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        auto* previous = vj_value_allocation_meter_enter(&meter);
        invoke(true);
        vj_value_allocation_meter_leave(previous);
        ASSERT_EQ(meter.allocation_count, 0U);
        VjValue target = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(vm, "_string_to_lower", &target));
        auto* native = reinterpret_cast<VjNative*>(vj_as_obj(target));
        auto* original = native->function;
        native->function = lowercase_rebound_identity;
        lowercase_rebound_calls = 0;
        lowercase_rebound_fail_at = fail_at;
        const auto deopts = function->mid_tier_deopt_count;
        ASSERT_TRUE(function->mid_tier_execution_count > 0);
        if (fail_at) {
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, label, args, 2, &result), VJ_RESULT_TYPE_ERROR);
            ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_TYPE_ERROR);
            ASSERT_NE(std::strstr(vj_vm_get_error_message(vm),
                fail_at == 1 ? "lowercase replacement failed at call 1"
                             : "lowercase replacement failed at call 2"), nullptr);
            ASSERT_EQ(lowercase_rebound_calls, fail_at);
            for (unsigned i = 0; i < fail_at; ++i)
                ASSERT_EQ(lowercase_rebound_arguments[i].bits, args[i].bits);
            vj_vm_clear_error(vm);
        } else {
            invoke(false);
            ASSERT_EQ(lowercase_rebound_calls, 2U);
        }
        ASSERT_EQ(function->mid_tier_deopt_count, deopts + 1);
        native->function = original;
        lowercase_rebound_fail_at = 0;
        invoke(true);
        vj_stack_pop(&vm->stack);
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_lowercase_fusion_deopts_before_rebound_calls) {
    check_lowercase_fusion_rebinding(false);
}

static unsigned key_count_rebound_calls = 0;
static void check_key_count_region(bool escaping, bool rebind_keys = false, bool forwarding = false,
                                   bool late_length = false) {
    setenv("VJ_VM_BASELINE_TIER", "1", 1);
    setenv("VJ_VM_MID_TIER", "1", 1);
    auto* vm = vj_vm_create();
    auto* mod = bc_module_create("keyCountRegion");
    auto length_name = bc_const_add_string(mod, "_array_len", 10);
    auto keys_name = bc_const_add_string(mod, "_json_object_keys_value", 23);
    auto length_wrapper = bc_const_add_string(mod, "forwardLength", 13);
    auto keys_wrapper = bc_const_add_string(mod, "forwardKeys", 11);
    if (!late_length)
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(forwarding ? length_wrapper : length_name));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(forwarding ? keys_wrapper : keys_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    if (escaping || late_length) {
        bc_emit_op(mod, BC_STORE_LOCAL_1);
        if (late_length)
            bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(forwarding ? length_wrapper : length_name));
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
    }
    bc_emit_op_u8(mod, BC_CALL, 1);
    if (escaping) {
        bc_emit_op(mod, BC_POP);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
    }
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef def{};
    def.name_idx = bc_const_add_string(mod, "countKeys", 9);
    def.code_size = static_cast<uint32_t>(mod->code_size);
    def.max_stack = 4;
    def.max_locals = 2;
    def.param_count = 1;
    def.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &def), 0U);
    if (forwarding) {
        for (const auto pair : {std::pair{length_wrapper, length_name}, std::pair{keys_wrapper, keys_name}}) {
            BCFuncDef wrapper{};
            wrapper.name_idx = pair.first;
            wrapper.code_offset = static_cast<uint32_t>(mod->code_size);
            bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(pair.second));
            bc_emit_op(mod, BC_LOAD_LOCAL_0);
            bc_emit_op_u8(mod, BC_CALL, 1);
            bc_emit_op(mod, BC_RETURN);
            wrapper.code_size = static_cast<uint32_t>(mod->code_size) - wrapper.code_offset;
            wrapper.max_stack = 2;
            wrapper.max_locals = 1;
            wrapper.param_count = 1;
            wrapper.flags = BC_FUNC_FLAG_EXPORTED;
            ASSERT_NE(bc_func_add(mod, &wrapper), UINT32_MAX);
        }
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    {
        VMAllocationScope scope(vm);
        auto parsed = vj_json_parse("{\"alpha\":1,\"beta\":2}");
        VjValue source = vj_value_obj(reinterpret_cast<VjObj*>(vj_json_wrap_value(parsed.value)));
        ASSERT_TRUE(vj_stack_push(&vm->stack, source));
        auto invoke = [&] {
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "countKeys", &source, 1, &result), VJ_RESULT_OK);
            if (escaping) {
                ASSERT_TRUE(vj_is_array(result));
                ASSERT_EQ(vj_as_array(result)->count, 2U);
                ASSERT_EQ(std::strcmp(vj_as_string(vj_as_array(result)->elements[0])->chars, "alpha"), 0);
            } else {
                ASSERT_TRUE(vj_is_int(result));
                ASSERT_EQ(vj_as_int(result), 2);
            }
        };
        for (unsigned i = 0; i < 32; ++i) invoke();
        auto* function = vm->constant_caches[0].functions[0]->function;
        await_mid_tier_execution(function, invoke);
        VjValueAllocationMeter meter;
        vj_value_allocation_meter_init(&meter);
        auto* previous = vj_value_allocation_meter_enter(&meter);
        invoke();
        vj_value_allocation_meter_leave(previous);
        if (escaping) ASSERT_TRUE(meter.allocation_count > 0);
        else ASSERT_EQ(meter.allocation_count, 0U);
        if (!escaping) {
            VjValue binding = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm,
                rebind_keys ? "_json_object_keys_value" : "_array_len", &binding));
            auto* target = reinterpret_cast<VjNative*>(vj_as_obj(binding));
            auto* original = target->function;
            key_count_rebound_calls = 0;
            if (rebind_keys) {
                target->function = [](int count, VjValue* args) -> VjValue {
                    ++key_count_rebound_calls;
                    ASSERT_EQ(count, 1);
                    ASSERT_TRUE(vj_is_json(args[0]));
                    return vj_value_array(vj_array_new(0));
                };
            } else {
                target->function = [](int count, VjValue* args) -> VjValue {
                    ++key_count_rebound_calls;
                    ASSERT_EQ(count, 1);
                    ASSERT_TRUE(vj_is_array(args[0]));
                    ASSERT_EQ(vj_as_array(args[0])->count, 2U);
                    return vj_value_int(77);
                };
            }
            const auto deopts = function->mid_tier_deopt_count;
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "countKeys", &source, 1, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), rebind_keys ? 0 : 77);
            ASSERT_EQ(key_count_rebound_calls, 1U);
            ASSERT_EQ(function->mid_tier_deopt_count, deopts + 1);
            target->function = original;
            invoke();
            if (forwarding) {
                for (unsigned index : {1U, 2U}) {
                    auto& contract = mod->func_table.functions[index];
                    BCCallParameterConstraint scalar{0, VJ_TYPE_INT};
                    contract.parameter_constraints = &scalar;
                    contract.constraint_count = 1;
                    contract.has_call_contract = true;
                    const auto before = function->mid_tier_deopt_count;
                    ASSERT_EQ(vj_vm_call(vm, "countKeys", &source, 1, &result), VJ_RESULT_UNCAUGHT_EXCEPTION);
                    ASSERT_EQ(function->mid_tier_deopt_count, before + 1);
                    contract.parameter_constraints = nullptr;
                    contract.constraint_count = 0;
                    contract.has_call_contract = false;
                    vj_vm_clear_error(vm);
                    invoke();
                }
            }
            if (late_length) {
                VjValue keys_binding = vj_value_null();
                VjValue length_binding = vj_value_null();
                const char* length_label = forwarding ? "forwardLength" : "_array_len";
                ASSERT_TRUE(vj_vm_get_global(vm, "_json_object_keys_value", &keys_binding));
                ASSERT_TRUE(vj_vm_get_global(vm, length_label, &length_binding));
                auto* keys_target = reinterpret_cast<VjNative*>(vj_as_obj(keys_binding));
                auto* keys_original = keys_target->function;
                keys_target->function = [](int count, VjValue*) -> VjValue {
                    ASSERT_EQ(count, 1);
                    ++key_count_rebound_calls;
                    return vj_value_array(vj_array_new(0));
                };
                ASSERT_TRUE(vj_vm_set_global(vm, length_label, vj_value_int(7)));
                key_count_rebound_calls = 0;
                const auto before = function->mid_tier_deopt_count;
                ASSERT_NE(vj_vm_call(vm, "countKeys", &source, 1, &result), VJ_RESULT_OK);
                ASSERT_EQ(key_count_rebound_calls, 1U);
                ASSERT_EQ(function->mid_tier_deopt_count, before + 1);
                keys_target->function = keys_original;
                ASSERT_TRUE(vj_vm_set_global(vm, length_label, length_binding));
                vj_vm_clear_error(vm);
                invoke();
            }
        }
        vj_stack_pop(&vm->stack);
    }
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_elides_unescaped_key_count_array) {
    check_key_count_region(false);
}

TEST(vm_mid_tier_preserves_escaped_key_count_array) {
    check_key_count_region(true);
}

TEST(vm_mid_tier_key_count_recovers_before_rebound_producer) {
    check_key_count_region(false, true);
}

TEST(vm_mid_tier_key_count_fuses_forwarders_and_recovers_rebinding) {
    check_key_count_region(false, false, true);
    check_key_count_region(false, true, true);
    check_key_count_region(true, false, true);
}

TEST(vm_mid_tier_key_count_preserves_source_binding_order) {
    check_key_count_region(false, false, true, true);
    check_key_count_region(false, true, true, true);
    check_key_count_region(true, false, true, true);
}

TEST(vm_mid_tier_lowercase_fusion_precedes_local_wrapper_inlining) {
    check_lowercase_fusion_rebinding(true);
}

TEST(vm_mid_tier_lowercase_fusion_preserves_rebound_error_order) {
    for (bool forwarding : {false, true}) {
        check_lowercase_fusion_rebinding(forwarding, 1);
        check_lowercase_fusion_rebinding(forwarding, 2);
    }
}

TEST(vm_mid_tier_executes_generic_string_equality) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-generic-string-equality");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_CMP_EQ);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "stringEqualsMidTier";
    const std::uint32_t name = bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2, .max_locals = 2, .param_count = 2, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto checked_call = [&](const char* left, const char* right, bool expected) {
        VjString* first = nullptr;
        VjString* second = nullptr;
        {
            VMAllocationScope const allocation_scope(vm);
            first = vj_string_new(left, std::strlen(left));
            second = vj_string_new(right, std::strlen(right));
        }
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        ASSERT_NE(first, second);
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&first->obj, vm));
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&second->obj, vm));
        VjValue arguments[] = {vj_value_string(first), vj_value_string(second)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), expected);
    };
    for (int invocation = 0; invocation < 32; ++invocation) {
        checked_call("same", "same", true);
    }
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    await_mid_tier_execution(materialized, [&] { checked_call("same", "same", true); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_call("same", "same", true);
    checked_call("same", "sand", false);
    checked_call("same", "same!", false);
    checked_call("", "", true);
    checked_call("", "a", false);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 5U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_generic_string_ordering) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-generic-string-ordering");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "stringOrdersMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2, .max_locals = 2, .param_count = 2, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto checked_call = [&](const char* left, const char* right, bool expected) {
        VjString* first = nullptr;
        VjString* second = nullptr;
        {
            VMAllocationScope const allocation_scope(vm);
            first = vj_string_new(left, std::strlen(left));
            second = vj_string_new(right, std::strlen(right));
        }
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        ASSERT_NE(first, second);
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&first->obj, vm));
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&second->obj, vm));
        VjValue arguments[] = {vj_value_string(first), vj_value_string(second)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), expected);
    };
    for (int invocation = 0; invocation < 32; ++invocation) {
        checked_call("apple", "zebra", true);
    }
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    await_mid_tier_execution(materialized, [&] { checked_call("apple", "zebra", true); });
    const auto executions = materialized->mid_tier_execution_count;
    checked_call("apple", "zebra", true);
    checked_call("zebra", "apple", false);
    checked_call("apple", "apple", false);
    checked_call("app", "apple", true);
    checked_call("apple", "app", false);
    checked_call("", "a", true);
    checked_call("a", "", false);
    checked_call("", "", false);
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 8U);
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_executes_tagged_string_add) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-tagged-string-add");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t first = bc_const_add_string(mod, "node", 4);
    const std::uint32_t second = bc_const_add_string(mod, "like", 4);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(first));
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(second));
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "stringAddsMidTier";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2, .max_locals = 0, .param_count = 0, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "nodelike"), 0);
        vj_vm_release_returned_value(vm, result);
    }
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&] {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "nodelike"), 0);
        ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&vj_as_string(result)->obj, vm));
        return result;
    };
    await_mid_tier_execution(materialized, [&] {
        vj_vm_release_returned_value(vm, checked_call());
    });
    const auto executions = materialized->mid_tier_execution_count;
    const auto collections = vm->gc_collections;
    vm->gc_next_threshold = 0;
    VjValue result = checked_call();
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    VjObj* const returned = &vj_as_string(result)->obj;
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(returned, VJ_OBJ_STRING));
    vj_vm_release_returned_value(vm, result);
    result = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(returned, VJ_OBJ_STRING));
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_mid_tier_preserves_live_local_across_tagged_add_gc) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-live-local-string-add");
    ASSERT_NE(mod, nullptr);
    const std::uint32_t first = bc_const_add_string(mod, "native", 6);
    const std::uint32_t second = bc_const_add_string(mod, "root", 4);
    const std::uint32_t code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(first));
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<std::uint16_t>(second));
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const char* const function_label = "keepLiveLocalAcrossAdd";
    const std::uint32_t name =
        bc_const_add_string(mod, function_label, std::strlen(function_label));
    const BCFuncDef function = {.name_idx = name, .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2, .max_locals = 1, .param_count = 1, .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0};
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjObject* holder = nullptr;
    {
        VMAllocationScope const allocation_scope(vm);
        holder = vj_object_new(987, 0);
    }
    ASSERT_NE(holder, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&holder->obj, vm));
    VjValue arguments[] = {vj_value_object(holder)};
    const std::size_t collections_before = vm->gc_collections;
    for (int invocation = 0; invocation < 32; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_EQ(vj_as_object(result), holder);
        vj_vm_release_returned_value(vm, result);
    }
    ASSERT_TRUE(vm->gc_collections > collections_before);
    VjFunction* const materialized = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);
    auto checked_call = [&] {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, arguments, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_EQ(vj_as_object(result), holder);
        ASSERT_TRUE(vj_gc_is_registered_object(&holder->obj, VJ_OBJ_OBJECT));
        return result;
    };
    await_mid_tier_execution(materialized, [&] {
        vj_vm_release_returned_value(vm, checked_call());
    });
    const auto executions = materialized->mid_tier_execution_count;
    const auto collections = vm->gc_collections;
    vm->gc_next_threshold = 0;
    VjValue result = checked_call();
    ASSERT_EQ(materialized->mid_tier_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    VjObj* const retained = &holder->obj;
    arguments[0] = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(retained, VJ_OBJ_OBJECT));
    vj_vm_release_returned_value(vm, result);
    result = vj_value_null();
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(retained, VJ_OBJ_OBJECT));
    ASSERT_NE(materialized->mid_tier_code, nullptr);
    ASSERT_TRUE(materialized->mid_tier_execution_count > 0U);
    ASSERT_EQ(materialized->mid_tier_deopt_count, 0U);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_collects_dynamic_call_targets_in_shared_runtime_feedback) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);
    BCModule* mod = bc_module_create("shared-call-target-feedback");
    ASSERT_NE(mod, nullptr);

    const uint32_t first_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t first_name = bc_const_add_string(mod, "feedbackAddOne", 14);
    const BCFuncDef first = {
        .name_idx = first_name,
        .code_offset = first_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - first_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &first), 0U);

    const uint32_t second_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t second_name = bc_const_add_string(mod, "feedbackAddTwo", 14);
    const BCFuncDef second = {
        .name_idx = second_name,
        .code_offset = second_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - second_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &second), 1U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    const uint32_t call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name =
        bc_const_add_string(mod, "callFeedbackSelected", 20);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 2U);

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const first_closure = vm->constant_caches[0].functions[0];
    VjClosure* const second_closure = vm->constant_caches[0].functions[1];
    VjClosure* const profiled_closure = vj_closure_new(first_closure->function);
    ASSERT_NE(profiled_closure, nullptr);
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[2]->function;

    for (int value = 0; value < 31; ++value) {
        VjValue arguments[] = {
            vj_value_closure(profiled_closure),
            vj_value_int(value),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callFeedbackSelected", arguments, 2,
                             &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    ASSERT_NE(caller_function->runtime_profile, nullptr);
    VjRuntimeOperationFeedback const* call =
        vj_runtime_feedback_get_operation(caller_function->runtime_profile,
                                          call_offset);
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->argument_count, 1U);
    ASSERT_EQ(call->call_targets.state, VJ_RUNTIME_FEEDBACK_MONOMORPHIC);
    ASSERT_EQ(call->call_targets.target_count, 1U);
    ASSERT_EQ(call->call_targets.targets[0].kind,
              VJ_RUNTIME_CALL_TARGET_CLOSURE);
    ASSERT_EQ(call->call_targets.targets[0].identity, profiled_closure);
    ASSERT_EQ(call->call_targets.targets[0].function,
              profiled_closure->function);
    ASSERT_EQ(call->call_targets.observation_count, 24U);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 2, caller_function->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* target_check =
        vj_mid_tier_graph_find_first_node(graph,
                                          VJ_MID_TIER_CHECK_CALL_TARGET);
    VjMidTierNodeView const* inlined_add =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_INT64_ADD);
    ASSERT_NE(target_check, nullptr);
    ASSERT_NE(inlined_add, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(graph,
                                                VJ_MID_TIER_CALL_GENERIC),
              nullptr);
    ASSERT_EQ(target_check->deopt_kind, VJ_MID_TIER_DEOPT_EAGER);
    ASSERT_EQ(target_check->call_target_kind,
              VJ_RUNTIME_CALL_TARGET_CLOSURE);
    ASSERT_EQ(target_check->call_target_identity, profiled_closure);
    ASSERT_EQ(target_check->call_target_function,
              profiled_closure->function);
    ASSERT_EQ(target_check->call_target_module, mod);
    ASSERT_EQ(target_check->call_target_function_index, 0U);
    ASSERT_NE(target_check->frame_state, nullptr);
    ASSERT_EQ(target_check->frame_state->bytecode_offset, call_offset);
    ASSERT_EQ(target_check->frame_state->resume_bytecode_offset, call_offset);
    ASSERT_EQ(target_check->frame_state->result_count, 0U);
    ASSERT_EQ(target_check->frame_state->stack_count, 2U);
    vj_mid_tier_graph_destroy(graph);
    graph = nullptr;

    VjValue arguments[] = {
        vj_value_closure(second_closure),
        vj_value_int(31),
    };
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callFeedbackSelected", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 33);
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_EQ(call->call_targets.state, VJ_RUNTIME_FEEDBACK_POLYMORPHIC);
    ASSERT_EQ(call->call_targets.target_count, 2U);
    ASSERT_EQ(call->call_targets.observation_count, 25U);

    ASSERT_EQ(vj_mid_tier_build_graph(mod, 2, caller_function->runtime_profile,
                                      &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_CALL_TARGET),
              nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_KNOWN_TARGET),
              nullptr);
    VjMidTierNodeView const* generic_call =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_CALL_GENERIC);
    ASSERT_NE(generic_call, nullptr);
    ASSERT_EQ(generic_call->argument_count, 1U);
    ASSERT_EQ(generic_call->input_count, 2U);
    ASSERT_EQ(generic_call->deopt_kind, VJ_MID_TIER_DEOPT_LAZY);
    ASSERT_NE(generic_call->frame_state, nullptr);
    ASSERT_EQ(generic_call->frame_state->resume_bytecode_offset,
              call_offset + 2);
    ASSERT_EQ(generic_call->frame_state->result_stack_index, 0U);
    ASSERT_EQ(generic_call->frame_state->result_count, 1U);
    vj_mid_tier_graph_destroy(graph);
    graph = nullptr;

    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(profiled_closure), VJ_OBJ_CLOSURE));
    ASSERT_EQ(call->call_targets.targets[0].identity, profiled_closure);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(mid_tier_builds_diamond_cfg_and_stack_phi) {
    BCModule* mod = bc_module_create("mid-tier-diamond-phi");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t false_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 10);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t merge_patch = static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t false_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 20);
    const uint32_t merge_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);

    const int32_t false_relative = static_cast<int32_t>(false_offset) -
                                   static_cast<int32_t>(false_patch + 2);
    const int32_t merge_relative = static_cast<int32_t>(merge_offset) -
                                   static_cast<int32_t>(merge_patch + 2);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    ASSERT_TRUE(merge_relative >= INT16_MIN && merge_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(false_relative)));
    bc_patch_u16(mod, merge_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(merge_relative)));

    const uint32_t name = bc_const_add_string(mod, "chooseValue", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_block_count(graph), 4U);

    VjMidTierBlockView const* entry = vj_mid_tier_graph_block(graph, 0);
    VjMidTierBlockView const* true_block = vj_mid_tier_graph_block(graph, 1);
    VjMidTierBlockView const* false_block = vj_mid_tier_graph_block(graph, 2);
    VjMidTierBlockView const* merge =
        vj_mid_tier_graph_find_block(graph, merge_offset);
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(true_block, nullptr);
    ASSERT_NE(false_block, nullptr);
    ASSERT_NE(merge, nullptr);
    ASSERT_EQ(entry->successor_count, 2U);
    ASSERT_EQ(true_block->successor_count, 1U);
    ASSERT_EQ(false_block->successor_count, 1U);
    ASSERT_EQ(true_block->successors[0], merge->id);
    ASSERT_EQ(false_block->successors[0], merge->id);
    ASSERT_EQ(merge->predecessor_count, 2U);

    VjMidTierNodeView const* branch = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_BRANCH);
    VjMidTierNodeView const* phi = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_PHI);
    ASSERT_NE(branch, nullptr);
    ASSERT_NE(phi, nullptr);
    ASSERT_EQ(branch->block_id, entry->id);
    ASSERT_NE(branch->frame_state, nullptr);
    ASSERT_EQ(branch->frame_state->stack_count, 1U);
    ASSERT_EQ(branch->frame_state->stack[0].representation,
              VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(phi->block_id, merge->id);
    ASSERT_EQ(phi->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(phi->input_count, 2U);
    ASSERT_NE(phi->inputs[0], phi->inputs[1]);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_uses_dominant_false_branch_for_code_layout) {
    BCModule* mod = bc_module_create("mid-tier-hot-false-layout");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t branch_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t false_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t false_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    bc_emit_op(mod, BC_RETURN);
    const int32_t false_relative = static_cast<int32_t>(false_offset) -
        static_cast<int32_t>(false_patch + 2U);
    ASSERT_TRUE(false_relative >= INT16_MIN && false_relative <= INT16_MAX);
    bc_patch_u16(mod, false_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(false_relative)));

    const uint32_t name = bc_const_add_string(mod, "hotFalse", 8);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    for (unsigned sample = 0; sample < 12; ++sample) {
        vj_runtime_feedback_record_branch(profile, branch_offset, true, false);
    }
    vj_runtime_feedback_record_branch(profile, branch_offset, false, false);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const VjMidTierBlockView* entry =
        vj_mid_tier_graph_find_block(graph, code_offset);
    ASSERT_NE(entry, nullptr);
    ASSERT_EQ(entry->successor_count, 2U);
    ASSERT_EQ(entry->hot_successor, 1U);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(mod, 0, profile, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    VjMidTierGraphProfile graph_profile{};
    ASSERT_TRUE(vj_mid_tier_graph_profile(graph, &graph_profile));

    VjValue slots[2] = {vj_value_bool(false), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame = {
        .module = mod,
        .slots = slots,
        .local_count = 1,
        .slot_capacity = 2,
        .stack_top = 1,
        .result = &result,
        .bytecode_offset = code_offset,
        .vm = nullptr,
        .call_error = false,
        .closure = nullptr,
        .parent = nullptr,
        .code = nullptr,
    };
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 2);
    slots[0] = vj_value_bool(true);
    frame.stack_top = 1;
    frame.bytecode_offset = code_offset;
    ASSERT_TRUE(vj_mid_tier_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 1);

    vj_mid_tier_destroy(code);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_materializes_interpreter_null_local) {
    BCModule* mod = bc_module_create("mid-tier-null-local");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "readNullLocal", 13);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* null_constant =
        vj_mid_tier_graph_find_first_node(graph,
                                          VJ_MID_TIER_NULL_CONSTANT);
    VjMidTierNodeView const* return_node =
        vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_RETURN);
    ASSERT_NE(null_constant, nullptr);
    ASSERT_NE(return_node, nullptr);
    ASSERT_EQ(null_constant->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(return_node->input_count, 1U);
    ASSERT_EQ(return_node->inputs[0], null_constant->id);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_splits_critical_edge_with_synthetic_block) {
    BCModule* mod = bc_module_create("mid-tier-critical-edge");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t direct_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t fallthrough_patch = static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t merge_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);

    const int32_t direct_relative = static_cast<int32_t>(merge_offset) -
                                    static_cast<int32_t>(direct_patch + 2);
    const int32_t fallthrough_relative = static_cast<int32_t>(merge_offset) -
                                         static_cast<int32_t>(fallthrough_patch + 2);
    ASSERT_TRUE(direct_relative >= INT16_MIN && direct_relative <= INT16_MAX);
    ASSERT_TRUE(fallthrough_relative >= INT16_MIN &&
                fallthrough_relative <= INT16_MAX);
    bc_patch_u16(mod, direct_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(direct_relative)));
    bc_patch_u16(mod, fallthrough_patch,
                 static_cast<uint16_t>(
                     static_cast<int16_t>(fallthrough_relative)));

    const uint32_t name = bc_const_add_string(mod, "criticalEdge", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);

    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_block_count(graph), 4U);

    VjMidTierBlockView const* synthetic = nullptr;
    for (std::size_t index = 0; index < vj_mid_tier_graph_block_count(graph);
         ++index) {
        VjMidTierBlockView const* block =
            vj_mid_tier_graph_block(graph, index);
        ASSERT_NE(block, nullptr);
        if (block->is_synthetic) {
            ASSERT_EQ(synthetic, nullptr);
            synthetic = block;
        }
    }
    ASSERT_NE(synthetic, nullptr);
    ASSERT_EQ(synthetic->predecessor_count, 1U);
    ASSERT_EQ(synthetic->successor_count, 1U);

    VjMidTierBlockView const* source =
        vj_mid_tier_graph_block(graph, synthetic->predecessors[0]);
    VjMidTierBlockView const* destination =
        vj_mid_tier_graph_block(graph, synthetic->successors[0]);
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    ASSERT_TRUE(source->successor_count > 1U);
    ASSERT_TRUE(destination->predecessor_count > 1U);
    ASSERT_EQ(synthetic->node_count, 1U);
    VjMidTierNodeView const* jump =
        vj_mid_tier_graph_node(graph, synthetic->nodes[0]);
    ASSERT_NE(jump, nullptr);
    ASSERT_EQ(jump->opcode, VJ_MID_TIER_JUMP);
    ASSERT_EQ(jump->block_id, synthetic->id);

    for (std::size_t index = 0; index < vj_mid_tier_graph_block_count(graph);
         ++index) {
        VjMidTierBlockView const* block =
            vj_mid_tier_graph_block(graph, index);
        for (std::size_t successor_index = 0;
             successor_index < block->successor_count; ++successor_index) {
            VjMidTierBlockView const* successor = vj_mid_tier_graph_block(
                graph, block->successors[successor_index]);
            ASSERT_NE(successor, nullptr);
            ASSERT_FALSE(block->successor_count > 1U &&
                         successor->predecessor_count > 1U);
        }
    }

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_rejects_inconsistent_merge_stack) {
    BCModule* mod = bc_module_create("mid-tier-invalid-merge-stack");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t false_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 10);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t merge_patch = static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t merge_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);
    bc_patch_u16(mod, false_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(merge_offset) -
                             static_cast<int32_t>(false_patch + 2))));
    bc_patch_u16(mod, merge_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(merge_offset) -
                             static_cast<int32_t>(merge_patch + 2))));
    const uint32_t name = bc_const_add_string(mod, "invalidMerge", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_INVALID_BYTECODE);
    ASSERT_EQ(graph, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_builds_loop_header_phi_from_entry_and_backedge) {
    BCModule* mod = bc_module_create("mid-tier-loop-phi-required");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const uint32_t jump_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(loop_offset) -
        static_cast<int32_t>(jump_offset + 3)));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(exit_offset) -
                             static_cast<int32_t>(exit_patch + 2))));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "loopPhi", 8);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_EQ(vj_mid_tier_graph_block_count(graph), 3U);
    VjMidTierBlockView const* header = vj_mid_tier_graph_block(graph, 0);
    ASSERT_NE(header, nullptr);
    ASSERT_TRUE(header->is_loop_header);
    ASSERT_EQ(header->predecessor_count, 1U);
    ASSERT_EQ(header->live_in_local_count, 1U);
    ASSERT_EQ(header->live_in_locals[0], 0U);
    VjMidTierNodeView const* phi = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_PHI);
    VjMidTierNodeView const* update = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_TAGGED_ADD);
    ASSERT_NE(phi, nullptr);
    ASSERT_NE(update, nullptr);
    ASSERT_EQ(phi->block_id, header->id);
    ASSERT_EQ(phi->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(phi->input_count, 2U);
    ASSERT_NE(phi->inputs[0], phi->inputs[1]);
    ASSERT_EQ(phi->inputs[1], update->id);
    std::size_t phi_count = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph);
         ++index) {
        VjMidTierNodeView const* node = vj_mid_tier_graph_node(graph, index);
        if (node && node->opcode == VJ_MID_TIER_PHI) ++phi_count;
    }
    ASSERT_EQ(phi_count, 1U);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_preserves_integer_representation_through_constant_merge) {
    BCModule* mod = bc_module_create("mid-tier-constant-merge");
    ASSERT_NE(mod, nullptr);
    const uint32_t integer_constant = bc_const_add_int(mod, 7);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t false_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t merge_patch = static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t false_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_CONST, static_cast<uint16_t>(integer_constant));
    const uint32_t merge_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);
    bc_patch_u16(mod, false_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(false_offset) -
                             static_cast<int32_t>(false_patch + 2))));
    bc_patch_u16(mod, merge_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(merge_offset) -
                             static_cast<int32_t>(merge_patch + 2))));
    const uint32_t name = bc_const_add_string(mod, "constantMerge", 13);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierNodeView const* phi = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_PHI);
    ASSERT_NE(phi, nullptr);
    ASSERT_EQ(phi->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(phi->input_count, 2U);
    for (std::size_t index = 0; index < phi->input_count; ++index) {
        VjMidTierNodeView const* input = vj_mid_tier_graph_node(
            graph, phi->inputs[index]);
        ASSERT_NE(input, nullptr);
        ASSERT_EQ(input->representation, VJ_MID_TIER_REP_INT64);
    }
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_rebuilds_loop_phi_when_tagged_backedge_widens_integer_entry) {
    BCModule* mod = bc_module_create("mid-tier-loop-phi-widening");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_CONST_NULL);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const uint32_t jump_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(loop_offset) -
        static_cast<int32_t>(jump_offset + 3)));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(exit_offset) -
                             static_cast<int32_t>(exit_patch + 2))));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "loopPhiWidening", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierBlockView const* header =
        vj_mid_tier_graph_find_block(graph, loop_offset);
    ASSERT_NE(header, nullptr);
    ASSERT_TRUE(header->is_loop_header);
    VjMidTierNodeView const* phi = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_PHI);
    ASSERT_NE(phi, nullptr);
    ASSERT_EQ(phi->representation, VJ_MID_TIER_REP_TAGGED);
    ASSERT_EQ(phi->input_count, 2U);
    VjMidTierNodeView const* boxed = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_BOX_INT64);
    ASSERT_NE(boxed, nullptr);
    ASSERT_EQ(phi->inputs[0], boxed->id);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_keeps_integer_pool_constant_loop_phi_unboxed) {
    BCModule* mod = bc_module_create("mid-tier-integer-pool-loop");
    ASSERT_NE(mod, nullptr);
    const uint32_t zero = bc_const_add_int(mod, 0);
    const uint32_t one = bc_const_add_int(mod, 1);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_CONST, static_cast<uint16_t>(zero));
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_CONST, static_cast<uint16_t>(one));
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    const uint32_t jump_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(loop_offset) -
        static_cast<int32_t>(jump_offset + 3)));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(exit_offset) -
                             static_cast<int32_t>(exit_patch + 2))));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t return_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "integerPoolLoop", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    VjMidTierBlockView const* header =
        vj_mid_tier_graph_find_block(graph, loop_offset);
    ASSERT_NE(header, nullptr);
    ASSERT_TRUE(header->is_loop_header);
    bool has_integer_phi = false;
    std::size_t box_count = 0;
    for (std::size_t index = 0; index < vj_mid_tier_graph_node_count(graph);
         ++index) {
        VjMidTierNodeView const* node = vj_mid_tier_graph_node(graph, index);
        if (!node) continue;
        if (node->opcode == VJ_MID_TIER_PHI &&
            node->representation == VJ_MID_TIER_REP_INT64) {
            has_integer_phi = true;
        }
        if (node->opcode != VJ_MID_TIER_BOX_INT64) continue;
        ++box_count;
        ASSERT_EQ(node->bytecode_offset, return_offset);
    }
    ASSERT_TRUE(has_integer_phi);
    ASSERT_EQ(box_count, 1U);
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_rejects_loop_backedge_stack_shape_change) {
    BCModule* mod = bc_module_create("mid-tier-loop-stack-shape");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    const uint32_t jump_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(loop_offset) -
        static_cast<int32_t>(jump_offset + 3)));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(exit_offset) -
                             static_cast<int32_t>(exit_patch + 2))));
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "badLoopStack", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_INVALID_BYTECODE);
    ASSERT_EQ(graph, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_builds_reducible_nested_loops_with_depth) {
    BCModule* mod = bc_module_create("mid-tier-nested-loops");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    const uint32_t outer_header = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t outer_exit_patch =
        static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t inner_header = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t inner_exit_patch =
        static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t inner_backedge = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(inner_header) -
        static_cast<int32_t>(inner_backedge + 3)));
    const uint32_t inner_exit = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, inner_exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(inner_exit) -
                             static_cast<int32_t>(inner_exit_patch + 2))));
    const uint32_t outer_backedge = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(outer_header) -
        static_cast<int32_t>(outer_backedge + 3)));
    const uint32_t outer_exit = static_cast<uint32_t>(mod->code_size);
    bc_patch_u16(mod, outer_exit_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(outer_exit) -
                             static_cast<int32_t>(outer_exit_patch + 2))));
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_RETURN);

    const uint32_t name = bc_const_add_string(mod, "nestedLoops", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);

    VjMidTierBlockView const* outer =
        vj_mid_tier_graph_find_block(graph, outer_header);
    VjMidTierBlockView const* inner =
        vj_mid_tier_graph_find_block(graph, inner_header);
    ASSERT_NE(outer, nullptr);
    ASSERT_NE(inner, nullptr);
    ASSERT_TRUE(outer->is_loop_header);
    ASSERT_TRUE(inner->is_loop_header);
    ASSERT_EQ(outer->loop_depth, 1U);
    ASSERT_EQ(inner->loop_depth, 2U);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_rejects_irreducible_two_entry_cycle) {
    BCModule* mod = bc_module_create("mid-tier-irreducible-cycle");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t entry_to_right_patch =
        static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t left_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t left_to_right_patch =
        static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t right_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(left_offset) -
        static_cast<int32_t>(right_offset + 3)));
    bc_patch_u16(mod, entry_to_right_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(right_offset) -
                             static_cast<int32_t>(entry_to_right_patch + 2))));
    bc_patch_u16(mod, left_to_right_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(right_offset) -
                             static_cast<int32_t>(left_to_right_patch + 2))));

    const uint32_t name = bc_const_add_string(mod, "irreducible", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_UNSUPPORTED_BYTECODE);
    ASSERT_EQ(graph, nullptr);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(mid_tier_accepts_acyclic_backward_layout_edge) {
    BCModule* mod = bc_module_create("mid-tier-acyclic-backward-layout");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, 0);
    const uint32_t entry_to_source_patch =
        static_cast<uint32_t>(mod->code_size - 2);
    const uint32_t landing_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t source_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(
        static_cast<int32_t>(landing_offset) -
        static_cast<int32_t>(source_offset + 3)));
    bc_patch_u16(mod, entry_to_source_patch, static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int32_t>(source_offset) -
                             static_cast<int32_t>(entry_to_source_patch + 2))));

    const uint32_t name = bc_const_add_string(mod, "backwardLayout", 14);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    VjRuntimeFeedbackManager* manager =
        vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    VjRuntimeFunctionFeedback* profile =
        vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    for (std::size_t index = 0; index < vj_mid_tier_graph_block_count(graph);
         ++index) {
        VjMidTierBlockView const* block =
            vj_mid_tier_graph_block(graph, index);
        ASSERT_NE(block, nullptr);
        ASSERT_FALSE(block->is_loop_header);
        ASSERT_EQ(block->loop_depth, 0U);
    }
    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

static void check_first_invocation_osr(bool promote_after_osr, bool unstable_calls = false) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = false;
    BCModule* mod = bc_module_create("baseline-osr-first-invocation");
    ASSERT_NE(mod, nullptr);
    if (unstable_calls) {
        vj_vm_register_native(vm, "postOsrObserve",
            [](int, VjValue* args) -> VjValue { return args[0]; }, 1);
        ASSERT_TRUE(vj_vm_set_global(vm, "postOsrArgument", vj_value_int(1)));
    }

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    uint32_t observed_call_offset = UINT32_MAX;
    if (unstable_calls) {
        const auto callee = bc_const_add_string(mod, "postOsrObserve", 14);
        const auto argument_name = bc_const_add_string(mod, "postOsrArgument", 15);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(callee));
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(argument_name));
        observed_call_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CALL, 1);
        bc_emit_op(mod, BC_POP);
    }
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    const uint32_t jump_opcode = static_cast<uint32_t>(mod->code_size);
    const int32_t backedge = static_cast<int32_t>(loop_offset) -
                             static_cast<int32_t>(jump_opcode + 3);
    ASSERT_TRUE(backedge >= INT16_MIN && backedge <= INT16_MAX);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(backedge));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t exit_relative = static_cast<int32_t>(exit_offset) -
                                  static_cast<int32_t>(exit_patch + 2);
    ASSERT_TRUE(exit_relative >= INT16_MIN && exit_relative <= INT16_MAX);
    bc_patch_u16(mod, exit_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(exit_relative)));
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);

    const uint32_t name = bc_const_add_string(mod, "hotLoopOnce", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const materialized =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);

    VjValue argument = vj_value_int(1000);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "hotLoopOnce", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 1000);
    ASSERT_EQ(materialized->baseline_invocation_count, 1U);
    ASSERT_TRUE(materialized->baseline_backedge_count >= 32U);
    ASSERT_NE(materialized->baseline_code, nullptr);
    ASSERT_TRUE(materialized->baseline_osr_execution_count > 0U);
    ASSERT_TRUE(materialized->baseline_execution_count > 0U);
    ASSERT_EQ(materialized->baseline_deopt_count, 0U);

    if (promote_after_osr) {
        VMAllocationScope scope(vm);
        auto* const installed = materialized->baseline_code;
        auto* const closure = vm->constant_caches[0].functions[0];
        auto checked_child = [&] {
            VjBaselineFrame caller{};
            caller.vm = vm;
            caller.slots = vm->stack.value_stack.values;
            caller.slot_capacity = vm->stack.value_stack.capacity;
            caller.stack_top = 0;
            VjValue value = vj_value_null();
            ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_child_values_impl(
                &caller, closure, 1, &argument, &value), vj::vm::VjTierInvokeResult::Success);
            ASSERT_EQ(vj_as_int(value), vj_as_int(argument));
            ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            ASSERT_EQ(vm->active_baseline_frame, nullptr);
        };
        for (unsigned i = 0; i < 64; ++i) checked_child();
        // Baseline branch feedback is retained while optimizing is disabled,
        // so later enabling the mid-tier can use the OSR-observed loop data.
        ASSERT_NE(materialized->runtime_profile, nullptr);
        ASSERT_EQ(materialized->mid_tier_code, nullptr);
        ASSERT_FALSE(materialized->mid_tier_compile_attempted);
        vm->mid_tier_enabled = true;
        if (unstable_calls) {
            while (materialized->baseline_execution_count < 256) {
                const auto value = materialized->baseline_execution_count % 2
                    ? vj_value_int(1) : vj_value_double(1.5);
                ASSERT_TRUE(vj_vm_set_global(vm, "postOsrArgument", value));
                checked_child();
            }
            ASSERT_NE(materialized->runtime_profile, nullptr);
            const auto* observed = vj_runtime_feedback_get_operation(
                materialized->runtime_profile, observed_call_offset);
            ASSERT_NE(observed, nullptr);
            ASSERT_TRUE(observed->observation_count > 0U);
            ASSERT_EQ(observed->argument_types[0].type_count, 2U);
            ASSERT_TRUE(vj_runtime_feedback_is_stable(materialized->runtime_profile));
            ASSERT_TRUE(vj_vm_set_global(vm, "postOsrArgument", vj_value_int(1)));
        }
        await_mid_tier_execution(materialized, checked_child);
        ASSERT_NE(materialized->runtime_profile, nullptr);
        ASSERT_EQ(materialized->baseline_invocation_count, 1U);
        ASSERT_EQ(materialized->baseline_code, installed);
        const auto optimized = materialized->mid_tier_execution_count;
        argument = vj_value_int(7);
        checked_child();
        ASSERT_EQ(materialized->mid_tier_execution_count, optimized + 1U);
        ASSERT_EQ(materialized->baseline_deopt_count, 0U);
    }
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_osr_enters_hot_loop_during_first_invocation) {
    check_first_invocation_osr(false);
}

TEST(vm_post_osr_compiled_children_progress_to_optimizing_tier) {
    check_first_invocation_osr(true);
}

TEST(vm_post_osr_mixed_call_arguments_can_promote) {
    check_first_invocation_osr(true, true);
}

TEST(vm_baseline_osr_deopts_once_and_resumes_exact_loop_state) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-osr-exact-deopt");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    const uint32_t jump_opcode = static_cast<uint32_t>(mod->code_size);
    const int32_t backedge = static_cast<int32_t>(loop_offset) -
                             static_cast<int32_t>(jump_opcode + 3);
    ASSERT_TRUE(backedge >= INT16_MIN && backedge <= INT16_MAX);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(backedge));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t exit_relative = static_cast<int32_t>(exit_offset) -
                                  static_cast<int32_t>(exit_patch + 2);
    ASSERT_TRUE(exit_relative >= INT16_MIN && exit_relative <= INT16_MAX);
    bc_patch_u16(mod, exit_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(exit_relative)));
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);

    const uint32_t name = bc_const_add_string(mod, "wideLoopOnce", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const materialized =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);

    constexpr double wide_value = 1125899906842624.0;
    VjValue arguments[2] = {vj_value_int(100), vj_value_double(wide_value)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "wideLoopOnce", arguments, 2, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_double(result));
    ASSERT_EQ(vj_as_double(result), wide_value);
    ASSERT_EQ(materialized->baseline_invocation_count, 1U);
    ASSERT_TRUE(materialized->baseline_backedge_count >= 32U);
    ASSERT_NE(materialized->baseline_code, nullptr);
    ASSERT_EQ(materialized->baseline_osr_execution_count, 0U);
    ASSERT_EQ(materialized->baseline_deopt_count, 1U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_osr_counts_taken_conditional_backedges) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-osr-conditional-backedge");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    const uint32_t loop_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_CMP_LT);
    const uint32_t branch_opcode = static_cast<uint32_t>(mod->code_size);
    const int32_t backedge = static_cast<int32_t>(loop_offset) -
                             static_cast<int32_t>(branch_opcode + 3);
    ASSERT_TRUE(backedge >= INT16_MIN && backedge <= INT16_MAX);
    bc_emit_op_i16(mod, BC_JUMP_IF_TRUE, static_cast<int16_t>(backedge));
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);

    const uint32_t name = bc_const_add_string(mod, "conditionalLoop", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjFunction* const materialized =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(materialized, nullptr);

    VjValue argument = vj_value_int(1000);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "conditionalLoop", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 1000);
    ASSERT_EQ(materialized->baseline_invocation_count, 1U);
    ASSERT_TRUE(materialized->baseline_backedge_count >= 32U);
    ASSERT_TRUE(materialized->baseline_osr_execution_count > 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_resumes_baseline_guard_at_exact_bytecode_pc) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-tier-deopt");
    ASSERT_NE(mod, nullptr);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "resumeGuard", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = 0; value < 40; ++value) {
        VjValue arguments[2] = {vj_value_int(value), vj_value_int(2)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "resumeGuard", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 3);
    }

    VjValue arguments[2] = {
        vj_value_int(1), vj_value_int((INT64_C(1) << 47) - 1)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "resumeGuard", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), (INT64_C(1) << 47) + 1);

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_EQ(tiered->baseline_deopt_count, 1U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_executes_direct_function_call) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-direct-call");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "increment", 9);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "incrementTwice", 14);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "incrementTwice", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 2);
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);
    ASSERT_EQ(vj_baseline_call_site_count(tiered->baseline_code), 1U);
    VjBaselineCallSiteStats direct_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(tiered->baseline_code, 0,
                                            &direct_stats));
    ASSERT_TRUE(direct_stats.direct);
    ASSERT_TRUE(direct_stats.inlined);
    ASSERT_TRUE(direct_stats.monomorphic);
    ASSERT_FALSE(direct_stats.polymorphic);
    ASSERT_EQ(direct_stats.miss_count, 0U);
    ASSERT_EQ(direct_stats.hit_count, 0U);
    ASSERT_EQ(direct_stats.activation_plan_hit_count, 0U);
    ASSERT_EQ(vm->constant_caches[0].functions[0]
                  ->function->baseline_child_execution_count,
              0U);
    vj::vm::VjBaselineChildPlan cached_plan{};
    ASSERT_TRUE(vj::vm::vj_vm_prepare_baseline_child_plan_impl(
        vm->constant_caches[0].functions[1], &cached_plan));
    ASSERT_TRUE(cached_plan.function->baseline_plan_valid);
    ASSERT_EQ(cached_plan.code, cached_plan.function->baseline_plan_code);
    ASSERT_EQ(cached_plan.slot_count,
              cached_plan.function->baseline_plan_slot_count);
    ASSERT_EQ(cached_plan.local_count,
              cached_plan.function->baseline_plan_local_count);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_discards_call_result_without_stack_round_trip) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-discard-call-result");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "discardCallee", 13);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "discardCaller", 13);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "discardCaller", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    }

    VjFunction const* const compiled =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(compiled->baseline_code, nullptr);
    ASSERT_EQ(vj_baseline_call_site_count(compiled->baseline_code), 1U);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(compiled->baseline_code, 0, &stats));
    ASSERT_TRUE(stats.discarded_result);
    ASSERT_FALSE(stats.inlined);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_owner_stack_entry_discards_result) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-owner-stack-entry");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "ownerIncrement", 14);
    const BCFuncDef function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    closure->function->baseline_code =
        vj_baseline_compile(mod, &function, nullptr);
    ASSERT_NE(closure->function->baseline_code, nullptr);
    closure->function->baseline_compile_attempted = true;
    vj::vm::VjBaselineChildPlan plan{};
    ASSERT_TRUE(vj::vm::vj_vm_prepare_baseline_child_plan_impl(closure, &plan));

    const std::size_t stack_depth = vj_stack_depth(&vm->stack);
    const VjValue argument = vj_value_int(41);
    ASSERT_EQ(vj::vm::vj_vm_invoke_discard_result_owner_stack_impl(
                  vm, closure, 1, &argument, &plan),
              vj::vm::VjTierInvokeResult::Success);
    ASSERT_EQ(vj_stack_depth(&vm->stack), stack_depth);
    ASSERT_EQ(closure->function->baseline_child_execution_count, 1U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_executes_dynamic_call_to_tiered_callee) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-dynamic-tier-call");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "dynamicIncrement", 16);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(callee_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t dynamic_call_offset =
        static_cast<uint32_t>(mod->code_size) - caller_offset;
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "callDynamicIncrement", 20);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "dynamicIncrement", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }
    ASSERT_NE(vm->constant_caches[0].functions[0]->function->baseline_code, nullptr);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callDynamicIncrement", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 2);
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[1]->function;
    VjFunction const* callee_function =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_TRUE(callee_function->baseline_child_execution_count > 0);
    ASSERT_EQ(vm->baseline_generic_child_frame_count, 0U);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);
    ASSERT_EQ(vj_baseline_call_site_count(tiered->baseline_code), 1U);
    VjBaselineCallSiteStats dynamic_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(tiered->baseline_code, 0,
                                            &dynamic_stats));
    ASSERT_FALSE(dynamic_stats.direct);
    ASSERT_TRUE(dynamic_stats.monomorphic);
    ASSERT_FALSE(dynamic_stats.polymorphic);
    ASSERT_TRUE(dynamic_stats.miss_count > 0);
    ASSERT_TRUE(dynamic_stats.hit_count > 0);
    ASSERT_TRUE(dynamic_stats.activation_plan_hit_count > 0);
    ASSERT_EQ(dynamic_stats.bytecode_offset, dynamic_call_offset);
    ASSERT_EQ(dynamic_stats.argument_count, 1U);
    ASSERT_EQ(dynamic_stats.function_index, 0U);
    ASSERT_NE(dynamic_stats.target_name, nullptr);
    ASSERT_EQ(std::strcmp(dynamic_stats.target_name, "dynamicIncrement"), 0);
    ASSERT_FALSE(dynamic_stats.target_is_native);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

static VjValue allocation_profile_reenter(int, VjValue*) {
    VjVM* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    ASSERT_NE(vm->active_baseline_frame, nullptr);
    ASSERT_NE(vj_string_new("before reentry", 14), nullptr);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "interpretedAlloc", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_array(result));
    ASSERT_NE(vj_string_new("after reentry", 13), nullptr);
    return vj_value_null();
}

static void assert_allocation_profile_activation_owners(bool optimizing) {
    const auto initial_bytes = vj_get_bytes_allocated();
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope scope(vm);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    BCModule* mod = bc_module_create("allocation-owner");
    ASSERT_NE(mod, nullptr);
    const auto probe_name = bc_const_add_string(mod, "allocationProbe", 15);
    BCFuncDef definitions[3]{};
    const char* names[] = {"interpretedAlloc", "compiledAlloc", "parentAlloc"};
    for (unsigned i = 0; i < 3; ++i) {
        auto& definition = definitions[i];
        definition.name_idx = bc_const_add_string(mod, names[i], std::strlen(names[i]));
        definition.code_offset = static_cast<uint32_t>(mod->code_size);
        if (i == 2) {
            bc_emit_op_u32(mod, BC_CALL_W, 1);
            bc_emit_u8_raw(mod, 0);
            bc_emit_op(mod, BC_POP);
        }
        bc_emit_op_u8(mod, BC_CONST_I8, 0);
        bc_emit_op_u16(mod, BC_A_NEW, 0);
        if (i == 1) {
            bc_emit_op(mod, BC_POP);
            bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(probe_name));
            bc_emit_op_u8(mod, BC_CALL, 0);
        }
        bc_emit_op(mod, BC_RETURN);
        definition.code_size = static_cast<uint32_t>(mod->code_size) - definition.code_offset;
        definition.max_stack = 1;
        definition.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &definition), i);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_register_native(vm, "allocationProbe", allocation_profile_reenter, 0));
    auto* interpreted = vm->constant_caches[0].functions[0]->function;
    interpreted->baseline_compile_attempted = true;
    for (unsigned i : {1U, 2U}) {
        auto* function = vm->constant_caches[0].functions[i]->function;
        function->baseline_code = vj_baseline_compile(mod, &definitions[i], nullptr);
        ASSERT_NE(function->baseline_code, nullptr);
    }
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "parentAlloc", nullptr, 0, &result), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    if (optimizing) {
        for (unsigned i : {1U, 2U}) {
            auto* function = vm->constant_caches[0].functions[i]->function;
            auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, i);
            function->mid_tier_code = vj_mid_tier_compile(mod, i, profile, nullptr);
            ASSERT_NE(function->mid_tier_code, nullptr);
        }
    }
    auto* child = vm->constant_caches[0].functions[1]->function;
    const auto child_before = child->baseline_child_execution_count;
    vm->allocation_profiler = vj_mem_profiler_create();
    ASSERT_NE(vm->allocation_profiler, nullptr);
    ASSERT_EQ(vj_vm_call(vm, "parentAlloc", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_array(result));
    ASSERT_EQ(child->baseline_child_execution_count - child_before, 1U);
    ASSERT_EQ(child->mid_tier_execution_count, optimizing ? 1U : 0U);
    ASSERT_EQ(child->baseline_deopt_count, 0U);
    ASSERT_EQ(interpreted->baseline_code, nullptr);
    ASSERT_EQ(vm->active_baseline_frame, nullptr);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    ASSERT_NE(vj_string_new("entry", 5), nullptr);
    size_t site_count = 0;
    const auto* sites = vj_mem_profiler_sites(vm->allocation_profiler, &site_count);
    auto count = [&](const char* owner, VjObjType type) {
        size_t total = 0;
        for (size_t i = 0; i < site_count; ++i) {
            const auto& site = sites[i];
            if (std::strcmp(site.site.file, "<vj-object>") == 0 &&
                site.site.line == static_cast<int>(type) &&
                std::strcmp(site.site.function, owner) == 0) total += site.total_allocs;
        }
        return total;
    };
    ASSERT_EQ(count("compiledAlloc", VJ_OBJ_ARRAY), 1U);
    ASSERT_EQ(count("compiledAlloc", VJ_OBJ_STRING), 2U);
    ASSERT_EQ(count("interpretedAlloc", VJ_OBJ_ARRAY), 1U);
    ASSERT_EQ(count("parentAlloc", VJ_OBJ_ARRAY), 1U);
    ASSERT_EQ(count("<vm-entry>", VJ_OBJ_STRING), 1U);
    vj_mem_profiler_destroy(vm->allocation_profiler);
    vm->allocation_profiler = nullptr;
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(vm_allocation_profile_tracks_compiled_and_reentrant_owners) {
    assert_allocation_profile_activation_owners(false);
    assert_allocation_profile_activation_owners(true);
}

TEST(vm_compiled_child_values_preserve_overlap_during_stack_growth) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVMConfig config = vj_vm_default_config();
    config.gc_threshold = 1;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("compiled-overlap-growth");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u16(mod, BC_LOAD_LOCAL, 6);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition = {
        .name_idx = bc_const_add_string(mod, "overlap", 7),
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 1,
        .max_locals = 1024,
        .param_count = 7,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    {
        VMAllocationScope scope(vm);
        VjFunction* function = vj_function_new();
        ASSERT_NE(function, nullptr);
        function->module = mod;
        function->func_idx = 0;
        function->arity = 7;
        const char* rejection = nullptr;
        function->baseline_code = vj_baseline_compile(mod, &definition, &rejection);
        ASSERT_NE(function->baseline_code, nullptr);
        VjClosure* closure = vj_closure_new(function);
        ASSERT_NE(closure, nullptr);
        ASSERT_TRUE(vj_stack_push(&vm->stack, vj_value_closure(closure)));
        VjValue* original_base = vm->stack.value_stack.values;
        const size_t initial_capacity = vm->stack.value_stack.capacity;
        for (int i = 1; i <= 7; ++i) original_base[i] = vj_value_int(i * 11);
        original_base[7] = vj_value_string(vj_string_new("retained", 8));
        VjBaselineFrame caller = {};
        caller.vm = vm;
        caller.slots = original_base;
        caller.slot_capacity = initial_capacity;
        caller.stack_top = 1;
        // New child arguments start at offset 2, overlapping source offsets
        // 1..7. The result also lives in the stack that reservation can move.
        const auto collections_before = vm->gc_collections;
        const auto status = vj::vm::vj_vm_invoke_baseline_child_values_impl(
            &caller, closure, 7, original_base + 1, original_base + 10);
        ASSERT_EQ(status, vj::vm::VjTierInvokeResult::Success);
        ASSERT_TRUE(vm->stack.value_stack.capacity > initial_capacity);
        ASSERT_EQ(caller.slots, vm->stack.value_stack.values);
        ASSERT_TRUE(vm->gc_collections > collections_before);
        ASSERT_TRUE(vj_is_string(vm->stack.value_stack.values[10]));
        ASSERT_EQ(std::strcmp(vj_as_string(vm->stack.value_stack.values[10])->chars,
                              "retained"), 0);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 1U);
        std::printf("    capacity %zu -> %zu, relocated=%s\n", initial_capacity,
                    vm->stack.value_stack.capacity,
                    original_base != vm->stack.value_stack.values ? "yes" : "no");
    }
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_compiled_child_values_avoid_temporary_cpp_allocation) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    for (const uint16_t arity : {uint16_t{0}, uint16_t{1}, uint16_t{7}, uint16_t{64}}) {
        VjVM* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        BCModule* mod = bc_module_create("compiled-child-values");
        ASSERT_NE(mod, nullptr);
        if (arity) bc_emit_op_u16(mod, BC_LOAD_LOCAL, arity - 1);
        else bc_emit_op_u8(mod, BC_CONST_I8, 42);
        bc_emit_op(mod, BC_RETURN);
        BCFuncDef definition = {
            .name_idx = bc_const_add_string(mod, "child", 5),
            .code_offset = 0,
            .code_size = static_cast<uint32_t>(mod->code_size),
            .max_stack = 1,
            .max_locals = arity,
            .param_count = static_cast<uint8_t>(arity),
            .return_type = 0,
            .flags = BC_FUNC_FLAG_EXPORTED,
            .reserved = 0,
        };
        ASSERT_EQ(bc_func_add(mod, &definition), 0U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        VjValue arguments[64];
        for (unsigned i = 0; i < 64; ++i) arguments[i] = vj_value_int(i + 1);
        VjValue result = vj_value_null();
        for (int i = 0; i < 40; ++i) {
            ASSERT_EQ(vj_vm_call(vm, "child", arguments, arity, &result), VJ_RESULT_OK);
        }
        VjClosure* closure = vm->constant_caches[0].functions[0];
        ASSERT_NE(closure->function->baseline_code, nullptr);
        VjBaselineFrame caller = {};
        caller.vm = vm;
        caller.slots = vm->stack.value_stack.values;
        caller.slot_capacity = vm->stack.value_stack.capacity;
        caller.result = &result;
        const char* entry_probe = std::getenv("VJ_VM_VALUES_ENTRY_PROBE");
        if (entry_probe && std::strcmp(entry_probe, "1") == 0) {
            // Attribution only: the raw leaf has no calls, allocation, captures
            // or exceptions. It is not an alternative product entry protocol.
            // Compare identical generated work against the full activation ABI.
            VMAllocationScope scope(vm);
            vm->baseline_child_plans_enabled = true;
            VjValue leaf_slots[65]{};
            std::copy_n(arguments, arity, leaf_slots);
            VjBaselineFrame leaf = {};
            leaf.module = mod;
            leaf.slots = leaf_slots;
            leaf.local_count = arity;
            leaf.slot_capacity = 65;
            leaf.stack_top = arity;
            leaf.result = &result;
            leaf.vm = vm;
            leaf.closure = closure;
            leaf.code = closure->function->baseline_code;
            auto measure_entry = [&](bool activation, unsigned calls) {
                const auto before = closure->function->baseline_child_execution_count;
                const auto start = std::chrono::steady_clock::now();
                for (unsigned i = 0; i < calls; ++i) {
                    if (activation) {
                        ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_child_values_impl(
                            &caller, closure, arity, arguments, &result),
                            vj::vm::VjTierInvokeResult::Success);
                    } else {
                        leaf.stack_top = arity;
                        ASSERT_TRUE(vj_baseline_execute(leaf.code, &leaf));
                    }
                    ASSERT_TRUE(vj_is_int(result));
                    ASSERT_EQ(vj_as_int(result), arity ? arity : 42);
                }
                const double elapsed = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
                ASSERT_EQ(closure->function->baseline_child_execution_count - before,
                          activation ? calls : 0U);
                ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
                ASSERT_EQ(vm->active_baseline_frame, nullptr);
                ASSERT_EQ(vm->stack.open_upvalues, nullptr);
                ASSERT_EQ(closure->function->baseline_deopt_count, 0U);
                return elapsed;
            };
            measure_entry(false, 10000);
            measure_entry(true, 10000);
            for (unsigned round = 0; round < 5; ++round) {
                double elapsed[2]{};
                for (unsigned order = 0; order < 2; ++order) {
                    const unsigned activation = (round + order) % 2;
                    elapsed[activation] = measure_entry(activation != 0, 500000);
                }
                std::printf("    values-entry-probe arity=%u round=%u raw_ms=%.3f entry_ms=%.3f excess_ns=%.3f\n",
                    arity, round + 1, elapsed[0], elapsed[1],
                    (elapsed[1] - elapsed[0]) * 2.0);
            }
        }
        const char* values_cost_gate = std::getenv("VJ_VM_VALUES_PLAN_COST_GATE");
        if (values_cost_gate && std::strcmp(values_cost_gate, "1") == 0) {
            auto measure = [&](bool enabled, unsigned calls) {
                vm->baseline_child_plans_enabled = enabled;
                const auto before = closure->function->baseline_child_execution_count;
                const auto start = std::chrono::steady_clock::now();
                for (unsigned i = 0; i < calls; ++i) {
                    ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_child_values_impl(
                        &caller, closure, arity, arguments, &result),
                        vj::vm::VjTierInvokeResult::Success);
                    ASSERT_TRUE(vj_is_int(result));
                    ASSERT_EQ(vj_as_int(result), arity ? arity : 42);
                }
                const double elapsed = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
                ASSERT_EQ(closure->function->baseline_child_execution_count - before, calls);
                ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
                return elapsed;
            };
            measure(true, 10000);
            measure(false, 10000);
            double ratios[5]{};
            for (unsigned round = 0; round < 5; ++round) {
                double elapsed[2]{};
                for (unsigned order = 0; order < 2; ++order) {
                    const unsigned enabled = (round + order) % 2;
                    elapsed[enabled] = measure(enabled != 0, 500000);
                }
                ratios[round] = elapsed[1] / elapsed[0];
                std::printf("    values-plan-cost arity=%u round=%u on_ms=%.3f off_ms=%.3f ratio=%.3f\n",
                    arity, round + 1, elapsed[1], elapsed[0], ratios[round]);
            }
            std::sort(std::begin(ratios), std::end(ratios));
            ASSERT_TRUE(ratios[2] < 0.95);
        }
        vm->baseline_child_plans_enabled = true;
        const auto admissions_before = closure->function->baseline_invocation_count;
        observed_cpp_allocations = 0;
        observe_cpp_allocations = true;
        for (int i = 0; i < 100; ++i) {
            const auto status = vj::vm::vj_vm_invoke_baseline_child_values_impl(
                &caller, closure, arity, arguments, &result);
            ASSERT_EQ(status, vj::vm::VjTierInvokeResult::Success);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), arity ? arity : 42);
        }
        observe_cpp_allocations = false;
        std::printf("    arity=%u ordinary C++ allocations=%zu\n", arity, observed_cpp_allocations);
        ASSERT_EQ(observed_cpp_allocations, 0U);
        ASSERT_EQ(closure->function->baseline_invocation_count, admissions_before);
        for (unsigned phase = 0; phase < 3; ++phase) {
            vm->baseline_child_plans_enabled = phase != 0;
            if (phase == 1) {
                auto* old = closure->function->baseline_code;
                closure->function->baseline_code = vj_baseline_compile(mod, &definition, nullptr);
                ASSERT_NE(closure->function->baseline_code, nullptr);
                ASSERT_NE(closure->function->baseline_code, old);
                vj_baseline_destroy(old);
            }
            if (phase == 2) vm->baseline_tier_enabled = false;
            const auto before = closure->function->baseline_invocation_count;
            const auto status = vj::vm::vj_vm_invoke_baseline_child_values_impl(
                &caller, closure, arity, arguments, &result);
            ASSERT_EQ(status, phase == 2 ? vj::vm::VjTierInvokeResult::NotHandled
                                        : vj::vm::VjTierInvokeResult::Success);
            ASSERT_EQ(closure->function->baseline_invocation_count - before, phase == 1 ? 0U : 1U);
            if (phase != 2) ASSERT_EQ(vj_as_int(result), arity ? arity : 42);
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        }
        vm->baseline_tier_enabled = true;
        auto* installed = closure->function->baseline_code;
        closure->function->baseline_code = nullptr;
        const auto cold_before = closure->function->baseline_invocation_count;
        ASSERT_EQ(vj::vm::vj_vm_invoke_baseline_child_values_impl(
            &caller, closure, arity, arguments, &result), vj::vm::VjTierInvokeResult::NotHandled);
        ASSERT_EQ(closure->function->baseline_invocation_count - cold_before, 1U);
        closure->function->baseline_code = installed;
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_compiles_wide_callee_beyond_native_abi_limit) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-wide-tier-call");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "wideCallee", 10);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 7,
        .param_count = 7,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_3);
    bc_emit_op_u16(mod, BC_LOAD_LOCAL, 4);
    bc_emit_op_u16(mod, BC_LOAD_LOCAL, 5);
    bc_emit_op_u16(mod, BC_LOAD_LOCAL, 6);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "wideCaller", 10);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 7,
        .max_locals = 7,
        .param_count = 7,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    for (int value = 0; value < 40; ++value) {
        VjValue arguments[7] = {
            vj_value_int(value), vj_value_int(1), vj_value_int(2),
            vj_value_int(3), vj_value_int(4), vj_value_int(5),
            vj_value_int(6),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "wideCaller", arguments, 7, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value);
    }

    VjFunction const* caller_function =
        vm->constant_caches[0].functions[1]->function;
    VjFunction const* callee_function =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_NE(callee_function->baseline_code, nullptr);
    ASSERT_TRUE(callee_function->baseline_child_execution_count > 0U);
    ASSERT_EQ(caller_function->baseline_deopt_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_executes_function_value_without_interpreter_deopt) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-function-value-tier-call");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name =
        bc_const_add_string(mod, "functionValueIncrement", 22);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name =
        bc_const_add_string(mod, "callFunctionValue", 17);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const callee_closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(callee_closure, nullptr);
    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "functionValueIncrement", &argument, 1,
                             &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 2);
    }
    ASSERT_NE(callee_closure->function->baseline_code, nullptr);

    for (int value = 0; value < 40; ++value) {
        VjValue arguments[] = {
            vj_value_function(callee_closure->function),
            vj_value_int(value),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callFunctionValue", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 2);
    }

    VjFunction const* caller_function =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_TRUE(caller_function->baseline_execution_count > 0U);
    ASSERT_EQ(caller_function->baseline_deopt_count, 0U);
    ASSERT_TRUE(callee_closure->function->baseline_child_execution_count > 0U);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &stats));
    ASSERT_TRUE(stats.monomorphic);
    ASSERT_FALSE(stats.polymorphic);
    ASSERT_TRUE(stats.hit_count > 0U);
    ASSERT_TRUE(stats.activation_plan_hit_count > 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_inlines_shared_feedback_dynamic_integer_leaf) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-feedback-dynamic-inline");
    ASSERT_NE(mod, nullptr);

    const uint32_t first_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t first_name = bc_const_add_string(mod, "inlineAddOne", 12);
    const BCFuncDef first = {
        .name_idx = first_name,
        .code_offset = first_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - first_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &first), 0U);

    const uint32_t second_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t second_name = bc_const_add_string(mod, "inlineAddTwo", 12);
    const BCFuncDef second = {
        .name_idx = second_name,
        .code_offset = second_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - second_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &second), 1U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name =
        bc_const_add_string(mod, "callInlineTarget", 16);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 2U);

    const uint32_t function_caller_offset =
        static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t function_caller_name =
        bc_const_add_string(mod, "callInlineFunctionTarget", 24);
    const BCFuncDef function_caller = {
        .name_idx = function_caller_name,
        .code_offset = function_caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) -
                     function_caller_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function_caller), 3U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const first_closure = vm->constant_caches[0].functions[0];
    VjClosure* const second_closure = vm->constant_caches[0].functions[1];
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[2]->function;
    for (int value = 0; value < 40; ++value) {
        VjValue arguments[] = {
            vj_value_closure(first_closure),
            vj_value_int(value),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callInlineTarget", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_TRUE(caller_function->baseline_execution_count > 0U);
    ASSERT_EQ(vj_baseline_call_site_count(caller_function->baseline_code), 1U);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &stats));
    ASSERT_FALSE(stats.direct);
    ASSERT_TRUE(stats.inlined);
    ASSERT_TRUE(stats.monomorphic);
    ASSERT_FALSE(stats.polymorphic);
    ASSERT_EQ(stats.hit_count, 0U);
    ASSERT_EQ(stats.miss_count, 0U);
    ASSERT_EQ(first_closure->function->baseline_child_execution_count, 0U);

    VjValue changed_arguments[] = {
        vj_value_closure(second_closure),
        vj_value_int(40),
    };
    VjValue changed_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callInlineTarget", changed_arguments, 2,
                         &changed_result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(changed_result), 42);
    ASSERT_EQ(caller_function->baseline_deopt_count, 1U);

    VjValue stable_arguments[] = {
        vj_value_closure(first_closure),
        vj_value_int(41),
    };
    VjValue stable_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callInlineTarget", stable_arguments, 2,
                         &stable_result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(stable_result), 42);
    ASSERT_EQ(caller_function->baseline_deopt_count, 1U);

    for (int value = 0; value < 40; ++value) {
        VjValue arguments[] = {
            vj_value_function(first_closure->function),
            vj_value_int(value),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callInlineFunctionTarget", arguments, 2,
                             &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction* const function_caller_function =
        vm->constant_caches[0].functions[3]->function;
    ASSERT_NE(function_caller_function->baseline_code, nullptr);
    VjBaselineCallSiteStats function_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(
        function_caller_function->baseline_code, 0, &function_stats));
    ASSERT_FALSE(function_stats.direct);
    ASSERT_TRUE(function_stats.inlined);
    ASSERT_TRUE(function_stats.monomorphic);
    ASSERT_EQ(first_closure->function->baseline_child_execution_count, 0U);

    VjValue changed_function_arguments[] = {
        vj_value_function(second_closure->function),
        vj_value_int(40),
    };
    VjValue changed_function_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callInlineFunctionTarget",
                         changed_function_arguments, 2,
                         &changed_function_result),
              VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(changed_function_result), 42);
    ASSERT_EQ(function_caller_function->baseline_deopt_count, 1U);

    // The baseline inline path can schedule asynchronous mid-tier work. The
    // VM owns the worker join and must therefore be destroyed before the
    // externally-owned bytecode module.
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_inlined_direct_call_deopts_before_mutating_arguments) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-inline-deopt");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "identity", 8);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "inlineIdentity", 14);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "inlineIdentity", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value);
    }

    VjValue wide_argument = vj_value_int(INT64_MAX);
    ASSERT_TRUE(vj_is_int(wide_argument));
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(
        reinterpret_cast<VjObj*>(wide_argument.bits & PAYLOAD_MASK), vm));
    VjValue wide_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "inlineIdentity", &wide_argument, 1,
                         &wide_result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(wide_result));
    ASSERT_EQ(vj_as_int(wide_result), INT64_MAX);

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_EQ(vj_baseline_call_site_count(tiered->baseline_code), 1U);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(tiered->baseline_code, 0, &stats));
    ASSERT_TRUE(stats.inlined);
    ASSERT_EQ(tiered->baseline_deopt_count, 1U);
    ASSERT_EQ(vm->constant_caches[0].functions[0]
                  ->function->baseline_child_execution_count,
              0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_hot_dynamic_callsite_promotes_cold_stable_callee) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-hot-callsite-cold-callee");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "coldIncrement", 13);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(callee_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "hotCaller", 9);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjFunction* const cold_function =
        vm->constant_caches[0].functions[0]->function;
    VjFunction* const hot_function =
        vm->constant_caches[0].functions[1]->function;

    for (int value = 0; value < 32; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "hotCaller", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 2);
    }
    ASSERT_NE(hot_function->baseline_code, nullptr);
    ASSERT_NE(cold_function->baseline_code, nullptr);
    ASSERT_EQ(cold_function->baseline_invocation_count, 32U);
    ASSERT_EQ(cold_function->baseline_execution_count, 1U);
    ASSERT_EQ(hot_function->baseline_deopt_count, 0U);
    ASSERT_EQ(hot_function->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_dynamic_callsite_becomes_polymorphic_without_stale_dispatch) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-polymorphic-callsite");
    ASSERT_NE(mod, nullptr);

    const uint32_t first_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t first_name = bc_const_add_string(mod, "addOne", 6);
    BCFuncDef const first = {
        .name_idx = first_name,
        .code_offset = first_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - first_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &first), 0U);

    const uint32_t second_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 2);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t second_name = bc_const_add_string(mod, "addTwo", 6);
    BCFuncDef const second = {
        .name_idx = second_name,
        .code_offset = second_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - second_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &second), 1U);

    const uint32_t selected_name =
        bc_const_add_string(mod, "selectedCallee", 14);
    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(selected_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "callSelected", 12);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 2U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (const char* name : {"addOne", "addTwo"}) {
        for (int value = 0; value < 40; ++value) {
            VjValue argument = vj_value_int(value);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, name, &argument, 1, &result),
                      VJ_RESULT_OK);
        }
    }

    VjClosure* const first_closure = vm->constant_caches[0].functions[0];
    VjClosure* const second_closure = vm->constant_caches[0].functions[1];
    ASSERT_TRUE(vj_vm_define_global(vm, "selectedCallee",
                                    vj_value_closure(first_closure)));
    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callSelected", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction const* caller_function =
        vm->constant_caches[0].functions[2]->function;
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_TRUE(vj_vm_set_global(vm, "selectedCallee",
                                 vj_value_closure(second_closure)));
    for (int value = 0; value < 8; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callSelected", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 2);
    }

    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &stats));
    ASSERT_FALSE(stats.direct);
    ASSERT_FALSE(stats.monomorphic);
    ASSERT_TRUE(stats.polymorphic);
    ASSERT_TRUE(stats.hit_count > 0);
    ASSERT_TRUE(stats.miss_count > 0);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_nested_lightweight_calls_preserve_each_slot_window) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-nested-lightweight-slots");
    ASSERT_NE(mod, nullptr);

    const uint32_t inner_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t inner_name = bc_const_add_string(mod, "innerIncrement", 14);
    const BCFuncDef inner = {
        .name_idx = inner_name,
        .code_offset = inner_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - inner_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);

    const uint32_t middle_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t middle_name = bc_const_add_string(mod, "middleIncrement", 15);
    const BCFuncDef middle = {
        .name_idx = middle_name,
        .code_offset = middle_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - middle_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &middle), 1U);

    const uint32_t outer_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 1);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t outer_name = bc_const_add_string(mod, "outerIncrement", 14);
    const BCFuncDef outer = {
        .name_idx = outer_name,
        .code_offset = outer_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - outer_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &outer), 2U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (const char* name : {"innerIncrement", "middleIncrement", "outerIncrement"}) {
        for (int value = 0; value < 40; ++value) {
            VjValue argument = vj_value_int(value);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, name, &argument, 1, &result), VJ_RESULT_OK);
        }
    }
    VjValue argument = vj_value_int(7);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "outerIncrement", &argument, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 10);
    ASSERT_TRUE(vm->constant_caches[0].functions[0]->function->baseline_child_execution_count > 0);
    ASSERT_TRUE(vm->constant_caches[0].functions[1]->function->baseline_child_execution_count > 0);
    ASSERT_EQ(vm->baseline_generic_child_frame_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_BASELINE_INLINE");
}

TEST(vm_baseline_caller_preserves_frame_across_interpreted_callee) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-interpreted-callee");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op_u8(mod, BC_VARIANT_NEW, 0);
    // BC_VARIANT_NEW has_payload8, type_id32: an untyped tag-only variant.
    bc_emit_u16_raw(mod, 0);
    bc_emit_u16_raw(mod, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "makeObject", 10);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(callee_name));
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "callObjectMaker", 15);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callObjectMaker", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    }

    assert_tag_only_variant_result(vm, vm->constant_caches[0].functions[0]);
    VjFunction const* const interpreted =
        vm->constant_caches[0].functions[0]->function;
    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_EQ(interpreted->baseline_code, nullptr);
    ASSERT_TRUE(interpreted->baseline_compile_attempted);
    ASSERT_TRUE(interpreted->baseline_interpreter_bridge_count > 0);
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_writes_and_reads_array_index_in_machine_code) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-array-set");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_A_SET);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "setArrayElement", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 3,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(3);
    ASSERT_NE(array, nullptr);
    vj_array_push(array, vj_value_int(1));
    vj_array_push(array, vj_value_int(2));
    vj_array_push(array, vj_value_int(3));
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue arguments[3] = {
            vj_value_array(array),
            vj_value_int(-1),
            vj_value_int(invocation),
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "setArrayElement", arguments, 3, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(vj_baseline_shared_builtin_count(tiered->baseline_code), 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_direct_call_preserves_frame_across_interpreted_callee) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-direct-interpreted-callee");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op_u8(mod, BC_VARIANT_NEW, 0);
    // Keep the direct-call control on the same complete operand contract.
    bc_emit_u16_raw(mod, 0);
    bc_emit_u16_raw(mod, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "makeDirectObject", 16);
    BCFuncDef const callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "callDirectObjectMaker", 21);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callDirectObjectMaker", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 9);
    }

    assert_tag_only_variant_result(vm, vm->constant_caches[0].functions[0]);
    VjFunction const* const interpreted =
        vm->constant_caches[0].functions[0]->function;
    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_EQ(interpreted->baseline_code, nullptr);
    ASSERT_TRUE(interpreted->baseline_compile_attempted);
    ASSERT_TRUE(interpreted->baseline_interpreter_bridge_count > 0);
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_allocates_typed_object) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-typed-object");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:Thing:struct_2_id_123:first,second";
    const uint32_t type_index =
        bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "makeTypedObject", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeTypedObject", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_object(result));
        VjObject const* const object = vj_as_object(result);
        ASSERT_EQ(object->field_count, 2U);
        ASSERT_TRUE(object->field_names_shared);
        ASSERT_TRUE(object->fields_inline);
        ASSERT_EQ(object->field_names,
                  vm->constant_caches[0].object_types[type_index].field_names);
        ASSERT_NE(object->field_names, nullptr);
        ASSERT_NE(object->field_names[0], nullptr);
        ASSERT_NE(object->field_names[1], nullptr);
        ASSERT_EQ(std::strcmp(object->field_names[0]->chars, "first"), 0);
        ASSERT_EQ(std::strcmp(object->field_names[1]->chars, "second"), 0);
        if (invocation == 0) {
            VjString* const cached_first_name = object->field_names[0];
            VjString* const replacement = vj_string_new("renamed", 7);
            ASSERT_NE(replacement, nullptr);
            vj_object_set_field_name(const_cast<VjObject*>(object), 0, replacement);
            ASSERT_FALSE(object->field_names_shared);
            ASSERT_NE(object->field_names,
                      vm->constant_caches[0].object_types[type_index].field_names);
            ASSERT_EQ(object->field_names[0], replacement);
            ASSERT_EQ(vm->constant_caches[0].object_types[type_index].field_names[0],
                      cached_first_name);
        }
        vj_vm_release_returned_value(vm, result);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    const auto collections = vm->gc_collections;
    const auto executions = tiered->baseline_execution_count;
    vm->gc_next_threshold = 0;
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "makeTypedObject", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_object(result));
    ASSERT_EQ(vj_as_object(result)->field_count, 2U);
    ASSERT_EQ(tiered->baseline_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    ASSERT_EQ(tiered->mid_tier_execution_count, 0U);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&vj_as_object(result)->obj, vm));
    vj_vm_release_returned_value(vm, result);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_initializes_typed_object_field) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-typed-object-field");
    ASSERT_NE(mod, nullptr);

    const char* const descriptor =
        "test:Thing:struct_2_id_123:first,second";
    const uint32_t type_index =
        bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type_index));
    bc_emit_op(mod, BC_DUP);
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op_u16(mod, BC_O_SET, 1);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "initializeThing", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 3,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "initializeThing", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_preserves_runtime_type_identity) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-runtime-type-identity");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_TYPE_IS);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "hasRuntimeType", 14);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjString* text = nullptr;
    {
        VMAllocationScope const allocation_scope(vm);
        text = vj_string_new("vj", 2);
    }
    ASSERT_NE(text, nullptr);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&text->obj, vm));
    VjValue arguments[2] = {vj_value_string(text), vj_value_int(1)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "hasRuntimeType", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_TRUE(vj_as_bool(result));
    }
    arguments[1] = vj_value_int(0x1001);
    VjValue mismatch = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "hasRuntimeType", arguments, 2, &mismatch),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_bool(mismatch));
    ASSERT_FALSE(vj_as_bool(mismatch));

    VjFunction* const tiered =
        vm->constant_caches[0].functions[0]->function;
    auto checked_call = [&](int64_t type_id, bool expected) {
        arguments[1] = vj_value_int(type_id);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "hasRuntimeType", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), expected);
    };
    await_mid_tier_execution(tiered, [&] { checked_call(1, true); });
    const auto executions = tiered->mid_tier_execution_count;
    checked_call(0x1001, false);
    checked_call(1, true);
    ASSERT_EQ(tiered->mid_tier_execution_count, executions + 2U);
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_NE(tiered->mid_tier_code, nullptr);
    ASSERT_TRUE(tiered->mid_tier_execution_count > 0U);
    ASSERT_EQ(tiered->mid_tier_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_keeps_cold_throw_edge_interpretable) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-cold-throw-edge");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t normal_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_CONST_NULL);
    bc_emit_op(mod, BC_THROW);
    const uint32_t normal_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t normal_relative = static_cast<int32_t>(normal_offset) -
                                    static_cast<int32_t>(normal_patch + 2);
    ASSERT_TRUE(normal_relative >= INT16_MIN && normal_relative <= INT16_MAX);
    bc_patch_u16(mod, normal_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(normal_relative)));
    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "maybeThrow", 10);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjValue condition = vj_value_bool(false);
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "maybeThrow", &condition, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    }
    VjFunction* const tiered =
        vm->constant_caches[0].functions[0]->function;
    auto checked_normal_call = [&] {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "maybeThrow", &condition, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    };
    await_mid_tier_execution(tiered, checked_normal_call);
    const auto executions = tiered->mid_tier_execution_count;
    checked_normal_call();
    ASSERT_EQ(tiered->mid_tier_execution_count, executions + 1U);
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_NE(tiered->mid_tier_code, nullptr);
    ASSERT_TRUE(tiered->mid_tier_execution_count > 0U);
    ASSERT_EQ(tiered->mid_tier_deopt_count, 0U);

    condition = vj_value_bool(true);
    VjValue ignored = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "maybeThrow", &condition, 1, &ignored),
              VJ_RESULT_UNCAUGHT_EXCEPTION);
    ASSERT_EQ(tiered->mid_tier_deopt_count, 1U);
    ASSERT_EQ(tiered->mid_tier_execution_count, executions + 1U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_allocates_array) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-array-allocation");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_A_NEW, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "makeArray", 9);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue size = vj_value_int(3);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeArray", &size, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(result));
        ASSERT_EQ(vj_as_array(result)->count, 3U);
        vj_vm_release_returned_value(vm, result);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    const auto collections = vm->gc_collections;
    const auto executions = tiered->baseline_execution_count;
    vm->gc_next_threshold = 0;
    VjValue size = vj_value_int(3);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "makeArray", &size, 1, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_array(result));
    ASSERT_EQ(vj_as_array(result)->count, 3U);
    ASSERT_EQ(tiered->baseline_execution_count, executions + 1U);
    ASSERT_TRUE(vm->gc_collections > collections);
    ASSERT_EQ(tiered->mid_tier_execution_count, 0U);
    ASSERT_TRUE(vj::vm::vj_gc_object_owned_by_impl(&vj_as_array(result)->obj, vm));
    vj_vm_release_returned_value(vm, result);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_reads_array_index_without_interpreter_bridge) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-array-index");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "arrayElement", 12);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(3);
    ASSERT_NE(array, nullptr);
    vj_array_push(array, vj_value_int(1));
    vj_array_push(array, vj_value_int(2));
    vj_array_push(array, vj_value_int(3));
    VjValue arguments[2] = {vj_value_array(array), vj_value_int(-1)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "arrayElement", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 3);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(vj_baseline_shared_builtin_count(tiered->baseline_code), 0U);

    arguments[1] = vj_value_bool(false);
    VjValue ignored = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "arrayElement", arguments, 2, &ignored),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(tiered->baseline_deopt_count, 1U);
    vj_vm_clear_error(vm);

    VjString* const text = vj_string_new("vj", 2);
    ASSERT_NE(text, nullptr);
    arguments[0] = vj_value_string(text);
    arguments[1] = vj_value_int(-1);
    VjValue character = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "arrayElement", arguments, 2, &character),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(character));
    ASSERT_EQ(vj_as_string(character)->length, 1U);
    ASSERT_EQ(vj_as_string(character)->chars[0], 'j');
    ASSERT_EQ(tiered->baseline_deopt_count, 2U);
    vj_vm_release_returned_value(vm, character);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_direct_array_inline_preserves_caller_local) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-direct-array-inline-local");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 3);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op(mod, BC_THROW);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "getAt", 5);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "directArrayInlineLocal";
    const uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 3,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(1);
    ASSERT_NE(array, nullptr);
    vj_array_push(array, vj_value_int(5));
    VjValue arguments[3] = {
        vj_value_array(array), vj_value_int(0), vj_value_int(7)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 3, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 12);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(tiered->baseline_code, 0, &stats));
    ASSERT_TRUE(stats.inlined);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_dynamic_array_inline_preserves_call_window) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-dynamic-array-inline-window");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 3);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op(mod, BC_THROW);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "dynamicGetAt";
    const uint32_t callee_name = bc_const_add_string(
        mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_3);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const char* const caller_label = "dynamicArrayInlineWindow";
    const uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 4,
        .param_count = 4,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjFunction* const callee_function =
        vm->constant_caches[0].functions[0]->function;
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(callee_function, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(1);
    ASSERT_NE(array, nullptr);
    vj_array_push(array, vj_value_int(5));
    VjValue arguments[4] = {
        vj_value_function(callee_function), vj_value_array(array),
        vj_value_int(0), vj_value_int(7)};
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue target_arguments[2] = {
            vj_value_array(array), vj_value_int(0)};
        VjValue target_result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, callee_label, target_arguments, 2, &target_result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(target_result));
        ASSERT_EQ(vj_as_int(target_result), 5);
    }
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 4, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 12);
    }

    ASSERT_NE(caller_function->baseline_code, nullptr);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &stats));
    ASSERT_TRUE(stats.inlined);
    ASSERT_FALSE(stats.direct);
    ASSERT_EQ(caller_function->baseline_deopt_count, 0U);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_osr_dynamic_array_inline_preserves_loop_state) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-osr-dynamic-array-inline");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CMP_LT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 3);
    bc_emit_op_u8(mod, BC_CONST_I8, 9);
    bc_emit_op(mod, BC_THROW);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_A_GET);
    bc_emit_op(mod, BC_RETURN);
    const char* const callee_label = "osrDynamicGetAt";
    const uint32_t callee_name = bc_const_add_string(
        mod, callee_label, std::strlen(callee_label));
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    const uint32_t loop_offset = caller_offset;
    bc_emit_op(mod, BC_LOAD_LOCAL_3);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CMP_GT);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const uint32_t exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_3);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_STORE_LOCAL_3);
    const uint32_t jump_opcode = static_cast<uint32_t>(mod->code_size);
    const int32_t backedge = static_cast<int32_t>(loop_offset) -
                             static_cast<int32_t>(jump_opcode + 3);
    ASSERT_TRUE(backedge >= INT16_MIN && backedge <= INT16_MAX);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(backedge));
    const uint32_t exit_offset = static_cast<uint32_t>(mod->code_size);
    const int32_t exit_relative = static_cast<int32_t>(exit_offset) -
                                  static_cast<int32_t>(exit_patch + 2);
    ASSERT_TRUE(exit_relative >= INT16_MIN && exit_relative <= INT16_MAX);
    bc_patch_u16(mod, exit_patch,
                 static_cast<uint16_t>(static_cast<int16_t>(exit_relative)));
    bc_emit_op_u8(mod, BC_LOAD_LOCAL, 4);
    bc_emit_op(mod, BC_RETURN);

    const char* const caller_label = "osrDynamicArrayInline";
    const uint32_t caller_name = bc_const_add_string(
        mod, caller_label, std::strlen(caller_label));
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 3,
        .max_locals = 5,
        .param_count = 5,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjFunction* const callee_function =
        vm->constant_caches[0].functions[0]->function;
    VjFunction* const caller_function =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(callee_function, nullptr);
    ASSERT_NE(caller_function, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjArray* const array = vj_array_new(1);
    ASSERT_NE(array, nullptr);
    vj_array_push(array, vj_value_int(5));
    VjValue arguments[5] = {
        vj_value_function(callee_function), vj_value_array(array),
        vj_value_int(0), vj_value_int(40), vj_value_int(7)};
    VjValue warm_arguments[5] = {
        vj_value_function(callee_function), vj_value_array(array),
        vj_value_int(0), vj_value_int(1), vj_value_int(7)};
    for (int invocation = 0; invocation < 8; ++invocation) {
        VjValue warm_result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, caller_label, warm_arguments, 5,
                             &warm_result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(warm_result));
        ASSERT_EQ(vj_as_int(warm_result), 7);
    }
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, caller_label, arguments, 5, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 7);

    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_TRUE(caller_function->baseline_osr_execution_count > 0U);
    ASSERT_EQ(caller_function->baseline_deopt_count, 0U);
    VjBaselineCallSiteStats stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &stats));
    ASSERT_TRUE(stats.inlined);
    ASSERT_FALSE(stats.direct);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_global_binding_cache_survives_table_growth) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "counter", vj_value_int(1)));

    BCModule* mod = bc_module_create("baseline-global-binding-cache");
    ASSERT_NE(mod, nullptr);
    const uint32_t counter_name = bc_const_add_string(mod, "counter", 7);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(counter_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_DUP);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(counter_name));
    bc_emit_op(mod, BC_RETURN);
    const uint32_t function_name = bc_const_add_string(mod, "incrementGlobal", 15);
    BCFuncDef const function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "incrementGlobal", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), invocation + 2);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    VjGlobalBindingCache const* binding =
        &vm->constant_caches[0].global_bindings[counter_name];
    ASSERT_EQ(binding->generation, vm->globals.generation);
    ASSERT_TRUE(binding->slot < vm->globals.capacity);
    ASSERT_NE(vm->globals.entries[binding->slot].name, nullptr);
    ASSERT_EQ(strcmp(vm->globals.entries[binding->slot].name->chars, "counter"), 0);
    ASSERT_NE(binding->cell, nullptr);
    VjValue* const stable_cell = binding->cell;

    const uint64_t generation_before_growth = vm->globals.generation;
    const size_t capacity_before_growth = vm->globals.capacity;
    for (size_t index = 0; vm->globals.capacity == capacity_before_growth;
         ++index) {
        char name[48]{};
        snprintf(name, sizeof(name), "bindingGrowth%zu", index);
        ASSERT_TRUE(vj_vm_define_global(vm, name, vj_value_int(index)));
    }
    ASSERT_TRUE(vm->globals.generation > generation_before_growth);
    ASSERT_TRUE(vj_vm_set_global(vm, "counter", vj_value_int(100)));

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "incrementGlobal", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 101);
    ASSERT_EQ(binding->generation, generation_before_growth);
    ASSERT_NE(binding->generation, vm->globals.generation);
    ASSERT_EQ(binding->cell, stable_cell);
    ASSERT_TRUE(vj_is_int(*binding->cell));
    ASSERT_EQ(vj_as_int(*binding->cell), 101);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_dynamic_call_executes_synchronous_native_once) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    g_baseline_native_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_vm_register_native(vm, "baselineCountOnce",
                                      baseline_counting_native, 1));

    BCModule* mod = bc_module_create("baseline-dynamic-call-deopt");
    ASSERT_NE(mod, nullptr);
    const uint32_t callee_name =
        bc_const_add_string(mod, "baselineCountOnce", 17);
    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(callee_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "callNativeOnce", 14);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callNativeOnce", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);
    ASSERT_EQ(g_baseline_native_calls.load(std::memory_order_relaxed), 40);
    VjBaselineCallSiteStats native_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(tiered->baseline_code, 0,
                                            &native_stats));
    ASSERT_TRUE(native_stats.monomorphic);
    ASSERT_FALSE(native_stats.polymorphic);
    ASSERT_TRUE(native_stats.miss_count > 0);
    ASSERT_TRUE(native_stats.hit_count > 0);
    VjValue cached_native_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "baselineCountOnce", &cached_native_value));
    ASSERT_TRUE(vj_is_obj(cached_native_value));
    VjObj* const cached_native = vj_as_obj(cached_native_value);
    ASSERT_TRUE(vj_vm_set_global(vm, "baselineCountOnce", vj_value_null()));
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(cached_native, VJ_OBJ_NATIVE));

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_dynamic_call_records_feedback_without_existing_profile) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_register_native(vm, "baselineFeedbackTarget",
                                      baseline_counting_native, 1));

    BCModule* mod = bc_module_create("baseline-call-feedback-first-use");
    ASSERT_NE(mod, nullptr);
    const uint32_t target_name =
        bc_const_add_string(mod, "baselineFeedbackTarget", 22);
    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<uint16_t>(target_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "feedbackCaller", 14);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    ASSERT_EQ(closure->function->runtime_profile, nullptr);
    VjBaselineCode* const code =
        vj_baseline_compile(mod, &caller, nullptr);
    ASSERT_NE(code, nullptr);
    closure->function->baseline_code = code;

    VjValue slots[3] = {vj_value_int(73), vj_value_null(), vj_value_null()};
    VjValue result = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 1;
    frame.slot_capacity = 3;
    frame.stack_top = 1;
    frame.result = &result;
    frame.bytecode_offset = caller_offset;
    frame.vm = vm;
    frame.closure = closure;
    ASSERT_TRUE(vj_baseline_execute(code, &frame));
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 73);

    VjRuntimeFunctionFeedback const* const feedback =
        closure->function->runtime_profile;
    ASSERT_NE(feedback, nullptr);
    const VjRuntimeOperationFeedback* const call_feedback =
        vj_runtime_feedback_get_operation(feedback, call_offset);
    ASSERT_NE(call_feedback, nullptr);
    ASSERT_EQ(call_feedback->site_kind, VJ_RUNTIME_FEEDBACK_SITE_CALL);
    ASSERT_EQ(call_feedback->observation_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.observation_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.target_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.targets[0].kind,
              VJ_RUNTIME_CALL_TARGET_NATIVE);
    ASSERT_EQ(call_feedback->call_targets.targets[0].native->function,
              baseline_counting_native);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_baseline_conditional_branch_records_feedback) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-conditional-branch-feedback");
    ASSERT_NE(mod, nullptr);

    const std::uint32_t function_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const std::uint32_t branch_offset =
        static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 2);
    bc_emit_op(mod, BC_CONST_TRUE);
    bc_emit_op(mod, BC_RETURN);
    bc_emit_op(mod, BC_CONST_FALSE);
    bc_emit_op(mod, BC_RETURN);
    const std::uint32_t name_index =
        bc_const_add_string(mod, "branchFeedback", 14);
    const BCFuncDef definition = {
        .name_idx = name_index,
        .code_offset = function_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - function_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(closure, nullptr);
    VjBaselineCode* const code = vj_baseline_compile(mod, &definition, nullptr);
    ASSERT_NE(code, nullptr);
    closure->function->baseline_code = code;

    for (const bool condition : {true, false}) {
        VjValue argument = vj_value_bool(condition);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "branchFeedback", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), condition);
    }
    VjRuntimeFunctionFeedback const* const feedback =
        closure->function->runtime_profile;
    ASSERT_NE(feedback, nullptr);
    const VjRuntimeOperationFeedback* const branch =
        vj_runtime_feedback_get_operation(feedback, branch_offset);
    ASSERT_NE(branch, nullptr);
    ASSERT_EQ(branch->site_kind, VJ_RUNTIME_FEEDBACK_SITE_BRANCH);
    ASSERT_EQ(branch->observation_count, 2U);
    ASSERT_EQ(branch->taken_count, 1U);
    ASSERT_EQ(branch->not_taken_count, 1U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_baseline_direct_call_records_feedback_without_existing_profile) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-direct-call-feedback-first-use");
    ASSERT_NE(mod, nullptr);

    const uint32_t target_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t target_name = bc_const_add_string(mod, "directIdentity", 14);
    const BCFuncDef target = {
        .name_idx = target_name,
        .code_offset = target_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - target_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &target), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const uint32_t call_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name = bc_const_add_string(mod, "directCaller", 12);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const closure = vm->constant_caches[0].functions[1];
    ASSERT_NE(closure, nullptr);
    ASSERT_EQ(closure->function->runtime_profile, nullptr);
    VjBaselineCode* const code = vj_baseline_compile(mod, &caller, nullptr);
    ASSERT_NE(code, nullptr);
    closure->function->baseline_code = code;

    VjValue argument = vj_value_int(91);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "directCaller", &argument, 1, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 91);

    VjRuntimeFunctionFeedback const* const feedback =
        closure->function->runtime_profile;
    ASSERT_NE(feedback, nullptr);
    const VjRuntimeOperationFeedback* const call_feedback =
        vj_runtime_feedback_get_operation(feedback, call_offset);
    ASSERT_NE(call_feedback, nullptr);
    ASSERT_EQ(call_feedback->site_kind, VJ_RUNTIME_FEEDBACK_SITE_CALL);
    ASSERT_EQ(call_feedback->observation_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.observation_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.target_count, 1U);
    ASSERT_EQ(call_feedback->call_targets.targets[0].kind,
              VJ_RUNTIME_CALL_TARGET_CLOSURE);
    ASSERT_EQ(call_feedback->call_targets.targets[0].function_index, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_baseline_folds_guarded_native_forwarding_wrapper) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    g_baseline_native_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_vm_register_native(vm, "forwardingNative",
                                      baseline_counting_native, 1));

    BCModule* mod = bc_module_create("baseline-native-forwarding-wrapper");
    ASSERT_NE(mod, nullptr);
    const uint32_t native_name =
        bc_const_add_string(mod, "forwardingNative", 16);

    const uint32_t wrapper_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(native_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t wrapper_name =
        bc_const_add_string(mod, "nativeForwarder", 15);
    BCFuncDef const wrapper = {
        .name_idx = wrapper_name,
        .code_offset = wrapper_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - wrapper_offset,
        .max_stack = 2,
        .max_locals = 3,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &wrapper), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name =
        bc_const_add_string(mod, "callNativeForwarder", 19);
    BCFuncDef const caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    // The caller may be promoted before the wrapper has executed its own
    // body. Compile only the wrapper and probe its immutable forwarding plan
    // while the wrapper call-site feedback is still empty. The current global
    // native binding is sufficient to prove the first optimized caller's
    // target; later rebinding remains guarded by the same load.
    VjClosure* const wrapper_closure = vm->constant_caches[0].functions[0];
    ASSERT_NE(wrapper_closure, nullptr);
    VjFunction* const wrapper_runtime = wrapper_closure->function;
    ASSERT_NE(wrapper_runtime, nullptr);
    const char* rejection_reason = nullptr;
    VjBaselineCode* const wrapper_probe = vj_baseline_compile(
        mod, bc_func_get(mod, 0), &rejection_reason);
    ASSERT_NE(wrapper_probe, nullptr);
    wrapper_runtime->baseline_code = wrapper_probe;
    VjBaselineFrame probe_frame{};
    probe_frame.module = mod;
    probe_frame.vm = vm;
    probe_frame.closure = wrapper_closure;
    ASSERT_NE(vj_baseline_forwarding_native_target_impl(
                  &probe_frame, wrapper_closure, 1), nullptr);
    wrapper_runtime->baseline_code = nullptr;
    vj_baseline_destroy(wrapper_probe);

    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callNativeForwarder", &argument, 1,
                             &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value);
    }
    ASSERT_EQ(g_baseline_native_calls.load(std::memory_order_relaxed), 40);

    VjFunction const* caller_function =
        vm->constant_caches[0].functions[1]->function;
    VjFunction const* wrapper_function =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_NE(wrapper_function->baseline_code, nullptr);
    VjBaselineCallSiteStats caller_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &caller_stats));
    ASSERT_TRUE(caller_stats.forwarded_native_count > 0U);
    ASSERT_TRUE(wrapper_function->baseline_child_execution_count <= 1U);

    ASSERT_TRUE(vj_vm_set_global(vm, "forwardingNative", vj_value_null()));
    VjValue argument = vj_value_int(41);
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "callNativeForwarder", &argument, 1, &result),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(g_baseline_native_calls.load(std::memory_order_relaxed), 40);

    // Baseline admission can schedule asynchronous mid-tier work. The VM
    // owns the worker join and must therefore be destroyed before the
    // externally-owned bytecode module.
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_folds_native_predicate_wrapper) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    g_baseline_native_calls.store(0, std::memory_order_relaxed);
    ASSERT_TRUE(vj_vm_register_native(vm, "predicateNative",
                                      baseline_counting_native, 1));

    BCModule* mod = bc_module_create("baseline-native-predicate-wrapper");
    ASSERT_NE(mod, nullptr);
    const uint32_t native_name =
        bc_const_add_string(mod, "predicateNative", 15);

    const uint32_t wrapper_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(native_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_STORE_LOCAL_3);
    bc_emit_op(mod, BC_LOAD_LOCAL_3);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CMP_GT);
    bc_emit_op_u8(mod, BC_STORE_LOCAL, 4);
    bc_emit_op_u8(mod, BC_LOAD_LOCAL, 4);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t wrapper_name =
        bc_const_add_string(mod, "nativePredicate", 15);
    const BCFuncDef wrapper = {
        .name_idx = wrapper_name,
        .code_offset = wrapper_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - wrapper_offset,
        .max_stack = 2,
        .max_locals = 5,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &wrapper), 0U);

    const uint32_t caller_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t caller_name =
        bc_const_add_string(mod, "callNativePredicate", 19);
    const BCFuncDef caller = {
        .name_idx = caller_name,
        .code_offset = caller_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - caller_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int value = -2; value <= 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "callNativePredicate", &argument, 1,
                             &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), value > 0);
    }
    ASSERT_EQ(g_baseline_native_calls.load(std::memory_order_relaxed), 43);

    VjFunction const* caller_function =
        vm->constant_caches[0].functions[1]->function;
    VjFunction const* wrapper_function =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(caller_function->baseline_code, nullptr);
    ASSERT_NE(wrapper_function->baseline_code, nullptr);
    VjBaselineCallSiteStats caller_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0,
                                            &caller_stats));
    ASSERT_TRUE(caller_stats.forwarded_native_count > 0U);
    ASSERT_TRUE(wrapper_function->baseline_child_execution_count <= 1U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_reuses_gc_rooted_string_constant) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-string-constant");
    ASSERT_NE(mod, nullptr);

    const uint32_t literal = bc_const_add_string(mod, "baseline-value", 14);
    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_S_NEW, static_cast<uint16_t>(literal));
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "baselineString", 14);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjString* cached = nullptr;
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "baselineString", nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        if (!cached) cached = vj_as_string(result);
        ASSERT_EQ(vj_as_string(result), cached);
        vj_vm_release_returned_value(vm, result);
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    vj_vm_collect_garbage(vm);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "baselineString", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));
    ASSERT_EQ(vj_as_string(result), cached);
    ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "baseline-value"), 0);
    vj_vm_release_returned_value(vm, result);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_executes_closure_with_closed_upvalue) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-closed-upvalue");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u8(mod, BC_STORE_CAPTURE, 0);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "addCaptured", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* captured_function_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, mod, 0);
    ASSERT_NE(captured_function_closure, nullptr);
    VjFunction* captured_function = captured_function_closure->function;
    ASSERT_NE(captured_function, nullptr);
    captured_function->upvalue_count = 1;
    VjClosure* captured_closure = nullptr;
    VjUpvalue* captured = nullptr;
    {
        VMAllocationScope allocation_scope(vm);
        captured_closure = vj_closure_new(captured_function);
        ASSERT_NE(captured_closure, nullptr);
        captured = vj_upvalue_new(nullptr);
        ASSERT_NE(captured, nullptr);
        captured->closed = vj_value_int(10);
        captured->is_closed = true;
        captured_closure->upvalues[0] = captured;
    }
    ASSERT_TRUE(vj_vm_push(vm, vj_value_closure(captured_closure)));

    int64_t expected = 10;
    for (int value = 0; value < 40; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call_value(vm, vj_value_closure(captured_closure),
                                   &argument, 1, &result),
                  VJ_RESULT_OK);
        expected += value;
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), expected);
    }

    ASSERT_NE(captured_function->baseline_code, nullptr);
    ASSERT_TRUE(captured_function->baseline_execution_count > 0);
    ASSERT_EQ(captured_function->baseline_deopt_count, 0U);
    ASSERT_EQ(captured_function->baseline_bailout_count, 0U);
    ASSERT_TRUE(captured->is_closed);
    ASSERT_TRUE(vj_is_int(captured->closed));
    ASSERT_EQ(vj_as_int(captured->closed), expected);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

static void assert_mid_tier_open_local_mutation(bool direct_bridge) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    BCModule* mod = bc_module_create("mid-tier-open-local-mutation");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u8(mod, BC_STORE_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN_VOID);
    const BCFuncDef inner = {
        .name_idx = bc_const_add_string(mod, "advanceCaptured", 15),
        .code_offset = 0, .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 2, .max_locals = 0, .param_count = 0,
        .return_type = 0, .flags = BC_FUNC_FLAG_CLOSURE, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);
    BCFuncDef bridge{};
    if (direct_bridge) {
        bridge.name_idx = bc_const_add_string(mod, "invokeCaptured", 14);
        bridge.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CALL, 0);
        bc_emit_op(mod, BC_RETURN);
        bridge.code_size = static_cast<uint32_t>(mod->code_size) - bridge.code_offset;
        bridge.max_stack = 1;
        bridge.max_locals = 1;
        bridge.param_count = 1;
        ASSERT_EQ(bc_func_add(mod, &bridge), 1U);
    }
    const uint32_t outer_index = direct_bridge ? 2U : 1U;
    const auto start = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    for (int call = 0; call < 40; ++call) {
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_CLOSURE_NEW);
        bc_emit_u16_raw(mod, 0);
        bc_emit_u8_raw(mod, 1);
        bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
        if (direct_bridge) {
            bc_emit_op_u32(mod, BC_CALL_W, 1);
            bc_emit_u8_raw(mod, 1);
        } else {
            bc_emit_op_u8(mod, BC_CALL, 0);
        }
        bc_emit_op(mod, BC_POP);
    }
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef outer = {
        .name_idx = bc_const_add_string(mod, "advanceLocal", 12),
        .code_offset = start,
        .code_size = static_cast<uint32_t>(mod->code_size) - start,
        .max_stack = 1, .max_locals = 400, .param_count = 1,
        .return_type = 0, .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &outer), outer_index);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, outer_index)->function;
    // Establish that the bytecode and open-capture mutation are valid before
    // demanding optimized execution of the same function below.
    vm->mid_tier_enabled = false;
    VjValue control_argument = vj_value_int(41);
    VjValue control_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "advanceLocal", &control_argument, 1,
                          &control_result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(control_result));
    ASSERT_EQ(vj_as_int(control_result), 81);
    ASSERT_EQ(vm->stack.open_upvalues, nullptr);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, outer_index);
    const char* rejection = nullptr;
    auto* code = vj_mid_tier_compile(mod, outer_index, profile, &rejection);
    if (!code) {
        std::fprintf(stderr, "closure compilation rejected: %s\n",
                     rejection ? rejection : "unspecified");
    }
    ASSERT_NE(code, nullptr);
    function->mid_tier_code = code;
    auto* inner_function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    auto* inner_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    inner_function->mid_tier_code = vj_mid_tier_compile(mod, 0, inner_profile, &rejection);
    if (!inner_function->mid_tier_code) {
        std::fprintf(stderr, "capture access rejected: %s\n",
                     rejection ? rejection : "unspecified");
    }
    ASSERT_NE(inner_function->mid_tier_code, nullptr);
    VjFunction* bridge_function = nullptr;
    uint64_t bridge_executions = 0;
    if (direct_bridge) {
        bridge_function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
        if (!bridge_function->baseline_code)
            bridge_function->baseline_code = vj_baseline_compile(mod, &bridge, nullptr);
        ASSERT_NE(bridge_function->baseline_code, nullptr);
        bridge_executions = bridge_function->baseline_child_execution_count;
    }
    vm->mid_tier_enabled = true;
    for (int value : {41, 99}) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "advanceLocal", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), value + 40);
        ASSERT_EQ(vm->stack.open_upvalues, nullptr);
    }
    ASSERT_EQ(function->mid_tier_execution_count, 2U);
    ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    ASSERT_EQ(inner_function->mid_tier_execution_count, 80U);
    ASSERT_EQ(inner_function->mid_tier_deopt_count, 0U);
    if (direct_bridge) {
        ASSERT_EQ(bridge_function->baseline_child_execution_count - bridge_executions, 80U);
        ASSERT_EQ(bridge_function->baseline_deopt_count, 0U);
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_closure_creation_preserves_open_local_mutation) {
    assert_mid_tier_open_local_mutation(false);
    assert_mid_tier_open_local_mutation(true);
}

static void assert_mid_tier_returned_closure_branch(bool dynamic_index) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    BCModule* mod = bc_module_create("mid-tier-branch-capture");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef inner = {
        .name_idx = bc_const_add_string(mod, "readBranch", 10),
        .code_offset = 0, .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 1, .max_locals = 0, .param_count = 0,
        .return_type = 0, .flags = BC_FUNC_FLAG_CLOSURE, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);
    const auto start = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 6);
    bc_emit_op_u8(mod, BC_CONST_I8, 11);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    bc_emit_op_u16(mod, BC_JUMP, 3);
    bc_emit_op_u8(mod, BC_CONST_I8, 22);
    bc_emit_op(mod, BC_STORE_LOCAL_0);
    if (dynamic_index) bc_emit_op(mod, BC_LOAD_LOCAL_2);
    else bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CLOSURE_NEW);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef outer = {
        .name_idx = bc_const_add_string(mod, "makeBranch", 10),
        .code_offset = start,
        .code_size = static_cast<uint32_t>(mod->code_size) - start,
        .max_stack = 1, .max_locals = 3, .param_count = 3,
        .return_type = 0, .flags = BC_FUNC_FLAG_EXPORTED, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &outer), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
    for (bool optimized : {false, true}) {
        if (optimized) {
            function->mid_tier_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
            ASSERT_NE(function->mid_tier_code, nullptr);
        }
        for (bool branch : {true, false}) {
            VjValue arguments[] = {vj_value_int(99), vj_value_bool(branch), vj_value_int(0)};
            VjValue closure = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "makeBranch", arguments, 3, &closure), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_closure(closure));
            ASSERT_TRUE(vj_as_closure(closure)->upvalues[0]->is_closed);
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call_value(vm, closure, nullptr, 0, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            if (vj_as_int(result) != (branch ? 11 : 22)) {
                std::fprintf(stderr, "branch capture: optimized=%d branch=%d actual=%lld\n",
                             optimized, branch, static_cast<long long>(vj_as_int(result)));
            }
            ASSERT_EQ(vj_as_int(result), branch ? 11 : 22);
            vj_vm_release_returned_value(vm, closure);
            ASSERT_EQ(vm->stack.open_upvalues, nullptr);
        }
    }
    ASSERT_EQ(function->mid_tier_execution_count, 2U);
    ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(mid_tier_returned_closure_preserves_branch_capture) {
    assert_mid_tier_returned_closure_branch(false);
    assert_mid_tier_returned_closure_branch(true);
}

TEST(mid_tier_inherited_closed_capture_survives_gc) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    BCModule* mod = bc_module_create("mid-tier-inherited-capture-gc");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    const BCFuncDef reader = {
        .name_idx = bc_const_add_string(mod, "readPayload", 11),
        .code_offset = 0, .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 1, .max_locals = 0, .param_count = 0,
        .return_type = 0, .flags = BC_FUNC_FLAG_CLOSURE, .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &reader), 0U);
    for (uint32_t index : {1U, 2U}) {
        const auto start = static_cast<uint32_t>(mod->code_size);
        if (index == 1U) bc_emit_op_u8(mod, BC_CONST_I8, 0);
        else bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_CLOSURE_NEW);
        bc_emit_u16_raw(mod, static_cast<uint16_t>(index - 1));
        bc_emit_u8_raw(mod, 1);
        bc_emit_u8_raw(mod, index == 1U ? BC_CAPTURE_UPVALUE : BC_CAPTURE_CLOSED);
        bc_emit_op(mod, BC_RETURN);
        BCFuncDef factory{};
        factory.name_idx = bc_const_add_string(mod, index == 1U ? "inherit" : "enclose", 7);
        factory.code_offset = start;
        factory.code_size = static_cast<uint32_t>(mod->code_size) - start;
        factory.max_stack = 1;
        factory.max_locals = index == 2U ? 1 : 0;
        factory.param_count = factory.max_locals;
        factory.flags = index == 1U ? BC_FUNC_FLAG_CLOSURE : BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &factory), index);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    auto* manager = vj_runtime_feedback_manager_create();
    for (uint32_t index : {0U, 1U, 2U}) {
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index);
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
        const char* rejection = nullptr;
        function->mid_tier_code = vj_mid_tier_compile(mod, index, profile, &rejection);
        if (!function->mid_tier_code) {
            std::fprintf(stderr, "capture factory %u rejected: %s\n", index,
                         rejection ? rejection : "unspecified");
        }
        ASSERT_NE(function->mid_tier_code, nullptr);
    }
    VjValue leaves[] = {vj_value_null(), vj_value_null()};
    const char* payloads[] = {"alpha", "bravo"};
    for (size_t index = 0; index < 2; ++index) {
        VjString* payload = vj_string_new(payloads[index], 5);
        ASSERT_NE(payload, nullptr);
        VjValue argument = vj_value_string(payload);
        VjValue parent = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "enclose", &argument, 1, &parent), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_closure(parent));
        auto* cell = vj_as_closure(parent)->upvalues[0];
        ASSERT_TRUE(cell->is_closed);
        vj_vm_collect_garbage(vm);
        ASSERT_EQ(vj_vm_call_value(vm, parent, nullptr, 0, &leaves[index]), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_closure(leaves[index]));
        ASSERT_EQ(vj_as_closure(leaves[index])->upvalues[0], cell);
        vj_vm_release_returned_value(vm, parent);
        vj_vm_collect_garbage(vm);
    }
    ASSERT_NE(vj_as_closure(leaves[0])->upvalues[0], vj_as_closure(leaves[1])->upvalues[0]);
    for (size_t index = 0; index < 2; ++index) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call_value(vm, leaves[index], nullptr, 0, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, payloads[index]), 0);
        vj_vm_release_returned_value(vm, result);
        vj_vm_release_returned_value(vm, leaves[index]);
    }
    for (uint32_t index : {0U, 1U, 2U}) {
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
        ASSERT_EQ(function->mid_tier_execution_count, 2U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    }
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

static VjValue grow_capture_stack_and_collect(int, VjValue*) {
    VjVM* vm = vj_vm_current();
    ASSERT_NE(vm, nullptr);
    const size_t depth = vj_stack_depth(&vm->stack);
    const size_t capacity = vm->stack.value_stack.capacity;
    const uintptr_t original = reinterpret_cast<uintptr_t>(vm->stack.value_stack.values);
    ASSERT_NE(vm->stack.open_upvalues, nullptr);
    std::printf("    capture growth entry: depth=%zu capacity=%zu\n", depth, capacity);
    const size_t target_depth = capacity < VJ_STACK_MAX ? capacity + 1 : depth + 16;
    for (size_t index = depth; index < target_depth; ++index)
        ASSERT_TRUE(vj_stack_push(&vm->stack, vj_value_null()));
    ASSERT_TRUE(capacity == VJ_STACK_MAX || vm->stack.value_stack.capacity > capacity);
    const uintptr_t current = reinterpret_cast<uintptr_t>(vm->stack.value_stack.values);
    for (VjUpvalue* cell = vm->stack.open_upvalues; cell; cell = cell->next) {
        const uintptr_t location = reinterpret_cast<uintptr_t>(cell->location);
        ASSERT_TRUE(location >= current);
        ASSERT_TRUE(location < current + vm->stack.value_stack.capacity * sizeof(VjValue));
    }
    const size_t collections = vm->gc_collections;
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vm->gc_collections > collections);
    while (vj_stack_depth(&vm->stack) > depth) vj_stack_pop(&vm->stack);
    std::printf("    capture stack capacity %zu -> %zu; relocated=%s\n", capacity,
                vm->stack.value_stack.capacity, current != original ? "yes" : "no");
    return vj_value_null();
}

TEST(mid_tier_open_heap_capture_survives_stack_growth_and_gc) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    vm->mid_tier_enabled = false;
    auto* native = new_native_owned_by_vm(
        vm, "stressCaptureStack", 0, grow_capture_stack_and_collect);
    ASSERT_NE(native, nullptr);
    ASSERT_TRUE(vj_vm_set_global(vm, "stressCaptureStack", vj_value_obj(&native->obj)));
    BCModule* mod = bc_module_create("mid-tier-capture-growth-gc");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef reader{};
    reader.name_idx = bc_const_add_string(mod, "readHeap", 8);
    reader.code_size = static_cast<uint32_t>(mod->code_size);
    reader.max_stack = 1;
    reader.flags = BC_FUNC_FLAG_CLOSURE;
    ASSERT_EQ(bc_func_add(mod, &reader), 0U);
    const auto start = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CLOSURE_NEW);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<uint16_t>(bc_const_add_string(mod, "stressCaptureStack", 18)));
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef outer{};
    outer.name_idx = bc_const_add_string(mod, "retainHeap", 10);
    outer.code_offset = start;
    outer.code_size = static_cast<uint32_t>(mod->code_size) - start;
    outer.max_stack = 1;
    outer.max_locals = 2;
    outer.param_count = 1;
    outer.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &outer), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    for (bool optimized : {false, true}) {
        if (optimized) {
            for (uint32_t index : {0U, 1U}) {
                auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index);
                auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
                function->mid_tier_code = vj_mid_tier_compile(mod, index, profile, nullptr);
                ASSERT_NE(function->mid_tier_code, nullptr);
            }
            vm->mid_tier_enabled = true;
        }
        VjValue argument = vj_value_string(vj_string_new("rooted-capture", 14));
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "retainHeap", &argument, 1, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_string(result));
        ASSERT_EQ(std::strcmp(vj_as_string(result)->chars, "rooted-capture"), 0);
        ASSERT_EQ(vm->stack.open_upvalues, nullptr);
        vj_vm_release_returned_value(vm, result);
    }
    for (uint32_t index : {0U, 1U}) {
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
        ASSERT_EQ(function->mid_tier_execution_count, 1U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

static VjValue observe_capture_error_tier(int, VjValue*) {
    auto* vm = vj_vm_current();
    auto* frame = vm ? vm->active_baseline_frame : nullptr;
    return vj_value_bool(frame && frame->closure &&
                         frame->closure->function->mid_tier_code != nullptr);
}

TEST(mid_tier_invalid_capture_does_not_replay_prior_effects) {
    for (bool optimized : {false, true}) {
        for (VjValue invalid : {vj_value_int(-1), vj_value_int(2), vj_value_bool(true)}) {
            VjVM* vm = vj_vm_create();
            ASSERT_NE(vm, nullptr);
            vm->mid_tier_enabled = false;
            ASSERT_TRUE(vj_vm_set_global(vm, "captureEffects", vj_value_int(0)));
            auto* probe = new_native_owned_by_vm(
                vm, "captureTierProbe", 0, observe_capture_error_tier);
            ASSERT_NE(probe, nullptr);
            ASSERT_TRUE(vj_vm_set_global(vm, "captureTierProbe", vj_value_obj(&probe->obj)));
            BCModule* mod = bc_module_create("mid-tier-capture-error-once");
            ASSERT_NE(mod, nullptr);
            bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
            bc_emit_op(mod, BC_RETURN);
            BCFuncDef reader{};
            reader.name_idx = bc_const_add_string(mod, "readCell", 8);
            reader.code_size = static_cast<uint32_t>(mod->code_size);
            reader.max_stack = 1;
            reader.flags = BC_FUNC_FLAG_CLOSURE;
            ASSERT_EQ(bc_func_add(mod, &reader), 0U);
            const auto start = static_cast<uint32_t>(mod->code_size);
            const auto counter = static_cast<uint16_t>(
                bc_const_add_string(mod, "captureEffects", 14));
            bc_emit_op_u16(mod, BC_LOAD_GLOBAL, counter);
            bc_emit_op_u8(mod, BC_CONST_I8, 1);
            bc_emit_op(mod, BC_I_ADD);
            bc_emit_op_u16(mod, BC_STORE_GLOBAL, counter);
            bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(
                bc_const_add_string(mod, "captureTierProbe", 16)));
            bc_emit_op_u8(mod, BC_CALL, 0);
            bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(
                bc_const_add_string(mod, "captureObservedTier", 19)));
            // Create one valid open cell before failing the second capture,
            // so the error boundary must also close partial environments.
            bc_emit_op_u8(mod, BC_CONST_I8, 0);
            bc_emit_op(mod, BC_LOAD_LOCAL_0);
            bc_emit_op(mod, BC_CLOSURE_NEW);
            bc_emit_u16_raw(mod, 0);
            bc_emit_u8_raw(mod, 2);
            bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
            bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
            bc_emit_op(mod, BC_RETURN);
            BCFuncDef outer{};
            outer.name_idx = bc_const_add_string(mod, "failCapture", 11);
            outer.code_offset = start;
            outer.code_size = static_cast<uint32_t>(mod->code_size) - start;
            outer.max_stack = 2;
            outer.max_locals = 1;
            outer.param_count = 1;
            outer.flags = BC_FUNC_FLAG_EXPORTED;
            ASSERT_EQ(bc_func_add(mod, &outer), 1U);
            ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
            auto* manager = vj_runtime_feedback_manager_create();
            auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
            if (optimized) {
                auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
                function->mid_tier_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
                ASSERT_NE(function->mid_tier_code, nullptr);
                vm->mid_tier_enabled = true;
            }
            VjValue result = vj_value_null();
            const auto status = vj_vm_call(vm, "failCapture", &invalid, 1, &result);
            std::printf("    capture error: optimized=%d status=%d\n",
                        optimized, static_cast<int>(status));
            ASSERT_EQ(status, VJ_RESULT_RUNTIME_ERROR);
            ASSERT_NE(vj_vm_get_error_message(vm), nullptr);
            ASSERT_NE(std::strstr(vj_vm_get_error_message(vm),
                                  "Invalid closure capture"), nullptr);
            VjValue effects = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, "captureEffects", &effects));
            ASSERT_TRUE(vj_is_int(effects));
            ASSERT_EQ(vj_as_int(effects), 1);
            ASSERT_EQ(vm->stack.open_upvalues, nullptr);
            VjValue observed = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, "captureObservedTier", &observed));
            ASSERT_TRUE(vj_is_bool(observed));
            ASSERT_EQ(vj_as_bool(observed), optimized);
            // The existing execution counter records successful returns only.
            // The native probe above observes the actual active tier instead.
            ASSERT_EQ(function->mid_tier_execution_count, 0U);
            ASSERT_EQ(function->mid_tier_deopt_count, 0U);
            vj_runtime_feedback_manager_destroy(manager);
            vj_vm_destroy(vm);
            bc_module_destroy(mod);
        }
    }
}

TEST(mid_tier_division_preserves_signed_integer_contract) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    vm->mid_tier_enabled = false;
    BCModule* mod = bc_module_create("mid-tier-division");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_DIV);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "division", 8);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 2;
    definition.param_count = 2;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    struct Case { int64_t lhs; int64_t rhs; int64_t expected; };
    const Case cases[] = {
        {8, 3, 2}, {-8, 3, -2}, {8, -3, -2}, {-8, -3, 2},
        {0, 3, 0}, {9, 3, 3}, {-8, -1, 8},
        {-(INT64_C(1) << 47), 1, -(INT64_C(1) << 47)},
        {(INT64_C(1) << 47) - 1, 1, (INT64_C(1) << 47) - 1},
        {-(INT64_C(1) << 47), -1, INT64_C(1) << 47},
        {INT64_MIN, -1, INT64_MIN},
        {INT64_MIN, 2, INT64_C(-4611686018427387904)},
        {INT64_MAX, 3, INT64_C(3074457345618258602)}, {1, INT64_MIN, 0},
    };
    for (bool optimized : {false, true}) {
        if (optimized) {
            function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
            ASSERT_NE(function->mid_tier_code, nullptr);
            vm->mid_tier_enabled = true;
        }
        for (const auto& item : cases) {
            VjValue arguments[] = {vj_value_int(item.lhs), vj_value_int(item.rhs)};
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "division", arguments, 2, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), item.expected);
        }
    }
    // Nine inline results stay optimized; one result-boxing boundary and
    // four boxed-argument cases preserve the existing eager recovery contract.
    ASSERT_EQ(function->mid_tier_execution_count, 9U);
    ASSERT_EQ(function->mid_tier_deopt_count, 5U);
    // Guard recovery must reconstruct both operands at the division opcode,
    // not restart the function or skip the operation that owns the error.
    VjValue slots[] = {vj_value_int(8), vj_value_int(0),
                       vj_value_int(456), vj_value_int(456)};
    VjValue recovered = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 2;
    frame.slot_capacity = 4;
    frame.stack_top = 2;
    frame.result = &recovered;
    ASSERT_FALSE(vj_mid_tier_execute(function->mid_tier_code, &frame));
    ASSERT_FALSE(frame.call_error);
    ASSERT_EQ(frame.bytecode_offset, 2U);
    ASSERT_EQ(frame.stack_top, 4U);
    ASSERT_EQ(vj_as_int(slots[2]), 8);
    ASSERT_EQ(vj_as_int(slots[3]), 0);
    VjValue arguments[] = {vj_value_double(-8.5), vj_value_int(2)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "division", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_double(result));
    ASSERT_EQ(vj_as_double(result), -4.25);
    ASSERT_TRUE(function->mid_tier_deopt_count > 0U);
    arguments[0] = vj_value_int(8);
    arguments[1] = vj_value_int(0);
    ASSERT_EQ(vj_vm_call(vm, "division", arguments, 2, &result), VJ_RESULT_DIVIDE_BY_ZERO);
    arguments[1] = vj_value_double(-0.0);
    ASSERT_EQ(vj_vm_call(vm, "division", arguments, 2, &result), VJ_RESULT_DIVIDE_BY_ZERO);
    arguments[0] = vj_value_bool(true);
    arguments[1] = vj_value_int(3);
    ASSERT_EQ(vj_vm_call(vm, "division", arguments, 2, &result), VJ_RESULT_TYPE_ERROR);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_remainder_preserves_signed_integer_contract) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    vm->mid_tier_enabled = false;
    BCModule* mod = bc_module_create("mid-tier-remainder");
    ASSERT_NE(mod, nullptr);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_MOD);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "remainder", 9);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 2;
    definition.param_count = 2;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    struct Case { int64_t lhs; int64_t rhs; int64_t expected; };
    const Case cases[] = {
        {8, 3, 2}, {-8, 3, -2}, {8, -3, 2}, {-8, -3, -2},
        {0, 3, 0}, {9, 3, 0}, {-8, -1, 0},
        {-(INT64_C(1) << 47), 3, -2}, {(INT64_C(1) << 47) - 1, 3, 1},
        {INT64_MIN, -1, 0},
        {INT64_MIN, 3, -2}, {INT64_MAX, 3, 1}, {1, INT64_MIN, 1},
    };
    for (bool optimized : {false, true}) {
        if (optimized) {
            function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
            ASSERT_NE(function->mid_tier_code, nullptr);
            vm->mid_tier_enabled = true;
        }
        for (const auto& item : cases) {
            VjValue arguments[] = {vj_value_int(item.lhs), vj_value_int(item.rhs)};
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "remainder", arguments, 2, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), item.expected);
        }
    }
    // Full-width arguments are boxed and use the existing eager integer
    // guard recovery; the nine inline cases must execute without recovery.
    ASSERT_EQ(function->mid_tier_execution_count, 9U);
    ASSERT_EQ(function->mid_tier_deopt_count, 4U);
    // Guard recovery must reconstruct both operands at the modulo opcode,
    // not restart the function or skip the operation that owns the error.
    VjValue slots[] = {vj_value_int(8), vj_value_int(0),
                       vj_value_int(456), vj_value_int(456)};
    VjValue recovered = vj_value_null();
    VjBaselineFrame frame{};
    frame.module = mod;
    frame.slots = slots;
    frame.local_count = 2;
    frame.slot_capacity = 4;
    frame.stack_top = 2;
    frame.result = &recovered;
    ASSERT_FALSE(vj_mid_tier_execute(function->mid_tier_code, &frame));
    ASSERT_FALSE(frame.call_error);
    ASSERT_EQ(frame.bytecode_offset, 2U);
    ASSERT_EQ(frame.stack_top, 4U);
    ASSERT_EQ(vj_as_int(slots[2]), 8);
    ASSERT_EQ(vj_as_int(slots[3]), 0);
    VjValue arguments[] = {vj_value_double(-8.5), vj_value_int(3)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "remainder", arguments, 2, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_double(result));
    ASSERT_EQ(vj_as_double(result), -2.5);
    ASSERT_TRUE(function->mid_tier_deopt_count > 0U);
    arguments[0] = vj_value_int(8);
    arguments[1] = vj_value_int(0);
    ASSERT_EQ(vj_vm_call(vm, "remainder", arguments, 2, &result), VJ_RESULT_DIVIDE_BY_ZERO);
    arguments[0] = vj_value_bool(true);
    arguments[1] = vj_value_int(3);
    ASSERT_EQ(vj_vm_call(vm, "remainder", arguments, 2, &result), VJ_RESULT_TYPE_ERROR);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

static void check_lazy_field_gc_root_window(uint16_t local_count, unsigned reads,
                                           bool captured = false, bool branch_dead = false,
                                           bool branch_taken = false, bool loop_join = false) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("lazy-field-gc");
    ASSERT_NE(mod, nullptr);
    const char* descriptor = "test:LazyFieldLive:struct_1_id_409:value";
    const auto type = bc_const_add_string(mod, descriptor, std::strlen(descriptor));
    if (loop_join) {
        bc_emit_op_u8(mod, BC_CONST_I8, 2);
        bc_emit_op(mod, BC_STORE_LOCAL_3);
    }
    if (branch_dead) {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        const auto skip = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 0);
        bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type));
        bc_emit_op(mod, BC_STORE_LOCAL_2);
        const auto join = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_JUMP, 0);
        bc_patch_u16(mod, skip + 1, static_cast<uint16_t>(mod->code_size - skip - 3));
        bc_emit_op(mod, BC_CONST_NULL);
        bc_emit_op(mod, BC_POP);
        bc_patch_u16(mod, join + 1, static_cast<uint16_t>(mod->code_size - join - 3));
    }
    const auto loop_header = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(type));
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    if (loop_join) {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_LOAD_LOCAL_3);
        bc_emit_op_u16(mod, BC_O_SET, 0);
    }
    if (captured) {
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_CLOSURE_NEW);
        bc_emit_u16_raw(mod, 1);
        bc_emit_u8_raw(mod, 1);
        bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
        bc_emit_op(mod, BC_STORE_LOCAL_2);
    }
    for (unsigned i = 0; i < reads; ++i) {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u16(mod, BC_O_GET, 0);
        bc_emit_op(mod, BC_POP);
    }
    if (loop_join) {
        bc_emit_op(mod, BC_LOAD_LOCAL_3);
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_SUB);
        bc_emit_op(mod, BC_STORE_LOCAL_3);
        bc_emit_op(mod, BC_LOAD_LOCAL_3);
        bc_emit_op_u16(mod, BC_JUMP_IF_FALSE, 3);
        bc_emit_op_i16(mod, BC_JUMP,
            static_cast<int16_t>(loop_header - (mod->code_size + 3)));
    }
    if (captured) {
        bc_emit_op(mod, BC_LOAD_LOCAL_2);
        bc_emit_op_u8(mod, BC_CALL, 0);
    } else {
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
    }
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "readLazy", 8);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = loop_join ? 2 : 1;
    definition.max_locals = local_count;
    definition.param_count = branch_dead ? 2 : 1;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    if (captured) {
        BCFuncDef child{};
        child.name_idx = bc_const_add_string(mod, "readCaptured", 12);
        child.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
        bc_emit_op(mod, BC_RETURN);
        child.code_size = static_cast<uint32_t>(mod->code_size) - child.code_offset;
        child.max_stack = 1;
        child.flags = BC_FUNC_FLAG_CLOSURE;
        ASSERT_EQ(bc_func_add(mod, &child), 1U);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    if (branch_dead) {
        VjMidTierGraph* graph = nullptr;
        const auto built = vj_mid_tier_build_graph(mod, 0, profile, &graph);
        if (built != VJ_MID_TIER_BUILD_OK) {
            const char* reason = nullptr;
            auto* diagnostic = vj_mid_tier_compile(mod, 0, profile, &reason);
            std::printf("    branch-root graph rejection=%s\n", reason ? reason : "<none>");
            vj_mid_tier_destroy(diagnostic);
        }
        ASSERT_EQ(built, VJ_MID_TIER_BUILD_OK);
        const auto* read = vj_mid_tier_graph_find_first_node(graph, VJ_MID_TIER_GENERIC_LOAD_FIELD);
        ASSERT_NE(read, nullptr);
        ASSERT_NE(read->frame_state, nullptr);
        // A dead branch-only definition cannot be restored or rooted after
        // the join: its spill does not exist on the other incoming path.
        ASSERT_EQ(read->frame_state->locals[2].kind, VJ_MID_TIER_FRAME_VALUE_NULL);
        vj_mid_tier_graph_destroy(graph);
    }
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);
    function->baseline_compile_attempted = true;
    struct Context { VjVM* vm; unsigned calls; } context{vm, 0};
    {
        VMAllocationScope scope(vm);
        auto* receiver = vj_object_new(0, 1);
        ASSERT_NE(receiver, nullptr);
        ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(receiver,
            [](void* opaque, size_t index) {
                auto* state = static_cast<Context*>(opaque);
                ASSERT_EQ(index, 0U);
                ++state->calls;
                vj_vm_collect_garbage(state->vm);
                return vj_value_int(42);
            }, nullptr, &context));
        VjValue arguments[] = {vj_value_object(receiver), vj_value_bool(branch_taken)};
        auto& argument = arguments[0];
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "readLazy", arguments, definition.param_count, &result), VJ_RESULT_OK);
        ASSERT_EQ(context.calls, 1U);
        ASSERT_EQ(function->mid_tier_execution_count, 1U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
        ASSERT_TRUE(vj_is_object(result));
        ASSERT_TRUE(vj_gc_is_registered_object(vj_as_obj(result), VJ_OBJ_OBJECT));
        ASSERT_EQ(vj_as_object(result)->field_count, 1U);
        if (loop_join) ASSERT_EQ(vj_as_int(vj_as_object(result)->fields[0]), 1);
        ASSERT_EQ(vj_as_int(receiver->fields[0]), 42);
        argument = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "readLazy", arguments, definition.param_count, &result), VJ_RESULT_TYPE_ERROR);
        ASSERT_EQ(context.calls, 1U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
        ASSERT_EQ(vm->active_baseline_frame, nullptr);
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(mid_tier_lazy_field_gc_preserves_ssa_local) {
    check_lazy_field_gc_root_window(2, 1);
}

TEST(mid_tier_dead_branch_local_cannot_enter_gc_roots) {
    check_lazy_field_gc_root_window(3, 1, false, true);
    check_lazy_field_gc_root_window(3, 1, false, true, true);
}

TEST(mid_tier_dead_loop_entry_local_cannot_enter_gc_roots) {
    check_lazy_field_gc_root_window(4, 1, false, true, false, true);
    check_lazy_field_gc_root_window(4, 1, false, true, true, true);
}

TEST(mid_tier_null_root_slots_do_not_exhaust_code_budget) {
    check_lazy_field_gc_root_window(512, 64);
}

TEST(mid_tier_captured_null_frame_runs_fit_code_budget) {
    check_lazy_field_gc_root_window(512, 64, true);
}

TEST(compiled_entry_dirty_locals_preserve_null_and_recovery) {
    const auto initial_bytes = vj_get_bytes_allocated();
    for (bool optimized : {false, true}) {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        vm->baseline_tier_enabled = true;
        vm->mid_tier_enabled = false;
        auto* mod = bc_module_create("dirty-entry-locals");
        ASSERT_NE(mod, nullptr);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_SUB);
        bc_emit_op(mod, BC_POP);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, BC_RETURN);
        BCFuncDef definition{};
        definition.name_idx = bc_const_add_string(mod, "readNull", 8);
        definition.code_size = static_cast<uint32_t>(mod->code_size);
        definition.max_stack = 2;
        definition.max_locals = 64;
        definition.param_count = 1;
        definition.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &definition), 0U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
        auto* manager = vj_runtime_feedback_manager_create();
        if (optimized) {
            auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
            function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
            ASSERT_NE(function->mid_tier_code, nullptr);
        } else {
            function->baseline_code = vj_baseline_compile(mod, &definition, nullptr);
            ASSERT_NE(function->baseline_code, nullptr);
        }
        function->baseline_compile_attempted = true;
        VjValue arguments[] = {vj_value_int(7), vj_value_double(2.5), vj_value_bool(true)};
        for (unsigned index = 0; index < 3; ++index) {
            // Populate the actual future entry window without making it live.
            std::fill_n(vm->stack.value_stack.values, 80, vj_value_int(99));
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            VjValue result = vj_value_int(99);
            const auto status = vj_vm_call(vm, "readNull", &arguments[index], 1, &result);
            ASSERT_EQ(status, index == 2 ? VJ_RESULT_TYPE_ERROR : VJ_RESULT_OK);
            if (index < 2) ASSERT_TRUE(vj_is_null(result));
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            ASSERT_EQ(vm->active_baseline_frame, nullptr);
        }
        if (optimized) {
            ASSERT_EQ(function->mid_tier_execution_count, 1U);
            ASSERT_EQ(function->mid_tier_deopt_count, 2U);
        } else {
            ASSERT_TRUE(function->baseline_execution_count > 0);
        }
        vj_runtime_feedback_manager_destroy(manager);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(mid_tier_direct_children_reuse_owner_plans) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* mod = bc_module_create("direct-child-plan-reuse");
    ASSERT_NE(mod, nullptr);
    const auto cell = static_cast<uint16_t>(bc_const_add_string(mod, "lastChild", 9));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, cell);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "child", 5);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    child.max_stack = 1;
    child.max_locals = 1;
    child.param_count = 1;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "parent", 6);
    parent.code_offset = static_cast<uint32_t>(mod->code_size);
    for (unsigned i = 0; i < 16; ++i) {
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 1);
        bc_emit_op(mod, BC_POP);
    }
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    parent.code_size = static_cast<uint32_t>(mod->code_size) - parent.code_offset;
    parent.max_stack = 1;
    parent.max_locals = 1;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    // A module shared by sequential VM owners must not reuse a former VM's plan.
    for (int owner = 0; owner < 2; ++owner) {
        auto* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        vm->baseline_tier_enabled = true;
        vm->mid_tier_enabled = false;
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        {
            VMAllocationScope scope(vm);
            ASSERT_TRUE(vj_vm_set_global(vm, "lastChild", vj_value_int(-1)));
            auto* callee = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
            auto* caller = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
            callee->baseline_code = vj_baseline_compile(mod, &child, nullptr);
            ASSERT_NE(callee->baseline_code, nullptr);
            callee->baseline_compile_attempted = true;
            auto* manager = vj_runtime_feedback_manager_create();
            auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
            caller->mid_tier_code = vj_mid_tier_compile(mod, 1, profile, nullptr);
            ASSERT_NE(caller->mid_tier_code, nullptr);
            caller->baseline_compile_attempted = true;
            const char* cost_gate = std::getenv("VJ_VM_DIRECT_PLAN_COST_GATE");
            if (cost_gate && std::strcmp(cost_gate, "1") == 0) {
                auto measure = [&](bool enabled, unsigned calls) {
                    vm->baseline_child_plans_enabled = enabled;
                    const auto before = callee->baseline_child_execution_count;
                    const auto start = std::chrono::steady_clock::now();
                    for (unsigned call = 0; call < calls; ++call) {
                        VjValue argument = vj_value_int(7);
                        VjValue result = vj_value_null();
                        ASSERT_EQ(vj_vm_call(vm, "parent", &argument, 1, &result), VJ_RESULT_OK);
                        ASSERT_EQ(vj_as_int(result), 7);
                    }
                    const double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                    ASSERT_EQ(callee->baseline_child_execution_count - before, calls * 16U);
                    VjValue last = vj_value_null();
                    ASSERT_TRUE(vj_vm_get_global(vm, "lastChild", &last));
                    ASSERT_EQ(vj_as_int(last), 7);
                    return ms;
                };
                measure(true, 10000);
                measure(false, 10000);
                double ratios[5]{};
                for (unsigned round = 0; round < 5; ++round) {
                    double ms[2]{};
                    for (unsigned order = 0; order < 2; ++order) {
                        const unsigned enabled = (round + order) % 2;
                        ms[enabled] = measure(enabled != 0, 100000);
                    }
                    ratios[round] = ms[1] / ms[0];
                    std::printf("    direct-plan-cost owner=%d round=%u on_ms=%.3f off_ms=%.3f ratio=%.3f\n",
                        owner, round + 1, ms[1], ms[0], ratios[round]);
                }
                std::sort(std::begin(ratios), std::end(ratios));
                // A counter reduction alone is not a successful optimization.
                ASSERT_TRUE(ratios[2] < 0.95);
            }
            for (unsigned phase = 0; phase < 3; ++phase) {
                vm->baseline_child_plans_enabled = phase != 1;
                if (phase == 2) {
                    auto* old = callee->baseline_code;
                    callee->baseline_code = vj_baseline_compile(mod, &child, nullptr);
                    ASSERT_NE(callee->baseline_code, nullptr);
                    ASSERT_NE(callee->baseline_code, old);
                    vj_baseline_destroy(old);
                    auto* child_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
                    callee->mid_tier_code = vj_mid_tier_compile(mod, 0, child_profile, nullptr);
                    ASSERT_NE(callee->mid_tier_code, nullptr);
                }
                const auto admissions = callee->baseline_invocation_count;
                const auto executions = callee->baseline_child_execution_count;
                const auto start = std::chrono::steady_clock::now();
                for (int call = 0; call < 1000; ++call) {
                    VjValue argument = vj_value_int(owner * 1000 + call);
                    VjValue result = vj_value_null();
                    ASSERT_EQ(vj_vm_call(vm, "parent", &argument, 1, &result), VJ_RESULT_OK);
                    ASSERT_EQ(vj_as_int(result), owner * 1000 + call);
                    VjValue last = vj_value_null();
                    ASSERT_TRUE(vj_vm_get_global(vm, "lastChild", &last));
                    ASSERT_EQ(vj_as_int(last), owner * 1000 + call);
                }
                const auto repeated_admissions = callee->baseline_invocation_count - admissions;
                std::printf("    owner=%d plans=%d children=16000 admissions=%llu elapsed_ms=%.3f\n",
                    owner, phase != 1, static_cast<unsigned long long>(repeated_admissions),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                ASSERT_EQ(callee->baseline_child_execution_count - executions, 16000U);
                ASSERT_EQ(repeated_admissions, phase == 1 ? 16000U : 0U);
                ASSERT_EQ(caller->mid_tier_deopt_count, 0U);
                if (phase == 2) ASSERT_EQ(callee->mid_tier_execution_count, 16000U);
                ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            }
            vj_runtime_feedback_manager_destroy(manager);
        }
        vj_vm_destroy(vm);
    }
    bc_module_destroy(mod);
    std::printf("    tracked bytes before=%zu after=%zu\n", initial_bytes, vj_get_bytes_allocated());
    ASSERT_EQ(vj_get_bytes_allocated(), initial_bytes);
}

TEST(mid_tier_large_direct_child_keeps_call_boundary) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("mid-tier-large-direct-child");
    ASSERT_NE(mod, nullptr);

    const auto child_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    for (unsigned index = 0; index < 40; ++index) {
        bc_emit_op_u8(mod, BC_CONST_I8, 1);
        bc_emit_op(mod, BC_I_ADD);
    }
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "largeDirectChild", 16);
    child.code_offset = child_offset;
    child.code_size = static_cast<std::uint32_t>(mod->code_size) - child_offset;
    child.max_stack = 2;
    child.max_locals = 1;
    child.param_count = 1;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);

    const auto parent_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef parent{};
    parent.name_idx = bc_const_add_string(mod, "largeDirectParent", 17);
    parent.code_offset = parent_offset;
    parent.code_size = static_cast<std::uint32_t>(mod->code_size) - parent_offset;
    parent.max_stack = 1;
    parent.max_locals = 1;
    parent.param_count = 1;
    parent.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &parent), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* parent_profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(parent_profile, nullptr);
    ASSERT_NE(vj_runtime_feedback_get_or_create_function(manager, mod, 0), nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, parent_profile, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CALL_DIRECT_TARGET), nullptr);
    vj_mid_tier_graph_destroy(graph);

    const char* rejection = nullptr;
    VjMidTierCode* code = vj_mid_tier_compile(
        mod, 1, parent_profile, &rejection);
    ASSERT_NE(code, nullptr);
    ASSERT_EQ(rejection, nullptr);
    ASSERT_TRUE(vj_mid_tier_code_has_function_dependency(code, mod, 0));
    ASSERT_FALSE(vj_mid_tier_code_has_function_dependency(code, mod, 1));
    vj_mid_tier_destroy(code);

    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_direct_call_local_capacity_cost) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false;
    auto* mod = bc_module_create("direct-call-local-capacity-cost");
    ASSERT_NE(mod, nullptr);
    const auto cell = static_cast<uint16_t>(bc_const_add_string(mod, "lastCall", 8));
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, cell); // Observable child, not an inline leaf.
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef child{};
    child.name_idx = bc_const_add_string(mod, "child", 5);
    child.code_size = static_cast<uint32_t>(mod->code_size);
    child.max_stack = 1;
    ASSERT_EQ(bc_func_add(mod, &child), 0U);
    const char* names[] = {"smallCaller", "largeCaller"};
    for (unsigned index = 0; index < 2; ++index) {
        BCFuncDef definition{};
        definition.name_idx = bc_const_add_string(mod, names[index], std::strlen(names[index]));
        definition.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u32(mod, BC_CALL_W, 0);
        bc_emit_u8_raw(mod, 0);
        bc_emit_op(mod, BC_RETURN);
        definition.code_size = static_cast<uint32_t>(mod->code_size) - definition.code_offset;
        definition.max_stack = 1;
        definition.max_locals = index == 0 ? 4 : 4000;
        definition.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &definition), index + 1U);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    {
        VMAllocationScope scope(vm);
        ASSERT_TRUE(vj_vm_set_global(vm, "lastCall", vj_value_int(0)));
        auto* callee = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
        callee->baseline_code = vj_baseline_compile(mod, &child, nullptr);
        ASSERT_NE(callee->baseline_code, nullptr);
        callee->baseline_compile_attempted = true;
        VjFunction* callers[2]{};
        for (unsigned index = 0; index < 2; ++index) {
            auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index + 1);
            callers[index] = vj::vm::vj_vm_get_module_function_impl(vm, mod, index + 1)->function;
            callers[index]->mid_tier_code = vj_mid_tier_compile(mod, index + 1, profile, nullptr);
            ASSERT_NE(callers[index]->mid_tier_code, nullptr);
            callers[index]->baseline_compile_attempted = true;
        }
        const char* gate = std::getenv("VJ_VM_DIRECT_FRAME_COST_GATE");
        const bool enforce = gate && std::strcmp(gate, "1") == 0;
        const unsigned calls = enforce ? 100000 : 100;
        auto measure = [&](unsigned index) {
            const auto child_before = callee->baseline_child_execution_count;
            const auto parent_before = callers[index]->mid_tier_execution_count;
            const auto start = std::chrono::steady_clock::now();
            for (unsigned call = 0; call < calls; ++call) {
                VjValue result = vj_value_null();
                ASSERT_EQ(vj_vm_call(vm, names[index], nullptr, 0, &result), VJ_RESULT_OK);
                ASSERT_TRUE(vj_is_int(result));
                ASSERT_EQ(vj_as_int(result), 42);
            }
            const double elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
            ASSERT_EQ(callee->baseline_child_execution_count - child_before, calls);
            ASSERT_EQ(callers[index]->mid_tier_execution_count - parent_before, calls);
            ASSERT_EQ(callers[index]->mid_tier_deopt_count, 0U);
            ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
            VjValue last = vj_value_null();
            ASSERT_TRUE(vj_vm_get_global(vm, "lastCall", &last));
            ASSERT_EQ(vj_as_int(last), 42);
            return elapsed;
        };
        measure(0);
        measure(1);
        double ratios[3]{};
        for (unsigned round = 0; round < 3; ++round) {
            double elapsed[2]{};
            for (unsigned order = 0; order < 2; ++order) {
                const unsigned index = (round + order) % 2;
                elapsed[index] = measure(index);
            }
            ratios[round] = elapsed[1] / elapsed[0];
            if (enforce) std::printf("    direct-frame-cost round=%u small_ms=%.3f large_ms=%.3f ratio=%.3f\n",
                round + 1, elapsed[0], elapsed[1], ratios[round]);
        }
        std::sort(std::begin(ratios), std::end(ratios));
        if (enforce) ASSERT_TRUE(ratios[1] < 2.0);
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_entry_local_capacity_cost) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->baseline_tier_enabled = true;
    vm->mid_tier_enabled = false; // Install synchronously; no background timing noise.
    auto* mod = bc_module_create("entry-local-capacity-cost");
    ASSERT_NE(mod, nullptr);
    const char* names[] = {"smallFrame", "largeFrame"};
    for (unsigned index = 0; index < 2; ++index) {
        BCFuncDef definition{};
        definition.name_idx = bc_const_add_string(mod, names[index], std::strlen(names[index]));
        definition.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u8(mod, BC_CONST_I8, 42);
        bc_emit_op(mod, BC_RETURN);
        definition.code_size = static_cast<uint32_t>(mod->code_size) - definition.code_offset;
        definition.max_stack = 1;
        definition.max_locals = index == 0 ? 4 : 4000;
        definition.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &definition), index);
    }
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    VjFunction* functions[2]{};
    for (unsigned index = 0; index < 2; ++index) {
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index);
        functions[index] = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
        functions[index]->mid_tier_code = vj_mid_tier_compile(mod, index, profile, nullptr);
        ASSERT_NE(functions[index]->mid_tier_code, nullptr);
        functions[index]->baseline_compile_attempted = true;
    }
    const char* gate = std::getenv("VJ_VM_FRAME_COST_GATE");
    const bool enforce_cost = gate && std::strcmp(gate, "1") == 0;
    const unsigned calls = enforce_cost ? 100000 : 100;
    auto measure = [&](unsigned index) {
        const auto executions = functions[index]->mid_tier_execution_count;
        const auto start = std::chrono::steady_clock::now();
        for (unsigned call = 0; call < calls; ++call) {
            VjValue result = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, names[index], nullptr, 0, &result), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_int(result));
            ASSERT_EQ(vj_as_int(result), 42);
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        ASSERT_EQ(functions[index]->mid_tier_execution_count - executions, calls);
        ASSERT_EQ(functions[index]->mid_tier_deopt_count, 0U);
        ASSERT_EQ(vj_stack_depth(&vm->stack), 0U);
        return std::chrono::duration<double, std::milli>(elapsed).count();
    };
    measure(0);
    measure(1); // Reserve stack and warm both installed entries before sampling.
    double ratios[3]{};
    for (unsigned round = 0; round < 3; ++round) {
        double elapsed[2]{};
        for (unsigned order = 0; order < 2; ++order) {
            const unsigned index = (round + order) % 2;
            elapsed[index] = measure(index);
        }
        ratios[round] = elapsed[1] / elapsed[0];
        if (enforce_cost) {
            std::printf("    frame-cost round=%u calls=%u small_ms=%.3f large_ms=%.3f ratio=%.3f\n",
                        round + 1, calls, elapsed[0], elapsed[1], ratios[round]);
        }
    }
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    if (enforce_cost) {
        // The identical leaf must not pay a capacity-proportional entry cost.
        // Keep timing enforcement opt-in and separate from ordinary semantic CI.
        const double median = ratios[0] + ratios[1] + ratios[2] -
            std::min(ratios[0], std::min(ratios[1], ratios[2])) -
            std::max(ratios[0], std::max(ratios[1], ratios[2]));
        ASSERT_TRUE(median < 2.0);
    }
}

TEST(mid_tier_division_error_does_not_replay_effects) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    auto* mod = bc_module_create("mid-tier-division-effects");
    ASSERT_NE(mod, nullptr);
    const auto counter = static_cast<uint16_t>(bc_const_add_string(mod, "divEffects", 10));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, counter);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, counter);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_DIV);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "division", 8);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 2;
    definition.param_count = 2;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_set_global(vm, "divEffects", vj_value_int(0)));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);
    const auto depth = vj_stack_depth(&vm->stack);
    VjValue args[] = {vj_value_int(8), vj_value_int(0)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "division", args, 2, &result), VJ_RESULT_DIVIDE_BY_ZERO);
    VjValue effects = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "divEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 1);
    ASSERT_EQ(vj_stack_depth(&vm->stack), depth);
    args[0] = vj_value_bool(true);
    args[1] = vj_value_int(3);
    ASSERT_EQ(vj_vm_call(vm, "division", args, 2, &result), VJ_RESULT_TYPE_ERROR);
    ASSERT_TRUE(vj_vm_get_global(vm, "divEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 2);
    ASSERT_EQ(vj_stack_depth(&vm->stack), depth);
    ASSERT_EQ(function->mid_tier_deopt_count, 2U);
    args[0] = vj_value_int(8);
    ASSERT_EQ(vj_vm_call(vm, "division", args, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 2);
    ASSERT_TRUE(vj_vm_get_global(vm, "divEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 3);
    ASSERT_EQ(function->mid_tier_execution_count, 1U);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_remainder_error_does_not_replay_effects) {
    auto* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = true;
    auto* mod = bc_module_create("mid-tier-remainder-effects");
    ASSERT_NE(mod, nullptr);
    const auto counter = static_cast<uint16_t>(bc_const_add_string(mod, "modEffects", 10));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, counter);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, counter);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_MOD);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "remainder", 9);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 2;
    definition.param_count = 2;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_set_global(vm, "modEffects", vj_value_int(0)));
    auto* manager = vj_runtime_feedback_manager_create();
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
    ASSERT_NE(function->mid_tier_code, nullptr);
    const auto depth = vj_stack_depth(&vm->stack);
    VjValue args[] = {vj_value_int(8), vj_value_int(0)};
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "remainder", args, 2, &result), VJ_RESULT_DIVIDE_BY_ZERO);
    VjValue effects = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "modEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 1);
    ASSERT_EQ(vj_stack_depth(&vm->stack), depth);
    args[0] = vj_value_bool(true);
    args[1] = vj_value_int(3);
    ASSERT_EQ(vj_vm_call(vm, "remainder", args, 2, &result), VJ_RESULT_TYPE_ERROR);
    ASSERT_TRUE(vj_vm_get_global(vm, "modEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 2);
    ASSERT_EQ(vj_stack_depth(&vm->stack), depth);
    ASSERT_EQ(function->mid_tier_deopt_count, 2U);
    args[0] = vj_value_int(8);
    ASSERT_EQ(vj_vm_call(vm, "remainder", args, 2, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 2);
    ASSERT_TRUE(vj_vm_get_global(vm, "modEffects", &effects));
    ASSERT_EQ(vj_as_int(effects), 3);
    ASSERT_EQ(function->mid_tier_execution_count, 1U);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_cold_subtract_and_multiply_keep_their_operator) {
    for (BCOpcode opcode : {BC_I_SUB, BC_I_MUL}) {
        VjVM* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        vm->mid_tier_enabled = true;
        BCModule* mod = bc_module_create("mid-tier-cold-arithmetic");
        ASSERT_NE(mod, nullptr);
        bc_emit_op(mod, BC_LOAD_LOCAL_0);
        bc_emit_op(mod, BC_LOAD_LOCAL_1);
        bc_emit_op(mod, opcode);
        bc_emit_op(mod, BC_RETURN);
        BCFuncDef definition{};
        definition.name_idx = bc_const_add_string(mod, "calculate", 9);
        definition.code_size = static_cast<uint32_t>(mod->code_size);
        definition.max_stack = 2;
        definition.max_locals = 2;
        definition.param_count = 2;
        definition.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &definition), 0U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        auto* manager = vj_runtime_feedback_manager_create();
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
        auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
        function->mid_tier_code = vj_mid_tier_compile(mod, 0, profile, nullptr);
        ASSERT_NE(function->mid_tier_code, nullptr);
        VjValue arguments[] = {vj_value_int(8), vj_value_int(2)};
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "calculate", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), opcode == BC_I_SUB ? 6 : 16);
        ASSERT_EQ(function->mid_tier_execution_count, 1U);
        ASSERT_EQ(function->mid_tier_deopt_count, 0U);
        arguments[0] = vj_value_double(8.5);
        ASSERT_EQ(vj_vm_call(vm, "calculate", arguments, 2, &result), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_double(result));
        ASSERT_EQ(vj_as_double(result), opcode == BC_I_SUB ? 6.5 : 17.0);
        ASSERT_TRUE(function->mid_tier_deopt_count > 0U);
        arguments[0] = vj_value_bool(true);
        ASSERT_EQ(vj_vm_call(vm, "calculate", arguments, 2, &result), VJ_RESULT_TYPE_ERROR);
        vj_runtime_feedback_manager_destroy(manager);
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
}

TEST(mid_tier_loop_capture_closes_and_keeps_mutating) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->mid_tier_enabled = false;
    BCModule* mod = bc_module_create("mid-tier-loop-capture");
    ASSERT_NE(mod, nullptr);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op_u8(mod, BC_STORE_CAPTURE, 0);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef inner{};
    inner.name_idx = bc_const_add_string(mod, "incrementCell", 13);
    inner.code_size = static_cast<uint32_t>(mod->code_size);
    inner.max_stack = 2;
    inner.flags = BC_FUNC_FLAG_CLOSURE;
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);
    const auto start = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CLOSURE_NEW);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
    bc_emit_op(mod, BC_STORE_LOCAL_2);
    const auto loop = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_i16(mod, BC_JUMP_IF_FALSE, 0);
    const auto exit_patch = static_cast<uint32_t>(mod->code_size - 2);
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op_u8(mod, BC_CALL, 0);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op(mod, BC_STORE_LOCAL_1);
    const auto jump = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_i16(mod, BC_JUMP, static_cast<int16_t>(loop - (jump + 3)));
    bc_patch_u16(mod, exit_patch, static_cast<uint16_t>(mod->code_size - (exit_patch + 2)));
    bc_emit_op(mod, BC_LOAD_LOCAL_2);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef outer{};
    outer.name_idx = bc_const_add_string(mod, "loopCapture", 11);
    outer.code_offset = start;
    outer.code_size = static_cast<uint32_t>(mod->code_size) - start;
    outer.max_stack = 2;
    outer.max_locals = 3;
    outer.param_count = 2;
    outer.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &outer), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    auto* manager = vj_runtime_feedback_manager_create();
    for (bool optimized : {false, true}) {
        if (optimized) {
            for (uint32_t index : {0U, 1U}) {
                auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, index);
                auto* function = vj::vm::vj_vm_get_module_function_impl(vm, mod, index)->function;
                function->mid_tier_code = vj_mid_tier_compile(mod, index, profile, nullptr);
                ASSERT_NE(function->mid_tier_code, nullptr);
            }
            vm->mid_tier_enabled = true;
        }
        for (int iterations : {0, 3}) {
            VjValue arguments[] = {vj_value_int(41), vj_value_int(iterations)};
            VjValue closure = vj_value_null();
            ASSERT_EQ(vj_vm_call(vm, "loopCapture", arguments, 2, &closure), VJ_RESULT_OK);
            ASSERT_TRUE(vj_is_closure(closure));
            ASSERT_TRUE(vj_as_closure(closure)->upvalues[0]->is_closed);
            ASSERT_TRUE(vj_vm_set_global(vm, "savedClosure", closure));
            for (int step : {1, 2}) {
                vj_vm_collect_garbage(vm);
                VjValue result = vj_value_null();
                ASSERT_EQ(vj_vm_call_value(vm, closure, nullptr, 0, &result), VJ_RESULT_OK);
                ASSERT_TRUE(vj_is_int(result));
                ASSERT_EQ(vj_as_int(result), 41 + iterations + step);
            }
            ASSERT_TRUE(vj_vm_set_global(vm, "savedClosure", vj_value_null()));
            vj_vm_release_returned_value(vm, closure);
            ASSERT_EQ(vm->stack.open_upvalues, nullptr);
        }
    }
    auto* caller = vj::vm::vj_vm_get_module_function_impl(vm, mod, 1)->function;
    auto* callee = vj::vm::vj_vm_get_module_function_impl(vm, mod, 0)->function;
    ASSERT_EQ(caller->mid_tier_execution_count, 2U);
    ASSERT_EQ(callee->mid_tier_execution_count, 7U);
    ASSERT_EQ(caller->mid_tier_deopt_count, 0U);
    ASSERT_EQ(callee->mid_tier_deopt_count, 0U);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_closure_decoder_rejects_invalid_descriptors) {
    const std::vector<std::vector<uint8_t>> invalid = {
        {BC_LOAD_CAPTURE},
        {BC_STORE_CAPTURE},
        {BC_STORE_CAPTURE, 0, BC_RETURN_VOID},
        {BC_CLOSURE_NEW},
        {BC_CLOSURE_NEW, 0, 0, 1},
        {BC_CONST_I8, 42, BC_CLOSURE_NEW, 0, 0, 1, 255, BC_RETURN},
        {BC_CONST_I8, 42, BC_CLOSURE_NEW, 1, 0, 1, BC_CAPTURE_CLOSED, BC_RETURN},
        {BC_CLOSURE_NEW, 0, 0, 1, BC_CAPTURE_CLOSED, BC_RETURN},
    };
    for (const auto& bytes : invalid) {
        BCModule* mod = bc_module_create("invalid-mid-tier-capture");
        ASSERT_NE(mod, nullptr);
        for (uint8_t byte : bytes) bc_emit_u8_raw(mod, byte);
        BCFuncDef function{};
        function.name_idx = bc_const_add_string(mod, "invalidCapture", 14);
        function.code_size = static_cast<uint32_t>(mod->code_size);
        function.max_stack = 1;
        ASSERT_EQ(bc_func_add(mod, &function), 0U);
        auto* manager = vj_runtime_feedback_manager_create();
        auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
        VjMidTierGraph* graph = nullptr;
        ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, profile, &graph),
                  VJ_MID_TIER_BUILD_INVALID_BYTECODE);
        ASSERT_EQ(graph, nullptr);
        vj_runtime_feedback_manager_destroy(manager);
        bc_module_destroy(mod);
    }
}

TEST(vm_baseline_tier_instantiates_closure_from_canonical_function) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    unsetenv("VJ_VM_BASELINE_CLOSURES");
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-closure-new-closed");
    ASSERT_NE(mod, nullptr);

    const uint32_t inner_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t inner_name = bc_const_add_string(mod, "readCaptured", 12);
    BCFuncDef const inner = {
        .name_idx = inner_name,
        .code_offset = inner_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - inner_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_CLOSURE,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);

    const uint32_t factory_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op(mod, BC_CLOSURE_NEW);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_u8_raw(mod, BC_CAPTURE_CLOSED);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t factory_name = bc_const_add_string(mod, "makeClosed", 10);
    BCFuncDef const factory = {
        .name_idx = factory_name,
        .code_offset = factory_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - factory_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &factory), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const canonical_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, mod, 0);
    ASSERT_NE(canonical_closure, nullptr);
    VjFunction* const canonical = canonical_closure->function;
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue closure_value = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeClosed", nullptr, 0, &closure_value),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_closure(closure_value));
        ASSERT_EQ(vj_as_closure(closure_value)->function, canonical);
        ASSERT_EQ(vj_as_closure(closure_value)->upvalue_count, 1U);

        VjValue captured = vj_value_null();
        ASSERT_EQ(vj_vm_call_value(vm, closure_value, nullptr, 0, &captured),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(captured));
        ASSERT_EQ(vj_as_int(captured), 42);
        vj_vm_release_returned_value(vm, closure_value);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0U);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_NE(canonical->baseline_code, nullptr);
    ASSERT_TRUE(canonical->baseline_execution_count > 0U);
    ASSERT_EQ(canonical->baseline_deopt_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_CLOSURES");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_closure_free_instantiation_reuses_canonical_function) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("closure-free-canonical");
    ASSERT_NE(mod, nullptr);

    bc_emit_op_u8(mod, BC_CONST_I8, 7);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef const function = {
        .name_idx = bc_const_add_string(mod, "closureFree", 11),
        .code_offset = 0,
        .code_size = static_cast<uint32_t>(mod->code_size),
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjClosure* const canonical = vj::vm::vj_vm_get_module_function_impl(
        vm, mod, 0);
    ASSERT_NE(canonical, nullptr);
    VjClosure* const first = vj::vm::vj_vm_instantiate_closure_impl(
        vm, mod, 0, nullptr, nullptr, 0, nullptr, 0, nullptr);
    VjClosure* const second = vj::vm::vj_vm_instantiate_closure_impl(
        vm, mod, 0, nullptr, nullptr, 0, nullptr, 0, nullptr);
    ASSERT_EQ(first, canonical);
    ASSERT_EQ(second, canonical);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_baseline_tier_closes_returned_open_capture) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    unsetenv("VJ_VM_BASELINE_CLOSURES");
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-closure-new-open");
    ASSERT_NE(mod, nullptr);

    const uint32_t inner_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_LOAD_CAPTURE, 0);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t inner_name = bc_const_add_string(mod, "readOpen", 8);
    BCFuncDef const inner = {
        .name_idx = inner_name,
        .code_offset = inner_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - inner_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_CLOSURE,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &inner), 0U);

    const uint32_t factory_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_CLOSURE_NEW);
    bc_emit_u16_raw(mod, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_u8_raw(mod, BC_CAPTURE_OPEN);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t factory_name = bc_const_add_string(mod, "makeOpen", 8);
    BCFuncDef const factory = {
        .name_idx = factory_name,
        .code_offset = factory_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - factory_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &factory), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue argument = vj_value_int(invocation);
        VjValue closure_value = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "makeOpen", &argument, 1, &closure_value),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_closure(closure_value));
        VjClosure* const closure = vj_as_closure(closure_value);
        ASSERT_EQ(closure->upvalue_count, 1U);
        ASSERT_TRUE(closure->upvalues[0]->is_closed);

        VjValue captured = vj_value_null();
        ASSERT_EQ(vj_vm_call_value(vm, closure_value, nullptr, 0, &captured),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(captured));
        ASSERT_EQ(vj_as_int(captured), invocation);
        vj_vm_release_returned_value(vm, closure_value);
    }

    VjFunction const* const tiered =
        vm->constant_caches[0].functions[1]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0U);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(vm->stack.open_upvalues, nullptr);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_CLOSURES");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_loads_object_field_without_deopt) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-object-get");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "secondField", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjObject* object = vj_object_new(73, 2);
    ASSERT_NE(object, nullptr);
    object->fields[0] = vj_value_int(10);
    object->fields[1] = vj_value_int(42);
    VjValue argument = vj_value_object(object);
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "secondField", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    VjValue invalid_argument = vj_value_int(7);
    VjValue invalid_result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "secondField", &invalid_argument, 1,
                         &invalid_result),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(vj_vm_get_error(vm), VJ_RESULT_TYPE_ERROR);
    vj_vm_clear_error(vm);
    VjValue recovered = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "secondField", &argument, 1, &recovered),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(recovered));
    ASSERT_EQ(vj_as_int(recovered), 42);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_lazy_source_borrowed_bitmap_lifetime_and_accounting) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);

    struct LazyState {
        unsigned loads = 0;
        unsigned destroys = 0;
        std::array<uint8_t, 2> loaded{};
    } state;
    VjObject* object = vj_object_new(0, state.loaded.size());
    ASSERT_NE(object, nullptr);
    size_t const before_borrowed_attachment = vm->bytes_allocated;
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_with_storage_impl(
        object,
        [](void* opaque, size_t index) {
            auto* state = static_cast<LazyState*>(opaque);
            ASSERT_EQ(index, 0U);
            ++state->loads;
            return vj_value_int(42);
        },
        [](void* opaque) {
            auto* state = static_cast<LazyState*>(opaque);
            ++state->destroys;
        },
        &state, state.loaded.data(), false));
    ASSERT_EQ(vm->bytes_allocated, before_borrowed_attachment);
    ASSERT_FALSE(object->lazy_loaded_owned);
    ASSERT_EQ(object->lazy_loaded, state.loaded.data());
    ASSERT_EQ(state.loaded[0], 0U);
    ASSERT_EQ(state.loaded[1], 0U);

    ASSERT_TRUE(vj::vm::vj_object_materialize_field_impl(object, 0));
    ASSERT_EQ(state.loads, 1U);
    ASSERT_EQ(state.loaded[0], 1U);
    ASSERT_EQ(vj_as_int(object->fields[0]), 42);

    vj_vm_collect_garbage(vm);
    ASSERT_EQ(state.destroys, 1U);
    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
    ASSERT_EQ(state.destroys, 1U);
}

TEST(vm_inline_object_tail_storage_is_gc_accounted) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VjVM* const previous_owner = vj::vm::vj_vm_native_enter_impl(vm);

    VjString* field_names[1] = {vj_string_new("value", 5)};
    ASSERT_NE(field_names[0], nullptr);
    size_t const tail_bytes = 32;
    VjObject* object = vj::vm::vj_object_new_with_shared_field_names_and_tail_impl(
        0, 1, field_names, tail_bytes);
    ASSERT_NE(object, nullptr);
    size_t const base_bytes = sizeof(VjObject) + sizeof(VjValue);
    ASSERT_EQ(object->obj.allocation_bytes, base_bytes + tail_bytes);
    ASSERT_EQ(object->inline_tail_bytes, tail_bytes);
    ASSERT_FALSE(vj::vm::vj_object_set_field_impl(object, 1, vj_value_int(1)));
    auto* const tail = reinterpret_cast<unsigned char*>(object) + base_bytes;
    for (size_t index = 0; index < tail_bytes; ++index) {
        tail[index] = static_cast<unsigned char>(index);
    }

    size_t const before_collect = vm->bytes_allocated;
    ASSERT_TRUE(before_collect >= base_bytes + tail_bytes);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vm->bytes_allocated < before_collect);

    vj::vm::vj_vm_native_leave_impl(previous_owner);
    vj_vm_destroy(vm);
}

TEST(vm_baseline_tier_materializes_lazy_object_field) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-lazy-object-get");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "lazySecondField", 15);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    struct LazyFieldState {
        unsigned loads = 0;
    } state;
    VjObject* object = vj_object_new(73, 2);
    ASSERT_NE(object, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        object,
        [](void* opaque, size_t index) {
            auto* state = static_cast<LazyFieldState*>(opaque);
            ASSERT_EQ(index, 1U);
            ++state->loads;
            return vj_value_int(42);
        },
        nullptr, &state));

    VjValue argument = vj_value_object(object);
    for (int invocation = 0; invocation < 40; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "lazySecondField", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
    }
    ASSERT_EQ(state.loads, 1U);
    ASSERT_TRUE(vj_is_int(object->fields[1]));
    ASSERT_EQ(vj_as_int(object->fields[1]), 42);
    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_interpreter_field_load_keeps_lazy_receiver_rooted) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "0", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* const vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope allocation_scope(vm);

    BCModule* const module = bc_module_create("interpreter-lazy-get-gc-root");
    ASSERT_NE(module, nullptr);
    const std::uint32_t native_name = bc_const_add_string(
        module, "returnLazyReceiver", std::strlen("returnLazyReceiver"));
    const std::uint32_t code_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(native_name));
    bc_emit_op_u8(module, BC_CALL, 0);
    bc_emit_op_u16(module, BC_O_GET, 0);
    bc_emit_op(module, BC_RETURN);
    const std::uint32_t function_name = bc_const_add_string(
        module, "readLazyField", std::strlen("readLazyField"));
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(module->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(module, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_register_native(
        vm, "returnLazyReceiver", interpreter_return_lazy_gc_receiver, 0));

    InterpreterLazyGcState state{vm, vj_object_new(0, 1), false};
    ASSERT_NE(state.receiver, nullptr);
    ASSERT_TRUE(vj::vm::vj_object_set_lazy_source_impl(
        state.receiver, interpreter_lazy_gc_field, nullptr, &state));
    g_interpreter_lazy_gc_state = &state;

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "readLazyField", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result));
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_TRUE(state.receiver_survived_collection);
    ASSERT_TRUE(vj_gc_is_registered_object(
        reinterpret_cast<const VjObj*>(state.receiver), VJ_OBJ_OBJECT));

    g_interpreter_lazy_gc_state = nullptr;
    bc_module_destroy(module);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(vm_baseline_tier_logical_not_preserves_truthiness_semantics) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-logical-not");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOG_NOT);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "logicalNot", 10);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjString* empty = vj_string_new("", 0);
    VjString* text = vj_string_new("vj", 2);
    ASSERT_NE(empty, nullptr);
    ASSERT_NE(text, nullptr);
    VjObject* object = vj_object_new(81, 0);
    ASSERT_NE(object, nullptr);
    const VjValue values[] = {
        vj_value_null(),
        vj_value_bool(false),
        vj_value_bool(true),
        vj_value_int(0),
        vj_value_int(1),
        vj_value_double(0.0),
        vj_value_double(1.5),
        vj_value_string(empty),
        vj_value_string(text),
        vj_value_object(object),
    };
    for (int invocation = 0; invocation < 50; ++invocation) {
        VjValue argument = values[invocation % 10];
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "logicalNot", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), !vj_value_truthy(argument));
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_baseline_tier_equality_preserves_generic_value_semantics) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("baseline-generic-equality");
    ASSERT_NE(mod, nullptr);

    const uint32_t code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_CMP_EQ);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t name = bc_const_add_string(mod, "valueEquals", 11);
    BCFuncDef const function = {
        .name_idx = name,
        .code_offset = code_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 2,
        .param_count = 2,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjString* left_text = vj_string_new("same", 4);
    VjString* right_text = vj_string_new("same", 4);
    VjString* different_text = vj_string_new("other", 5);
    ASSERT_NE(left_text, nullptr);
    ASSERT_NE(right_text, nullptr);
    ASSERT_NE(different_text, nullptr);
    VjObject* object = vj_object_new(91, 0);
    VjObject* other_object = vj_object_new(91, 0);
    ASSERT_NE(object, nullptr);
    ASSERT_NE(other_object, nullptr);
    const VjValue pairs[][2] = {
        {vj_value_null(), vj_value_null()},
        {vj_value_bool(true), vj_value_bool(false)},
        {vj_value_int(42), vj_value_int(42)},
        {vj_value_double(2.5), vj_value_double(2.5)},
        {vj_value_string(left_text), vj_value_string(right_text)},
        {vj_value_string(left_text), vj_value_string(different_text)},
        {vj_value_object(object), vj_value_object(object)},
        {vj_value_object(object), vj_value_object(other_object)},
    };
    for (int invocation = 0; invocation < 48; ++invocation) {
        VjValue arguments[2] = {
            pairs[invocation % 8][0],
            pairs[invocation % 8][1],
        };
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "valueEquals", arguments, 2, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_bool(result));
        ASSERT_EQ(vj_as_bool(result), vj_value_equal(arguments[0], arguments[1]));
    }

    VjFunction const* tiered = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(tiered->baseline_code, nullptr);
    ASSERT_TRUE(tiered->baseline_execution_count > 0);
    ASSERT_EQ(tiered->baseline_deopt_count, 0U);
    ASSERT_EQ(tiered->baseline_bailout_count, 0U);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(exec_push_constants) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = {
        OP_INT_0,      // push 0
        OP_INT_1,      // push 1
        OP_INT_2,      // push 2
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    // Check stack: [0, 1, 2]
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 2);
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 1)), 1);
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 2)), 0);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_stack_ops) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = {
        OP_INT_1,      // [1]
        OP_INT_2,      // [1, 2]
        OP_DUP,        // [1, 2, 2]
        OP_SWAP,       // [1, 2, 2] -> [1, 2, 2] (swap top 2)
        OP_POP,        // [1, 2]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 2);
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 1)), 1);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_arithmetic) {
    VjVM* vm = vj_vm_create();

    // Test: 3 + 4 * 2 - 1 = 10 (but we do it as stack ops)
    // Push 3, 4, mul -> 12, sub with 3 -> wait, let's simplify
    // 5 + 3 = 8
    uint8_t code[] = {
        OP_INT_2,      // [2]
        OP_INT_1,      // [2, 1]
        OP_INT_1,      // [2, 1, 1]
        OP_ADD,        // [2, 2]
        OP_ADD,        // [4]
        OP_INT_1,      // [4, 1]
        OP_ADD,        // [5]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 5);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_comparison) {
    VjVM* vm = vj_vm_create();

    // 1 < 2 = true
    uint8_t code[] = {
        OP_INT_1,      // [1]
        OP_INT_2,      // [1, 2]
        OP_LT,         // [true]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_TRUE(vj_is_bool(vj_vm_peek(vm, 0)));
    ASSERT_TRUE(vj_as_bool(vj_vm_peek(vm, 0)));

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_logical) {
    VjVM* vm = vj_vm_create();

    // !false = true
    uint8_t code[] = {
        OP_FALSE,      // [false]
        OP_NOT,        // [true]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_TRUE(vj_as_bool(vj_vm_peek(vm, 0)));

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_jump_if_false_consumes_condition) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = {
        OP_FALSE,
        OP_JUMP_IF_FALSE, 0, 0,
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);
    ASSERT_EQ((size_t)(vm->stack.value_stack.top - vm->stack.value_stack.values), 0);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_locals) {
    VjVM* vm = vj_vm_create();

    // store 42 in local 0, then load it
    uint8_t code[] = {
        OP_INT_1,           // [1] - placeholder for local 0
        OP_INT_2,           // [1, 2]
        OP_INT_2,           // [1, 2, 2]
        OP_ADD,             // [1, 4]
        OP_STORE_LOCAL, 0,  // [1] - store 4 in slot 0 and consume it
        OP_LOAD_LOCAL, 0,   // [1, 4]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    // Top should be 4
    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 4);
    ASSERT_EQ((size_t)(vm->stack.value_stack.top - vm->stack.value_stack.values), 2);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_negation) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = {
        OP_INT_2,      // [2]
        OP_INT_1,      // [2, 1]
        OP_ADD,        // [3]
        OP_NEG,        // [-3]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), -3);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(exec_inc_dec) {
    VjVM* vm = vj_vm_create();

    uint8_t code[] = {
        OP_INT_2,      // [2]
        OP_INC,        // [3]
        OP_INC,        // [4]
        OP_DEC,        // [3]
        OP_HALT
    };
    BCModule* mod = create_simple_module(code, sizeof(code));

    vj_vm_load_module(vm, mod);
    VjResult const result = vj_vm_run(vm);
    ASSERT_EQ(result, VJ_RESULT_HALTED);

    ASSERT_EQ(vj_as_int(vj_vm_peek(vm, 0)), 3);

    bc_module_destroy(mod);
    vj_vm_destroy(vm);
}

TEST(vm_mid_tier_admits_working_set_before_isolated_leaf_threshold) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_BASELINE_INLINE", "0", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("mid-tier-working-set-admission");
    ASSERT_NE(mod, nullptr);

    const uint32_t callee_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t callee_name = bc_const_add_string(mod, "handlerLeaf", 11);
    const BCFuncDef callee = {
        .name_idx = callee_name,
        .code_offset = callee_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - callee_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = 0,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const uint32_t handler_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    const uint32_t handler_name = bc_const_add_string(mod, "requestHandler", 14);
    const BCFuncDef handler = {
        .name_idx = handler_name,
        .code_offset = handler_offset,
        .code_size = static_cast<uint32_t>(mod->code_size) - handler_offset,
        .max_stack = 2,
        .max_locals = 1,
        .param_count = 1,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &handler), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    VjFunction* const handler_function =
        vm->constant_caches[0].functions[1]->function;
    for (int value = 0; value < 256; ++value) {
        VjValue argument = vj_value_int(value);
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, "requestHandler", &argument, 1, &result),
                  VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), value + 1);
    }

    ASSERT_TRUE(handler_function->baseline_execution_count >= 128U);
    ASSERT_TRUE(handler_function->baseline_execution_count < 1024U);
    ASSERT_TRUE(handler_function->tier_activation_count >= 256U);
    VjBaselineCallSiteStats call_stats{};
    ASSERT_TRUE(vj_baseline_call_site_stats(handler_function->baseline_code, 0,
                                            &call_stats));
    ASSERT_TRUE(call_stats.activation_plan_hit_count > 0U);
    ASSERT_TRUE(handler_function->mid_tier_compile_attempted);

    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_BASELINE_INLINE");
    unsetenv("VJ_VM_MID_TIER");
}

// ============================================================================
// Interpreter Options Tests
// ============================================================================

TEST(interpreter_options) {
    VjInterpreterOptions const opts = vj_interpreter_default_options();

    ASSERT_FALSE(opts.single_step);
    ASSERT_FALSE(opts.trace_execution);
    ASSERT_FALSE(opts.trace_stack);
    ASSERT_TRUE(opts.check_overflow);
    ASSERT_EQ(opts.max_iterations, 0);
}

TEST(result_names) {
    ASSERT_EQ(strcmp(vj_result_name(VJ_RESULT_OK), "OK"), 0);
    ASSERT_EQ(strcmp(vj_result_name(VJ_RESULT_STACK_OVERFLOW), "STACK_OVERFLOW"), 0);
    ASSERT_EQ(strcmp(vj_result_name(VJ_RESULT_TYPE_ERROR), "TYPE_ERROR"), 0);
}

// ============================================================================
// Native Function Tests
// ============================================================================

TEST(vm_host_native_call_roots_arguments_and_rejects_foreign_values) {
    VjVM* const owner = vj_vm_create();
    ASSERT_NE(owner, nullptr);
    owner->config.suppress_errors = true;
    {
        VMAllocationScope allocation_scope(owner);
        ASSERT_TRUE(vj_vm_register_native(owner, "collectAndObserve",
                                          host_native_collect_and_observe, 1));
    }
    VjValue const callback = [&] {
        VjValue value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(owner, "collectAndObserve", &value));
        return value;
    }();

    VjValue owner_value = vj_value_null();
    {
        VMAllocationScope allocation_scope(owner);
        owner_value = vj_value_string(vj_string_new("host-call-root", 14));
    }
    g_host_native_gc_calls.store(0, std::memory_order_relaxed);
    VjValue result = vj_value_null();
    const VjResult host_call_status =
        vj_vm_call_value(owner, callback, &owner_value, 1, &result);
    ASSERT_EQ(host_call_status, VJ_RESULT_OK);
    ASSERT_TRUE(vj_as_bool(result));
    ASSERT_EQ(g_host_native_gc_calls.load(std::memory_order_relaxed), 1);
    vj_vm_release_returned_value(owner, result);

    VjVM* const foreign_owner = vj_vm_create();
    ASSERT_NE(foreign_owner, nullptr);
    VjValue foreign_value = vj_value_null();
    {
        VMAllocationScope allocation_scope(foreign_owner);
        foreign_value = vj_value_string(vj_string_new("foreign", 7));
    }
    ASSERT_TRUE(vj_vm_set_global(foreign_owner, "foreignValue", foreign_value));
    ASSERT_EQ(vj_vm_call_value(owner, callback, &foreign_value, 1, &result),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(g_host_native_gc_calls.load(std::memory_order_relaxed), 1);

    ASSERT_TRUE(vj_vm_register_native(foreign_owner, "foreignCallback",
                                      host_native_collect_and_observe, 1));
    VjValue const foreign_callback = [&] {
        VjValue value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(foreign_owner, "foreignCallback", &value));
        return value;
    }();
    ASSERT_EQ(vj_vm_call_value(owner, foreign_callback, &owner_value, 1, &result),
              VJ_RESULT_TYPE_ERROR);
    ASSERT_EQ(g_host_native_gc_calls.load(std::memory_order_relaxed), 1);

    vj_vm_clear_error(owner);
    vj_vm_destroy(foreign_owner);
    vj_vm_destroy(owner);
}

TEST(vm_public_value_ingress_rejects_foreign_and_forged_values) {
    VjVM* const owner = vj_vm_create();
    ASSERT_NE(owner, nullptr);
    VjVM* const foreign_owner = vj_vm_create();
    ASSERT_NE(foreign_owner, nullptr);

    VjValue foreign_value = vj_value_null();
    {
        VMAllocationScope allocation_scope(foreign_owner);
        foreign_value = vj_value_string(vj_string_new("foreign-ingress", 15));
    }
    ASSERT_TRUE(vj_vm_define_global(foreign_owner, "foreignIngress", foreign_value));

    ASSERT_TRUE(vj_vm_define_global(owner, "stableIngress", vj_value_int(17)));
    ASSERT_FALSE(vj_vm_define_global(owner, "foreignIngress", foreign_value));
    ASSERT_FALSE(vj_vm_set_global(owner, "stableIngress", foreign_value));
    VjValue stable_value = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(owner, "stableIngress", &stable_value));
    ASSERT_EQ(vj_as_int(stable_value), 17);

    size_t const saved_stack_depth = vj_stack_depth(&owner->stack);
    ASSERT_FALSE(vj_vm_push(owner, foreign_value));
    ASSERT_EQ(vj_stack_depth(&owner->stack), saved_stack_depth);

    VjValue const forged_object = VjValue{
        .bits = QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << TAG_SHIFT) | 0x1234U};
    ASSERT_FALSE(vj_vm_define_global(owner, "forgedIngress", forged_object));
    ASSERT_FALSE(vj_vm_push(owner, forged_object));
    ASSERT_EQ(vj_stack_depth(&owner->stack), saved_stack_depth);

    VjFuture* const foreign_task = vj_vm_task_submit(
        owner, foreign_value, nullptr, 0);
    ASSERT_EQ(foreign_task, nullptr);
    VjValue const valid_callee = [&] {
        ASSERT_TRUE(vj_vm_register_native(owner, "ingressCallee",
                                          host_native_collect_and_observe, 1));
        VjValue value = vj_value_null();
        ASSERT_TRUE(vj_vm_get_global(owner, "ingressCallee", &value));
        return value;
    }();
    VjFuture* const foreign_argument_task = vj_vm_task_submit(
        owner, valid_callee, &foreign_value, 1);
    ASSERT_EQ(foreign_argument_task, nullptr);

    vj_vm_destroy(foreign_owner);
    vj_vm_destroy(owner);
}

TEST(vm_dynamic_scalar_contract_rejects_before_entry) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vm->config.suppress_errors = true;
    BCModule* mod = bc_module_create("scalarEntryContract");
    ASSERT_NE(mod, nullptr);
    const auto effect = bc_const_add_string(mod, "entered", 7);
    bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 1);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(effect));
    bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 42);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraint{0, VJ_TYPE_STRING};
    BCFuncDef definition{};
    definition.name_idx = bc_const_add_string(mod, "typedTarget", 11);
    definition.code_size = static_cast<uint32_t>(mod->code_size);
    definition.max_stack = 2;
    definition.max_locals = 1;
    definition.param_count = 1;
    definition.flags = BC_FUNC_FLAG_EXPORTED;
    definition.has_call_contract = true;
    definition.constraint_count = 1;
    definition.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &definition), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    VjValue callable;
    ASSERT_TRUE(vj_vm_get_global(vm, "typedTarget", &callable));
    VjValue result = vj_value_null();
    VjValue valid = vj_value_string(vj_string_new("valid", 5));
    ASSERT_TRUE(vj_vm_set_global(vm, "validArgument", valid));
    // Warm the real baseline entry, then reject without executing that entry.
    for (int iteration = 0; iteration < 64; ++iteration) {
        ASSERT_EQ(vj_vm_call_value(vm, callable, &valid, 1, &result), VJ_RESULT_OK);
        ASSERT_EQ(vj_as_int(result), 42);
    }
    const VjFunction* function = vj_is_closure(callable)
        ? vj_as_closure(callable)->function : vj_as_function(callable);
    ASSERT_NE(function, nullptr);
    ASSERT_TRUE(function->baseline_execution_count > 0);
    const auto executions = function->baseline_execution_count;
    VjValue invalid[] = {vj_value_int(7), vj_value_bool(true), vj_value_double(1.5), vj_value_null()};
    for (VjValue argument : invalid) {
        ASSERT_TRUE(vj_vm_set_global(vm, "entered", vj_value_int(0)));
        ASSERT_EQ(vj_vm_call_value(vm, callable, &argument, 1, &result), VJ_RESULT_TYPE_ERROR);
        VjValue entered;
        ASSERT_TRUE(vj_vm_get_global(vm, "entered", &entered));
        ASSERT_EQ(vj_as_int(entered), 0);
        ASSERT_EQ(function->baseline_execution_count, executions);
        vj_vm_clear_error(vm);
    }
    // The same unused-parameter body exposes strict scalar matching without
    // introducing arithmetic or implicit conversion into the oracle.
    const uint32_t kinds[] = {VJ_TYPE_STRING, VJ_TYPE_INT, VJ_TYPE_BOOL, VJ_TYPE_FLOAT, VJ_TYPE_NULL};
    VjValue values[] = {valid, vj_value_int(7), vj_value_bool(true), vj_value_double(1.5), vj_value_null()};
    for (size_t target = 0; target < 5; ++target) {
        mod->func_table.functions[0].parameter_constraints[0].kind = kinds[target];
        for (size_t source = 0; source < 5; ++source) {
            ASSERT_TRUE(vj_vm_set_global(vm, "entered", vj_value_int(0)));
            const auto before = function->baseline_execution_count;
            const auto status = vj_vm_call_value(vm, callable, &values[source], 1, &result);
            VjValue entered;
            ASSERT_TRUE(vj_vm_get_global(vm, "entered", &entered));
            if (source == target) {
                ASSERT_EQ(status, VJ_RESULT_OK);
                ASSERT_EQ(vj_as_int(entered), 1);
                ASSERT_EQ(vj_as_int(result), 42);
            } else {
                ASSERT_EQ(status, VJ_RESULT_TYPE_ERROR);
                ASSERT_EQ(vj_as_int(entered), 0);
                ASSERT_EQ(function->baseline_execution_count, before);
                vj_vm_clear_error(vm);
            }
        }
    }
    mod->func_table.functions[0].parameter_constraints[0].kind = VJ_TYPE_STRING;
    ASSERT_EQ(vj_vm_call_value(vm, callable, &valid, 1, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 42);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(vm_compiled_dynamic_caller_checks_scalar_contract) {
    for (unsigned lane = 0; lane < 8; ++lane) {
        const bool mid = lane >= 4;
        const bool bare_function = (lane % 2) != 0;
        const bool inline_target = (lane % 4) >= 2;
        ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
        ASSERT_EQ(setenv("VJ_VM_MID_TIER", mid ? "1" : "0", 1), 0);
        VjVM* vm = vj_vm_create();
        ASSERT_NE(vm, nullptr);
        vj::vm::VmExecutionScope owner_scope(vm);
        ASSERT_TRUE(static_cast<bool>(owner_scope));
        vm->config.suppress_errors = true;
        BCModule* mod = bc_module_create("compiledScalarContract");
        ASSERT_NE(mod, nullptr);
        const auto target_name = bc_const_add_string(mod, "typedTarget", 11);
        const auto argument_name = bc_const_add_string(mod, "argument", 8);
        const auto effect_name = bc_const_add_string(mod, "entered", 7);
        if (!inline_target) {
            bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 1);
            bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(effect_name));
        }
        bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 42);
        bc_emit_op(mod, BC_RETURN);
        BCCallParameterConstraint constraint{0, VJ_TYPE_STRING};
        BCFuncDef target{};
        target.name_idx = target_name;
        target.code_size = static_cast<uint32_t>(mod->code_size);
        target.max_stack = 2; target.max_locals = 1; target.param_count = 1;
        target.flags = BC_FUNC_FLAG_EXPORTED;
        target.has_call_contract = true; target.constraint_count = 1;
        target.parameter_constraints = &constraint;
        ASSERT_EQ(bc_func_add(mod, &target), 0U);
        BCFuncDef caller{};
        caller.name_idx = bc_const_add_string(mod, "dynamicCaller", 13);
        caller.code_offset = static_cast<uint32_t>(mod->code_size);
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(target_name));
        bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(argument_name));
        bc_emit_op_u8(mod, BC_CALL, 1);
        bc_emit_op(mod, BC_RETURN);
        caller.code_size = static_cast<uint32_t>(mod->code_size) - caller.code_offset;
        caller.max_stack = 2; caller.flags = BC_FUNC_FLAG_EXPORTED;
        ASSERT_EQ(bc_func_add(mod, &caller), 1U);
        ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
        VjValue valid = vj_value_string(vj_string_new("valid", 5));
        ASSERT_TRUE(vj_vm_set_global(vm, "argument", valid));
        ASSERT_TRUE(vj_vm_set_global(vm, "savedArgument", valid));
        VjValue result = vj_value_null();
        auto* target_function = vm->constant_caches[0].functions[0]->function;
        auto* caller_function = vm->constant_caches[0].functions[1]->function;
        if (bare_function) {
            ASSERT_TRUE(vj_vm_set_global(vm, "typedTarget", vj_value_function(target_function)));
        }
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        for (unsigned iteration = 0; iteration < 128 ||
             (mid && caller_function->mid_tier_execution_count == 0); ++iteration) {
            ASSERT_TRUE(std::chrono::steady_clock::now() < deadline);
            ASSERT_EQ(vj_vm_call(vm, "dynamicCaller", nullptr, 0, &result), VJ_RESULT_OK);
            ASSERT_EQ(vj_as_int(result), 42);
            std::this_thread::yield();
        }
        ASSERT_TRUE(caller_function->baseline_execution_count > 0);
        if (mid) ASSERT_TRUE(caller_function->mid_tier_execution_count > 0);
        if (inline_target) {
            VjBaselineCallSiteStats stats{};
            ASSERT_TRUE(vj_baseline_call_site_stats(caller_function->baseline_code, 0, &stats));
            ASSERT_TRUE(stats.inlined);
        }
        for (bool feedback : {true, false}) {
            printf("    compiled scalar boundary: mid=%d bare=%d inline=%d feedback=%d\n",
                   mid, bare_function, inline_target, feedback);
            vm->baseline_call_feedback_enabled = feedback;
            ASSERT_TRUE(vj_vm_set_global(vm, "entered", vj_value_int(0)));
            ASSERT_TRUE(vj_vm_set_global(vm, "argument", vj_value_int(7)));
            const auto target_executions = target_function->baseline_execution_count;
            const auto target_mid_executions = target_function->mid_tier_execution_count;
            const auto caller_deopts = caller_function->baseline_deopt_count;
            const auto caller_mid_deopts = caller_function->mid_tier_deopt_count;
            const auto invalid_status = vj_vm_call(vm, "dynamicCaller", nullptr, 0, &result);
            if (invalid_status != VJ_RESULT_TYPE_ERROR)
                printf("    dynamic contract status=%d mid_deopts=%llu\n",
                    static_cast<int>(invalid_status),
                    static_cast<unsigned long long>(caller_function->mid_tier_deopt_count));
            ASSERT_EQ(invalid_status, VJ_RESULT_TYPE_ERROR);
            VjValue entered;
            ASSERT_TRUE(vj_vm_get_global(vm, "entered", &entered));
            ASSERT_EQ(vj_as_int(entered), 0);
            ASSERT_EQ(target_function->baseline_execution_count, target_executions);
            ASSERT_EQ(target_function->mid_tier_execution_count, target_mid_executions);
            ASSERT_EQ(caller_function->baseline_deopt_count, caller_deopts);
            ASSERT_EQ(caller_function->mid_tier_deopt_count, caller_mid_deopts);
            vj_vm_clear_error(vm);
            ASSERT_TRUE(vj_vm_set_global(vm, "argument", valid));
            ASSERT_EQ(vj_vm_call(vm, "dynamicCaller", nullptr, 0, &result), VJ_RESULT_OK);
            ASSERT_EQ(vj_as_int(result), 42);
        }
        vj_vm_destroy(vm);
        bc_module_destroy(mod);
    }
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(mid_tier_static_global_call_uses_owner_snapshot) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("staticGlobalCall");
    ASSERT_NE(mod, nullptr);
    const char* target_text = "staticTarget";
    const auto target_name = bc_const_add_string(
        mod, target_text, std::strlen(target_text));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef target{};
    target.name_idx = target_name;
    target.code_size = static_cast<std::uint32_t>(mod->code_size);
    target.max_stack = 1;
    target.max_locals = 1;
    target.param_count = 1;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &target), 0U);

    const char* caller_text = "staticCaller";
    BCFuncDef caller{};
    caller.name_idx = bc_const_add_string(
        mod, caller_text, std::strlen(caller_text));
    caller.code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<std::uint16_t>(target_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) -
                       caller.code_offset;
    caller.max_stack = 2;
    caller.max_locals = 1;
    caller.param_count = 1;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    ASSERT_EQ(vj_runtime_feedback_invocation_count(profile), 0U);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    // Resolving a static managed target also materializes its owner-side
    // profile, so a worker can recursively build the target graph after the
    // live feedback manager is no longer available.
    ASSERT_NE(vj_runtime_feedback_related_function(snapshot, mod, 0), nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    bool has_generic_call = false;
    bool has_target_guard = false;
    for (std::size_t index = 0;
         index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        has_generic_call |= node->opcode == VJ_MID_TIER_CALL_GENERIC;
        if (node->opcode == VJ_MID_TIER_CHECK_CALL_TARGET) {
            has_target_guard = true;
            ASSERT_EQ(node->call_target_module, mod);
            ASSERT_EQ(node->call_target_function_index, 0U);
            ASSERT_NE(node->call_target_identity, nullptr);
        }
    }
    ASSERT_FALSE(has_generic_call);
    ASSERT_TRUE(has_target_guard);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_dynamic_leaf_inline_uses_only_frozen_callee_feedback) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("dynamicLeafSnapshot");
    ASSERT_NE(mod, nullptr);

    const auto callee_name = bc_const_add_string(mod, "leaf", 4);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u16(mod, BC_O_GET, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef callee{};
    callee.name_idx = callee_name;
    callee.code_size = static_cast<std::uint32_t>(mod->code_size);
    callee.max_stack = 1;
    callee.max_locals = 1;
    callee.param_count = 1;
    callee.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const auto caller_name = bc_const_add_string(mod, "caller", 6);
    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 1;
    caller.max_locals = 1;
    caller.param_count = 1;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* live_caller = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    auto* live_callee = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(live_caller, nullptr);
    ASSERT_NE(live_callee, nullptr);
    VjFunction* const target_function = vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(target_function, nullptr);
    target_function->runtime_profile = live_callee;

    const VjRuntimeShapeObservation receiver_shape{
        .shape_id = 7,
        .type_id = 1,
        .field_count = 1,
        .lazy = false,
        .valid = true,
    };
    vj_runtime_feedback_record_object_load(live_callee, 1, 0,
                                           receiver_shape, vj_value_int(42));
    const VjRuntimeCallTargetObservation target{
        .kind = VJ_RUNTIME_CALL_TARGET_FUNCTION,
        .identity = target_function,
        .function = target_function,
        .module = mod,
        .function_index = 0,
        .valid = true,
    };
    const VjValue argument = vj_value_null();
    vj_runtime_feedback_record_call(live_caller, call_offset, 1,
                                    &argument, target);
    auto* snapshot = vj_runtime_feedback_clone(live_caller);
    ASSERT_NE(snapshot, nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(snapshot, mod, 0), nullptr);

    // Make live feedback unavailable after capture. Graph construction must
    // still use the immutable dependency embedded in the owner snapshot.
    target_function->runtime_profile = nullptr;
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_CHECK_OBJECT_SHAPE), nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_LOAD_FIELD), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_GENERIC_LOAD_FIELD), nullptr);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_known_managed_call_preserves_scalar_i64_argument) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("knownManagedScalarCall");
    ASSERT_NE(mod, nullptr);

    const auto target_name = bc_const_add_string(mod, "scalarTarget", 11);
    const auto missing_native = bc_const_add_string(mod, "missingNative", 13);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(missing_native));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraint{0, VJ_TYPE_INT};
    BCFuncDef target{};
    target.name_idx = target_name;
    target.code_size = static_cast<std::uint32_t>(mod->code_size);
    target.max_stack = 2;
    target.max_locals = 1;
    target.param_count = 1;
    target.return_type = BC_TYPE_I64;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    target.has_call_contract = true;
    target.constraint_count = 1;
    target.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &target), 0U);

    const auto caller_name = bc_const_add_string(mod, "scalarCaller", 12);
    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(target_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    const auto call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 2;
    caller.max_locals = 1;
    caller.param_count = 1;
    caller.return_type = BC_TYPE_I64;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    caller.has_call_contract = true;
    caller.constraint_count = 1;
    caller.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    const auto* call = vj_mid_tier_graph_find_first_node(
        graph, VJ_MID_TIER_CALL_KNOWN_TARGET);
    ASSERT_NE(call, nullptr);
    ASSERT_EQ(call->bytecode_offset, call_offset);
    ASSERT_EQ(call->argument_count, 1U);
    ASSERT_EQ(call->input_count, 2U);
    const auto* scalar_argument = vj_mid_tier_graph_node(
        graph, call->inputs[1]);
    ASSERT_NE(scalar_argument, nullptr);
    ASSERT_EQ(scalar_argument->representation, VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BOX_INT64), nullptr);
    ASSERT_NE(call->frame_state, nullptr);
    ASSERT_EQ(call->frame_state->result_stack_index, 0U);
    ASSERT_EQ(call->frame_state->stack_count, 2U);
    ASSERT_EQ(call->frame_state->stack[1].kind,
              VJ_MID_TIER_FRAME_VALUE_NODE);
    ASSERT_EQ(call->frame_state->stack[1].representation,
              VJ_MID_TIER_REP_INT64);
    ASSERT_EQ(call->frame_state->stack[1].node_id,
              scalar_argument->id);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

// A module provider is reentrant and may grow either table before resolving
// the original name. Binding lookup must reacquire descriptors after it runs.
TEST(vm_lazy_binding_survives_provider_table_growth) {
    for (bool provider_success : {false, true}) {
        struct ProviderState {
            BCModule* modules[64]{};
            size_t count = 0;
            bool success = false;
            bool publish_target = true;
        } state;
        state.success = provider_success;
        VjVMConfig config = vj_vm_default_config();
        config.lazy_function_publication = true;
        config.lazy_module_provider_context = &state;
        config.lazy_module_provider = [](void* context, VjVM* vm, const char* name) {
            auto* state = static_cast<ProviderState*>(context);
            const size_t cache_capacity = vm->constant_cache_capacity;
            while (vm->constant_cache_capacity == cache_capacity) {
                ASSERT_TRUE(state->count < 64);
                BCModule* module = bc_module_create("providerGrowth");
                ASSERT_NE(module, nullptr);
                state->modules[state->count++] = module;
                ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);
            }
            const size_t global_capacity = vm->globals.capacity;
            for (size_t i = 0; vm->globals.capacity == global_capacity; ++i) {
                char global_name[64];
                std::snprintf(global_name, sizeof(global_name), "providerGrowth%zu", i);
                ASSERT_TRUE(vj_vm_define_global(vm, global_name, vj_value_int(1)));
            }
            if (state->publish_target) {
                ASSERT_TRUE(vj_vm_define_global(vm, name, vj_value_int(42)));
            }
            return state->success;
        };
        VjVM* vm = vj_vm_create_with_config(&config);
        ASSERT_NE(vm, nullptr);
        BCModule* caller = bc_module_create("providerCaller");
        ASSERT_NE(caller, nullptr);
        const char* name = "providerTarget.vj::value";
        const auto name_index = bc_const_add_string(caller, name, std::strlen(name));
        ASSERT_EQ(vj_vm_load_module(vm, caller), VJ_RESULT_OK);
        ASSERT_TRUE(vj_vm_define_global(vm, name, vj_value_null()));
        VjValue result = vj_value_null();
        ASSERT_TRUE(vj::vm::vj_vm_load_global_binding_impl(vm, caller, name_index, &result));
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 42);
        ASSERT_TRUE(vj::vm::vj_vm_store_global_binding_impl(
            vm, caller, name_index, vj_value_int(43)));
        ASSERT_TRUE(vj::vm::vj_vm_load_global_binding_impl(vm, caller, name_index, &result));
        ASSERT_EQ(vj_as_int(result), 43);
        // A missing global reaches STORE_GLOBAL's post-provider definition,
        // which consumes the returned module-cache descriptor as well.
        state.publish_target = false;
        const char* new_name = "providerTarget.vj::newValue";
        const auto new_index = bc_const_add_string(caller, new_name, std::strlen(new_name));
        ASSERT_TRUE(vj::vm::vj_vm_store_global_binding_impl(
            vm, caller, new_index, vj_value_int(99)));
        ASSERT_TRUE(vj::vm::vj_vm_load_global_binding_impl(vm, caller, new_index, &result));
        ASSERT_EQ(vj_as_int(result), 99);
        vj_vm_destroy(vm);
        bc_module_destroy(caller);
        for (size_t i = 0; i < state.count; ++i) bc_module_destroy(state.modules[i]);
    }
}

TEST(mid_tier_static_linked_call_resolves_lazy_module_binding) {
    VjVMConfig config = vj_vm_default_config();
    config.lazy_function_publication = true;
    VjVM* vm = vj_vm_create_with_config(&config);
    ASSERT_NE(vm, nullptr);

    BCModule* target_mod = bc_module_create("lazyTargetModule");
    ASSERT_NE(target_mod, nullptr);
    const char* target_text = "lazyTarget.vj::staticTarget";
    const auto target_name = bc_const_add_string(
        target_mod, target_text, std::strlen(target_text));
    bc_emit_op(target_mod, BC_LOAD_LOCAL_0);
    bc_emit_op(target_mod, BC_RETURN);
    BCCallParameterConstraint target_constraints[] = {
        {0, VJ_TYPE_INT}, {1, VJ_TYPE_INT}};
    BCFuncDef target_def{};
    target_def.name_idx = target_name;
    target_def.code_size = static_cast<std::uint32_t>(target_mod->code_size);
    target_def.max_stack = 1;
    target_def.max_locals = 2;
    target_def.param_count = 2;
    target_def.return_type = BC_TYPE_I64;
    target_def.flags = BC_FUNC_FLAG_EXPORTED | BC_FUNC_FLAG_ASYNC;
    target_def.has_call_contract = true;
    target_def.constraint_count = 2;
    target_def.parameter_constraints = target_constraints;
    ASSERT_EQ(bc_func_add(target_mod, &target_def), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, target_mod), VJ_RESULT_OK);

    // The caller carries a different constant-pool index. The target module
    // has no local reference that would eagerly publish this function, so the
    // feedback resolver must use the authenticated module identity index.
    BCModule* caller_mod = bc_module_create("lazyCallerModule");
    ASSERT_NE(caller_mod, nullptr);
    const auto caller_target_name = bc_const_add_string(
        caller_mod, target_text, std::strlen(target_text));
    const auto caller_name = bc_const_add_string(
        caller_mod, "staticCaller", std::strlen("staticCaller"));
    bc_emit_op(caller_mod, BC_LOAD_LOCAL_0);
    bc_emit_op(caller_mod, BC_LOAD_LOCAL_1);
    bc_emit_op_u32(caller_mod, BC_CALL_LINKED, caller_target_name);
    bc_emit_u8_raw(caller_mod, 2);
    bc_emit_op(caller_mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_size = static_cast<std::uint32_t>(caller_mod->code_size);
    caller.max_stack = 2;
    caller.max_locals = 2;
    caller.param_count = 2;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(caller_mod, &caller), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, caller_mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(
        manager, caller_mod, 0);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    const auto* static_target = vj_runtime_feedback_static_global_target(
        profile, caller_target_name);
    ASSERT_NE(static_target, nullptr);
    ASSERT_EQ(static_target->module, target_mod);
    ASSERT_EQ(static_target->function_index, 0U);

    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(caller_mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    bool has_generic_call = false;
    bool has_target_guard = false;
    const VjMidTierNodeView* typed_call = nullptr;
    for (std::size_t index = 0;
         index < vj_mid_tier_graph_node_count(graph); ++index) {
        const auto* node = vj_mid_tier_graph_node(graph, index);
        has_generic_call |= node->opcode == VJ_MID_TIER_CALL_GENERIC;
        if (node->opcode == VJ_MID_TIER_CALL_KNOWN_TARGET ||
            node->opcode == VJ_MID_TIER_CALL_DIRECT_TARGET) {
            typed_call = node;
        }
        if (node->opcode == VJ_MID_TIER_CHECK_CALL_TARGET) {
            has_target_guard = true;
            ASSERT_EQ(node->call_target_module, target_mod);
            ASSERT_EQ(node->call_target_function_index, 0U);
        }
    }
    ASSERT_FALSE(has_generic_call);
    ASSERT_TRUE(has_target_guard);
    ASSERT_NE(typed_call, nullptr);
    ASSERT_NE(typed_call->frame_state, nullptr);
    ASSERT_EQ(typed_call->frame_state->stack_count, 2U);
    ASSERT_EQ(typed_call->frame_state->stack[1].representation,
              VJ_MID_TIER_REP_INT64);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(caller_mod);
    bc_module_destroy(target_mod);
}

TEST(mid_tier_fuses_string_str_i64_value_call) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("stringStrI64Value");
    ASSERT_NE(mod, nullptr);

    const auto string_str_name = bc_const_add_string(mod, "_string_str", 11);
    const auto code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(string_str_name));
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    const auto call_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const auto function_name = bc_const_add_string(mod, "stringStrI64", 11);
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 2,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_STRING,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_NATIVE_I64_TO_VALUE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BOX_INT64), nullptr);
    vj_mid_tier_graph_destroy(graph);

    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    (void)call_offset;
}

TEST(mid_tier_preserves_typed_integer_through_direct_wrapper) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("typedStringWrapper");
    ASSERT_NE(mod, nullptr);

    const auto string_str_name = bc_const_add_string(mod, "_string_str", 11);
    const auto wrapper_name = bc_const_add_string(mod, "typedStringWrapper", 18);
    const auto caller_name = bc_const_add_string(mod, "typedStringCaller", 17);
    const auto wrapper_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(string_str_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    const auto wrapper_size = static_cast<std::uint32_t>(mod->code_size) - wrapper_offset;
    BCCallParameterConstraint constraint{0, VJ_TYPE_INT};
    BCFuncDef wrapper{};
    wrapper.name_idx = wrapper_name;
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = wrapper_size;
    wrapper.max_stack = 2;
    wrapper.max_locals = 1;
    wrapper.param_count = 1;
    wrapper.return_type = BC_TYPE_STRING;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    wrapper.has_call_contract = true;
    wrapper.constraint_count = 1;
    wrapper.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &wrapper), 0U);

    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(wrapper_name));
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 42);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 2;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_NATIVE_I64_TO_VALUE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BOX_INT64), nullptr);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(mid_tier_fuses_array_reserve_tagged_i64_value_call) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("arrayReserveTaggedI64Value");
    ASSERT_NE(mod, nullptr);

    const auto reserve_name = bc_const_add_string(mod, "_array_reserve", 14);
    const auto function_name = bc_const_add_string(mod, "reserveArray", 12);
    const auto code_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(reserve_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 8);
    bc_emit_op_u8(mod, BC_CALL, 2);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraints[] = {
        {0, VJ_TYPE_ARRAY},
        {1, VJ_TYPE_INT},
    };
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(mod->code_size) - code_offset,
        .max_stack = 3,
        .max_locals = 2,
        .param_count = 2,
        .return_type = BC_TYPE_ARRAY,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
        .parameter_constraints = constraints,
        .constraint_count = 2,
        .has_call_contract = true,
    };
    ASSERT_EQ(bc_func_add(mod, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjValue reserve_binding = vj_value_null();
    ASSERT_TRUE(vj_vm_get_global(vm, "_array_reserve", &reserve_binding));
    ASSERT_TRUE(vj_is_obj(reserve_binding));
    ASSERT_EQ(reinterpret_cast<VjNative*>(vj_as_obj(reserve_binding))->scalar_signature,
              VJ_NATIVE_SCALAR_TAGGED_I64_TO_VALUE);
    ASSERT_TRUE(vj::vm::vj_vm_is_canonical_array_reserve_impl(
        reinterpret_cast<VjNative*>(vj_as_obj(reserve_binding))));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 0);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 0, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_NATIVE_TAGGED_I64_TO_VALUE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BOX_INT64), nullptr);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_snapshots_direct_callee_static_globals) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* mod = bc_module_create("directStaticStringWrapper");
    ASSERT_NE(mod, nullptr);

    const auto string_str_name = bc_const_add_string(mod, "_string_str", 11);
    const auto wrapper_name = bc_const_add_string(mod, "directStringWrapper", 19);
    const auto caller_name = bc_const_add_string(mod, "directStringCaller", 18);

    const auto wrapper_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(string_str_name));
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CALL, 1);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraint{0, VJ_TYPE_INT};
    BCFuncDef wrapper{};
    wrapper.name_idx = wrapper_name;
    wrapper.code_offset = wrapper_offset;
    wrapper.code_size = static_cast<std::uint32_t>(mod->code_size) - wrapper_offset;
    wrapper.max_stack = 2;
    wrapper.max_locals = 1;
    wrapper.param_count = 1;
    wrapper.return_type = BC_TYPE_STRING;
    wrapper.flags = BC_FUNC_FLAG_EXPORTED;
    wrapper.has_call_contract = true;
    wrapper.constraint_count = 1;
    wrapper.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &wrapper), 0U);

    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u8(mod, BC_CONST_I8, 42);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 1);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 1;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    vj_runtime_feedback_resolve_static_global_targets(profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(snapshot, mod, 0), nullptr);

    VjMidTierGraph* graph = nullptr;
    ASSERT_EQ(vj_mid_tier_build_graph(mod, 1, snapshot, &graph),
              VJ_MID_TIER_BUILD_OK);
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_NATIVE_I64_TO_VALUE), nullptr);
    ASSERT_EQ(vj_mid_tier_graph_find_first_node(
                  graph, VJ_MID_TIER_BOX_INT64), nullptr);

    vj_mid_tier_graph_destroy(graph);
    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_clone_materializes_missing_direct_profile) {
    BCModule* mod = bc_module_create("missingDirectProfile");
    ASSERT_NE(mod, nullptr);
    const auto callee_name = bc_const_add_string(mod, "directCallee", 12);
    const auto caller_name = bc_const_add_string(mod, "directCaller", 12);

    const auto callee_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_u8_raw(mod, 7);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef callee{};
    callee.name_idx = callee_name;
    callee.code_offset = callee_offset;
    callee.code_size = static_cast<std::uint32_t>(mod->code_size) - callee_offset;
    callee.max_stack = 1;
    callee.max_locals = 0;
    callee.param_count = 0;
    ASSERT_EQ(bc_func_add(mod, &callee), 0U);

    const auto caller_offset = static_cast<std::uint32_t>(mod->code_size);
    bc_emit_op_u32(mod, BC_CALL_W, 0);
    bc_emit_u8_raw(mod, 0);
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = caller_name;
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(mod->code_size) - caller_offset;
    caller.max_stack = 1;
    caller.max_locals = 0;
    caller.param_count = 0;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* profile = vj_runtime_feedback_get_or_create_function(manager, mod, 1);
    ASSERT_NE(profile, nullptr);
    auto* snapshot = vj_runtime_feedback_clone(profile);
    ASSERT_NE(snapshot, nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(snapshot, mod, 0), nullptr);

    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    bc_module_destroy(mod);
}

TEST(runtime_feedback_resolves_dynamic_callee_before_snapshot) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    BCModule* callee_module = bc_module_create("dynamicSnapshotCallee");
    BCModule* caller_module = bc_module_create("dynamicSnapshotCaller");
    ASSERT_NE(callee_module, nullptr);
    ASSERT_NE(caller_module, nullptr);

    const auto callee_offset = static_cast<std::uint32_t>(callee_module->code_size);
    bc_emit_op_u8(callee_module, BC_CONST_I8, 7);
    bc_emit_op(callee_module, BC_RETURN);
    BCFuncDef callee{};
    callee.name_idx = bc_const_add_string(callee_module, "dynamicCallee", 13);
    callee.code_offset = callee_offset;
    callee.code_size = static_cast<std::uint32_t>(callee_module->code_size) - callee_offset;
    callee.max_stack = 1;
    callee.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(callee_module, &callee), 0U);

    const auto target_name = bc_const_add_string(caller_module, "dynamicTarget", 13);
    const auto caller_offset = static_cast<std::uint32_t>(caller_module->code_size);
    bc_emit_op_u16(caller_module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(target_name));
    const auto call_offset = static_cast<std::uint32_t>(caller_module->code_size);
    bc_emit_op_u8(caller_module, BC_CALL, 0);
    bc_emit_op(caller_module, BC_RETURN);
    BCFuncDef caller{};
    caller.name_idx = bc_const_add_string(caller_module, "dynamicCaller", 13);
    caller.code_offset = caller_offset;
    caller.code_size = static_cast<std::uint32_t>(caller_module->code_size) - caller_offset;
    caller.max_stack = 1;
    caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(caller_module, &caller), 0U);

    ASSERT_EQ(vj_vm_load_module(vm, callee_module), VJ_RESULT_OK);
    ASSERT_EQ(vj_vm_load_module(vm, caller_module), VJ_RESULT_OK);
    auto* callee_closure = vj::vm::vj_vm_get_module_function_impl(
        vm, callee_module, 0);
    ASSERT_NE(callee_closure, nullptr);
    ASSERT_TRUE(vj_vm_define_global(vm, "dynamicTarget",
                                    vj_value_function(callee_closure->function)));

    auto* manager = vj_runtime_feedback_manager_create();
    ASSERT_NE(manager, nullptr);
    auto* caller_profile = vj_runtime_feedback_get_or_create_function(
        manager, caller_module, 0);
    ASSERT_NE(caller_profile, nullptr);
    const auto target = vj_runtime_feedback_observe_call_target(
        vj_value_function(callee_closure->function));
    for (unsigned hit = 0; hit < 5; ++hit)
        vj_runtime_feedback_record_call(caller_profile, call_offset, 0,
                                         nullptr, target);

    // The callee profile is deliberately not registered first. Resolution of
    // a stable dynamic call must materialize it before the immutable snapshot
    // is cloned, just as the direct-call path does for BC_CALL_W.
    vj_runtime_feedback_resolve_static_global_targets(caller_profile, vm);
    auto* snapshot = vj_runtime_feedback_clone(caller_profile);
    ASSERT_NE(snapshot, nullptr);
    ASSERT_NE(vj_runtime_feedback_related_function(snapshot, callee_module, 0),
              nullptr);

    vj_runtime_feedback_destroy_clone(snapshot);
    vj_runtime_feedback_manager_destroy(manager);
    vj_vm_destroy(vm);
    bc_module_destroy(caller_module);
    bc_module_destroy(callee_module);
}

TEST(vm_dynamic_tail_call_checks_before_frame_reuse) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "0", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "0", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    vj::vm::VmExecutionScope owner_scope(vm);
    ASSERT_TRUE(static_cast<bool>(owner_scope));
    vm->config.suppress_errors = true;
    BCModule* mod = bc_module_create("tailScalarContract");
    const auto target_name = bc_const_add_string(mod, "tailTarget", 10);
    const auto argument_name = bc_const_add_string(mod, "argument", 8);
    const auto effect_name = bc_const_add_string(mod, "entered", 7);
    bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 1);
    bc_emit_op_u16(mod, BC_STORE_GLOBAL, static_cast<uint16_t>(effect_name));
    bc_emit_op(mod, BC_CONST_I8); bc_emit_u8_raw(mod, 42);
    bc_emit_op(mod, BC_RETURN);
    BCCallParameterConstraint constraint{0, VJ_TYPE_STRING};
    BCFuncDef target{};
    target.name_idx = target_name;
    target.code_size = static_cast<uint32_t>(mod->code_size);
    target.max_stack = 2; target.max_locals = 1; target.param_count = 1;
    target.flags = BC_FUNC_FLAG_EXPORTED;
    target.has_call_contract = true; target.constraint_count = 1;
    target.parameter_constraints = &constraint;
    ASSERT_EQ(bc_func_add(mod, &target), 0U);
    BCFuncDef caller{};
    caller.name_idx = bc_const_add_string(mod, "tailCaller", 10);
    caller.code_offset = static_cast<uint32_t>(mod->code_size);
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(target_name));
    bc_emit_op_u16(mod, BC_LOAD_GLOBAL, static_cast<uint16_t>(argument_name));
    bc_emit_op_u8(mod, BC_TAIL_CALL, 1);
    caller.code_size = static_cast<uint32_t>(mod->code_size) - caller.code_offset;
    caller.max_stack = 2; caller.flags = BC_FUNC_FLAG_EXPORTED;
    ASSERT_EQ(bc_func_add(mod, &caller), 1U);
    ASSERT_EQ(vj_vm_load_module(vm, mod), VJ_RESULT_OK);
    VjValue valid = vj_value_string(vj_string_new("valid", 5));
    ASSERT_TRUE(vj_vm_set_global(vm, "savedArgument", valid));
    ASSERT_TRUE(vj_vm_set_global(vm, "argument", valid));
    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "tailCaller", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 42);
    ASSERT_TRUE(vj_vm_set_global(vm, "argument", vj_value_int(7)));
    ASSERT_TRUE(vj_vm_set_global(vm, "entered", vj_value_int(0)));
    ASSERT_EQ(vj_vm_call(vm, "tailCaller", nullptr, 0, &result), VJ_RESULT_UNCAUGHT_EXCEPTION);
    VjValue entered;
    ASSERT_TRUE(vj_vm_get_global(vm, "entered", &entered));
    ASSERT_EQ(vj_as_int(entered), 0);
    ASSERT_EQ(vm->stack.call_stack.frame_count, 0U);
    vj_vm_clear_exception(vm);
    vj_vm_clear_error(vm);
    ASSERT_TRUE(vj_vm_set_global(vm, "argument", valid));
    ASSERT_EQ(vj_vm_call(vm, "tailCaller", nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_EQ(vj_as_int(result), 42);
    vj_vm_destroy(vm);
    bc_module_destroy(mod);
    unsetenv("VJ_VM_BASELINE_TIER");
    unsetenv("VJ_VM_MID_TIER");
}

TEST(native_type) {
    VjVM* vm = vj_vm_create();

    VjValue fn_val;
    ASSERT_TRUE(vj_vm_get_global(vm, "type", &fn_val));

    // Call type(42)
    VjValue args[] = { vj_value_int(42) };
    VjValue result;

    VjResult const status = vj_vm_call_value(vm, fn_val, args, 1, &result);
    ASSERT_EQ(status, VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_string(result));

    VjString* str = vj_as_string(result);
    ASSERT_EQ(strcmp(str->chars, "int"), 0);

    vj_vm_destroy(vm);
}

TEST(native_len) {
    VjVM* vm = vj_vm_create();

    VjValue fn_val;
    ASSERT_TRUE(vj_vm_get_global(vm, "len", &fn_val));

    // Test len on string
    VjString* str = nullptr;
    VjArray* arr = nullptr;
    {
        VMAllocationScope allocation_scope(vm);
        str = vj_string_new("hello", 5);
        arr = vj_array_new(0);
        ASSERT_NE(str, nullptr);
        ASSERT_NE(arr, nullptr);
        vj_array_push(arr, vj_value_int(1));
        vj_array_push(arr, vj_value_int(2));
        vj_array_push(arr, vj_value_int(3));
    }
    VjValue args1[] = { vj_value_string(str) };
    VjValue result1;

    ASSERT_EQ(vj_vm_call_value(vm, fn_val, args1, 1, &result1), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result1));
    ASSERT_EQ(vj_as_int(result1), 5);

    // Test len on array
    VjValue args2[] = { vj_value_array(arr) };
    VjValue result2;

    ASSERT_EQ(vj_vm_call_value(vm, fn_val, args2, 1, &result2), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_int(result2));
    ASSERT_EQ(vj_as_int(result2), 3);

    vj_vm_destroy(vm);
}

TEST(vm_returned_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_register_native(vm, "returnAggregate", vm_native_return_aggregate, 0));

    VjValue fn;
    VjValue result;
    ASSERT_TRUE(vj_vm_get_global(vm, "returnAggregate", &fn));
    ASSERT_EQ(vj_vm_call_value(vm, fn, nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_array(result));

    vj_vm_collect_garbage(vm);

    VjArray const* outer = vj_as_array(result);
    ASSERT_EQ(outer->count, 1);
    ASSERT_TRUE(vj_is_array(outer->elements[0]));
    VjArray const* inner = vj_as_array(outer->elements[0]);
    ASSERT_EQ(inner->count, 1);
    ASSERT_EQ(vj_as_int(inner->elements[0]), 42);

    vj_vm_release_returned_value(vm, result);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(interpreter_native_result_transfers_reentrant_returned_root) {
    VjVM* const vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_register_native(
        vm, "makeManagedArray", vm_native_make_managed_array, 0));
    ASSERT_TRUE(vj_vm_register_native(
        vm, "reentrantArrayCall", vm_native_reentrant_array_call, 0));

    BCModule* const module = bc_module_create("native-result-root-transfer");
    ASSERT_NE(module, nullptr);
    const std::uint32_t reentrant_name = bc_const_add_string(
        module, "reentrantArrayCall", std::strlen("reentrantArrayCall"));
    const std::uint32_t code_offset = static_cast<std::uint32_t>(module->code_size);
    bc_emit_op_u16(module, BC_LOAD_GLOBAL,
                   static_cast<std::uint16_t>(reentrant_name));
    bc_emit_op_u8(module, BC_CALL, 0);
    bc_emit_op(module, BC_RETURN);
    const std::uint32_t function_name = bc_const_add_string(
        module, "invokeReentrant", std::strlen("invokeReentrant"));
    const BCFuncDef function = {
        .name_idx = function_name,
        .code_offset = code_offset,
        .code_size = static_cast<std::uint32_t>(module->code_size) - code_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(module, &function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, module), VJ_RESULT_OK);

    VjValue result = vj_value_null();
    ASSERT_EQ(vj_vm_call(vm, "invokeReentrant", nullptr, 0, &result),
              VJ_RESULT_OK);
    ASSERT_TRUE(vj_is_array(result));
    ASSERT_EQ(vm->returned_root_count, 1U);
    VjArray* const array = vj_as_array(result);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(array), VJ_OBJ_ARRAY));

    vj_vm_release_returned_value(vm, result);
    ASSERT_EQ(vm->returned_root_count, 0U);
    vj_vm_collect_garbage(vm);
    ASSERT_FALSE(vj_gc_is_registered_object(
        reinterpret_cast<VjObj*>(array), VJ_OBJ_ARRAY));

    bc_module_destroy(module);
    vj_vm_destroy(vm);
}

TEST(vm_returned_aggregate_roots_release_out_of_order) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_register_native(vm, "returnAggregate", vm_native_return_aggregate, 0));

    VjValue fn;
    ASSERT_TRUE(vj_vm_get_global(vm, "returnAggregate", &fn));
    VjValue values[3];
    for (VjValue& value : values) {
        ASSERT_EQ(vj_vm_call_value(vm, fn, nullptr, 0, &value), VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_array(value));
    }
    ASSERT_EQ(vm->returned_root_count, 3);
    vj_vm_release_returned_value(vm, values[0]);
    vj_vm_release_returned_value(vm, values[2]);
    ASSERT_EQ(vm->returned_root_count, 1);
    vj_vm_collect_garbage(vm);
    ASSERT_TRUE(vj_is_array(values[1]));
    vj_vm_release_returned_value(vm, values[1]);
    ASSERT_EQ(vm->returned_root_count, 0);
    vj_vm_destroy(vm);
}

TEST(vm_reset_releases_returned_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    ASSERT_TRUE(vj_vm_register_native(vm, "returnAggregate", vm_native_return_aggregate, 0));

    VjValue fn;
    VjValue result;
    ASSERT_TRUE(vj_vm_get_global(vm, "returnAggregate", &fn));
    ASSERT_EQ(vj_vm_call_value(vm, fn, nullptr, 0, &result), VJ_RESULT_OK);
    ASSERT_EQ(vm->returned_root_count, 1);

    vj_vm_reset(vm);
    ASSERT_EQ(vm->returned_root_count, 0);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(vm_reset_invalidates_async_promotion_generation) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    const uint64_t initial_generation = vm->execution_generation;
    ASSERT_EQ(initial_generation, 1U);
    vj_vm_reset(vm);
    ASSERT_EQ(vm->execution_generation, initial_generation + 1U);
    vj_vm_reset(vm);
    ASSERT_EQ(vm->execution_generation, initial_generation + 2U);

    vm->execution_generation = UINT64_MAX;
    vj_vm_reset(vm);
    ASSERT_EQ(vm->execution_generation, 1U);
    vj_vm_destroy(vm);
}

TEST(vm_mid_tier_published_code_retains_module_across_reset_and_replacement) {
    ASSERT_EQ(setenv("VJ_VM_BASELINE_TIER", "1", 1), 0);
    ASSERT_EQ(setenv("VJ_VM_MID_TIER", "1", 1), 0);
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    BCModule* original = bc_module_create("mid-tier-stale-original");
    ASSERT_NE(original, nullptr);
    const std::uint32_t original_offset =
        static_cast<std::uint32_t>(original->code_size);
    for (int index = 0; index < 600; ++index) {
        bc_emit_op(original, BC_CONST_I8);
        bc_emit_u8_raw(original, 1);
        bc_emit_op(original, BC_POP);
    }
    bc_emit_op(original, BC_CONST_I8);
    bc_emit_u8_raw(original, 7);
    bc_emit_op(original, BC_RETURN);
    const char* const function_label = "stalePromotionTarget";
    const std::uint32_t function_name = bc_const_add_string(
        original, function_label, std::strlen(function_label));
    const BCFuncDef original_function = {
        .name_idx = function_name,
        .code_offset = original_offset,
        .code_size = static_cast<std::uint32_t>(original->code_size) - original_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_TRUE(original_function.code_size > 1024U);
    ASSERT_EQ(bc_func_add(original, &original_function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, original), VJ_RESULT_OK);

    for (int invocation = 0; invocation < 1055; ++invocation) {
        VjValue result = vj_value_null();
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(result));
        ASSERT_EQ(vj_as_int(result), 7);
    }
    VjFunction* const original_materialized =
        vm->constant_caches[0].functions[0]->function;
    ASSERT_NE(original_materialized, nullptr);
    ASSERT_TRUE(original_materialized->mid_tier_compile_attempted);
    VjMidTierCode* const original_code = original_materialized->mid_tier_code;
    ASSERT_NE(original_code, nullptr);

    vj_vm_reset(vm);

    BCModule* replacement = bc_module_create("mid-tier-stale-replacement");
    ASSERT_NE(replacement, nullptr);
    const std::uint32_t replacement_offset =
        static_cast<std::uint32_t>(replacement->code_size);
    bc_emit_op(replacement, BC_CONST_I8);
    bc_emit_u8_raw(replacement, 9);
    bc_emit_op(replacement, BC_RETURN);
    const std::uint32_t replacement_name = bc_const_add_string(
        replacement, function_label, std::strlen(function_label));
    const BCFuncDef replacement_function = {
        .name_idx = replacement_name,
        .code_offset = replacement_offset,
        .code_size = static_cast<std::uint32_t>(replacement->code_size) - replacement_offset,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = 0,
        .flags = BC_FUNC_FLAG_EXPORTED,
        .reserved = 0,
    };
    ASSERT_EQ(bc_func_add(replacement, &replacement_function), 0U);
    ASSERT_EQ(vj_vm_load_module(vm, replacement), VJ_RESULT_OK);

    // Reset advances the generation and retires unpublished work. Published
    // code remains attached to its function and keeps its module lease alive.
    vj_vm_task_pump(vm, 0);
    ASSERT_EQ(original_materialized->mid_tier_code, original_code);
    ASSERT_EQ(original_materialized->module, original);
    VjValue replacement_result = vj_value_null();
    for (int invocation = 0; invocation < 1055; ++invocation) {
        ASSERT_EQ(vj_vm_call(vm, function_label, nullptr, 0, &replacement_result),
                  VJ_RESULT_OK);
        ASSERT_TRUE(vj_is_int(replacement_result));
        ASSERT_EQ(vj_as_int(replacement_result), 9);
    }
    VjFunction* replacement_materialized = nullptr;
    for (size_t index = 0; index < vm->constant_cache_count; ++index) {
        if (vm->constant_caches[index].module == replacement) {
            replacement_materialized = vm->constant_caches[index].functions[0]->function;
        }
    }
    ASSERT_NE(replacement_materialized, nullptr);
    ASSERT_TRUE(replacement_materialized->mid_tier_compile_attempted);
    // A second generation must still be able to schedule work and reach the
    // same lifetime barrier without destroying or stranding the worker pool.
    vj_vm_reset(vm);
    vj_vm_task_pump(vm, 0);
    ASSERT_EQ(original_materialized->mid_tier_code, original_code);

    bc_module_destroy(replacement);
    bc_module_destroy(original);
    vj_vm_destroy(vm);
    unsetenv("VJ_VM_MID_TIER");
    unsetenv("VJ_VM_BASELINE_TIER");
}

TEST(vm_reset_releases_pending_exception_aggregate) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* payload = vj_array_new(1);
    ASSERT_NE(payload, nullptr);
    vj_array_push(payload, vj_value_int(99));
    ASSERT_TRUE(vj_vm_throw_value(vm, VJ_RESULT_RUNTIME_ERROR, "aggregate failure",
                                  vj_value_array(payload)) != VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_has_exception(vm));
    ASSERT_NE(vj_vm_get_exception(vm), nullptr);
    ASSERT_TRUE(vj_vm_get_exception(vm)->value_valid);

    vj_vm_reset(vm);
    ASSERT_FALSE(vj_vm_has_exception(vm));
    ASSERT_EQ(vj_vm_get_exception(vm), nullptr);
    vj_vm_collect_garbage(vm);
    vj_vm_destroy(vm);
}

TEST(vm_gc_preserves_pending_exception_aggregate_root) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    VMAllocationScope const allocation_scope(vm);

    VjArray* inner = vj_array_new(1);
    ASSERT_NE(inner, nullptr);
    vj_array_push(inner, vj_value_int(67));
    VjArray* payload = vj_array_new(1);
    ASSERT_NE(payload, nullptr);
    vj_array_push(payload, vj_value_array(inner));

    VjObj const* inner_obj = (VjObj*)inner;
    VjObj const* payload_obj = (VjObj*)payload;
    ASSERT_TRUE(vj_vm_throw_value(vm, VJ_RESULT_RUNTIME_ERROR, "pending aggregate",
                                  vj_value_array(payload)) != VJ_RESULT_OK);
    ASSERT_TRUE(vj_vm_has_exception(vm));
    ASSERT_NE(vj_vm_get_exception(vm), nullptr);
    ASSERT_TRUE(vj_vm_get_exception(vm)->value_valid);

    vj_vm_collect_garbage(vm);

    bool saw_inner = false;
    bool saw_payload = false;
    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        if (obj == inner_obj) saw_inner = true;
        if (obj == payload_obj) saw_payload = true;
    }
    ASSERT_TRUE(saw_inner);
    ASSERT_TRUE(saw_payload);

    vj_vm_clear_exception(vm);
    vj_vm_collect_garbage(vm);

    for (VjObj const* obj = vj_get_all_objects(); obj; obj = obj->next) {
        ASSERT_NE(obj, inner_obj);
        ASSERT_NE(obj, payload_obj);
    }

    vj_vm_destroy(vm);
}

// ============================================================================
// Function and Closure Tests
// ============================================================================

TEST(function_new) {
    VjFunction const* fn = vj_function_new();
    ASSERT_NE(fn, nullptr);
    ASSERT_EQ(fn->arity, 0);
    ASSERT_FALSE(fn->is_variadic);
    ASSERT_EQ(fn->min_arity, 0);
    ASSERT_EQ(fn->name, nullptr);
}

TEST(function_variadic) {
    // Test vj_function_new_variadic
    VjFunction const* fn1 = vj_function_new_variadic(2);
    ASSERT_NE(fn1, nullptr);
    ASSERT_TRUE(fn1->is_variadic);
    ASSERT_EQ(fn1->min_arity, 2);

    // Test vj_function_set_variadic
    VjFunction* fn2 = vj_function_new();
    ASSERT_FALSE(fn2->is_variadic);
    vj_function_set_variadic(fn2, 1);
    ASSERT_TRUE(fn2->is_variadic);
    ASSERT_EQ(fn2->min_arity, 1);

    // Test nullptr safety
    vj_function_set_variadic(nullptr, 0); // Should not crash
}

TEST(closure_new) {
    VjFunction* fn = vj_function_new();
    fn->arity = 2;
    fn->upvalue_count = 0;

    VjClosure const* closure = vj_closure_new(fn);
    ASSERT_NE(closure, nullptr);
    ASSERT_EQ(closure->function, fn);
    ASSERT_EQ(closure->upvalue_count, 0);
}

TEST(closure_variadic) {
    // Test closure with variadic function
    VjFunction* fn = vj_function_new_variadic(1);
    fn->arity = 2;  // 1 required + 1 for varargs array

    VjClosure const* closure = vj_closure_new(fn);
    ASSERT_NE(closure, nullptr);
    ASSERT_TRUE(closure->function->is_variadic);
    ASSERT_EQ(closure->function->min_arity, 1);
}

// ============================================================================
// Main
// ============================================================================

#include "string_accumulation_lowering_tests.hpp" // Guard exits, GC and error recovery
#include "compiled_live_extent_tests.hpp"
#include "compiled_managed_call_tests.hpp"
// Cross-module inline tests cover forwarded module environments and rebinds.
#include "managed_inline_region_tests.hpp"

static void run_vm_value_and_stack_tests() {
    RUN_TEST(value_null);
    RUN_TEST(value_bool);
    RUN_TEST(value_int);
    RUN_TEST(value_int_full_signed_range);
    RUN_TEST(value_double);
    RUN_TEST(value_quiet_nan_remains_numeric);
    RUN_TEST(value_string);
    RUN_TEST(value_string_concat);
    RUN_TEST(value_array);
    RUN_TEST(value_equality);
    RUN_TEST(stack_basic);
    RUN_TEST(stack_slots);
    RUN_TEST(stack_reset);
}

static void run_vm_lifecycle_tests() {
    RUN_TEST(vm_create);
    RUN_TEST(vm_request_window_tier_admission);
    RUN_TEST(vm_records_request_dispatch_target_feedback_only_in_owner_window);
    RUN_TEST(vm_continuation_handler_closes_ordinary_request_admission);
    RUN_TEST(vm_request_selected_handler_bypasses_leaf_profitability_gate);
    RUN_TEST(vm_request_graph_promotes_direct_feedback_callee);
    RUN_TEST(bytecode_modules_have_distinct_runtime_identities);
    RUN_TEST(vm_retains_loaded_module_until_destroy);
    RUN_TEST(vm_destroy_releases_unrooted_value_graph);
    RUN_TEST(db_resources_close_at_vm_boundary);
    RUN_TEST(vm_db_short_text_cache_reuses_immutable_values_across_rows);
    RUN_TEST(vm_compact_typed_db_rows_preserve_stride_and_promote);
    RUN_TEST(mid_tier_compiles_typed_db_row_push);
    RUN_TEST(mid_tier_fuses_typed_object_field_initialization);
    RUN_TEST(mid_tier_forwards_typed_object_field_load_to_value_slot);
    RUN_TEST(mid_tier_fuses_db_query_params_i64_pair);
    RUN_TEST(mid_tier_fuses_canonical_db_field_reads);
    RUN_TEST(mid_tier_typed_native_scalar_call_skips_boxing);
    RUN_TEST(vm_config);
    RUN_TEST(vm_lazy_function_body_materializes_at_public_call_entry);
    RUN_TEST(vm_globals);
    RUN_TEST(vm_natives);
    RUN_TEST(vm_json_contract_natives);
    RUN_TEST(vm_json_stringify_value_preserves_object_scalars_without_child_wrappers);
    RUN_TEST(vm_json_stringify_value_materializes_lazy_object_fields);
    RUN_TEST(vm_json_stringify_value_streams_dynamic_wrapper_overrides);
    RUN_TEST(vm_json_stringify_value_serializes_deferred_static_fields);
    RUN_TEST(vm_string_trim_reuses_unchanged_values);
    RUN_TEST(vm_string_trim_value_results_reuse_bounded_bytes);
    RUN_TEST(vm_string_trim_preserves_byte_boundaries);
    RUN_TEST(vm_string_integer_cache_preserves_owner_lifetimes);
    RUN_TEST(vm_string_integer_adaptive_cache_reuses_repeated_values);
    RUN_TEST(vm_substring_preserves_byte_ranges_and_short_result_cost);
    RUN_TEST(vm_substring_short_results_preserve_owner_lifetimes);
    RUN_TEST(vm_substring_value_results_reuse_bounded_bytes);
    RUN_TEST(vm_lowercase_compare_primitive_checks_identity_and_allocates_nothing);
    RUN_TEST(vm_string_lower_unchanged_ascii_avoids_allocation);
    RUN_TEST(vm_string_lower_preserves_conversion_boundaries);
    RUN_TEST(vm_string_lower_changed_ascii_reuses_value_results);
    RUN_TEST(vm_json_key_snapshot_preserves_binary_names_after_source_collection);
    RUN_TEST(vm_json_key_snapshot_reports_materialization_oom_without_partial_result);
    RUN_TEST(vm_json_virtual_key_reads_preserve_identity_bytes_and_allocate_nothing);
    RUN_TEST(vm_json_virtual_key_lowercase_compare_allocates_nothing);
    RUN_TEST(vm_json_key_snapshot_repeated_text_allocation_cost);
    RUN_TEST(vm_string_concat_parts_flatten_cost_and_lifetime);
    RUN_TEST(vm_string_concat_parts_rejects_invalid_and_overflow);
    RUN_TEST(vm_json_key_text_reuse_preserves_bounded_owner_lifetimes);
    RUN_TEST(vm_json_node_type_preserves_wrapped_and_tagged_semantics);
    RUN_TEST(vm_json_node_type_reuses_owner_root_across_gc_and_reset);
    RUN_TEST(vm_json_value_type_reuses_owner_root_across_gc_and_reset);
    RUN_TEST(vm_json_string_empty_result_reuses_owner_root);
    RUN_TEST(vm_json_text_insensitive_lookup_avoids_key_snapshot);
    RUN_TEST(vm_fs_contract_natives);
    RUN_TEST(vm_push_pop);
    RUN_TEST(vm_reset);
    RUN_TEST(vm_error);
    RUN_TEST(vm_error_reports_lightweight_baseline_chain);
    RUN_TEST(vm_stats);
}

static void run_vm_task_bridge_tests() {
    RUN_TEST(vm_task_owner_bridge);
    RUN_TEST(vm_task_owner_activation_queue_identity_does_not_retain_future);
    RUN_TEST(vm_task_owner_bridge_roots_survive_gc);
    RUN_TEST(vm_task_bridge_cancels_before_owner_pump);
    RUN_TEST(vm_task_bridge_cancel_completion_race_has_one_winner);
    RUN_TEST(vm_task_bridge_timeout_then_owner_completion);
    RUN_TEST(vm_task_bridge_shutdown_cancels_pending_work);
    RUN_TEST(vm_task_bridge_rejects_non_callable_callee);
    RUN_TEST(vm_task_bridge_rejects_native_arity_mismatch);
    RUN_TEST(vm_task_bridge_does_not_reinterpret_raw_integer_handles);
    RUN_TEST(vm_task_bridge_releases_duplicate_returned_roots);
    RUN_TEST(vm_task_bridge_defers_heap_result_release_to_owner);
}

static void run_vm_task_lifetime_tests() {
    RUN_TEST(vm_task_bridge_heap_result_survives_gc_until_future_release);
    RUN_TEST(vm_task_bridge_queued_closure_graph_survives_gc);
    RUN_TEST(vm_task_handle_gc_preserves_executor_lifetime);
    RUN_TEST(vm_task_failure_injection_fails_closed);
    RUN_TEST(vm_task_failure_injection_callable_failure);
    RUN_TEST(vm_task_failure_injection_executor_closure);
    RUN_TEST(vm_task_invalid_state_transitions_are_stable);
    RUN_TEST(vm_task_bridge_records_file_handle_capture);
    RUN_TEST(vm_task_bridge_preserves_original_error_value);
    RUN_TEST(vm_task_bridge_rejects_non_owner_submission);
}

static void run_vm_gc_tests() {
    RUN_TEST(vm_accumulation_guard_exit_and_gc);
    RUN_TEST(vm_accumulation_ignores_redefined_helpers);
    RUN_TEST(vm_accumulation_preserves_redefined_source_callee);
    RUN_TEST(vm_managed_sequence_single_step);
    RUN_TEST(vm_gc_jit_spills_supplement_unproven_physical_roots);
    RUN_TEST(vm_gc_precise_jit_locals_release_dead_values_and_preserve_neighbors);
    RUN_TEST(vm_gc_precise_jit_windows_fail_closed);
    RUN_TEST(vm_gc_nested_precise_windows_preserve_interpreter_overlap);
    RUN_TEST(vm_gc_preserves_nested_aggregate_roots);
    RUN_TEST(vm_gc_preserves_iterator_collection_root);
    RUN_TEST(vm_reset_releases_iterator_collection_root);
    RUN_TEST(vm_reset_releases_closure_upvalue_aggregate_root);
    RUN_TEST(vm_reset_releases_object_field_aggregate_root);
    RUN_TEST(vm_reset_releases_interface_concrete_aggregate_root);
    RUN_TEST(vm_gc_preserves_call_frame_closure_aggregate_root);
    RUN_TEST(vm_gc_preserves_global_aggregate_root);
    RUN_TEST(vm_caches_string_constants_across_gc);
    RUN_TEST(vm_gc_threshold_triggers_collection);
    RUN_TEST(vm_destroy_preserves_objects_owned_by_another_vm);
    RUN_TEST(vm_registered_object_index_survives_growth_and_collection);
    RUN_TEST(vm_gc_heap_batches_small_object_allocations_into_pages);
    RUN_TEST(vm_gc_heap_reuses_swept_slots_while_survivors_pin_pages);
    RUN_TEST(vm_gc_mixed_storage_retirement_preserves_other_owner);
    RUN_TEST(vm_gc_private_owner_head_selects_unowned_list);
    RUN_TEST(vm_gc_owner_lists_are_isolated_without_global_observation_chain);
    RUN_TEST(vm_gc_sweep_trusts_owner_private_heap_list);
    RUN_TEST(vm_gc_diagnostics_count_embedded_array_storage_once);
    RUN_TEST(vm_gc_sweep_destructors_preserve_order_and_release_registry_lock);
    RUN_TEST(vm_gc_registry_retirement_across_parallel_heaps);
}

static void run_vm_execution_tests() {
    RUN_TEST(exec_interface_native_dispatch);
    RUN_TEST(vm_loads_module_graph_without_replacing_entry);
    RUN_TEST(vm_selects_explicit_entry_after_dependency_first_load);
    RUN_TEST(exec_halt);
    RUN_TEST(exec_direct_function_call);
    RUN_TEST(baseline_compiler_executes_linear_bytecode_without_ir);
    RUN_TEST(baseline_compiler_executes_direct_integer_subtraction);
    RUN_TEST(baseline_compiler_records_resumable_guard_state);
    RUN_TEST(mid_tier_inlines_one_block_child_with_static_direct_call);
    RUN_TEST(mid_tier_forwards_branched_typed_result_fields_to_value_slots);
    RUN_TEST(mid_tier_specializes_typed_call_result_field_load);
    RUN_TEST(vm_direct_dispatch_function_value_inlines_pure_handler);
    RUN_TEST(vm_native_runtime_bridge_enters_installed_tier);
    RUN_TEST(mid_tier_restores_cross_module_inline_continuations);
    RUN_TEST(mid_tier_inlines_context_free_cross_module_managed_child);
    RUN_TEST(baseline_compiler_executes_control_flow_loop);
    RUN_TEST(baseline_compiler_rejects_invalid_control_flow_graph);
    RUN_TEST(vm_tiers_hot_linear_function_to_baseline_machine_code);
    RUN_TEST(vm_deserialized_artifact_stays_source_free_without_native_provider);
    RUN_TEST(vm_collects_runtime_operation_feedback_before_baseline_compilation);
    RUN_TEST(runtime_feedback_snapshot_round_trips_relocatable_state);
    RUN_TEST(runtime_feedback_wide_calls_preserve_bounded_type_evidence);
    RUN_TEST(runtime_feedback_shape_identity_includes_type_and_field_layout);
    RUN_TEST(runtime_feedback_reports_first_admission_instability);
    RUN_TEST(runtime_feedback_keeps_nested_dispatch_target_separate);
    RUN_TEST(mid_tier_wide_call_keeps_unprofiled_tail_tagged_and_target_guarded);
    RUN_TEST(runtime_feedback_records_branch_outcomes_and_loop_backedges);
    RUN_TEST(runtime_feedback_native_allocation_scope_preserves_nested_calls);
    RUN_TEST(runtime_feedback_native_allocation_scope_aggregates_function_totals);
    RUN_TEST(vm_collects_branch_feedback_from_interpreter_control_flow);
    RUN_TEST(vm_collects_allocation_feedback_from_interpreter_array_creation);
    RUN_TEST(mid_tier_nullable_field_profile_preserves_tagged_mutation_and_guards);
    RUN_TEST(mid_tier_integer_field_deopt_replays_receiver);
    RUN_TEST(mid_tier_fuses_typed_constructor_with_specialized_stores);
    RUN_TEST(mid_tier_materializes_scalar_replaced_typed_object_on_deopt);
    RUN_TEST(mid_tier_lazy_shape_uses_owner_field_load);
    RUN_TEST(vm_collects_object_shape_feedback_for_mid_tier_field_access);
    RUN_TEST(mid_tier_async_continuation_deopts_on_object_shape_miss);
    RUN_TEST(vm_baseline_records_object_shape_feedback_for_field_access);
    RUN_TEST(mid_tier_executes_feedback_specialized_integer_graph_and_deopts_exactly);
    RUN_TEST(mid_tier_shared_guard_exits_fit_existing_code_budget);
    RUN_TEST(mid_tier_equivalent_snapshots_fit_existing_code_budget);
    RUN_TEST(mid_tier_large_recovery_frames_fit_existing_code_budget);
    RUN_TEST(mid_tier_recovery_keeps_distinct_branch_pcs_after_feedback_destroy);
    RUN_TEST(mid_tier_hot_caller_keeps_cold_callee_transition_local);
    RUN_TEST(vm_mid_tier_admits_working_set_before_isolated_leaf_threshold);
    RUN_TEST(vm_installs_and_executes_feedback_mid_tier_with_interpreter_deopt);
    RUN_TEST(vm_mid_tier_executes_cached_global_load);
    RUN_TEST(vm_mid_tier_stores_global_binding);
    RUN_TEST(vm_mid_tier_executes_guarded_dynamic_call);
    RUN_TEST(vm_mid_tier_executes_direct_function_call);
    RUN_TEST(vm_mid_tier_inlines_http_request_query_positive_int);
    RUN_TEST(vm_mid_tier_keeps_query_positive_int_fallback_typed);
    RUN_TEST(vm_mid_tier_query_positive_int_preserves_raw_integer_abi);
    RUN_TEST(vm_mid_tier_inlines_http_request_header);
    RUN_TEST(vm_mid_tier_inlines_http_request_header_has_trimmed_text);
    RUN_TEST(vm_mid_tier_inlines_http_request_id);
    RUN_TEST(vm_mid_tier_inlines_http_frame_value_field);
    RUN_TEST(vm_mid_tier_inlines_http_frame_i64_field);
    RUN_TEST(mid_tier_keeps_unobserved_direct_cold_branch_guarded);
    RUN_TEST(vm_mid_tier_inlines_http_response_headers_sent);
    RUN_TEST(vm_mid_tier_inlines_http_response_is_head_request);
    RUN_TEST(vm_mid_tier_inlines_direct_integer_negation);
    RUN_TEST(vm_mid_tier_inlines_direct_field_load_leaf);
    RUN_TEST(vm_mid_tier_inlines_direct_integer_arithmetic_leaves);
    RUN_TEST(vm_mid_tier_preserves_typed_integer_through_direct_graph_return);
    RUN_TEST(vm_mid_tier_preserves_live_local_across_direct_call_gc);
    RUN_TEST(compiled_reentrant_gc_does_not_trace_unused_operand_capacity);
    RUN_TEST(vm_generated_and_inlined_managed_child_preserves_arguments_across_gc);
    RUN_TEST(mid_tier_inlines_context_free_cross_module_managed_child);
    RUN_TEST(mid_tier_admits_stable_cross_module_call_after_early_miss);
    RUN_TEST(mid_tier_inlines_cross_module_object_constructor_with_owner_module);
    RUN_TEST(mid_tier_inlines_cross_module_fused_object_initializer);
    RUN_TEST(mid_tier_inlines_same_module_leaf_inside_cross_module_graph);
    RUN_TEST(mid_tier_splices_multi_block_direct_child_with_forwarded_global);
    RUN_TEST(mid_tier_splices_only_hot_branched_call_with_cumulative_budget);
    RUN_TEST(mid_tier_inlines_cross_module_native_forwarding_wrapper);
    RUN_TEST(mid_tier_inlines_nested_cross_module_wrapper_through_same_module_direct_child);
    RUN_TEST(mid_tier_splices_branched_context_free_cross_module_managed_child);
    RUN_TEST(mid_tier_splices_cross_module_constants_and_direct_calls);
    RUN_TEST(mid_tier_splices_cross_module_loop_region_without_child_entry);
    RUN_TEST(mid_tier_splices_branched_logical_cross_module_managed_child);
    RUN_TEST(mid_tier_splices_nested_branched_logical_cross_module_managed_child);
    RUN_TEST(nested_interpreter_yields_before_ancestor_exception_handler);
    RUN_TEST(exception_unwind_closes_only_discarded_captures);
    RUN_TEST(mid_tier_managed_region_preserves_effects_without_child_entry);
    RUN_TEST(mid_tier_inline_ancestor_drops_dead_branch_definition);
    RUN_TEST(mid_tier_collected_dead_local_is_not_republished);
    RUN_TEST(mid_tier_collected_dead_local_stays_null_after_deopt);
    RUN_TEST(mid_tier_inline_recovery_preserves_parent_call_site);
    RUN_TEST(mid_tier_dynamic_managed_region_eliminates_child_entry);
    RUN_TEST(mid_tier_dynamic_managed_region_recovers_after_relocation);
    RUN_TEST(mid_tier_function_value_managed_region_preserves_gc_and_rebinding);
    RUN_TEST(mid_tier_function_value_managed_region_recovers_after_relocation);
    RUN_TEST(mid_tier_branched_managed_region_preserves_source_throw);
    RUN_TEST(mid_tier_cfg_splice_preserves_return_and_merge_order);
    RUN_TEST(mid_tier_cfg_splice_preserves_caller_loop_phis);
    RUN_TEST(mid_tier_managed_region_recovers_exact_slots_after_relocation);
    RUN_TEST(mid_tier_managed_region_preserves_terminal_error_trace);
    RUN_TEST(mid_tier_managed_region_preserves_native_error_trace);
    RUN_TEST(mid_tier_managed_region_preserves_reentrant_error_trace);
    RUN_TEST(mid_tier_managed_region_preserves_array_write_error_trace);
    RUN_TEST(mid_tier_inline_tagged_add_preserves_error_trace);
    RUN_TEST(mid_tier_inline_array_new_preserves_error_trace);
    RUN_TEST(mid_tier_inline_array_push_preserves_error_trace);
    RUN_TEST(typed_object_cache_allocation_failure_reports_oom);
    RUN_TEST(interpreter_typed_object_allocation_failure_reports_oom);
    RUN_TEST(baseline_typed_object_allocation_failure_reports_oom);
    RUN_TEST(optimizing_typed_object_allocation_failure_reports_oom);
    RUN_TEST(typed_object_partial_name_cache_failure_reports_oom);
    RUN_TEST(interpreter_typed_object_partial_name_failure_reports_oom);
    RUN_TEST(baseline_typed_object_partial_name_failure_reports_oom);
    RUN_TEST(optimizing_typed_object_partial_name_failure_reports_oom);
    RUN_TEST(typed_object_growth_buffer_failure_preserves_inline_object);
    RUN_TEST(mid_tier_inline_object_new_preserves_inline_storage);
    RUN_TEST(mid_tier_inline_global_store_preserves_oom_trace);
    RUN_TEST(mid_tier_inline_wide_global_store_preserves_oom_trace);
    RUN_TEST(mid_tier_inline_terminal_helpers_clear_frame_state);
    RUN_TEST(interpreter_sized_array_initial_values_survive_gc);
    RUN_TEST(baseline_sized_array_initial_values_survive_gc);
    RUN_TEST(optimizing_sized_array_initial_values_survive_gc);
    RUN_TEST(mid_tier_inline_generic_compare_preserves_error_trace);
    RUN_TEST(mid_tier_inline_generic_field_load_preserves_error_trace);
    RUN_TEST(mid_tier_inline_generic_field_store_preserves_error_trace);
    RUN_TEST(mid_tier_inline_global_load_preserves_error_trace);
    RUN_TEST(mid_tier_inline_wide_global_load_preserves_error_trace);
    RUN_TEST(mid_tier_inline_constant_bounds_preserves_error_trace);
    RUN_TEST(mid_tier_inline_wide_constant_bounds_preserves_error_trace);
    RUN_TEST(mid_tier_inline_string_constant_type_preserves_error_trace);
    RUN_TEST(mid_tier_managed_region_ignores_unrelated_feedback_registration_order);
    RUN_TEST(runtime_feedback_snapshot_deduplicates_before_capacity_limit);
    RUN_TEST(runtime_feedback_snapshot_freezes_dynamic_dependencies);
    RUN_TEST(runtime_feedback_snapshot_keeps_cross_module_dependencies_distinct);
    RUN_TEST(runtime_feedback_snapshot_accepts_stable_dynamic_dependency_after_early_miss);
    RUN_TEST(runtime_feedback_calls_function_includes_static_direct_call);
    RUN_TEST(runtime_feedback_snapshot_freezes_transitive_dependencies);
    RUN_TEST(runtime_feedback_snapshot_prioritizes_transitive_dynamic_dependencies);
    RUN_TEST(runtime_feedback_snapshot_mixed_calls_share_limits);
    RUN_TEST(runtime_feedback_snapshot_rejects_truncated_direct_call);
    RUN_TEST(runtime_feedback_snapshot_accounts_remaining_operation_budget);
    RUN_TEST(runtime_feedback_snapshot_skips_closure_descriptor_payload);
    RUN_TEST(mid_tier_inline_call_checks_parameters_before_effects);
    RUN_TEST(mid_tier_dynamic_parameter_check_cleans_terminal_frame);
    RUN_TEST(mid_tier_sparse_root_prefix_preserves_dynamic_arguments);
    RUN_TEST(mid_tier_dynamic_parameter_check_transfers_to_catch_finally);
    RUN_TEST(interpreter_direct_call_checks_parameters_before_effects);
    RUN_TEST(mid_tier_reads_borrowed_parameters_and_materializes_deopt);
    RUN_TEST(mid_tier_nested_typed_managed_call_preserves_scalar_frame);
    RUN_TEST(mid_tier_recovers_inlined_entry_arguments_after_root_slot_materialization);
    RUN_TEST(mid_tier_entry_backedge_initializes_parameters_once);
    RUN_TEST(vm_mid_tier_executes_zero_argument_direct_call);
    RUN_TEST(vm_mid_tier_reuses_gc_rooted_string_constant);
    RUN_TEST(vm_mid_tier_executes_boolean_branch_with_phi_merge);
    RUN_TEST(mid_tier_integer_truthiness_branch_avoids_boxing);
    RUN_TEST(mid_tier_constant_integer_compare_avoids_boxing_without_feedback);
    RUN_TEST(vm_mid_tier_boxes_integer_on_mixed_representation_phi_merge);
    RUN_TEST(mid_tier_keeps_integer_pool_constant_loop_phi_unboxed);
    RUN_TEST(vm_mid_tier_executes_boolean_literal);
    RUN_TEST(vm_mid_tier_executes_specialized_integer_comparison_branch);
    RUN_TEST(vm_mid_tier_executes_specialized_integer_sub_mul_and_neg);
    RUN_TEST(vm_mid_tier_executes_logical_not_with_interpreter_truthiness);
    RUN_TEST(vm_mid_tier_executes_return_void_as_null);
    RUN_TEST(vm_mid_tier_allocates_typed_object_with_gc_visible_frame);
    RUN_TEST(mid_tier_empty_precise_publication_is_observed_during_gc);
    RUN_TEST(mid_tier_direct_call_reclaims_dead_physical_slots);
    RUN_TEST(mid_tier_dynamic_forwarding_reclaims_dead_physical_slots);
    RUN_TEST(mid_tier_function_forwarding_reclaims_dead_physical_slots);
    RUN_TEST(vm_mid_tier_allocates_sized_array_with_gc_visible_frame);
    RUN_TEST(vm_mid_tier_reads_array_with_interpreter_index_semantics);
    RUN_TEST(vm_mid_tier_reads_array_length_without_interpreter_bridge);
    RUN_TEST(vm_mid_tier_writes_array_with_interpreter_index_semantics);
    RUN_TEST(vm_mid_tier_lowercase_fusion_deopts_before_rebound_calls);
    RUN_TEST(vm_mid_tier_elides_unescaped_key_count_array);
    RUN_TEST(vm_mid_tier_preserves_escaped_key_count_array);
    RUN_TEST(vm_mid_tier_key_count_recovers_before_rebound_producer);
    RUN_TEST(vm_mid_tier_key_count_fuses_forwarders_and_recovers_rebinding);
    RUN_TEST(vm_mid_tier_key_count_preserves_source_binding_order);
    RUN_TEST(vm_mid_tier_lowercase_fusion_precedes_local_wrapper_inlining);
    RUN_TEST(vm_mid_tier_lowercase_fusion_preserves_rebound_error_order);
    RUN_TEST(vm_mid_tier_executes_generic_string_equality);
    RUN_TEST(vm_mid_tier_executes_generic_string_ordering);
    RUN_TEST(vm_mid_tier_executes_tagged_string_add);
    RUN_TEST(vm_mid_tier_preserves_live_local_across_tagged_add_gc);
    RUN_TEST(vm_collects_dynamic_call_targets_in_shared_runtime_feedback);
    RUN_TEST(mid_tier_builds_diamond_cfg_and_stack_phi);
    RUN_TEST(mid_tier_uses_dominant_false_branch_for_code_layout);
    RUN_TEST(mid_tier_materializes_interpreter_null_local);
    RUN_TEST(mid_tier_splits_critical_edge_with_synthetic_block);
    RUN_TEST(mid_tier_rejects_inconsistent_merge_stack);
    RUN_TEST(mid_tier_preserves_integer_representation_through_constant_merge);
    RUN_TEST(mid_tier_builds_loop_header_phi_from_entry_and_backedge);
    RUN_TEST(mid_tier_rebuilds_loop_phi_when_tagged_backedge_widens_integer_entry);
    RUN_TEST(mid_tier_rejects_loop_backedge_stack_shape_change);
    RUN_TEST(mid_tier_builds_reducible_nested_loops_with_depth);
    RUN_TEST(mid_tier_rejects_irreducible_two_entry_cycle);
    RUN_TEST(mid_tier_accepts_acyclic_backward_layout_edge);
    RUN_TEST(vm_baseline_osr_enters_hot_loop_during_first_invocation);
    RUN_TEST(vm_post_osr_compiled_children_progress_to_optimizing_tier);
    RUN_TEST(vm_post_osr_mixed_call_arguments_can_promote);
    RUN_TEST(vm_baseline_osr_deopts_once_and_resumes_exact_loop_state);
    RUN_TEST(vm_baseline_osr_counts_taken_conditional_backedges);
    RUN_TEST(vm_resumes_baseline_guard_at_exact_bytecode_pc);
    RUN_TEST(vm_baseline_tier_executes_direct_function_call);
    RUN_TEST(vm_baseline_owner_stack_entry_discards_result);
    RUN_TEST(vm_baseline_tier_discards_call_result_without_stack_round_trip);
    RUN_TEST(vm_baseline_tier_executes_dynamic_call_to_tiered_callee);
    RUN_TEST(vm_compiled_child_values_preserve_overlap_during_stack_growth);
    RUN_TEST(vm_allocation_profile_tracks_compiled_and_reentrant_owners);
    RUN_TEST(vm_compiled_child_values_avoid_temporary_cpp_allocation);
    RUN_TEST(vm_baseline_tier_compiles_wide_callee_beyond_native_abi_limit);
    RUN_TEST(vm_baseline_tier_executes_function_value_without_interpreter_deopt);
    RUN_TEST(vm_baseline_inlines_shared_feedback_dynamic_integer_leaf);
    RUN_TEST(vm_baseline_inlined_direct_call_deopts_before_mutating_arguments);
    RUN_TEST(vm_baseline_hot_dynamic_callsite_promotes_cold_stable_callee);
    RUN_TEST(vm_baseline_dynamic_callsite_becomes_polymorphic_without_stale_dispatch);
    RUN_TEST(vm_baseline_nested_lightweight_calls_preserve_each_slot_window);
    RUN_TEST(vm_baseline_caller_preserves_frame_across_interpreted_callee);
    RUN_TEST(vm_baseline_direct_call_preserves_frame_across_interpreted_callee);
    RUN_TEST(vm_baseline_tier_allocates_typed_object);
    RUN_TEST(vm_baseline_tier_initializes_typed_object_field);
    RUN_TEST(vm_baseline_tier_preserves_runtime_type_identity);
    RUN_TEST(vm_baseline_tier_keeps_cold_throw_edge_interpretable);
    RUN_TEST(vm_baseline_tier_allocates_array);
    RUN_TEST(vm_baseline_tier_reads_array_index_without_interpreter_bridge);
    RUN_TEST(vm_baseline_tier_reads_array_length_without_interpreter_bridge);
    RUN_TEST(vm_baseline_direct_array_inline_preserves_caller_local);
    RUN_TEST(vm_baseline_dynamic_array_inline_preserves_call_window);
    RUN_TEST(vm_baseline_osr_dynamic_array_inline_preserves_loop_state);
    RUN_TEST(vm_baseline_tier_writes_and_reads_array_index_in_machine_code);
    RUN_TEST(vm_baseline_global_binding_cache_survives_table_growth);
    RUN_TEST(vm_baseline_dynamic_call_executes_synchronous_native_once);
    RUN_TEST(vm_baseline_conditional_branch_records_feedback);
    RUN_TEST(vm_baseline_dynamic_call_records_feedback_without_existing_profile);
    RUN_TEST(vm_baseline_direct_call_records_feedback_without_existing_profile);
    RUN_TEST(vm_baseline_folds_guarded_native_forwarding_wrapper);
    RUN_TEST(vm_baseline_folds_native_predicate_wrapper);
    RUN_TEST(vm_baseline_tier_reuses_gc_rooted_string_constant);
    RUN_TEST(vm_baseline_tier_executes_closure_with_closed_upvalue);
    RUN_TEST(mid_tier_closure_creation_preserves_open_local_mutation);
    RUN_TEST(mid_tier_returned_closure_preserves_branch_capture);
    RUN_TEST(mid_tier_inherited_closed_capture_survives_gc);
    RUN_TEST(mid_tier_closure_decoder_rejects_invalid_descriptors);
    RUN_TEST(mid_tier_loop_capture_closes_and_keeps_mutating);
    RUN_TEST(mid_tier_remainder_preserves_signed_integer_contract);
    RUN_TEST(mid_tier_division_preserves_signed_integer_contract);
    RUN_TEST(mid_tier_division_error_does_not_replay_effects);
    RUN_TEST(mid_tier_entry_local_capacity_cost);
    RUN_TEST(mid_tier_direct_call_local_capacity_cost);
    RUN_TEST(mid_tier_direct_children_reuse_owner_plans);
    RUN_TEST(mid_tier_large_direct_child_keeps_call_boundary);
    RUN_TEST(compiled_entry_dirty_locals_preserve_null_and_recovery);
    RUN_TEST(mid_tier_lazy_field_gc_preserves_ssa_local);
    RUN_TEST(mid_tier_dead_branch_local_cannot_enter_gc_roots);
    RUN_TEST(mid_tier_dead_loop_entry_local_cannot_enter_gc_roots);
    RUN_TEST(mid_tier_null_root_slots_do_not_exhaust_code_budget);
    RUN_TEST(mid_tier_captured_null_frame_runs_fit_code_budget);
    RUN_TEST(mid_tier_remainder_error_does_not_replay_effects);
    RUN_TEST(mid_tier_cold_subtract_and_multiply_keep_their_operator);
    RUN_TEST(mid_tier_open_heap_capture_survives_stack_growth_and_gc);
    RUN_TEST(mid_tier_invalid_capture_does_not_replay_prior_effects);
    RUN_TEST(vm_baseline_tier_instantiates_closure_from_canonical_function);
    RUN_TEST(vm_baseline_tier_closes_returned_open_capture);
    RUN_TEST(vm_baseline_tier_loads_object_field_without_deopt);
    RUN_TEST(vm_lazy_source_borrowed_bitmap_lifetime_and_accounting);
    RUN_TEST(vm_inline_object_tail_storage_is_gc_accounted);
    RUN_TEST(vm_baseline_tier_materializes_lazy_object_field);
    RUN_TEST(vm_interpreter_field_load_keeps_lazy_receiver_rooted);
    RUN_TEST(vm_baseline_tier_logical_not_preserves_truthiness_semantics);
    RUN_TEST(vm_baseline_tier_equality_preserves_generic_value_semantics);
    RUN_TEST(exec_push_constants);
    RUN_TEST(exec_stack_ops);
    RUN_TEST(exec_arithmetic);
    RUN_TEST(exec_comparison);
    RUN_TEST(exec_logical);
    RUN_TEST(exec_jump_if_false_consumes_condition);
    RUN_TEST(exec_locals);
    RUN_TEST(exec_negation);
    RUN_TEST(exec_inc_dec);
}

static void run_vm_native_and_function_tests() {
    RUN_TEST(interpreter_native_result_transfers_reentrant_returned_root);
    RUN_TEST(interpreter_options);
    RUN_TEST(result_names);
    RUN_TEST(native_type);
    RUN_TEST(vm_host_native_call_roots_arguments_and_rejects_foreign_values);
    RUN_TEST(vm_public_value_ingress_rejects_foreign_and_forged_values);
    RUN_TEST(vm_dynamic_scalar_contract_rejects_before_entry);
    RUN_TEST(vm_compiled_dynamic_caller_checks_scalar_contract);
    RUN_TEST(mid_tier_static_global_call_uses_owner_snapshot);
    RUN_TEST(mid_tier_dynamic_leaf_inline_uses_only_frozen_callee_feedback);
    RUN_TEST(mid_tier_known_managed_call_preserves_scalar_i64_argument);
    RUN_TEST(vm_lazy_binding_survives_provider_table_growth);
    RUN_TEST(mid_tier_static_linked_call_resolves_lazy_module_binding);
    RUN_TEST(mid_tier_fuses_string_str_i64_value_call);
    RUN_TEST(mid_tier_fuses_array_reserve_tagged_i64_value_call);
    RUN_TEST(mid_tier_typed_tagged3_native_call_uses_direct_entry);
    RUN_TEST(mid_tier_json_static_object_i64_set_keeps_raw_value);
    RUN_TEST(mid_tier_json_static_object_string_set_uses_value_slot);
    RUN_TEST(mid_tier_keeps_integer_array_push_unboxed);
    RUN_TEST(mid_tier_fuses_static_json_object_initialization);
    RUN_TEST(mid_tier_preserves_typed_integer_through_direct_wrapper);
    RUN_TEST(runtime_feedback_snapshots_direct_callee_static_globals);
    RUN_TEST(runtime_feedback_clone_materializes_missing_direct_profile);
    RUN_TEST(runtime_feedback_resolves_dynamic_callee_before_snapshot);
    RUN_TEST(vm_dynamic_tail_call_checks_before_frame_reuse);
    RUN_TEST(native_len);
    RUN_TEST(vm_returned_aggregate_root);
    RUN_TEST(vm_returned_aggregate_roots_release_out_of_order);
    RUN_TEST(vm_reset_releases_returned_aggregate_root);
    RUN_TEST(vm_reset_invalidates_async_promotion_generation);
    RUN_TEST(vm_mid_tier_published_code_retains_module_across_reset_and_replacement);
    RUN_TEST(vm_reset_releases_pending_exception_aggregate);
    RUN_TEST(vm_gc_preserves_pending_exception_aggregate_root);
    RUN_TEST(function_new);
    RUN_TEST(function_variadic);
    RUN_TEST(vm_closure_free_instantiation_reuses_canonical_function);
    RUN_TEST(closure_new);
    RUN_TEST(closure_variadic);
}

int main(void) {
    printf("=== VJ Virtual Machine Tests ===\n\n");

    run_vm_value_and_stack_tests();
    run_vm_lifecycle_tests();
    run_vm_task_bridge_tests();
    run_vm_task_lifetime_tests();
    run_vm_gc_tests();
    run_vm_execution_tests();
    run_vm_native_and_function_tests();

    printf("\n=================================\n");
    printf("Tests passed: %d/%d\n", tests_passed, tests_run);

    return tests_passed == tests_run ? 0 : 1;
}

// NOLINTEND(concurrency-mt-unsafe)
