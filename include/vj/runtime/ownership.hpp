#pragma once
/**
 * @file ownership.hpp
 * @brief Runtime handle move/copy policy for the B3 C++20 migration.
 *
 * Documents how project-owned C++ code must treat VM, GC, async, event-loop,
 * and resource handles. Public C entry points in `include/vj/{gc,async,
 * event_loop,runtime}.h` remain the compatibility surface until B3-ABI-01.
 *
 * @namespace vj::runtime::ownership
 * @see vj::RuntimeGuard
 * @see vj::GcGuard
 * @see vj::FutureGuard
 * @see vj::ExecutorGuard
 * @see destruction_order.hpp
 */

struct GC;
struct GCObject;
struct VjFuture;
struct VjPromise;
struct VjAsyncExecutor;
struct VjAsyncTask;
struct VjRuntime;
struct VjVM;

namespace vj::runtime::ownership {

/** Whether a handle type may be duplicated by copy or move in C++ wrappers. */
enum class HandleTransfer : unsigned char {
    /** Copy and move are both forbidden (thread-local or unique owner). */
    NonTransferable,
    /** Move transfers sole ownership; copy is forbidden. */
    MoveOnly,
    /** Reference counting (`retain` / `release`) governs lifetime. */
    SharedRetain,
    /** Borrowed view; owner must outlive all uses. */
    BorrowedView,
};

/** Canonical lifecycle state for an externally-owned handle. */
enum class HandleState : unsigned char {
    /** One owner currently has the release obligation. */
    Owned,
    /** A non-owning view may use the resource while its owner remains live. */
    Borrowed,
    /** Ownership moved away; the source handle is no longer usable. */
    Moved,
    /** The handle identity remains observable, but its backing resource is gone. */
    Closed,
    /** No live resource was acquired, or the handle is not valid in its owner domain. */
    Invalid,
};

struct VmHandleOwnership {
    static constexpr HandleTransfer standalone_vm = HandleTransfer::MoveOnly;
};

struct RuntimeOwnership {
    static constexpr HandleTransfer runtime_handle = HandleTransfer::MoveOnly;
    /** VM and GC returned from a runtime are owned by the runtime shell. */
    static constexpr HandleTransfer vm_component = HandleTransfer::BorrowedView;
    static constexpr HandleTransfer gc_component = HandleTransfer::BorrowedView;
};

struct GcOwnership {
    static constexpr HandleTransfer collector_handle = HandleTransfer::MoveOnly;
    /** `gc_alloc` objects are GC-managed; callers hold borrowed pointers. */
    static constexpr HandleTransfer allocated_object = HandleTransfer::BorrowedView;
    /** Roots must be registered before storing `GCObject**` across safepoints. */
    static constexpr bool roots_required_for_stored_pointers = true;
};

struct AsyncOwnership {
    static constexpr HandleTransfer future_handle = HandleTransfer::SharedRetain;
    static constexpr HandleTransfer promise_handle = HandleTransfer::MoveOnly;
    static constexpr HandleTransfer executor_handle = HandleTransfer::MoveOnly;
    static constexpr HandleTransfer task_handle = HandleTransfer::MoveOnly;
    /** Payload hooks in `VjAsyncOwnership` classify opaque value bits. */
    static constexpr bool payload_hooks_classify_value_bits = true;
};

/** Ownership phases for a value submitted through the VM task bridge. */
struct VmTaskOwnership {
    /** The admitted call record owns the VM callee/argument roots until settle. */
    static constexpr HandleTransfer admitted_call = HandleTransfer::MoveOnly;
    /** The returned observation future is one caller-owned shared reference. */
    static constexpr HandleTransfer result_future = HandleTransfer::SharedRetain;
    /** Submission inputs are borrowed only for the admission call itself. */
    static constexpr bool submission_inputs_borrowed_during_call = true;
    /** Managed callee/argument values are rooted before queue admission. */
    static constexpr bool admitted_values_rooted_until_settlement = true;
};

/** Ownership phases for a compiler job crossing the worker queue boundary. */
struct CompilerWorkerOwnership {
    /** Submitted input has one worker-queue/job release obligation. */
    static constexpr HandleTransfer submitted_input = HandleTransfer::MoveOnly;
    /** A polled artifact has one caller release obligation. */
    static constexpr HandleTransfer polled_artifact = HandleTransfer::MoveOnly;
    /** Taking a payload moves its release obligation out of the artifact. */
    static constexpr bool payload_take_transfers_to_caller = true;
};

/** Ownership phases for values and descriptors crossing the FFI boundary. */
struct FfiBoundaryOwnership {
    /** A context guard owns its context and may move that obligation. */
    static constexpr HandleTransfer context = HandleTransfer::MoveOnly;
    /** Registered descriptors are released by the context after registration. */
    static constexpr HandleTransfer registered_descriptor = HandleTransfer::MoveOnly;
    /** FFI_TYPE_VJ_VALUE is a non-retaining value view for one foreign call. */
    static constexpr HandleTransfer foreign_vj_value = HandleTransfer::BorrowedView;
    /** A bound function borrows its separately-owned signature descriptor. */
    static constexpr HandleTransfer function_signature = HandleTransfer::BorrowedView;
};

/** Ownership phases for durable Workflow snapshots crossing the C ABI. */
struct WorkflowSnapshotOwnership {
    /** Snapshot creation, deserialization, and store loading return one owner. */
    static constexpr HandleTransfer snapshot = HandleTransfer::MoveOnly;
    /** Serialization writes into a caller-owned buffer and never retains it. */
    static constexpr HandleTransfer serialized_buffer = HandleTransfer::BorrowedView;
    /** Restore and store-save inspect a snapshot without consuming it. */
    static constexpr HandleTransfer restore_input = HandleTransfer::BorrowedView;
    /** The state store copies serialized bytes before the caller releases the snapshot. */
    static constexpr bool store_copies_serialized_payload = true;
};

/** Ownership phases for the owner-local HTTP frame/sink entry boundary. */
struct HttpFrameOwnership {
    /** The request frame is borrowed by a synchronous handler entry. */
    static constexpr HandleTransfer request_frame = HandleTransfer::BorrowedView;
    /** The response sink is borrowed by the same owner-local handler entry. */
    static constexpr HandleTransfer response_sink = HandleTransfer::BorrowedView;
    /** Method, URI, header, body, and commit bytes remain transport-borrowed. */
    static constexpr HandleTransfer transport_slices = HandleTransfer::BorrowedView;
    /** The frame entry must not materialize the public Request aggregate first. */
    static constexpr bool public_aggregate_materialized_before_entry = false;
    /** A commit callback owns the terminal operation; the sink never retains payload bytes. */
    static constexpr bool commit_payload_borrowed_until_callback_returns = true;
    /** Borrowed frame and sink pointers cannot be retained in global storage. */
    static constexpr bool global_storage_allowed = false;
    /** Borrowed frame and sink pointers cannot be retained in heap/aggregate storage. */
    static constexpr bool heap_storage_allowed = false;
    /** Borrowed frame and sink pointers cannot cross into detached tasks. */
    static constexpr bool detached_task_allowed = false;
    /** Borrowed frame and sink pointers cannot cross a post-request callback. */
    static constexpr bool post_request_callback_allowed = false;
    /** Crossing await requires an owned promotion; raw frame views stay synchronous. */
    static constexpr bool borrow_across_await_requires_owned_promotion = true;
};

struct EventLoopOwnership {
    static constexpr HandleTransfer loop_state = HandleTransfer::NonTransferable;
    /** `vj_next_tick_enqueue` / `vj_microtask_enqueue` borrow callback + user_data until drain. */
    static constexpr HandleTransfer queued_callback = HandleTransfer::BorrowedView;
    static constexpr bool callbacks_run_on_current_thread = true;
};

struct ResourceHandleOwnership {
    /** FFI/dlopened symbols and OS handles follow platform RAII guards. */
    static constexpr HandleTransfer os_handle = HandleTransfer::MoveOnly;
    static constexpr HandleTransfer ffi_symbol = HandleTransfer::BorrowedView;
};

}  // namespace vj::runtime::ownership
