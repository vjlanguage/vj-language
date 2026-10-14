#pragma once
/**
 * @file destruction_order.hpp
 * @brief Explicit runtime teardown ordering for B3 memory safety.
 *
 * These phases mirror the owning implementation paths in:
 *  - `src/runtime/runtime.cpp` (`vj_runtime_shutdown`)
 *  - `src/runtime/async.cpp` (`vj_executor_shutdown` / `vj_executor_destroy`)
 *  - `src/runtime/gc.cpp` (`gc_destroy`)
 *  - `src/runtime/vj_native_runtime.cpp` (`vj_native_runtime_cleanup`)
 *
 * @namespace vj::runtime::destruction
 * @see ownership.hpp
 */

namespace vj::runtime::destruction {

enum class RuntimePhase : unsigned char {
    VmDestroy = 0,
    GcDestroy,
    RuntimeShellFree,
};

enum class AsyncExecutorPhase : unsigned char {
    ShutdownRequested = 0,
    CancelQueuedTasks,
    WaitWorkersIdle,
    DestroyQueues,
    FreeExecutorStorage,
};

enum class GcPhase : unsigned char {
    FinalizeLiveObjects = 0,
    FreeObjectList,
    FreeRootList,
    FreeGrayStack,
    FreeCollector,
};

enum class NativeBackendPhase : unsigned char {
    TaskRecords = 0,
    SocketHandles,
    FilesystemHandles,
    ProcessHandles,
    DatabaseHandles,
    AsyncValueRootBarriers,
    InterfaceTable,
    IteratorTable,
    BoxedObjects,
};

struct RuntimeTeardown {
    static constexpr RuntimePhase vm_destroy = RuntimePhase::VmDestroy;
    static constexpr RuntimePhase gc_destroy = RuntimePhase::GcDestroy;
    static constexpr RuntimePhase shell_free = RuntimePhase::RuntimeShellFree;
};

struct AsyncExecutorTeardown {
    static constexpr AsyncExecutorPhase shutdown = AsyncExecutorPhase::ShutdownRequested;
    static constexpr AsyncExecutorPhase cancel_queued = AsyncExecutorPhase::CancelQueuedTasks;
    static constexpr AsyncExecutorPhase wait_workers = AsyncExecutorPhase::WaitWorkersIdle;
    static constexpr AsyncExecutorPhase destroy_queues = AsyncExecutorPhase::DestroyQueues;
    static constexpr AsyncExecutorPhase free_storage = AsyncExecutorPhase::FreeExecutorStorage;
};

struct GcTeardown {
    static constexpr GcPhase finalize_objects = GcPhase::FinalizeLiveObjects;
    static constexpr GcPhase free_objects = GcPhase::FreeObjectList;
    static constexpr GcPhase free_roots = GcPhase::FreeRootList;
    static constexpr GcPhase free_gray_stack = GcPhase::FreeGrayStack;
    static constexpr GcPhase free_collector = GcPhase::FreeCollector;
};

struct NativeBackendTeardown {
    static constexpr NativeBackendPhase tasks = NativeBackendPhase::TaskRecords;
    static constexpr NativeBackendPhase socket_handles = NativeBackendPhase::SocketHandles;
    static constexpr NativeBackendPhase fs_handles = NativeBackendPhase::FilesystemHandles;
    static constexpr NativeBackendPhase process_handles = NativeBackendPhase::ProcessHandles;
    static constexpr NativeBackendPhase database_handles = NativeBackendPhase::DatabaseHandles;
    static constexpr NativeBackendPhase async_roots = NativeBackendPhase::AsyncValueRootBarriers;
    static constexpr NativeBackendPhase interfaces = NativeBackendPhase::InterfaceTable;
    static constexpr NativeBackendPhase iterators = NativeBackendPhase::IteratorTable;
    static constexpr NativeBackendPhase boxed_objects = NativeBackendPhase::BoxedObjects;
};

static_assert(static_cast<unsigned>(RuntimeTeardown::vm_destroy) <
              static_cast<unsigned>(RuntimeTeardown::gc_destroy));
static_assert(static_cast<unsigned>(RuntimeTeardown::gc_destroy) <
              static_cast<unsigned>(RuntimeTeardown::shell_free));

static_assert(static_cast<unsigned>(AsyncExecutorTeardown::shutdown) <
              static_cast<unsigned>(AsyncExecutorTeardown::cancel_queued));
static_assert(static_cast<unsigned>(AsyncExecutorTeardown::cancel_queued) <
              static_cast<unsigned>(AsyncExecutorTeardown::wait_workers));
static_assert(static_cast<unsigned>(AsyncExecutorTeardown::wait_workers) <
              static_cast<unsigned>(AsyncExecutorTeardown::destroy_queues));
static_assert(static_cast<unsigned>(AsyncExecutorTeardown::destroy_queues) <
              static_cast<unsigned>(AsyncExecutorTeardown::free_storage));

static_assert(static_cast<unsigned>(GcTeardown::finalize_objects) <
              static_cast<unsigned>(GcTeardown::free_objects));
static_assert(static_cast<unsigned>(GcTeardown::free_objects) <
              static_cast<unsigned>(GcTeardown::free_roots));
static_assert(static_cast<unsigned>(GcTeardown::free_roots) <
              static_cast<unsigned>(GcTeardown::free_gray_stack));
static_assert(static_cast<unsigned>(GcTeardown::free_gray_stack) <
              static_cast<unsigned>(GcTeardown::free_collector));

static_assert(static_cast<unsigned>(NativeBackendTeardown::tasks) <
              static_cast<unsigned>(NativeBackendTeardown::socket_handles));
static_assert(static_cast<unsigned>(NativeBackendTeardown::socket_handles) <
              static_cast<unsigned>(NativeBackendTeardown::fs_handles));
static_assert(static_cast<unsigned>(NativeBackendTeardown::fs_handles) <
              static_cast<unsigned>(NativeBackendTeardown::process_handles));
static_assert(static_cast<unsigned>(NativeBackendTeardown::process_handles) <
              static_cast<unsigned>(NativeBackendTeardown::database_handles));
static_assert(static_cast<unsigned>(NativeBackendTeardown::database_handles) <
              static_cast<unsigned>(NativeBackendTeardown::async_roots));
static_assert(static_cast<unsigned>(NativeBackendTeardown::async_roots) <
              static_cast<unsigned>(NativeBackendTeardown::interfaces));
static_assert(static_cast<unsigned>(NativeBackendTeardown::interfaces) <
              static_cast<unsigned>(NativeBackendTeardown::iterators));
static_assert(static_cast<unsigned>(NativeBackendTeardown::iterators) <
              static_cast<unsigned>(NativeBackendTeardown::boxed_objects));

}  // namespace vj::runtime::destruction
