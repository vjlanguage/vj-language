/** @file vj_native_closure.cpp */
#include "../utils/vj_alloc.hpp"
#include "vj/value.hpp"
#include "vj/runtime/vj_native_closure_impl.hpp"
#include "vj/runtime/vj_native_closure_runtime_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/native_abi_signature.hpp"

#include <cstdlib>
#include <cstring>

namespace vj::runtime {

#define VJ_NATIVE_CLOSURE_MAX_CAPTURES 16
inline constexpr int64_t kNativeClosureMaxCallArguments =
    static_cast<int64_t>(vj::kNativeAbiMaxEncodedParameters);

static VjValue closure_unpack_value_bits(int64_t bits) {
    VjValue value;
    value.bits = static_cast<uint64_t>(bits);
    return value;
}

static uint64_t closure_value_bits(int64_t bits) {
    return closure_unpack_value_bits(bits).bits;
}

static int64_t vj_unbox_int_value(int64_t value_bits) {
    return native_closure_unbox_int_impl(value_bits);
}

static const char* vj_unbox_string_value(int64_t value_bits) {
    return native_closure_unbox_string_impl(value_bits);
}

#if defined(__aarch64__)
// Invoke a generated native closure using the AArch64 Procedure Call Standard.
// VJ stores dynamic arguments as words, but generated functions still use the
// platform's independent GPR/FP register banks. Keeping this boundary in one
// ABI helper avoids making each async/runtime feature grow another handwritten
// signature case.
extern "C" __attribute__((naked, noinline)) uint64_t vj_native_abi_call(
    void* fn, const uint64_t* gpr_args, const uint64_t* fp_args,
    const uint64_t* stack_args, uint64_t return_category, uint64_t* out_result) {
    __asm__ volatile(
        "mov x9, x0\n\t"
        "mov x10, x1\n\t"
        "mov x11, x2\n\t"
        "mov x12, x3\n\t"
        "mov x13, x4\n\t"
        "mov x14, x5\n\t"
        "sub sp, sp, #128\n\t"
        "str x30, [sp, #104]\n\t"
        "str x13, [sp, #112]\n\t"
        "str x14, [sp, #120]\n\t"
        "ldr x15, [x12, #0]\n\t"
        "str x15, [sp, #0]\n\t"
        "ldr x15, [x12, #8]\n\t"
        "str x15, [sp, #8]\n\t"
        "ldr x15, [x12, #16]\n\t"
        "str x15, [sp, #16]\n\t"
        "ldr x15, [x12, #24]\n\t"
        "str x15, [sp, #24]\n\t"
        "ldr x15, [x12, #32]\n\t"
        "str x15, [sp, #32]\n\t"
        "ldr x15, [x12, #40]\n\t"
        "str x15, [sp, #40]\n\t"
        "ldr x15, [x12, #48]\n\t"
        "str x15, [sp, #48]\n\t"
        "ldr x15, [x12, #56]\n\t"
        "str x15, [sp, #56]\n\t"
        "ldr x15, [x12, #64]\n\t"
        "str x15, [sp, #64]\n\t"
        "ldr x0, [x10, #0]\n\t"
        "ldr x1, [x10, #8]\n\t"
        "ldr x2, [x10, #16]\n\t"
        "ldr x3, [x10, #24]\n\t"
        "ldr x4, [x10, #32]\n\t"
        "ldr x5, [x10, #40]\n\t"
        "ldr x6, [x10, #48]\n\t"
        "ldr x7, [x10, #56]\n\t"
        "ldr d0, [x11, #0]\n\t"
        "ldr d1, [x11, #8]\n\t"
        "ldr d2, [x11, #16]\n\t"
        "ldr d3, [x11, #24]\n\t"
        "ldr d4, [x11, #32]\n\t"
        "ldr d5, [x11, #40]\n\t"
        "ldr d6, [x11, #48]\n\t"
        "ldr d7, [x11, #56]\n\t"
        "blr x9\n\t"
        "ldr x10, [sp, #120]\n\t"
        "ldr x11, [sp, #112]\n\t"
        "cmp x11, #2\n\t"
        "b.eq 1f\n\t"
        "cmp x11, #5\n\t"
        "b.eq 2f\n\t"
        "str x0, [x10]\n\t"
        "b 3f\n\t"
        "1:\n\t"
        "str d0, [x10]\n\t"
        "b 3f\n\t"
        "2:\n\t"
        "str xzr, [x10]\n\t"
        "3:\n\t"
        "ldr x30, [sp, #104]\n\t"
        "add sp, sp, #128\n\t"
        "ret\n\t");
}
#elif defined(__x86_64__)
// System V x86-64 counterpart of the AArch64 helper above. Integer/pointer
// values use the six GPR argument registers, floating-point values use the
// eight XMM argument registers, and the remaining values use the outgoing
// stack area.
extern "C" __attribute__((naked, noinline)) uint64_t vj_native_abi_call(
    void* fn, const uint64_t* gpr_args, const uint64_t* fp_args,
    const uint64_t* stack_args, uint64_t return_category, uint64_t* out_result) {
    __asm__ volatile(
        "movq %rdi, %r10\n\t"
        "movq %rsi, %r11\n\t"
        "movq %rdx, %rax\n\t"
        "movq %rcx, %rdx\n\t"
        "movq %r8, %rcx\n\t"
        "movq %r9, %r8\n\t"
        "subq $144, %rsp\n\t"
        "movq %r10, 80(%rsp)\n\t"
        "movq %r11, 88(%rsp)\n\t"
        "movq %rax, 96(%rsp)\n\t"
        "movq %rdx, 104(%rsp)\n\t"
        "movq %rcx, 112(%rsp)\n\t"
        "movq %r8, 120(%rsp)\n\t"
        "movq 104(%rsp), %r10\n\t"
        "movq 0(%r10), %r11\n\t"
        "movq %r11, 0(%rsp)\n\t"
        "movq 8(%r10), %r11\n\t"
        "movq %r11, 8(%rsp)\n\t"
        "movq 16(%r10), %r11\n\t"
        "movq %r11, 16(%rsp)\n\t"
        "movq 24(%r10), %r11\n\t"
        "movq %r11, 24(%rsp)\n\t"
        "movq 32(%r10), %r11\n\t"
        "movq %r11, 32(%rsp)\n\t"
        "movq 40(%r10), %r11\n\t"
        "movq %r11, 40(%rsp)\n\t"
        "movq 48(%r10), %r11\n\t"
        "movq %r11, 48(%rsp)\n\t"
        "movq 56(%r10), %r11\n\t"
        "movq %r11, 56(%rsp)\n\t"
        "movq 64(%r10), %r11\n\t"
        "movq %r11, 64(%rsp)\n\t"
        "movq 88(%rsp), %r10\n\t"
        "movq 0(%r10), %rdi\n\t"
        "movq 8(%r10), %rsi\n\t"
        "movq 16(%r10), %rdx\n\t"
        "movq 24(%r10), %rcx\n\t"
        "movq 32(%r10), %r8\n\t"
        "movq 40(%r10), %r9\n\t"
        "movq 96(%rsp), %r10\n\t"
        "movsd 0(%r10), %xmm0\n\t"
        "movsd 8(%r10), %xmm1\n\t"
        "movsd 16(%r10), %xmm2\n\t"
        "movsd 24(%r10), %xmm3\n\t"
        "movsd 32(%r10), %xmm4\n\t"
        "movsd 40(%r10), %xmm5\n\t"
        "movsd 48(%r10), %xmm6\n\t"
        "movsd 56(%r10), %xmm7\n\t"
        "movq 80(%rsp), %r10\n\t"
        "callq *%r10\n\t"
        "movq 120(%rsp), %r10\n\t"
        "movq 112(%rsp), %r11\n\t"
        "cmpq $2, %r11\n\t"
        "je 1f\n\t"
        "cmpq $5, %r11\n\t"
        "je 2f\n\t"
        "movq %rax, 0(%r10)\n\t"
        "jmp 3f\n\t"
        "1:\n\t"
        "movsd %xmm0, 0(%r10)\n\t"
        "jmp 3f\n\t"
        "2:\n\t"
        "movq $0, 0(%r10)\n\t"
        "3:\n\t"
        "addq $144, %rsp\n\t"
        "retq\n\t");
}
#endif


#define VJ_NATIVE_CLOSURE_MAGIC 0x564A434C52520000ULL

struct VjNativeClosureEnv {
    uint64_t magic;
    size_t ref_count;
    void* fn;
    uint64_t signature;
    bool has_signature;
    int64_t cap_count;
    int64_t caps[VJ_NATIVE_CLOSURE_MAX_CAPTURES];
    int64_t owned_slot_values[VJ_NATIVE_CLOSURE_MAX_CAPTURES];
    NativeDynamicValueOwnership capture_ownership[VJ_NATIVE_CLOSURE_MAX_CAPTURES];
    uint16_t owned_slot_mask;
    struct VjNativeClosureEnv* next;
};

struct VjNativeClosureCellRecord {
    int64_t* value;
    NativeDynamicValueOwnership value_ownership;
    size_t ref_count;
    struct VjNativeClosureCellRecord* next;
    struct VjNativeClosureCellRecord* lexical_previous;
};

static thread_local VjNativeClosureCellRecord* g_native_lexical_cells = nullptr;

static VjNativeClosureEnv* g_native_closure_envs = nullptr;
static VjNativeClosureCellRecord* g_native_closure_cells = nullptr;
static size_t g_native_closure_env_count = 0;
static size_t g_native_closure_cell_count = 0;
static bool g_native_closure_cleanup_registered = false;

void native_closure_runtime_cleanup_impl(void);
void native_closure_release_impl(void* callable);

static void native_closure_cell_release(const void* ptr);
static VjNativeClosureCellRecord* native_closure_cell_record(const void* ptr);

static void native_closure_register_cleanup(void) {
    if (!g_native_closure_cleanup_registered) {
        std::atexit(native_closure_runtime_cleanup_impl);
        g_native_closure_cleanup_registered = true;
    }
}

void* native_closure_cell_new_impl(void) {
    native_closure_register_cleanup();
    int64_t* value = static_cast<int64_t*>(vj_heap_calloc(1, sizeof(int64_t)));
    if (!value) {
        return nullptr;
    }
    VjNativeClosureCellRecord* record = static_cast<VjNativeClosureCellRecord*>(
        vj_heap_calloc(1, sizeof(VjNativeClosureCellRecord)));
    if (!record) {
        vj_heap_free(value);
        return nullptr;
    }
    record->value = value;
    memset(&record->value_ownership, 0, sizeof(record->value_ownership));
    record->ref_count = 0;
    record->next = g_native_closure_cells;
    g_native_closure_cells = record;
    g_native_closure_cell_count++;
    return value;
}

void* native_closure_cell_new_scoped_impl(void) {
    void* cell = native_closure_cell_new_impl();
    if (!cell) return nullptr;
    VjNativeClosureCellRecord* record = native_closure_cell_record(cell);
    record->ref_count = 1;  // The enclosing function, independent of its closures.
    record->lexical_previous = g_native_lexical_cells;
    g_native_lexical_cells = record;
    return cell;
}

void* native_closure_cell_scope_mark_impl(void) {
    return g_native_lexical_cells;
}

void* native_closure_cell_scope_swap_impl(void* cells) {
    VjNativeClosureCellRecord* previous = g_native_lexical_cells;
    g_native_lexical_cells = static_cast<VjNativeClosureCellRecord*>(cells);
    return previous;
}

void native_closure_cell_scope_restore_impl(void* mark) {
    while (g_native_lexical_cells != mark && g_native_lexical_cells) {
        VjNativeClosureCellRecord* record = g_native_lexical_cells;
        g_native_lexical_cells = record->lexical_previous;
        record->lexical_previous = nullptr;
        native_closure_cell_release(record->value);
    }
}

size_t native_closure_runtime_live_cells_impl(void) {
    return g_native_closure_cell_count;
}

size_t native_closure_runtime_live_envs_impl(void) {
    return g_native_closure_env_count;
}

void native_closure_cell_store_impl(void* cell, int64_t value) {
    VjNativeClosureCellRecord* record = native_closure_cell_record(cell);
    if (!record) {
        return;
    }

    NativeDynamicValueOwnership next_ownership{};
    if (!native_retain_stored_json_dynamic_value_impl(
            closure_value_bits(value), &next_ownership, false, true)) {
        return;
    }

    native_release_json_dynamic_value_impl(&record->value_ownership);
    *record->value = value;
    record->value_ownership = next_ownership;
}

void native_closure_runtime_cleanup_impl(void) {
    g_native_lexical_cells = nullptr;
    while (g_native_closure_envs) {
        VjNativeClosureEnv* env = g_native_closure_envs;
        g_native_closure_envs = env->next;
        for (int64_t i = 0; i < env->cap_count; ++i) {
            native_release_json_dynamic_value_impl(&env->capture_ownership[i]);
            if ((env->owned_slot_mask & (uint16_t)(UINT16_C(1) << i)) == 0) {
                native_closure_cell_release(reinterpret_cast<void*>(static_cast<uintptr_t>(env->caps[i])));
            }
        }
        vj_heap_free(env);
    }
    g_native_closure_env_count = 0;

    while (g_native_closure_cells) {
        VjNativeClosureCellRecord* record = g_native_closure_cells;
        g_native_closure_cells = record->next;
        native_release_json_dynamic_value_impl(&record->value_ownership);
        vj_heap_free(record->value);
        vj_heap_free(record);
    }
    g_native_closure_cell_count = 0;
}

static VjNativeClosureCellRecord* native_closure_cell_record(const void* ptr) {
    if (!ptr) {
        return nullptr;
    }
    for (VjNativeClosureCellRecord* record = g_native_closure_cells; record;
         record = record->next) {
        if (record->value == ptr) {
            return record;
        }
    }
    return nullptr;
}

static void native_closure_cell_retain(const void* ptr) {
    VjNativeClosureCellRecord* record = native_closure_cell_record(ptr);
    if (record) {
        record->ref_count++;
    }
}

static void native_closure_cell_release(const void* ptr) {
    VjNativeClosureCellRecord** link = &g_native_closure_cells;
    while (*link) {
        VjNativeClosureCellRecord* record = *link;
        if (record->value != ptr) {
            link = &record->next;
            continue;
        }
        if (record->ref_count > 0) {
            record->ref_count--;
        }
        if (record->ref_count != 0) {
            return;
        }
        *link = record->next;
        native_release_json_dynamic_value_impl(&record->value_ownership);
        vj_heap_free(record->value);
        vj_heap_free(record);
        g_native_closure_cell_count--;
        return;
    }
}

static void native_closure_env_release_captures(VjNativeClosureEnv* env) {
    if (!env) return;
    for (int64_t i = 0; i < env->cap_count; ++i) {
        native_release_json_dynamic_value_impl(&env->capture_ownership[i]);
        if ((env->owned_slot_mask & (uint16_t)(UINT16_C(1) << i)) == 0) {
            native_closure_cell_release(reinterpret_cast<void*>(static_cast<uintptr_t>(env->caps[i])));
        }
    }
}

bool native_closure_env_is_impl(const void* ptr) {
    if (!ptr) {
        return false;
    }
    // Raw `any` values may be ordinary integers or legacy handles. Never
    // dereference an untrusted word while probing it as a closure pointer;
    // the registry is the ownership and validity source for environments.
    for (const VjNativeClosureEnv* env = g_native_closure_envs; env; env = env->next) {
        if (env == ptr) {
            return env->magic == VJ_NATIVE_CLOSURE_MAGIC && (env->fn != nullptr);
        }
    }
    return false;
}

void* native_callable_storage_pointer_impl(int64_t value) {
    void* raw = reinterpret_cast<void*>(static_cast<uintptr_t>(value));
    if (native_closure_env_is_impl(raw)) {
        return raw;
    }

    VjValue const tagged = closure_unpack_value_bits(value);
    if ((tagged.bits & QNAN_TAG_MASK) == QNAN) {
        uint64_t const tag = (tagged.bits & TAG_MASK) >> TAG_SHIFT;
        if (tag == VJ_TAG_INT) {
            void* const payload = reinterpret_cast<void*>(
                static_cast<uintptr_t>(tagged.bits & PAYLOAD_MASK));
            if (native_closure_env_is_impl(payload)) {
                return payload;
            }
        }
        if (tag == VJ_TAG_FUNCTION || tag == VJ_TAG_CLOSURE) {
            return reinterpret_cast<void*>(static_cast<uintptr_t>(tagged.bits & PAYLOAD_MASK));
        }
    }
    return raw;
}

void* native_closure_env_function_impl(void* ptr) {
    return native_closure_env_is_impl(ptr) ? static_cast<VjNativeClosureEnv*>(ptr)->fn : nullptr;
}

bool native_closure_env_capture_info_impl(void* ptr, void** fn, const int64_t** caps,
                                          int64_t* cap_count) {
    if (!fn || !caps || !cap_count || !native_closure_env_is_impl(ptr)) {
        return false;
    }
    VjNativeClosureEnv* env = static_cast<VjNativeClosureEnv*>(ptr);
    *fn = env->fn;
    *caps = env->caps;
    *cap_count = env->cap_count;
    return true;
}

static void* native_closure_pack_owned(void* fn, int64_t cap_count, const int64_t* caps,
                                       uint16_t owned_slot_mask) {
    if (!fn || cap_count < 0 || cap_count > VJ_NATIVE_CLOSURE_MAX_CAPTURES) {
        return nullptr;
    }
    if (cap_count > 0 && !caps) {
        return nullptr;
    }
    uint16_t const valid_mask =
        (uint16_t)(owned_slot_mask & ((UINT16_C(1) << VJ_NATIVE_CLOSURE_MAX_CAPTURES) - 1));
    if ((owned_slot_mask & (uint16_t)~valid_mask) != 0 ||
        (cap_count < VJ_NATIVE_CLOSURE_MAX_CAPTURES && (valid_mask >> cap_count) != 0)) {
        return nullptr;
    }

    VjNativeClosureEnv* env =
        static_cast<VjNativeClosureEnv*>(vj_heap_calloc(1, sizeof(VjNativeClosureEnv)));
    if (!env) {
        return nullptr;
    }

    env->magic = VJ_NATIVE_CLOSURE_MAGIC;
    env->ref_count = 1;
    native_closure_register_cleanup();
    env->next = g_native_closure_envs;
    g_native_closure_envs = env;
    g_native_closure_env_count++;
    env->fn = fn;
    env->cap_count = cap_count;
    env->owned_slot_mask = valid_mask;
    if (cap_count > 0) {
        memcpy(env->caps, caps, (size_t)cap_count * sizeof(int64_t));
    }
    for (int64_t i = 0; i < cap_count; ++i) {
        int64_t const captured_value = env->caps[i];
        if ((valid_mask & (uint16_t)(UINT16_C(1) << i)) == 0) {
            if (native_closure_cell_record(reinterpret_cast<void*>(static_cast<uintptr_t>(captured_value)))) {
                native_closure_cell_retain(reinterpret_cast<void*>(static_cast<uintptr_t>(captured_value)));
            } else if (!native_retain_stored_json_dynamic_value_impl(
                           closure_value_bits(captured_value),
                           &env->capture_ownership[i], false, true)) {
                native_closure_release_impl(env);
                return nullptr;
            }
            continue;
        }
        env->owned_slot_values[i] = captured_value;
        env->caps[i] = (int64_t)(uintptr_t)&env->owned_slot_values[i];
        if (!native_retain_stored_json_dynamic_value_impl(
                closure_value_bits(captured_value), &env->capture_ownership[i], false,
                                         true)) {
            native_closure_release_impl(env);
            return nullptr;
        }
    }
    return env;
}

void native_closure_retain_impl(void* callable) {
    if (!callable) {
        return;
    }
    for (VjNativeClosureEnv* env = g_native_closure_envs; env; env = env->next) {
        if (env == callable && env->magic == VJ_NATIVE_CLOSURE_MAGIC) {
            env->ref_count++;
            return;
        }
    }
}

void native_closure_release_impl(void* callable) {
    if (!callable) {
        return;
    }
    VjNativeClosureEnv** link = &g_native_closure_envs;
    while (*link) {
        VjNativeClosureEnv* env = *link;
        if (env != callable) {
            link = &env->next;
            continue;
        }
        if (env->magic != VJ_NATIVE_CLOSURE_MAGIC || env->ref_count == 0) {
            return;
        }
        env->ref_count--;
        if (env->ref_count != 0) {
            return;
        }
        *link = env->next;
        native_closure_env_release_captures(env);
        env->magic = 0;
        vj_heap_free(env);
        g_native_closure_env_count--;
        native_cleanup_if_no_async_roots_impl();
        return;
    }
}

void* native_closure_pack_impl(void* fn, int64_t cap_count, const int64_t* caps) {
    return native_closure_pack_owned(fn, cap_count, caps, 0);
}

void* native_closure_pack_owned_impl(void* fn, int64_t cap_count, const int64_t* caps,
                                     int64_t owned_slot_mask) {
    return native_closure_pack_owned(fn, cap_count, caps, (uint16_t)owned_slot_mask);
}

void* native_closure_pack_typed_impl(void* fn, int64_t cap_count, const int64_t* caps,
                                    int64_t owned_slot_mask, uint64_t signature) {
    int64_t const params = static_cast<int64_t>(signature & 0xffU);
    bool const variadic = (signature >> 63) != 0;
    if (cap_count < 0 || params < cap_count || (variadic && params <= cap_count)) return nullptr;
    auto* env = static_cast<VjNativeClosureEnv*>(
        native_closure_pack_owned(fn, cap_count, caps, static_cast<uint16_t>(owned_slot_mask)));
    if (env) {
        env->signature = signature;
        env->has_signature = true;
    }
    return env;
}

bool native_closure_env_signature_impl(const void* callable, uint64_t* signature) {
    if (!signature || !native_closure_env_is_impl(callable)) return false;
    auto const* env = static_cast<const VjNativeClosureEnv*>(callable);
    if (!env->has_signature) return false;
    *signature = env->signature;
    return true;
}


static double closure_dispatch_bits_to_double(uint64_t bits) {
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint64_t closure_normalize_float_bits(uint64_t bits) {
    VjValue const value = closure_unpack_value_bits(static_cast<int64_t>(bits));
    if (vj_is_int(value) || vj_is_bool(value)) {
        double const numeric = native_unbox_float_value_impl(static_cast<int64_t>(bits));
        memcpy(&bits, &numeric, sizeof(bits));
    }
    return bits;
}

template <typename T>
static T* closure_pointer_from_bits(uint64_t bits) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(bits));
}

class NativeClosureArgumentValueScope {
public:
    NativeClosureArgumentValueScope(const int64_t* values, int64_t count)
        : values_(values), count_(count) {
        native_closure_argument_scope_begin_impl(values_, count_);
    }

    ~NativeClosureArgumentValueScope() {
        native_closure_argument_scope_end_impl(values_, count_);
    }

    NativeClosureArgumentValueScope(const NativeClosureArgumentValueScope&) = delete;
    NativeClosureArgumentValueScope& operator=(const NativeClosureArgumentValueScope&) = delete;

private:
    const int64_t* values_;
    int64_t count_;
};

static int64_t native_invoke_promoted_fn(void* fn, int64_t arg_count, const uint64_t* args) {
    switch (arg_count) {
        case 0:
            return ((int64_t(*)(void))fn)();
        case 1:
            return ((int64_t(*)(uint64_t))fn)((uint64_t)args[0]);
        case 2:
            return ((int64_t(*)(uint64_t, uint64_t))fn)((uint64_t)args[0], (uint64_t)args[1]);
        case 3:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2]);
        case 4:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3]);
        case 5:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4]);
        case 6:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5]);
        case 7:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6]);
        case 8:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7]);
        case 9:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8]);
        case 10:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9]);
        case 11:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10]);
        case 12:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11]);
        case 13:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11],
                (uint64_t)args[12]);
        case 14:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11],
                (uint64_t)args[12], (uint64_t)args[13]);
        case 15:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11],
                (uint64_t)args[12], (uint64_t)args[13], (uint64_t)args[14]);
        case 16:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11],
                (uint64_t)args[12], (uint64_t)args[13], (uint64_t)args[14], (uint64_t)args[15]);
        case 17:
            return ((int64_t(*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))fn)(
                (uint64_t)args[0], (uint64_t)args[1], (uint64_t)args[2], (uint64_t)args[3],
                (uint64_t)args[4], (uint64_t)args[5], (uint64_t)args[6], (uint64_t)args[7],
                (uint64_t)args[8], (uint64_t)args[9], (uint64_t)args[10], (uint64_t)args[11],
                (uint64_t)args[12], (uint64_t)args[13], (uint64_t)args[14], (uint64_t)args[15],
                (uint64_t)args[16]);
        default:
            return 0;
    }
}

bool native_closure_invoke_mixed_category_fn_impl(void* fn, int64_t arg_count,
                                            const uint64_t* args, uint64_t encoded_signature,
                                            int64_t* out_result) {
    if (!fn || !args || !out_result) return false;

    uint64_t categories[kNativeClosureMaxCallArguments] = {};
    for (int64_t i = 0; i < arg_count && i < kNativeClosureMaxCallArguments; ++i) {
        categories[i] = (encoded_signature >> (8 + (i * 3))) & 0x7U;
    }

#if defined(__aarch64__) || defined(__x86_64__)
    if (arg_count <= kNativeClosureMaxCallArguments) {
        uint64_t gpr_args[8] = {};
        uint64_t fp_args[8] = {};
        uint64_t stack_args[kNativeClosureMaxCallArguments] = {};
        int64_t gpr_count = 0;
        int64_t fp_count = 0;
        int64_t stack_count = 0;
        for (int64_t i = 0; i < arg_count; ++i) {
            if (categories[i] == 2 && fp_count < 8) {
                fp_args[fp_count++] = args[i];
            } else if (categories[i] != 2 && gpr_count < 8) {
                gpr_args[gpr_count++] = args[i];
            } else {
                stack_args[stack_count++] = args[i];
            }
        }
        uint64_t result = 0;
        uint64_t const return_category = (encoded_signature >> 60) & 0x7U;
        (void)vj_native_abi_call(fn, gpr_args, fp_args, stack_args, return_category, &result);
        *out_result = static_cast<int64_t>(result);
        return true;
    }
#endif

    // Keep verified fallback adapters for targets without the platform call
    // helper. A target-specific implementation must cover its complete ABI
    // classification before adding another entry here.
    if (arg_count == 12 && categories[0] == 4 && categories[1] == 4 &&
        categories[2] == 4 && categories[3] == 3 && categories[4] == 3 &&
        categories[5] == 3 && categories[6] == 3 && categories[7] == 3 &&
        categories[8] == 1 && categories[9] == 2 && categories[10] == 3 &&
        categories[11] == 7) {
        using RouteRejectionFn = int64_t (*)(const void*, const void*, const void*,
                                             const void*, const void*, const void*,
                                             const void*, const void*, uint64_t, double,
                                             const void*, uint64_t);
        *out_result = reinterpret_cast<RouteRejectionFn>(fn)(
            closure_pointer_from_bits<const void>(args[0]),
            closure_pointer_from_bits<const void>(args[1]),
            closure_pointer_from_bits<const void>(args[2]),
            closure_pointer_from_bits<const void>(args[3]),
            closure_pointer_from_bits<const void>(args[4]),
            closure_pointer_from_bits<const void>(args[5]),
            closure_pointer_from_bits<const void>(args[6]),
            closure_pointer_from_bits<const void>(args[7]), args[8],
            closure_dispatch_bits_to_double(args[9]),
            closure_pointer_from_bits<const void>(args[10]), args[11]);
        return true;
    }

    if (arg_count == 7 && categories[0] == 2 && categories[1] == 2 &&
        categories[2] == 2 && categories[3] == 2 && categories[4] == 2 &&
        categories[5] == 2 && categories[6] == 2) {
        using WideFloatFn = double (*)(double, double, double, double, double, double, double);
        double result = reinterpret_cast<WideFloatFn>(fn)(
            closure_dispatch_bits_to_double(args[0]), closure_dispatch_bits_to_double(args[1]),
            closure_dispatch_bits_to_double(args[2]), closure_dispatch_bits_to_double(args[3]),
            closure_dispatch_bits_to_double(args[4]), closure_dispatch_bits_to_double(args[5]),
            closure_dispatch_bits_to_double(args[6]));
        *out_result = static_cast<int64_t>(vj_value_double(result).bits);
        return true;
    }

    if (arg_count == 7 && categories[0] == 1 && categories[1] == 2 &&
        categories[2] == 3 && categories[3] == 1 && categories[4] == 1 &&
        categories[5] == 2 && categories[6] == 3) {
        using WideMixedFn = int64_t (*)(uint64_t, double, const char*, uint64_t, uint64_t,
                                        double, const char*);
        *out_result = reinterpret_cast<WideMixedFn>(fn)(
            args[0], closure_dispatch_bits_to_double(args[1]),
            closure_pointer_from_bits<const char>(args[2]), args[3], args[4],
            closure_dispatch_bits_to_double(args[5]), closure_pointer_from_bits<const char>(args[6]));
        return true;
    }

    if (arg_count == 8 && categories[0] == 1 && categories[1] == 1 &&
        categories[2] == 2 && categories[3] == 3 && categories[4] == 1 &&
        categories[5] == 1 && categories[6] == 2 && categories[7] == 3) {
        using CapturedWideMixedFn = int64_t (*)(uint64_t, uint64_t, double, const char*, uint64_t,
                                               uint64_t, double, const char*);
        *out_result = reinterpret_cast<CapturedWideMixedFn>(fn)(
            args[0], args[1], closure_dispatch_bits_to_double(args[2]),
            closure_pointer_from_bits<const char>(args[3]), args[4], args[5],
            closure_dispatch_bits_to_double(args[6]), closure_pointer_from_bits<const char>(args[7]));
        return true;
    }

    if (arg_count == 8 && categories[0] == 2 && categories[1] == 2 &&
        categories[2] == 2 && categories[3] == 2 && categories[4] == 2 &&
        categories[5] == 2 && categories[6] == 2 && categories[7] == 2) {
        using CapturedFloatValueFn = double (*)(double, double, double, double, double, double,
                                               double, double);
        double result = reinterpret_cast<CapturedFloatValueFn>(fn)(
            closure_dispatch_bits_to_double(args[0]), closure_dispatch_bits_to_double(args[1]),
            closure_dispatch_bits_to_double(args[2]), closure_dispatch_bits_to_double(args[3]),
            closure_dispatch_bits_to_double(args[4]), closure_dispatch_bits_to_double(args[5]),
            closure_dispatch_bits_to_double(args[6]), closure_dispatch_bits_to_double(args[7]));
        *out_result = static_cast<int64_t>(vj_value_double(result).bits);
        return true;
    }

    if (arg_count == 4 && categories[0] == 1 && categories[1] == 3 && categories[2] == 2 &&
        categories[3] == 1) {
        using PermutationFn = int64_t (*)(uint64_t, const char*, double, uint64_t);
        *out_result = reinterpret_cast<PermutationFn>(fn)(
            args[0], closure_pointer_from_bits<const char>(args[1]),
            closure_dispatch_bits_to_double(args[2]), args[3]);
        return true;
    }

    if (arg_count == 5 && categories[0] == 1 && categories[1] == 1 && categories[2] == 3 &&
        categories[3] == 2 && categories[4] == 1) {
        using CapturedPermutationFn = int64_t (*)(uint64_t, uint64_t, const char*, double, uint64_t);
        *out_result = reinterpret_cast<CapturedPermutationFn>(fn)(
            args[0], args[1], closure_pointer_from_bits<const char>(args[2]),
            closure_dispatch_bits_to_double(args[3]), args[4]);
        return true;
    }

    if (arg_count == 4 && categories[0] == 1 && categories[1] == 2 && categories[2] == 3 &&
        categories[3] == 1) {
        using MixedFn = int64_t (*)(uint64_t, double, const char*, uint64_t);
        *out_result = reinterpret_cast<MixedFn>(fn)(
            args[0], closure_dispatch_bits_to_double(args[1]),
            closure_pointer_from_bits<const char>(args[2]), args[3]);
        return true;
    }

    if (arg_count == 5 && categories[0] == 1 && categories[1] == 1 && categories[2] == 2 &&
        categories[3] == 3 && categories[4] == 1) {
        using CapturedMixedFn = int64_t (*)(uint64_t, uint64_t, double, const char*, uint64_t);
        *out_result = reinterpret_cast<CapturedMixedFn>(fn)(
            args[0], args[1], closure_dispatch_bits_to_double(args[2]),
            closure_pointer_from_bits<const char>(args[3]), args[4]);
        return true;
    }

    return false;
}

int64_t native_closure_call_values_runtime_impl(void* callable, int64_t user_arg_count, // NOLINT(readability-function-size): closure ABI argument marshalling and invocation remain one ownership-safe call path.
                                          const int64_t* user_args, bool user_args_are_packed,
                                          const uint64_t* caller_signature) {
    if (!callable || user_arg_count < 0 || (user_arg_count > 0 && !user_args)) {
        return 0;
    }

    // Closure call sites may arrive through either the raw pointer ABI or an
    // `any`/function value ABI.  Normalize tagged callable bits before probing
    // the environment registry; otherwise the NaN-box header becomes part of
    // the address and a live closure is incorrectly treated as an invalid
    // native function pointer.
    callable = native_callable_storage_pointer_impl(
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(callable)));
    if (!callable) {
        return 0;
    }

    void* fn = callable;
    const int64_t* caps = nullptr;
    int64_t cap_count = 0;
    uint64_t encoded_signature = 0;
    bool has_signature = false;
    if (native_closure_env_is_impl(callable)) {
        if (!vj::runtime::native_closure_env_capture_info_impl(callable, &fn, &caps,
                                                               &cap_count)) {
            return 0;
        }
        auto const* env = static_cast<const VjNativeClosureEnv*>(callable);
        encoded_signature = env->signature;
        has_signature = env->has_signature;
    }

    // Environment metadata describes hidden capture parameters and wins over
    // the user-visible callsite type. Bare targets have no hidden parameters.
    if (!has_signature && cap_count == 0 && caller_signature) {
        encoded_signature = *caller_signature;
        has_signature = true;
    }

    // Captures are stored as owned NaN-boxed VJ values so the environment can
    // retain them safely.  The generated closure ABI, however, uses the
    // captured source type for each hidden parameter.  Normalize the typed
    // string representation before invoking the function; otherwise a
    // captured string reaches a `const VjNativeString*` parameter as tagged
    // bits and is dereferenced as an invalid address.
    int64_t normalized_captures[16] = {};
    if (cap_count > 16) return 0;
    for (int64_t i = 0; i < cap_count; ++i) {
        normalized_captures[i] = caps[i];
        if (!has_signature && native_closure_dispatch_word_is_boxed_string_impl(
                static_cast<uint64_t>(normalized_captures[i]))) {
            normalized_captures[i] = static_cast<int64_t>(
                native_closure_dispatch_word_normalize_pointer_impl(
                    static_cast<uint64_t>(normalized_captures[i])));
        }
    }
    if (cap_count > 0) caps = normalized_captures;

    int64_t param_count = 0;
    bool is_variadic = false;
    if (has_signature) {
        param_count = static_cast<int64_t>(encoded_signature & 0xffU);
        is_variadic = (encoded_signature >> 63) != 0;
    } else {
        const char* symbol = native_closure_dispatch_callable_symbol_impl(fn);
        has_signature = native_closure_lookup_dispatch_signature_impl(
            symbol, &param_count, &is_variadic, &encoded_signature);
    }
    if (has_signature && is_variadic && param_count > 0) {
        int64_t const fixed_total = param_count - 1;
        int64_t const fixed_user_count = fixed_total - cap_count;
        if (fixed_user_count < 0 || user_arg_count < fixed_user_count ||
            param_count > kNativeClosureMaxCallArguments) {
            return 0;
        }
        NativeClosureArgumentValueScope const argument_roots(user_args, user_arg_count);

        uint64_t packed[kNativeClosureMaxCallArguments] = {};
        int64_t idx = 0;
        for (int64_t i = 0; i < cap_count; ++i) {
            packed[idx++] = (uint64_t)caps[i];
        }
        if (user_args_are_packed) {
            int64_t const expected_user_count = param_count - cap_count;
            if (user_arg_count != expected_user_count) return 0;
            for (int64_t i = 0; i < user_arg_count; ++i) {
                packed[idx++] = (uint64_t)user_args[i];
            }
        } else {
            for (int64_t i = 0; i < fixed_user_count; ++i) {
                packed[idx++] = (uint64_t)user_args[i];
            }

            int64_t packed_array = native_closure_array_new_impl();
            for (int64_t i = fixed_user_count; i < user_arg_count; ++i) {
                packed_array = native_closure_array_push_impl(packed_array, user_args[i]);
            }
            packed[idx++] = (uint64_t)packed_array;
        }

        // Small-arity ABI dispatch owns conversion from boxed inputs. Try it
        // before preparing raw words for the wider dispatch paths, so a raw
        // integer whose bits resemble a tag is never decoded twice.
        uint64_t abi_result = 0;
        if (native_closure_abi_dispatch_signature_impl(fn, idx, packed, encoded_signature, &abi_result)) {
            return native_closure_track_and_return_value_impl((int64_t)abi_result);
        }
        for (int64_t i = 0; i < fixed_total; ++i) {
            uint64_t const abi_category = (encoded_signature >> (8 + (i * 3))) & 0x7U;
            if (abi_category == 1 && native_closure_dispatch_word_is_boxed_int_impl(packed[i])) {
                packed[i] = (uint64_t)vj_unbox_int_value((int64_t)packed[i]);
            } else if (abi_category == 2) {
                packed[i] = closure_normalize_float_bits(packed[i]);
            } else if (abi_category == 3 && native_closure_dispatch_word_is_boxed_string_impl(packed[i])) {
                packed[i] = (uint64_t)(uintptr_t)
                    vj_unbox_string_value((int64_t)packed[i]);
            } else if (abi_category == 4 || abi_category == 6) {
                packed[i] = native_closure_dispatch_word_normalize_pointer_impl(packed[i]);
            }
        }
        int64_t mixed_result = 0;
        if (native_closure_invoke_mixed_category_fn_impl(fn, idx, packed, encoded_signature, &mixed_result)) {
            return native_closure_track_and_return_value_impl(mixed_result);
        }
        return native_closure_track_and_return_value_impl(native_invoke_promoted_fn(fn, idx, packed));
    }

    int64_t const total = cap_count + user_arg_count;
    if (total > kNativeClosureMaxCallArguments) return 0;
    NativeClosureArgumentValueScope const argument_roots(user_args, user_arg_count);
    uint64_t packed[kNativeClosureMaxCallArguments] = {};
    int64_t idx = 0;
    for (int64_t i = 0; i < cap_count; ++i) {
        packed[idx++] = (uint64_t)caps[i];
    }
    for (int64_t i = 0; i < user_arg_count; ++i) {
        packed[idx++] = (uint64_t)user_args[i];
    }
    uint64_t abi_result = 0;
    if (has_signature &&
        native_closure_abi_dispatch_signature_impl(fn, idx, packed, encoded_signature, &abi_result)) {
        return native_closure_track_and_return_value_impl((int64_t)abi_result);
    }
    if (has_signature) {
        int64_t const fixed_count = param_count < idx ? param_count : idx;
        for (int64_t i = 0; i < fixed_count; ++i) {
            uint64_t const abi_category = (encoded_signature >> (8 + (i * 3))) & 0x7U;
            if (abi_category == 1 && native_closure_dispatch_word_is_boxed_int_impl(packed[i])) {
                packed[i] = (uint64_t)vj_unbox_int_value((int64_t)packed[i]);
            } else if (abi_category == 2) {
                packed[i] = closure_normalize_float_bits(packed[i]);
            } else if (abi_category == 3 && native_closure_dispatch_word_is_boxed_string_impl(packed[i])) {
                packed[i] = (uint64_t)(uintptr_t)
                    vj_unbox_string_value((int64_t)packed[i]);
            } else if (abi_category == 4 || abi_category == 6) {
                packed[i] = native_closure_dispatch_word_normalize_pointer_impl(packed[i]);
            }
        }
    }
    int64_t mixed_result = 0;
    if (has_signature &&
        native_closure_invoke_mixed_category_fn_impl(fn, idx, packed, encoded_signature, &mixed_result)) {
        return native_closure_track_and_return_value_impl(mixed_result);
    }
    return native_closure_track_and_return_value_impl(native_invoke_promoted_fn(fn, idx, packed));
}

int64_t native_closure_call_impl(void* callable, int64_t user_arg_count, int64_t a0, int64_t a1,
                                 int64_t a2, int64_t a3, int64_t a4, int64_t a5) {
    if (!callable) {
        return 0;
    }

    int64_t user_args[6] = {a0, a1, a2, a3, a4, a5};
    if (user_arg_count < 0 || user_arg_count > 6) {
        return 0;
    }
    native_closure_validate_scalar_arguments_impl(callable, user_args, user_arg_count);
    return native_closure_call_values_runtime_impl(callable, user_arg_count, user_args, true);
}

int64_t native_closure_call_values_impl(void* callable, int64_t user_arg_count,
                                        const int64_t* user_args) {
    native_closure_validate_scalar_arguments_impl(callable, user_args, user_arg_count);
    return native_closure_call_values_runtime_impl(callable, user_arg_count, user_args, true);
}

int64_t native_closure_call_values_typed_impl(void* callable, int64_t user_arg_count,
                                             const int64_t* user_args, uint64_t signature) {
    native_closure_validate_scalar_arguments_impl(callable, user_args, user_arg_count);
    return native_closure_call_values_runtime_impl(callable, user_arg_count, user_args, true,
                                                   &signature);
}
}  // namespace vj::runtime
