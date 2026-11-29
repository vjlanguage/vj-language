#ifndef VJ_NATIVE_ABI_H
#define VJ_NATIVE_ABI_H

#include <stddef.h>
#include <stdint.h>

#define VJ_NATIVE_ABI_VERSION 6u

#define VJ_VALUE_INVALID 0u
#define VJ_VALUE_NULL 1u
#define VJ_VALUE_BOOL 2u
#define VJ_VALUE_INT 3u
#define VJ_VALUE_FLOAT64 4u
#define VJ_VALUE_HEAP_HANDLE 5u
#define VJ_VALUE_FUNCTION_ID 6u
#define VJ_VALUE_HOST_FUNCTION_ID 7u
#define VJ_VALUE_TASK_HANDLE 8u

/* Reserved in the low payload word of Rust native callable identities to
 * distinguish owner-managed closure handles from named function indices. */
#define VJ_NATIVE_CLOSURE_REFERENCE_BIT UINT64_C(0x0000000080000000)

#define VJ_STATUS_OK 0
#define VJ_STATUS_FAILED 1
#define VJ_STATUS_PENDING 2
/* Generated step saved its continuation and yielded an async child activation. */
#define VJ_STATUS_ACTIVATION 3

/* The struct tag is deliberately distinct from the legacy eight-byte VjValue.
 * C++ template mangling uses the underlying tag, even through this C typedef.
 * Sharing the legacy tag would violate ODR and collide in linked containers. */
typedef struct VjNativeAbiValue {
    uint32_t tag;
    uint32_t auxiliary;
    /* Runtime-value handles use auxiliary as arena id and low/high payload
     * halves as slot/generation. Named function IDs pack module and declaration
     * indices into high/low payload words and require auxiliary == 0. Rust
     * native callable payloads reserve VJ_NATIVE_CLOSURE_REFERENCE_BIT for
     * owner-managed closure handles; native value slots stay below that bit.
     * Host-function IDs pack module/ordinal, and task handles use auxiliary as
     * the TaskArena identity and pack slot/generation into low/high halves. */
    uint64_t payload;
} VjValue;

/* Runtime-owned resumable activation storage. `values` and `slot_tags` are
 * immutable-layout payload and type views; `initialized` tracks which payload
 * words have been published by the current activation. `arguments` is a
 * separate, call-scoped input array. */
typedef struct VjNativeFrame {
    uint32_t resume_state;
    uint32_t slot_count;
    uint64_t *values;
    const uint32_t *slot_tags;
    uint32_t argument_count;
    uint32_t reserved;
    const VjValue *arguments;
    VjValue awaited_task;
    VjValue resume_value;
    VjValue result;
    uint8_t *initialized;
} VjNativeFrame;

typedef int32_t VjStatus;

typedef struct VjSourceSpan {
    uint32_t module_index;
    uint32_t start_byte;
    uint32_t end_byte;
    uint32_t reserved;
} VjSourceSpan;

typedef struct VjHostFunctionId {
    uint32_t module_index;
    uint32_t function_ordinal;
} VjHostFunctionId;

/* The caller supplies the checked result tag and zero-based TypeStore index;
 * the runtime resolves that index in its owner and validates both before
 * returning a value with the expected tag. */
typedef VjStatus (*VjHostCallFn)(
    void *context,
    uint32_t module_index,
    uint32_t function_ordinal,
    uint32_t expected_result_tag,
    uint32_t expected_result_type_index,
    const VjValue *arguments,
    uint64_t argument_count,
    VjValue *result);

/* Generated resumable native function entry point. */
typedef VjStatus (*VjNativeStepFn)(void *context, VjNativeFrame *frame);

#if defined(__cplusplus)
static_assert(sizeof(VjValue) == 16, "VjValue ABI size mismatch");
static_assert(alignof(VjValue) == 8, "VjValue ABI alignment mismatch");
static_assert(offsetof(VjValue, payload) == 8, "VjValue ABI offset mismatch");
static_assert(alignof(VjNativeFrame) == 8, "VjNativeFrame ABI alignment mismatch");
static_assert(offsetof(VjNativeFrame, values) == 8, "VjNativeFrame values offset mismatch");
#if UINTPTR_MAX == UINT64_MAX
static_assert(sizeof(VjNativeFrame) == 96, "VjNativeFrame ABI size mismatch");
static_assert(offsetof(VjNativeFrame, slot_tags) == 16, "VjNativeFrame slot-tags offset mismatch");
static_assert(offsetof(VjNativeFrame, argument_count) == 24, "VjNativeFrame argument-count offset mismatch");
static_assert(offsetof(VjNativeFrame, reserved) == 28, "VjNativeFrame reserved offset mismatch");
static_assert(offsetof(VjNativeFrame, arguments) == 32, "VjNativeFrame arguments offset mismatch");
static_assert(offsetof(VjNativeFrame, awaited_task) == 40, "VjNativeFrame task offset mismatch");
static_assert(offsetof(VjNativeFrame, resume_value) == 56, "VjNativeFrame resume offset mismatch");
static_assert(offsetof(VjNativeFrame, result) == 72, "VjNativeFrame result offset mismatch");
static_assert(offsetof(VjNativeFrame, initialized) == 88, "VjNativeFrame initialized offset mismatch");
#elif UINTPTR_MAX == UINT32_MAX
static_assert(sizeof(VjNativeFrame) == 88, "VjNativeFrame ABI size mismatch");
static_assert(offsetof(VjNativeFrame, slot_tags) == 12, "VjNativeFrame slot-tags offset mismatch");
static_assert(offsetof(VjNativeFrame, argument_count) == 16, "VjNativeFrame argument-count offset mismatch");
static_assert(offsetof(VjNativeFrame, reserved) == 20, "VjNativeFrame reserved offset mismatch");
static_assert(offsetof(VjNativeFrame, arguments) == 24, "VjNativeFrame arguments offset mismatch");
static_assert(offsetof(VjNativeFrame, awaited_task) == 32, "VjNativeFrame task offset mismatch");
static_assert(offsetof(VjNativeFrame, resume_value) == 48, "VjNativeFrame resume offset mismatch");
static_assert(offsetof(VjNativeFrame, result) == 64, "VjNativeFrame result offset mismatch");
static_assert(offsetof(VjNativeFrame, initialized) == 80, "VjNativeFrame initialized offset mismatch");
#endif
static_assert(sizeof(VjStatus) == 4, "VjStatus ABI size mismatch");
static_assert(sizeof(VjSourceSpan) == 16, "VjSourceSpan ABI size mismatch");
static_assert(sizeof(VjHostFunctionId) == 8, "VjHostFunctionId ABI size mismatch");
#else
_Static_assert(sizeof(VjValue) == 16, "VjValue ABI size mismatch");
_Static_assert(_Alignof(VjValue) == 8, "VjValue ABI alignment mismatch");
_Static_assert(offsetof(VjValue, payload) == 8, "VjValue ABI offset mismatch");
_Static_assert(_Alignof(VjNativeFrame) == 8, "VjNativeFrame ABI alignment mismatch");
_Static_assert(offsetof(VjNativeFrame, values) == 8, "VjNativeFrame values offset mismatch");
#if UINTPTR_MAX == UINT64_MAX
_Static_assert(sizeof(VjNativeFrame) == 96, "VjNativeFrame ABI size mismatch");
_Static_assert(offsetof(VjNativeFrame, slot_tags) == 16, "VjNativeFrame slot-tags offset mismatch");
_Static_assert(offsetof(VjNativeFrame, argument_count) == 24, "VjNativeFrame argument-count offset mismatch");
_Static_assert(offsetof(VjNativeFrame, reserved) == 28, "VjNativeFrame reserved offset mismatch");
_Static_assert(offsetof(VjNativeFrame, arguments) == 32, "VjNativeFrame arguments offset mismatch");
_Static_assert(offsetof(VjNativeFrame, awaited_task) == 40, "VjNativeFrame task offset mismatch");
_Static_assert(offsetof(VjNativeFrame, resume_value) == 56, "VjNativeFrame resume offset mismatch");
_Static_assert(offsetof(VjNativeFrame, result) == 72, "VjNativeFrame result offset mismatch");
_Static_assert(offsetof(VjNativeFrame, initialized) == 88, "VjNativeFrame initialized offset mismatch");
#elif UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(VjNativeFrame) == 88, "VjNativeFrame ABI size mismatch");
_Static_assert(offsetof(VjNativeFrame, slot_tags) == 12, "VjNativeFrame slot-tags offset mismatch");
_Static_assert(offsetof(VjNativeFrame, argument_count) == 16, "VjNativeFrame argument-count offset mismatch");
_Static_assert(offsetof(VjNativeFrame, reserved) == 20, "VjNativeFrame reserved offset mismatch");
_Static_assert(offsetof(VjNativeFrame, arguments) == 24, "VjNativeFrame arguments offset mismatch");
_Static_assert(offsetof(VjNativeFrame, awaited_task) == 32, "VjNativeFrame task offset mismatch");
_Static_assert(offsetof(VjNativeFrame, resume_value) == 48, "VjNativeFrame resume offset mismatch");
_Static_assert(offsetof(VjNativeFrame, result) == 64, "VjNativeFrame result offset mismatch");
_Static_assert(offsetof(VjNativeFrame, initialized) == 80, "VjNativeFrame initialized offset mismatch");
#endif
_Static_assert(sizeof(VjStatus) == 4, "VjStatus ABI size mismatch");
_Static_assert(sizeof(VjSourceSpan) == 16, "VjSourceSpan ABI size mismatch");
_Static_assert(sizeof(VjHostFunctionId) == 8, "VjHostFunctionId ABI size mismatch");
#endif

#endif
