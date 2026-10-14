/**
 * @file test_cpp20_vm.cpp
 * @brief Phase 7 C++20 VM wrapper smoke tests.
 *
 * Tests: value_view.hpp, callframe_view.hpp, vm_result.hpp
 *
 * Compile and run:
 *   zig build test-cpp20-vm
 */

// ---- C API ----
#include <cstdint>
#include <utility>
#include "vj/callframe.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"


// ---- C++20 wrappers under test ----
#include "vj/value_view.hpp"
#include "vj/callframe_view.hpp"
#include "vj/vm_result.hpp"

// ---- test harness ----
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

// ============================================================================
// Minimal test framework (same pattern as test_cpp20_semantic.cpp)
// ============================================================================

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg)                                                          \
    do {                                                                          \
        if (cond) {                                                               \
            ++g_pass;                                                             \
        } else {                                                                  \
            ++g_fail;                                                             \
            std::fprintf(stderr, "FAIL [%s:%d] %s\n", __FILE__, __LINE__, (msg)); \
        }                                                                         \
    } while (0)

#define CHECK_EQ(a, b, msg) CHECK((a) == (b), (msg))
#define CHECK_NE(a, b, msg) CHECK((a) != (b), (msg))
#define CHECK_SV(sv, str, msg) CHECK((sv) == std::string_view(str), (msg))

// ============================================================================
// value_view.hpp tests
// ============================================================================

static void test_vj_value_tag_enum() {
    // Enum values match C constants
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Null), VJ_TAG_NULL, "Null tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Bool), VJ_TAG_BOOL, "Bool tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Int), VJ_TAG_INT, "Int tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Object), VJ_TAG_OBJECT, "Object tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::String), VJ_TAG_STRING, "String tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Array), VJ_TAG_ARRAY, "Array tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Function), VJ_TAG_FUNCTION, "Function tag");
    CHECK_EQ(static_cast<int>(vj::VjValueTagEnum::Closure), VJ_TAG_CLOSURE, "Closure tag");
}

static void test_interface_value_creation() {
    VjObject* data = vj_object_new(7, 0);
    VjFunction* method = vj_function_new();
    VjVTable* table = vj_vtable_new(42, 7, 1);
    VjVTableEntry entry = {};
    entry.function = method;
    CHECK(table != nullptr, "vtable allocation");
    CHECK(vj_vtable_set_method(table, 0, entry), "vtable entry initialization");
    CHECK(!vj_vtable_set_method(table, 1, entry), "vtable rejects out-of-range entry");
    VjInterface* interface_value = vj_interface_new(data, table, 42);

    CHECK(interface_value != nullptr, "interface wrapper allocation");
    CHECK(interface_value && interface_value->data == data, "interface keeps concrete data");
    CHECK(interface_value && interface_value->vtable == table, "interface keeps vtable");
    CHECK(interface_value && interface_value->interface_id == 42, "interface id");

    VjValue const value = vj_value_interface(interface_value);
    CHECK(vj_is_interface(value), "interface value tag");
    CHECK(vj_as_interface(value) == interface_value, "interface value extraction");
    VjVTableEntry* expected_method = table == nullptr ? nullptr : &table->methods[0];
    CHECK(vj_interface_get_method(interface_value, 42, 0) == expected_method,
          "interface method lookup");
    CHECK(vj_interface_get_method(interface_value, 41, 0) == nullptr,
          "interface lookup rejects mismatched id");
    CHECK(vj_interface_get_method(interface_value, 42, 1) == nullptr,
          "interface lookup rejects out-of-range method");

    vj_free_all_objects();
}

static void test_vj_obj_type_enum() {
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::String), VJ_OBJ_STRING, "ObjString");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Array), VJ_OBJ_ARRAY, "ObjArray");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Object), VJ_OBJ_OBJECT, "ObjObject");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Function), VJ_OBJ_FUNCTION, "ObjFunction");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Closure), VJ_OBJ_CLOSURE, "ObjClosure");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Native), VJ_OBJ_NATIVE, "ObjNative");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Upvalue), VJ_OBJ_UPVALUE, "ObjUpvalue");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Interface), VJ_OBJ_INTERFACE, "ObjInterface");
    CHECK_EQ(static_cast<int>(vj::VjObjTypeEnum::Iterator), VJ_OBJ_ITERATOR, "ObjIterator");
}

static void test_value_view_null() {
    vj::ValueView const v = vj::make_null();
    CHECK(v.is_null(), "null: is_null");
    CHECK(!v.is_bool(), "null: not bool");
    CHECK(!v.is_int(), "null: not int");
    CHECK(!v.is_double(), "null: not double");
    CHECK(!v.is_truthy(), "null: not truthy");
    CHECK_EQ(v.tag(), vj::VjValueTagEnum::Null, "null: tag");
}

static void test_value_view_bool() {
    vj::ValueView const t = vj::make_bool(true);
    vj::ValueView const f = vj::make_bool(false);
    CHECK(t.is_bool(), "bool(true): is_bool");
    CHECK(t.as_bool(), "bool(true): value");
    CHECK(t.is_truthy(), "bool(true): truthy");
    CHECK(f.is_bool(), "bool(false): is_bool");
    CHECK(!f.as_bool(), "bool(false): value");
    CHECK(!f.is_truthy(), "bool(false): not truthy");
    CHECK_EQ(t.tag(), vj::VjValueTagEnum::Bool, "bool: tag");
}

static void test_value_view_int() {
    vj::ValueView const v = vj::make_int(42);
    CHECK(v.is_int(), "int: is_int");
    CHECK(!v.is_double(), "int: not double");
    CHECK(v.is_number(), "int: is_number");
    CHECK_EQ(v.as_int(), (int64_t)42, "int: value");
    CHECK_EQ(v.tag(), vj::VjValueTagEnum::Int, "int: tag");

    vj::ValueView const neg = vj::make_int(-1);
    CHECK(neg.is_int(), "int(-1): is_int");
    CHECK_EQ(neg.as_int(), (int64_t)-1, "int(-1): value");

    vj::ValueView const zero = vj::make_int(0);
    CHECK(!zero.is_truthy(), "int(0): not truthy");
    vj::ValueView const nonzero = vj::make_int(1);
    CHECK(nonzero.is_truthy(), "int(1): truthy");
}

static void test_value_view_double() {
    vj::ValueView const v = vj::make_double(3.14);
    CHECK(v.is_double(), "double: is_double");
    CHECK(!v.is_int(), "double: not int");
    CHECK(v.is_number(), "double: is_number");
    CHECK(v.as_double() > 3.13 && v.as_double() < 3.15, "double: value ~3.14");
    CHECK_EQ(v.tag(), vj::VjValueTagEnum::Double, "double: tag");
}

static void test_value_view_optional() {
    vj::ValueView const iv = vj::make_int(7);
    auto oi = iv.opt_int();
    CHECK(oi.has_value() && *oi == 7, "opt_int: has value");
    CHECK(!iv.opt_bool().has_value(), "opt_bool: empty for int");
    CHECK(!iv.opt_double().has_value(), "opt_double: empty for int");

    vj::ValueView const bv = vj::make_bool(false);
    CHECK(bv.opt_bool().has_value(), "opt_bool: has value");
    CHECK(!bv.opt_int().has_value(), "opt_int: empty for bool");
}

static void test_value_view_equality() {
    vj::ValueView const a = vj::make_int(5);
    vj::ValueView const b = vj::make_int(5);
    vj::ValueView const c = vj::make_int(6);
    CHECK(a == b, "equality: 5==5");
    CHECK(a != c, "equality: 5!=6");
    CHECK(a.equals(b), "equals: 5==5");
}

static void test_value_view_type_name() {
    CHECK_SV(std::string_view{vj::make_null().type_name()}, "null", "type_name: null");
    CHECK_SV(std::string_view{vj::make_bool(true).type_name()}, "bool", "type_name: bool");
    CHECK_SV(std::string_view{vj::make_int(0).type_name()}, "int", "type_name: int");
}

// ============================================================================
// callframe_view.hpp tests
// ============================================================================

static void test_vj_frame_flags_enum() {
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::None), VJ_FRAME_NONE, "None flag");
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::Native), VJ_FRAME_NATIVE, "Native flag");
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::TailCall), VJ_FRAME_TAIL_CALL, "TailCall flag");
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::Generator), VJ_FRAME_GENERATOR,
             "Generator flag");
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::Coroutine), VJ_FRAME_COROUTINE,
             "Coroutine flag");
    CHECK_EQ(static_cast<int>(vj::VjFrameFlagsEnum::ErrorHandler), VJ_FRAME_ERROR_HANDLER,
             "ErrorHandler flag");
}

static void test_frame_flags_bitwise() {
    auto combined = vj::VjFrameFlagsEnum::Native | vj::VjFrameFlagsEnum::TailCall;
    CHECK(vj::has_flag(combined, vj::VjFrameFlagsEnum::Native), "has_flag: Native in combined");
    CHECK(vj::has_flag(combined, vj::VjFrameFlagsEnum::TailCall), "has_flag: TailCall in combined");
    CHECK(!vj::has_flag(combined, vj::VjFrameFlagsEnum::Generator),
          "has_flag: Generator NOT in combined");
}

static void test_callframe_view_null() {
    vj::CallFrameView const f{nullptr};
    CHECK(!bool(f), "null frame: operator bool() == false");
}

static void test_callstack_guard_create_destroy() {
    vj::CallStackGuard const cs{vj_callstack_create(64)};
    CHECK(bool(cs), "callstack: created");
    CHECK(cs.empty(), "callstack: initially empty");
    CHECK_EQ(cs.depth(), (size_t)0, "callstack: depth == 0");
    CHECK_EQ(cs.max_depth(), (size_t)64, "callstack: max_depth == 64");
    // destructor will call vj_callstack_destroy
}

static void test_callstack_guard_null() {
    vj::CallStackGuard const cs{nullptr};
    CHECK(!bool(cs), "null callstack: operator bool() == false");
    CHECK(cs.empty(), "null callstack: empty == true");
    CHECK_EQ(cs.depth(), (size_t)0, "null callstack: depth == 0");
}

static void test_callstack_guard_move() {
    vj::CallStackGuard a{vj_callstack_create(32)};
    CHECK(bool(a), "before move: a valid");
    vj::CallStackGuard const b{std::move(a)};
    CHECK(bool(b), "after move: b valid");
    CHECK_EQ(b.max_depth(), (size_t)32, "after move: b max_depth == 32");
}

static void test_callstack_guard_release() {
    vj::CallStackGuard cs{vj_callstack_create(16)};
    VjCallStack* raw = cs.release();
    CHECK(!bool(cs), "after release: guard empty");
    CHECK(raw != nullptr, "after release: raw pointer valid");
    vj_callstack_destroy(raw);  // manual cleanup since guard released ownership
}

// ============================================================================
// vm_result.hpp tests
// ============================================================================

static void test_vm_result_enum_values() {
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::Ok), VJ_RESULT_OK, "VmResult::Ok");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::CompileError), VJ_RESULT_COMPILE_ERROR,
             "VmResult::CompileError");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::RuntimeError), VJ_RESULT_RUNTIME_ERROR,
             "VmResult::RuntimeError");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::StackOverflow), VJ_RESULT_STACK_OVERFLOW,
             "VmResult::StackOverflow");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::TypeError), VJ_RESULT_TYPE_ERROR,
             "VmResult::TypeError");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::Halted), VJ_RESULT_HALTED, "VmResult::Halted");
    CHECK_EQ(static_cast<int>(vj::VmResultEnum::UncaughtException), VJ_RESULT_UNCAUGHT_EXCEPTION,
             "VmResult::UncaughtException");
}

static void test_vm_result_view_ok() {
    vj::VmResultView const r{VJ_RESULT_OK};
    CHECK(r.is_ok(), "ok: is_ok");
    CHECK(r.is_success(), "ok: is_success");
    CHECK(!r.is_error(), "ok: not is_error");
    CHECK(!r.is_compile_error(), "ok: not compile_error");
    CHECK(!r.is_runtime_error(), "ok: not runtime_error");
    CHECK_SV(r.name(), "ok", "ok: name");
}

static void test_vm_result_view_halted() {
    vj::VmResultView const r{VJ_RESULT_HALTED};
    CHECK(r.is_halted(), "halted: is_halted");
    CHECK(r.is_success(), "halted: is_success");
    CHECK(!r.is_error(), "halted: not is_error");
    CHECK_SV(r.name(), "halted", "halted: name");
}

static void test_vm_result_view_compile_error() {
    vj::VmResultView const r{VJ_RESULT_COMPILE_ERROR};
    CHECK(!r.is_ok(), "compile_err: not ok");
    CHECK(r.is_compile_error(), "compile_err: is_compile_error");
    CHECK(r.is_error(), "compile_err: is_error");
    CHECK(!r.is_runtime_error(), "compile_err: not runtime_error");
    CHECK_SV(r.name(), "compile_error", "compile_err: name");
}

static void test_vm_result_view_runtime_errors() {
    const VjResult runtime_codes[] = {
        VJ_RESULT_RUNTIME_ERROR, VJ_RESULT_STACK_OVERFLOW, VJ_RESULT_STACK_UNDERFLOW,
        VJ_RESULT_OUT_OF_MEMORY, VJ_RESULT_INVALID_OPCODE, VJ_RESULT_TYPE_ERROR,
        VJ_RESULT_UNDEFINED_VAR, VJ_RESULT_ARITY_ERROR,    VJ_RESULT_DIVIDE_BY_ZERO,
        VJ_RESULT_INDEX_ERROR,   VJ_RESULT_EXCEPTION,      VJ_RESULT_UNCAUGHT_EXCEPTION,
    };
    for (VjResult const code : runtime_codes) {
        vj::VmResultView const r{code};
        CHECK(r.is_runtime_error(), "runtime_codes: is_runtime_error");
        CHECK(r.is_error(), "runtime_codes: is_error");
        CHECK(!r.is_success(), "runtime_codes: not success");
    }
}

static void test_vm_result_view_specific() {
    CHECK(vj::VmResultView{VJ_RESULT_STACK_OVERFLOW}.is_stack_overflow(), "StackOverflow");
    CHECK(vj::VmResultView{VJ_RESULT_STACK_UNDERFLOW}.is_stack_underflow(), "StackUnderflow");
    CHECK(vj::VmResultView{VJ_RESULT_OUT_OF_MEMORY}.is_out_of_memory(), "OutOfMemory");
    CHECK(vj::VmResultView{VJ_RESULT_TYPE_ERROR}.is_type_error(), "TypeError");
    CHECK(vj::VmResultView{VJ_RESULT_UNDEFINED_VAR}.is_undefined_var(), "UndefinedVar");
    CHECK(vj::VmResultView{VJ_RESULT_ARITY_ERROR}.is_arity_error(), "ArityError");
    CHECK(vj::VmResultView{VJ_RESULT_DIVIDE_BY_ZERO}.is_divide_by_zero(), "DivideByZero");
    CHECK(vj::VmResultView{VJ_RESULT_INDEX_ERROR}.is_index_error(), "IndexError");
    CHECK(vj::VmResultView{VJ_RESULT_TASK_TIMEOUT}.is_task_timeout(), "TaskTimeout");
    CHECK(vj::VmResultView{VJ_RESULT_EXCEPTION}.is_exception(), "Exception");
    CHECK(vj::VmResultView{VJ_RESULT_UNCAUGHT_EXCEPTION}.is_uncaught_exception(),
          "UncaughtException");
    CHECK(vj::VmResultView{VJ_RESULT_INVALID_ARGUMENT}.is_invalid_argument(), "InvalidArgument");
    CHECK(vj::VmResultView{VJ_RESULT_WRONG_THREAD}.is_wrong_thread(), "WrongThread");
    CHECK(vj::VmResultView{VJ_RESULT_WRONG_THREAD}.is_error(), "WrongThread is an error");
    CHECK(vj::VmResultView{VJ_RESULT_FRAME_RETURN}.is_control_flow(), "FrameReturn control flow");
    CHECK(vj::VmResultView{VJ_RESULT_AWAIT_SUSPENDED}.is_control_flow(),
          "AwaitSuspended control flow");
    CHECK(!vj::VmResultView{VJ_RESULT_FRAME_RETURN}.is_error(), "FrameReturn is not an error");
    CHECK(!vj::VmResultView{VJ_RESULT_AWAIT_SUSPENDED}.is_error(),
          "AwaitSuspended is not an error");
}

static void test_vm_result_view_equality() {
    vj::VmResultView const a{VJ_RESULT_OK};
    vj::VmResultView const b{VJ_RESULT_OK};
    vj::VmResultView const c{VJ_RESULT_TYPE_ERROR};
    CHECK(a == b, "equality: ok == ok");
    CHECK(a != c, "equality: ok != type_error");
    CHECK(a == vj::VmResultEnum::Ok, "equality: ok == enum Ok");
}

static void test_vm_result_view_names() {
    struct {
        VjResult code;
        const char* name;
    } cases[] = {
        {VJ_RESULT_OK, "ok"},
        {VJ_RESULT_COMPILE_ERROR, "compile_error"},
        {VJ_RESULT_RUNTIME_ERROR, "runtime_error"},
        {VJ_RESULT_STACK_OVERFLOW, "stack_overflow"},
        {VJ_RESULT_STACK_UNDERFLOW, "stack_underflow"},
        {VJ_RESULT_OUT_OF_MEMORY, "out_of_memory"},
        {VJ_RESULT_INVALID_OPCODE, "invalid_opcode"},
        {VJ_RESULT_TYPE_ERROR, "type_error"},
        {VJ_RESULT_UNDEFINED_VAR, "undefined_var"},
        {VJ_RESULT_ARITY_ERROR, "arity_error"},
        {VJ_RESULT_DIVIDE_BY_ZERO, "divide_by_zero"},
        {VJ_RESULT_INDEX_ERROR, "index_error"},
        {VJ_RESULT_HALTED, "halted"},
        {VJ_RESULT_EXCEPTION, "exception"},
        {VJ_RESULT_UNCAUGHT_EXCEPTION, "uncaught_exception"},
    };
    for (auto& tc : cases) {
        CHECK_SV(vj::VmResultView{tc.code}.name(), tc.name, "result name");
    }
}

static void test_vm_c_abi_embedding_boundary() {
    VjVM* const vm = vj_vm_create();
    CHECK(vm != nullptr, "C ABI embedding: VM create");
    if (vm == nullptr) {
        return;
    }

    const std::uint8_t payload[4] = {0x56, 0x4a, 0x42, 0x43};
    CHECK_EQ(vj_vm_load_bytes(vm, nullptr, sizeof(payload)), VJ_RESULT_RUNTIME_ERROR,
             "C ABI embedding: null bytecode is rejected");
    CHECK_EQ(vj_vm_load_bytes(nullptr, payload, sizeof(payload)), VJ_RESULT_RUNTIME_ERROR,
             "C ABI embedding: null VM is rejected");
    CHECK_EQ(vj_vm_load_bytes(vm, payload, sizeof(payload)), VJ_RESULT_COMPILE_ERROR,
             "C ABI embedding: invalid bytecode is rejected");
    CHECK_EQ(vj_vm_run(vm), VJ_RESULT_COMPILE_ERROR,
             "C ABI embedding: run without a loaded module is rejected");
    vj_vm_destroy(vm);
    vj_vm_destroy(nullptr);
    CHECK(true, "C ABI embedding: owner destroys VM and tolerates null destroy");
}

// ============================================================================
// main
// ============================================================================

int main() {
    std::printf("=== Phase 7 C++20 VM Wrapper Tests ===\n");

    // value_view.hpp
    test_vj_value_tag_enum();
    test_interface_value_creation();
    test_vj_obj_type_enum();
    test_value_view_null();
    test_value_view_bool();
    test_value_view_int();
    test_value_view_double();
    test_value_view_optional();
    test_value_view_equality();
    test_value_view_type_name();

    // callframe_view.hpp
    test_vj_frame_flags_enum();
    test_frame_flags_bitwise();
    test_callframe_view_null();
    test_callstack_guard_create_destroy();
    test_callstack_guard_null();
    test_callstack_guard_move();
    test_callstack_guard_release();

    // vm_result.hpp
    test_vm_result_enum_values();
    test_vm_result_view_ok();
    test_vm_result_view_halted();
    test_vm_result_view_compile_error();
    test_vm_result_view_runtime_errors();
    test_vm_result_view_specific();
    test_vm_result_view_equality();
    test_vm_result_view_names();
    test_vm_c_abi_embedding_boundary();

    int const total = g_pass + g_fail;
    std::printf("%s  %d/%d tests\n", g_fail == 0 ? "PASSED" : "FAILED", g_pass, total);
    return g_fail == 0 ? 0 : 1;
}
