/**
 * @file value.h
 * @brief VJ Language Runtime Value Representation
 *
 * This module defines the runtime value representation for the VJ VM.
 * Values use NaN-boxing for efficient storage and type checking.
 *
 * NaN-Boxing Scheme (64-bit):
 * - Doubles: Standard IEEE 754 representation
 * - Other types: Encoded in NaN payloads
 *
 * Quiet NaN pattern: 0x7FFC_xxxx_xxxx_xxxx
 *   Bits 48-50 encode the type tag
 *   Bits 0-47 encode the payload (pointers or small values)
 */

#ifndef VJ_VALUE_HPP
#define VJ_VALUE_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "vj/bytecode.hpp"
#include "vj/platform.hpp"

struct VjJsonValue;
struct VjFile;
struct VjFuture;
struct VjVM;
struct BCModule;
struct VjCancellationTokenTimerContext;
struct VjBaselineCode;
struct VjMidTierCode;
struct VjContinuationCodeCache;
struct VjRuntimeFunctionFeedback;
struct Shape;

// Strict native tier entry ABI. The entry receives no VM-owned pointers.
using VjNativeTierEntry = int64_t (*)(void);

// ============================================================================
// NaN-Boxing Constants
// ============================================================================

/** Quiet NaN with sign bit clear, tag bits clear for encoding */
#define QNAN            ((uint64_t)0x7FF8000000000000)

/** Sign bit for negative numbers */
#define SIGN_BIT        ((uint64_t)0x8000000000000000)

/** NaN-box discriminant including the sign bit; tagged values use positive QNaN. */
#define QNAN_TAG_MASK   (QNAN | SIGN_BIT)

/** Type tag mask (3 bits, positions 48-50) */
#define TAG_MASK        ((uint64_t)0x0007000000000000)
#define TAG_SHIFT       48

/** Payload mask (48 bits) */
#define PAYLOAD_MASK    ((uint64_t)0x0000FFFFFFFFFFFF)

// ============================================================================
// Type Tags (3 bits = 8 types in NaN payload)
// ============================================================================

enum VjValueTag {
    VJ_TAG_NULL     = 0,  // null value
    VJ_TAG_BOOL     = 1,  // boolean (payload: 0 or 1)
    VJ_TAG_INT      = 2,  // small integer (48-bit signed)
    VJ_TAG_OBJECT   = 3,  // heap object pointer
    VJ_TAG_STRING   = 4,  // string pointer
    VJ_TAG_ARRAY    = 5,  // array pointer
    VJ_TAG_FUNCTION = 6,  // function pointer
    VJ_TAG_CLOSURE  = 7,  // closure pointer
};

// ============================================================================
// Value Type (64-bit)
// ============================================================================

/**
 * Runtime value using NaN-boxing.
 *
 * Layout:
 * - If all bits in the exponent are not all 1s and mantissa high bits
 *   are not 0x7FFC, it's a double.
 * - Otherwise, it's a tagged value with type in bits 48-50.
 */
struct VjValue {
    // The VM representation is always the raw 64-bit NaN-box payload. Double
    // conversion is explicit so the representation is a typed scalar rather
    // than a C type-punning union.
    uint64_t bits;
};

static_assert(sizeof(VjValue) == sizeof(uint64_t), "VjValue must remain one 64-bit word");

// ============================================================================
// Heap Object Types
// ============================================================================

/** Object type identifiers */
enum VjObjType {
    VJ_OBJ_STRING,
    VJ_OBJ_ARRAY,
    VJ_OBJ_OBJECT,
    VJ_OBJ_FUNCTION,
    VJ_OBJ_CLOSURE,
    VJ_OBJ_NATIVE,
    VJ_OBJ_UPVALUE,
    VJ_OBJ_INTERFACE,     // Interface value (fat pointer)
    VJ_OBJ_ITERATOR,      // Iterator for collections
    VJ_OBJ_JSON,          // Native JSON value wrapper
    VJ_OBJ_FILE,          // Native file handle wrapper
    VJ_OBJ_DIR,           // Native directory handle wrapper
    VJ_OBJ_INT64,         // Boxed integer outside the inline 48-bit payload range
    VJ_OBJ_TASK,           // Opaque VM task handle backed by a native future
    VJ_OBJ_JS_PROMISE,     // Language Promise (Node model); not a bare int handle
    VJ_OBJ_PROCESS,        // Opaque child-process handle
    VJ_OBJ_SOCKET,         // Opaque TCP/UDP socket handle (listener/connection/datagram)
    VJ_OBJ_BYTES,          // First-class binary byte buffer
    VJ_OBJ_CANCELLATION_TOKEN, // Opaque cooperative cancellation source
};

/** Per-execution allocation accounting used by isolated runtime realms. */
struct VjValueAllocationMeter {
    size_t current_bytes;
    size_t peak_bytes;
    uint64_t allocation_count;
};

/**
 * Base header for all heap-allocated objects.
 * Must be the first member of any object struct.
 */
struct VjObj {
    VjObjType type;           // Object type
    bool is_marked;           // GC mark bit
    struct VjObj* next;       // Next object in allocation list
    size_t allocation_bytes;  // Object plus owned auxiliary buffers
    VjValueAllocationMeter* allocation_meter;
};

struct VjInt64 {
    VjObj obj;
    int64_t value;
};

#define VJ_FLEX_ARRAY_MEMBER(type, name) type name[1]

/**
 * String object.
 */
struct VjString {
    VjObj obj;                // Object header
    uint32_t length;          // String length (not including null terminator)
    uint32_t hash;            // Cached hash value
    VJ_FLEX_ARRAY_MEMBER(char, chars); // Flexible array member for string data
};

using VjObjectLazyQueryPositiveIntFn = int64_t (*) (
    void* context, const VjString* name, int64_t fallback);

using VjObjectLazyHeaderFn = VjValue (*) (
    void* context, const VjString* name);

using VjObjectLazyHeaderHasTrimmedTextFn = bool (*) (
    void* context, const VjString* name);

using VjObjectLazyRequestIdFn = VjValue (*) (void* context);

using VjObjectLazyResponseHeadersSentFn = bool (*) (void* context);

using VjObjectLazyResponseIsHeadRequestFn = bool (*) (void* context);

using VjObjectLazyBodyLengthFn = bool (*) (void* context, int64_t* result);

// Optional owner-local scalar field accessor for lazy execution frames. The
// compiler uses this only for authenticated integer Request/Response slots;
// false keeps the ordinary materialization path as the recovery boundary.
using VjObjectLazyInt64FieldFn = bool (*) (
    void* context, size_t field_index, int64_t* result);

// Optional owner-local tagged field accessor for lazy HTTP-style execution
// frames. The compiler supplies the observed field index; false keeps the
// ordinary object materialization path as the recovery boundary.
using VjObjectLazyValueFieldFn = bool (*) (
    void* context, size_t field_index, VjValue* result);

/**
 * Array object.
 */
struct VjArray {
    VjObj obj;                // Object header
    size_t count;             // Number of elements
    size_t capacity;          // Allocated capacity
    VjValue* elements;        // Array of values
    // VM-owned compact storage for homogeneous typed database rows. The
    // normal elements buffer remains the stable public array ABI; this
    // sidecar is populated only by the proven bytecode row-lowering path and
    // is promoted before generic mutation or element access.
    struct VjTypedDbRows* typed_db_rows;
};

/**
 * Generic object (struct/class instance).
 */
struct VjObject {
    VjObj obj;                // Object header
    Shape* shape;             // VM-owned immutable layout identity; null is slow/dynamic mode
    uint32_t type_id;         // Type identifier
    size_t field_count;       // Number of fields
    VjValue* fields;          // Field values
    VjString** field_names;   // Optional field names for dynamic access
    bool field_names_shared;  // Field-name storage is owned by an immutable type cache
    // Typed objects can keep their initial value slots in the GC allocation
    // immediately following this header. A later growth may move fields to
    // an owned buffer while the original inline tail remains part of the
    // object allocation.
    bool fields_inline;
    uint32_t inline_field_count;
    // Optional VM-owned lazy field source.  The callback must return a fully
    // rooted value or null; the object retains the materialized value until
    // it is collected.
    VjValue (*lazy_loader)(void* context, size_t field_index);
    void (*lazy_destroyer)(void* context);
    void* lazy_context;
    uint8_t* lazy_loaded;
    // Whether the lazy-loaded bitmap is a VM-owned allocation. A false value
    // means the lazy context owns storage that remains valid until destroyer.
    bool lazy_loaded_owned;
    // Private storage appended after inline fields. Objects with a non-zero
    // tail use a fixed field layout and cannot grow beyond those fields.
    uint32_t inline_tail_bytes;
    // Optional owner-local scalar accessor for lazy HTTP-style query sources.
    // The callback must not retain the name pointer after returning.
    VjObjectLazyQueryPositiveIntFn lazy_query_positive_int;
    // Optional owner-local header accessor for lazy HTTP-style request sources.
    // The callback returns a VM-owned string value or an empty string value.
    VjObjectLazyHeaderFn lazy_header;
    // Optional owner-local predicate for testing a lazy header after ASCII
    // whitespace trimming without creating a temporary VM string.
    VjObjectLazyHeaderHasTrimmedTextFn lazy_header_has_trimmed_text;
    // Optional owner-local request identity accessor for lazy HTTP-style
    // request sources. The callback returns a VM-owned string value.
    VjObjectLazyRequestIdFn lazy_request_id;
    // Optional owner-local response predicate for lazy HTTP-style response
    // sources. The callback reads transport state without materializing the
    // public serverId/connId fields.
    VjObjectLazyResponseHeadersSentFn lazy_response_headers_sent;
    // Optional owner-local request-method predicate for lazy HTTP-style
    // response sources. The callback avoids materializing the public req
    // field solely to select the HEAD response transport.
    VjObjectLazyResponseIsHeadRequestFn lazy_response_is_head_request;
    // Optional owner-local byte-length accessor for lazy HTTP request bodies.
    // The callback avoids materializing the public body string.
    VjObjectLazyBodyLengthFn lazy_body_length;
    // Optional owner-local integer field accessor for transport identity and
    // other fixed frame slots. The callback must not retain the result
    // pointer after returning.
    VjObjectLazyInt64FieldFn lazy_int64_field;
    // Optional owner-local tagged accessor for lazy HTTP frame fields. The
    // callback may allocate a managed value, but must not retain the result
    // pointer after returning.
    VjObjectLazyValueFieldFn lazy_value_field;
};

/**
 * Bytecode function.
 */
struct VjFunction {
    VjObj obj;                // Object header
    VjString* name;           // Function name
    uint32_t arity;           // Parameter count (minimum for varargs)
    uint32_t upvalue_count;   // Number of upvalues
    uint32_t func_idx;        // Index in module function table
    uint32_t module_cache_index; // Owning VM module-cache index when materialized
    struct BCModule* module;  // Owning module
    bool is_async;            // Requires task suspension/resumption semantics
    bool has_async_calls;     // Calls across a suspendable async boundary
    bool requires_continuation; // This activation can actually suspend
    bool is_async_wrapper;    // Promise wrapper; its private body owns suspension
    bool is_variadic;         // Whether function accepts variable arguments
    uint8_t min_arity;        // Minimum required args (for varargs functions)
    // Authenticated Request/Response frame contract copied from bytecode at
    // materialization.  A zero contract keeps the ordinary aggregate ABI.
    BCHttpFrameContract http_frame_contract;
    VjNativeTierEntry native_entry; // Optional strict native tier entry
    void* native_entry_address; // Same entry as an opaque parameterized ABI address
    uint32_t native_entry_param_count;
    bool native_entry_variadic;
    uint64_t native_entry_signature;
    uint64_t native_invocation_count; // Calls observed by the opt-in native tier
    bool native_promotion_attempted;  // Do not retry a failed promotion
    uint64_t native_execution_count; // Calls executed through the native tier
    uint64_t native_execution_start_ns; // Monotonic start of native execution
    bool native_steady_trace_emitted; // Do not repeat the opt-in steady sample
    VjBaselineCode* baseline_code; // Bytecode-linear non-optimizing machine code
    // Cached immutable entry metadata for the installed baseline code.  This
    // is the function-owned equivalent of a V8 call-site feedback entry: it
    // avoids rescanning the bytecode function table on every generic closure
    // call while the code/module identity guard remains authoritative.
    VjBaselineCode* baseline_plan_code;
    size_t baseline_plan_slot_count;
    size_t baseline_plan_local_count;
    uint32_t baseline_plan_code_offset;
    bool baseline_plan_valid;
    VjMidTierCode* mid_tier_code; // Feedback-specialized SSA machine code
    // Function-owned optimizing entries for exact async resume offsets. The
    // cache is opaque because VjFunction is a GC-managed C-layout object.
    VjContinuationCodeCache* continuation_code_cache;
    bool mid_tier_code_stale; // Existing code needs a feedback-directed replacement
    uint64_t mid_tier_dependency_generation; // Mid-tier publication generation captured by installed code
    uint64_t mid_tier_active_count; // Active executions keep stale code alive
    uint64_t tier_activation_count; // Valid owner-thread tier activations, independent of execution tier
    uint64_t baseline_invocation_count;
    uint64_t async_activation_count; // Async task activations observed outside synchronous tiers
    uint64_t baseline_backedge_count;
    uint64_t baseline_osr_next_backedge;
    uint64_t mid_tier_osr_next_backedge;
    uint64_t baseline_execution_count;
    uint64_t baseline_osr_execution_count;
    uint64_t baseline_deopt_count;
    uint64_t baseline_bailout_count;
    uint64_t baseline_interpreter_bridge_count;
    uint64_t baseline_child_execution_count;
    uint64_t request_dispatch_count;
    uint64_t mid_tier_execution_count;
    uint64_t mid_tier_deopt_count;
    VjRuntimeFunctionFeedback* runtime_profile; // VM-owned warmup feedback for optimizing tiers
    uint32_t mid_tier_multi_block_inline_budget;
    uint32_t mid_tier_multi_block_inline_budget_attempted;
    uint32_t mid_tier_inline_budget;
    uint32_t mid_tier_inline_budget_attempted;
    bool mid_tier_compile_attempted;
    bool baseline_compile_attempted;
    bool baseline_rejection_traced;
    bool baseline_execution_traced;
    bool baseline_deopt_traced;
    bool baseline_bailout_traced;
};

/**
 * Upvalue for closures (captured variable).
 */
struct VjUpvalue {
    VjObj obj;                // Object header
    VjValue* location;        // Pointer to captured value (NULL when closed)
    VjValue closed;           // Closed-over value (when local goes out of scope)
    bool is_closed;           // Whether the upvalue is closed
    struct VjUpvalue* next;   // Next upvalue in open list
};

/**
 * Closure (function + captured environment).
 */
struct VjClosure {
    VjObj obj;                // Object header
    VjFunction* function;     // The underlying function
    VjUpvalue** upvalues;     // Array of upvalue pointers
    size_t upvalue_count;     // Number of upvalues
};

/**
 * Native function signature.
 */
using VjNativeFn = VjValue(int arg_count, VjValue* args);

/**
 * Synchronous scalar native signature used by optimizing tiers.
 *
 * Each callback is a bounded synchronous ABI owned by the native object. The
 * optimizing tier admits only an exact signature and verifies the boxed entry
 * identity before execution, so typed calls cannot silently change the normal
 * VjValue ABI.
 */
enum VjNativeScalarSignature : uint8_t {
    VJ_NATIVE_SCALAR_NONE = 0,
    VJ_NATIVE_SCALAR_I64_TO_BOOL = 1,
    VJ_NATIVE_SCALAR_I64_TO_VALUE = 2,
    VJ_NATIVE_SCALAR_TAGGED3_TO_BOOL = 3,
    VJ_NATIVE_SCALAR_TAGGED_I64_TO_VALUE = 4,
};

using VjNativeScalarFn = int64_t (*)(const int64_t* args, uint32_t arg_count);
using VjNativeScalarValueFn = VjValue (*)(VjVM* vm, int64_t value);
using VjNativeScalarTagged3BoolFn = bool (*)(VjVM* vm, VjValue first,
                                             VjValue second, VjValue third);
using VjNativeScalarTaggedI64ValueFn = VjValue (*)(VjVM* vm, VjValue receiver,
                                                   int64_t value);

/**
 * Native function object.
 */
struct VjNative {
    VjObj obj;                // Object header
    VjString* name;           // Function name
    int arity;                // Expected argument count (-1 for variadic)
    VjNativeFn* function;     // C function pointer
    bool may_suspend;         // Whether the native can park the active VM task
    VjNativeScalarSignature scalar_signature; // Optimizing-tier scalar ABI
    VjNativeScalarFn scalar_function;         // Borrowed typed entry
    VjNativeScalarValueFn scalar_value_function; // Managed-value typed entry
    VjNativeScalarTagged3BoolFn scalar_tagged3_bool_function;
    VjNativeScalarTaggedI64ValueFn scalar_tagged_i64_value_function;
    VjNativeFn* scalar_boxed_function;        // Entry identity guard
};

/**
 * Interface vtable entry - maps method index to function.
 */
struct VjVTableEntry {
    VjFunction* function;     // The implementing function
    VjClosure* closure;       // Or closure if method is a closure
    VjNative* native;         // Or native function
};

/**
 * Interface vtable - method dispatch table for a specific impl.
 */
struct VjVTable {
    uint32_t interface_id;    // Which interface this vtable is for
    uint32_t impl_type_id;    // Which concrete type implements the interface
    size_t method_count;      // Number of methods in vtable
    VjVTableEntry* methods;   // Method function pointers
};

/**
 * Interface value - a fat pointer containing vtable and data.
 *
 * When a struct is cast to an interface type, this wrapper is created
 * to enable dynamic dispatch.
 */
struct VjInterface {
    VjObj obj;                // Object header
    VjObject* data;           // Pointer to the concrete object
    VjVTable* vtable;         // Owned vtable for dispatch
    uint32_t interface_id;    // Interface type identifier
};

/**
 * Iterator - supports iteration over collections with destructuring.
 *
 * Implements a simple iterator protocol:
 * - next() returns (has_value: bool, value: T)
 * - When has_value is false, iteration is complete
 */
struct VjIterator {
    VjObj obj;                // Object header
    VjValue collection;       // The collection being iterated
    size_t index;             // Current position
    size_t count;             // Total elements (for bounds check)
    bool is_exhausted;        // Whether iteration is complete
};

/**
 * Native JSON value wrapper.
 *
 * Owns an underlying VjJsonValue tree so the VM can carry structured JSON
 * without flattening everything into strings.
 */
struct VjJsonObject {
    VjObj obj;                // Object header
    VjJsonValue* json;        // Owned JSON tree
    size_t dynamic_count;
    size_t dynamic_capacity;
    VjString** dynamic_keys;
    VjValue* dynamic_values;
    // Compiler-generated JSON object literals may keep their typed VJ values
    // in these slots until the terminal serializer is reached. The slots are
    // rooted by the VM and materialized into `json` on a dynamic object
    // operation or another public tree-only operation.
    bool deferred_static;
    size_t static_count;
    size_t static_capacity;
    VjString** static_keys;
    VjValue* static_values;
};

/**
 * Native file handle wrapper.
 *
 * Carries an owned VjFile pointer through the VM as a first-class object.
 * The wrapper survives close(); close only releases the underlying handle.
 */
struct VjFileObject {
    VjObj obj;                // Object header
    VjFile* file;             // Owned file handle, null after close
};

/**
 * Opaque VM directory handle.
 *
 * Streaming enumeration over an owned VjDir; close releases the OS DIR*.
 */
struct VjDir;
struct VjDirObject {
    VjObj obj;                // Object header
    VjDir* dir;               // Owned directory handle, null after close
};

/**
 * Opaque VM task handle.
 *
 * VJ code can retain this object but cannot inspect or construct the native
 * future it contains. The object owns one future reference until reclaimed.
 */
struct VjTaskObject {
    VjObj obj;                // Object header
    VjFuture* future;         // Owned future reference
    bool closed;              // Caller has released this task handle
    bool close_on_cancel;     // Opt-in: cancel closes registered file captures
    bool close_applied;       // Close policy already executed
    size_t close_file_count;  // Registered closable file wrappers / handles
    VjValue* close_files;     // Owned array of registered file values (VM)
};

/**
 * Opaque cooperative cancellation source.
 *
 * This is distinct from VjTaskObject: a token may be cancelled while a
 * consumer such as an HTTP request is running, while task cancellation is
 * only admissible before its callable starts.
 */
struct VjCancellationTokenObject {
    VjObj obj;                // Object header
    VjFuture* future;         // Owned cancellation state
    VjCancellationTokenTimerContext* timer_context; // Owner-loop timer state
    bool closed;              // Caller has released this token
};

/**
 * Opaque language Promise handle (std.promise / Node Promise model).
 *
 * Must not be a bare integer: Promise.resolve(1) must not collide with
 * internal registry handle id 1.
 */
struct VjJsPromiseObject {
    VjObj obj;                // Object header
    int64_t handle;           // vj_js_promise registry handle (>0)
};

/**
 * Opaque VM child-process handle.
 *
 * VJ code retains this object but cannot inspect the OS process id. The object
 * owns one child registration until wait/close reaps and releases it.
 */
struct VjProcessObject {
    VjObj obj;                // Object header
    int64_t pid;              // OS process id while live; -1 after close
    int channel_fd;           // POSIX bidirectional framed channel; -1 when absent
    bool closed;              // Caller has released this process handle
    bool reaped;              // wait collected the child status
    bool terminate_requested; // cooperative terminate was requested
    bool kill_requested;      // forced kill was requested
    int exit_code;            // portable exit code when kind == exited
    char kind[16];            // exited | signaled | failed | unknown
    char signal_name[32];     // stable signal name when kind == signaled
};

/**
 * Opaque VM socket handle for the std.socket foundation.
 *
 * kind discriminates TCP listener, TCP connection, and UDP endpoint. The
 * object owns one OS socket descriptor until close or GC leak-safety.
 */
enum VjSocketKind {
    VJ_SOCKET_TCP_LISTENER = 1,
    VJ_SOCKET_TCP_CONNECTION = 2,
    VJ_SOCKET_UDP = 3,
};

struct VjSocketObject {
    VjObj obj;                // Object header
    VjSocketKind kind;        // Listener, connection, or UDP
    int fd;                   // OS socket descriptor while live; -1 after close
    bool closed;              // Caller has released this socket handle
    bool write_shutdown;      // TCP write half-close completed
    int port;                 // Bound/connected port when known
    char host[64];            // Bound/connected host text when known
};

/**
 * First-class binary byte buffer.
 *
 * Carries a contiguous uint8_t array through the VM as a value.
 * capacity == length for buffers produced by builtins; kept for future growth.
 */
struct VjBytes {
    VjObj obj;
    uint32_t length;
    uint32_t capacity;
    VJ_FLEX_ARRAY_MEMBER(uint8_t, data);
};

// ============================================================================
// Value Creation (inline for performance)
// ============================================================================

/** Create a null value */
static inline VjValue vj_value_null(void) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_NULL << TAG_SHIFT);
    return v;
}

/** Create a boolean value */
static inline VjValue vj_value_bool(bool b) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_BOOL << TAG_SHIFT) | (b ? 1 : 0);
    return v;
}

/** Allocate a boxed 64-bit integer outside the inline payload range. */
VJ_API VjValue vj_value_int64_boxed(int64_t value);

/** Create an integer value. Small values stay inline; large values are boxed. */
static inline VjValue vj_value_int(int64_t i) {
    VjValue v;
    // For small integers, use tagged representation
    if (i >= -(1LL << 47) && i < (1LL << 47)) {
        v.bits = QNAN | ((uint64_t)VJ_TAG_INT << TAG_SHIFT) | (i & PAYLOAD_MASK);
    } else {
        return vj_value_int64_boxed(i);
    }
    return v;
}

/** Create a double value */
static inline VjValue vj_value_double(double d) {
    VjValue v;
    memcpy(&v.bits, &d, sizeof(v.bits));
    // Positive quiet-NaNs overlap the positive QNaN tag space. Canonicalize
    // every IEEE NaN to the negative half of that space before it enters VjValue.
    constexpr uint64_t exponent_mask = UINT64_C(0x7FF0000000000000);
    constexpr uint64_t fraction_mask = UINT64_C(0x000FFFFFFFFFFFFF);
    if ((v.bits & exponent_mask) == exponent_mask && (v.bits & fraction_mask) != 0) {
        v.bits |= SIGN_BIT;
    }
    return v;
}

/** Create an object value */
static inline VjValue vj_value_obj(VjObj* obj) {
    VjValue v;
    uint64_t tag = (uint64_t)VJ_TAG_OBJECT;
    if (obj) {
        switch (obj->type) {
            case VJ_OBJ_STRING:
                tag = (uint64_t)VJ_TAG_STRING;
                break;
            case VJ_OBJ_ARRAY:
                tag = (uint64_t)VJ_TAG_ARRAY;
                break;
            case VJ_OBJ_FUNCTION:
                tag = (uint64_t)VJ_TAG_FUNCTION;
                break;
            case VJ_OBJ_CLOSURE:
                tag = (uint64_t)VJ_TAG_CLOSURE;
                break;
            default:
                tag = (uint64_t)VJ_TAG_OBJECT;
                break;
        }
    }
    v.bits = QNAN | (tag << TAG_SHIFT) | ((uint64_t)obj & PAYLOAD_MASK);
    return v;
}

/** Create a string value */
static inline VjValue vj_value_string(VjString* str) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_STRING << TAG_SHIFT) | ((uint64_t)str & PAYLOAD_MASK);
    return v;
}

/** Create an array value */
static inline VjValue vj_value_array(VjArray* arr) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_ARRAY << TAG_SHIFT) | ((uint64_t)arr & PAYLOAD_MASK);
    return v;
}

/** Create a function value */
static inline VjValue vj_value_function(VjFunction* fn) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_FUNCTION << TAG_SHIFT) | ((uint64_t)fn & PAYLOAD_MASK);
    return v;
}

/** Create a closure value */
static inline VjValue vj_value_closure(VjClosure* closure) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_CLOSURE << TAG_SHIFT) | ((uint64_t)closure & PAYLOAD_MASK);
    return v;
}

/** Create a generic object value */
static inline VjValue vj_value_object(VjObject* obj) {
    VjValue v;
    v.bits = QNAN | ((uint64_t)VJ_TAG_OBJECT << TAG_SHIFT) | ((uint64_t)obj & PAYLOAD_MASK);
    return v;
}

/** Create an interface value. */
static inline VjValue vj_value_interface(VjInterface* interface_value) {
    return vj_value_obj((VjObj*)interface_value);
}

// ============================================================================
// Type Checking (inline for performance)
// ============================================================================

// Declared here because scalar predicates use the managed-object registry to
// distinguish VM boxed values from foreign native OBJECT-tag payloads.
bool vj_gc_is_registered_object(const VjObj* obj, VjObjType expected_type);
bool vj_gc_is_registered_object_any(const VjObj* obj);

/** Check if value is a double */
static inline bool vj_is_double(VjValue v) {
    return (v.bits & QNAN_TAG_MASK) != QNAN;
}

/** Check if value is null */
static inline bool vj_is_null(VjValue v) {
    return v.bits == (QNAN | ((uint64_t)VJ_TAG_NULL << TAG_SHIFT));
}

/** Check if value is a boolean */
static inline bool vj_is_bool(VjValue v) {
    return (v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_BOOL << TAG_SHIFT));
}

/** Check if value is an integer */
static inline bool vj_is_int(VjValue v) {
    if ((v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_INT << TAG_SHIFT))) {
        return true;
    }
    if ((v.bits & (QNAN_TAG_MASK | TAG_MASK)) != (QNAN | ((uint64_t)VJ_TAG_OBJECT << TAG_SHIFT))) {
        return false;
    }
    VjObj* obj = (VjObj*)(v.bits & PAYLOAD_MASK);
    return vj_gc_is_registered_object(obj, VJ_OBJ_INT64);
}

/** Check if value is a number (int or double) */
static inline bool vj_is_number(VjValue v) {
    return vj_is_double(v) || vj_is_int(v);
}

/** Check if value is an object (any heap-allocated type) */
static inline bool vj_is_obj(VjValue v) {
    uint64_t tag = (v.bits & TAG_MASK) >> TAG_SHIFT;
    if ((v.bits & QNAN_TAG_MASK) != QNAN || tag < VJ_TAG_OBJECT) return false;
    if (tag == VJ_TAG_OBJECT) {
        return vj_gc_is_registered_object_any(
            (VjObj*)(v.bits & PAYLOAD_MASK));
    }
    return true;
}

/** Check if value is a string */
static inline bool vj_is_string(VjValue v) {
    return (v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_STRING << TAG_SHIFT));
}

/** Check if value is an array */
static inline bool vj_is_array(VjValue v) {
    return (v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_ARRAY << TAG_SHIFT));
}

/** Check if value is a function */
static inline bool vj_is_function(VjValue v) {
    return (v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_FUNCTION << TAG_SHIFT));
}

/** Check if value is a closure */
static inline bool vj_is_closure(VjValue v) {
    return (v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_CLOSURE << TAG_SHIFT));
}

/** Check if value is a generic object */
static inline bool vj_is_object(VjValue v) {
    if ((v.bits & (QNAN_TAG_MASK | TAG_MASK)) != (QNAN | ((uint64_t)VJ_TAG_OBJECT << TAG_SHIFT))) {
        return false;
    }
    VjObj* obj = (VjObj*)(v.bits & PAYLOAD_MASK);
    return vj_gc_is_registered_object(obj, VJ_OBJ_OBJECT);
}

/** Check if value is a native JSON wrapper */
static inline bool vj_is_json(VjValue v) {
    return vj_is_obj(v) && ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_JSON;
}

/** Check if value is an opaque VM task handle. */
static inline bool vj_is_task(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_TASK;
}

/** Check if value is an opaque cooperative cancellation token. */
static inline bool vj_is_cancellation_token(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_CANCELLATION_TOKEN;
}

/** Check if value is a language Promise object (std.promise). */
static inline bool vj_is_js_promise(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_JS_PROMISE;
}

/** Check if value is an opaque VM process handle. */
static inline bool vj_is_process(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_PROCESS;
}

/** Check if value is an opaque VM socket handle. */
static inline bool vj_is_socket(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_SOCKET;
}

/** Check if value is an opaque VM file handle. */
static inline bool vj_is_file(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_FILE;
}

/** Check if value is an opaque VM directory handle. */
static inline bool vj_is_dir(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_DIR;
}

/** Check if value is a first-class bytes buffer. */
static inline bool vj_is_bytes(VjValue v) {
    return vj_is_obj(v) &&
           ((VjObj*)(v.bits & PAYLOAD_MASK))->type == VJ_OBJ_BYTES;
}

/** Check if value is callable (function or closure) */
static inline bool vj_is_callable(VjValue v) {
    return vj_is_function(v) || vj_is_closure(v);
}

// ============================================================================
// Value Extraction (inline for performance)
// ============================================================================

/** Extract double from value */
static inline double vj_as_double(VjValue v) {
    double result;
    memcpy(&result, &v.bits, sizeof(result));
    return result;
}

/** Extract boolean from value */
static inline bool vj_as_bool(VjValue v) {
    return (v.bits & 1) != 0;
}

/** Extract integer from value */
static inline int64_t vj_as_int(VjValue v) {
    if ((v.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | ((uint64_t)VJ_TAG_OBJECT << TAG_SHIFT))) {
        VjObj* obj = (VjObj*)(v.bits & PAYLOAD_MASK);
        if (vj_gc_is_registered_object(obj, VJ_OBJ_INT64)) {
            return ((VjInt64*)obj)->value;
        }
    }
    // Sign-extend the 48-bit value
    int64_t payload = v.bits & PAYLOAD_MASK;
    if (payload & (1LL << 47)) {
        payload |= 0xFFFF000000000000LL;
    }
    return payload;
}

/** Extract number as double (works for both int and double) */
static inline double vj_as_number(VjValue v) {
    if (vj_is_int(v)) {
        return (double)vj_as_int(v);
    }
    return vj_as_double(v);
}

/** Extract object pointer from value */
static inline VjObj* vj_as_obj(VjValue v) {
    return (VjObj*)(v.bits & PAYLOAD_MASK);
}

/** Extract string from value */
static inline VjString* vj_as_string(VjValue v) {
    return (VjString*)(v.bits & PAYLOAD_MASK);
}

/** Extract array from value */
static inline VjArray* vj_as_array(VjValue v) {
    return (VjArray*)(v.bits & PAYLOAD_MASK);
}

/** Extract function from value */
static inline VjFunction* vj_as_function(VjValue v) {
    return (VjFunction*)(v.bits & PAYLOAD_MASK);
}

/** Extract closure from value */
static inline VjClosure* vj_as_closure(VjValue v) {
    return (VjClosure*)(v.bits & PAYLOAD_MASK);
}

/** Extract generic object from value */
static inline VjObject* vj_as_object(VjValue v) {
    return (VjObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract an interface value. The caller must ensure vj_is_interface(v). */
static inline VjInterface* vj_as_interface(VjValue v) {
    return (VjInterface*)(v.bits & PAYLOAD_MASK);
}

/** Check whether a value is an interface object. */
static inline bool vj_is_interface(VjValue v) {
    return vj_is_obj(v) && vj_as_obj(v)->type == VJ_OBJ_INTERFACE;
}

/** Extract native JSON wrapper */
static inline VjJsonObject* vj_as_json(VjValue v) {
    return (VjJsonObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract an opaque VM task handle. */
static inline VjTaskObject* vj_as_task(VjValue v) {
    return (VjTaskObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract an opaque cooperative cancellation token. */
static inline VjCancellationTokenObject* vj_as_cancellation_token(VjValue v) {
    return (VjCancellationTokenObject*)(v.bits & PAYLOAD_MASK);
}

static inline VjJsPromiseObject* vj_as_js_promise(VjValue v) {
    return (VjJsPromiseObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract an opaque VM process handle. */
static inline VjProcessObject* vj_as_process(VjValue v) {
    return (VjProcessObject*)(v.bits & PAYLOAD_MASK);
}

static inline VjSocketObject* vj_as_socket(VjValue v) {
    return (VjSocketObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract native file wrapper */
static inline VjFileObject* vj_as_file(VjValue v) {
    return (VjFileObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract native directory wrapper */
static inline VjDirObject* vj_as_dir(VjValue v) {
    return (VjDirObject*)(v.bits & PAYLOAD_MASK);
}

/** Extract bytes buffer. Caller must ensure vj_is_bytes(v). */
static inline VjBytes* vj_as_bytes(VjValue v) {
    return (VjBytes*)(v.bits & PAYLOAD_MASK);
}

// ============================================================================
// Value Operations
// ============================================================================

/**
 * Check if two values are equal.
 */
VJ_API bool vj_value_equal(VjValue a, VjValue b);

/**
 * Get the truthiness of a value.
 * null, false, 0, 0.0, and empty strings are falsy.
 * Arrays, objects, functions, and non-empty strings are truthy.
 */
static inline bool vj_value_truthy(VjValue v) {
    if (vj_is_null(v)) return false;
    if (vj_is_bool(v)) return vj_as_bool(v);
    if (vj_is_int(v)) return vj_as_int(v) != 0;
    if (vj_is_double(v)) return vj_as_double(v) != 0.0;
    if (vj_is_string(v)) return vj_as_string(v)->length > 0;
    return true;
}

/**
 * Get a human-readable type name for a value.
 */
VJ_API const char* vj_value_type_name(VjValue v);

/** Return the stable runtime type identity used by IR_TYPE_IS. */
VJ_API uint32_t vj_value_runtime_type_id(VjValue v);

/**
 * Print a value to stdout (for debugging).
 */
VJ_API void vj_value_print(VjValue v);

/**
 * Print a value to a file (for stderr support).
 */
VJ_API void vj_value_fprint(FILE* file, VjValue v);

/**
 * Print a value to a buffer.
 * Returns the number of characters written.
 */
VJ_API size_t vj_value_to_string(VjValue v, char* buffer, size_t buffer_size);

// ============================================================================
// Object Allocation
// ============================================================================

/**
 * Allocate a new string object.
 * The string data is copied.
 */
VJ_API VjString* vj_string_new(const char* chars, size_t length);

/**
 * Allocate a string by taking ownership of existing data.
 */
VJ_API VjString* vj_string_take(char* chars, size_t length);

/**
 * Concatenate two strings.
 */
VJ_API VjString* vj_string_concat(VjString* a, VjString* b);

/**
 * Compute hash of a string.
 */
VJ_API uint32_t vj_string_hash(const char* chars, size_t length);

/**
 * Allocate a new array.
 */
VJ_API VjArray* vj_array_new(size_t initial_capacity);

/**
 * Push a value onto an array.
 */
VJ_API void vj_array_push(VjArray* arr, VjValue value);

/**
 * Pop a value from an array.
 */
VJ_API VjValue vj_array_pop(VjArray* arr);

/**
 * Get a value from an array by index.
 */
VJ_API VjValue vj_array_get(VjArray* arr, size_t index);

/**
 * Set a value in an array by index.
 */
VJ_API void vj_array_set(VjArray* arr, size_t index, VjValue value);

/**
 * Allocate a new generic object.
 */
VJ_API VjObject* vj_object_new(uint32_t type_id, size_t field_count);
VJ_API void vj_object_set_field_name(VjObject* obj, size_t index, VjString* name);

/** Allocate an interface wrapper for a concrete object and its vtable. */
// Takes ownership of vtable. The vtable is destroyed when the interface object
// is reclaimed by the VM object lifecycle.
VJ_API VjInterface* vj_interface_new(VjObject* data, VjVTable* vtable, uint32_t interface_id);

/** Allocate an interface vtable and its method-entry storage. */
VJ_API VjVTable* vj_vtable_new(uint32_t interface_id, uint32_t impl_type_id,
                              size_t method_count);

/** Set one vtable entry without taking ownership of the referenced callable. */
VJ_API bool vj_vtable_set_method(VjVTable* vtable, size_t method_index, VjVTableEntry entry);

/** Release vtable storage; callable objects remain owned by the VM heap. */
VJ_API void vj_vtable_destroy(VjVTable* vtable);

/** Resolve one interface method after validating interface identity and bounds. */
VJ_API const VjVTableEntry* vj_interface_get_method(const VjInterface* interface_value,
                                                     uint32_t interface_id, size_t method_index);

/**
 * Wrap an owned VjJsonValue so it can travel through the VM as a first-class
 * runtime value.
 */
VjJsonObject* vj_json_wrap_value(VjJsonValue* json);

/**
 * Wrap an owned VjFile handle so it can travel through the VM as a first-class
 * runtime value.
 */
VjFileObject* vj_file_wrap_handle(VjFile* file);

/** Wrap an owned VjDir so it can travel through the VM as a first-class value. */
VjDirObject* vj_dir_wrap_handle(VjDir* dir);

/** Wrap an owned future as an opaque VM task handle. */
VjTaskObject* vj_task_wrap_future(VjFuture* future);

/** Wrap an owned future as an opaque cooperative cancellation token. */
VjCancellationTokenObject* vj_cancellation_token_wrap_future(VjFuture* future);

/** Arm an owner-loop cancellation timer for a VM cancellation token. */
bool vj_cancellation_token_schedule_timer(VjCancellationTokenObject* token,
                                           int64_t delay_ms);

/** Cancel and release a VM cancellation token's owner-loop timer state. */
void vj_cancellation_token_dispose_timer(VjCancellationTokenObject* token);

/** Wrap a language Promise registry handle as a first-class VM value. */
VjJsPromiseObject* vj_js_promise_wrap_handle(int64_t handle);

/** Register a heap object with the VM GC object list (VM builds only). */
void vj_gc_register_allocated_object(VjObj* obj, size_t size);

/**
 * Check whether a heap pointer is currently registered with the VM object
 * owner and has the expected runtime type. This is a lookup-only safety
 * boundary for isolated ABI consumers; it does not retain the object.
 */
bool vj_gc_is_registered_object(const VjObj* obj, VjObjType expected_type);

/** Allocate an opaque VM process handle for a live child pid. */
VjProcessObject* vj_process_wrap_pid(int64_t pid);

/** Allocate an opaque VM socket handle for a live OS descriptor. */
VjSocketObject* vj_socket_wrap(VjSocketKind kind, int fd, const char* host, int port);

/** Allocate a bytes buffer with a copy of data. NULL data + length 0 = empty. */
VjBytes* vj_bytes_new(const uint8_t* data, size_t length);

/**
 * Allocate a new function object.
 */
VjFunction* vj_function_new(void);

/**
 * Allocate a new variadic function object.
 * @param min_arity Minimum number of required arguments
 */
VjFunction* vj_function_new_variadic(uint8_t min_arity);

/**
 * Set function as variadic.
 * @param fn The function to make variadic
 * @param min_arity Minimum required arguments
 */
void vj_function_set_variadic(VjFunction* fn, uint8_t min_arity);

/** Attach or clear a strict native-tier entry. The entry is not owned. */
void vj_function_set_native_entry(VjFunction* fn, VjNativeTierEntry entry);

/**
 * Apply bytecode-level function signature flags to a runtime function object.
 */
void vj_function_apply_bytecode_signature(VjFunction* fn, const BCFuncDef* def);

/**
 * Allocate a new closure.
 */
VjClosure* vj_closure_new(VjFunction* function);

/**
 * Allocate a new upvalue.
 */
VjUpvalue* vj_upvalue_new(VjValue* slot);

/**
 * Allocate a new native function.
 */
VjNative* vj_native_new(const char* name, int arity, VjNativeFn* function);

// ============================================================================
// Iterator Protocol
// ============================================================================

/**
 * Create a new iterator for a collection (array, etc.)
 */
VjIterator* vj_iterator_new(VjValue collection);

/**
 * Advance the iterator and get the next value.
 * Returns true if there's a value, false if exhausted.
 * The value is stored in *out_value if successful.
 */
bool vj_iterator_next(VjIterator* iter, VjValue* out_value);

/**
 * Unpack an element from a collection value for destructuring.
 * For arrays/tuples, this extracts the element at the given index.
 */
VjValue vj_iterator_unpack(VjValue value, size_t index);

/**
 * Close/cleanup an iterator (optional, for resource cleanup).
 */
void vj_iterator_close(VjIterator* iter);

// ============================================================================
// Memory Management
// ============================================================================

/** Read-only traversal of the current VM's objects or the null-owner heap. */
const VjObj* vj_get_all_objects(void);

/**
 * Get the total bytes allocated by the value system.
 */
size_t vj_get_bytes_allocated(void);

/** Bind value allocations on the current thread to an execution meter. */
void vj_value_allocation_meter_init(VjValueAllocationMeter* meter);
void* vj_value_allocation_meter_enter(VjValueAllocationMeter* meter);
void vj_value_allocation_meter_leave(void* previous_meter);

/**
 * Free a single object.
 */
void vj_free_object(VjObj* obj);

/**
 * Free all allocated objects.
 */
void vj_free_all_objects(void);

// ============================================================================
// Compatibility Macros (for simpler API)
// ============================================================================

// Alternative naming convention for value creation
#define vj_null_value()           vj_value_null()
#define vj_bool_value(b)          vj_value_bool(b)
#define vj_int_value(i)           vj_value_int(i)
#define vj_number_value(d)        vj_value_double(d)

// String convenience: create string value from C string literal
VJ_API VjValue vj_string_value(const char* str);

// Get C string from value (returns VjString.chars)
static inline const char* vj_as_cstring(VjValue v) {
    VjString* str = vj_as_string(v);
    return str ? str->chars : NULL;
}

#endif /* VJ_VALUE_H */
