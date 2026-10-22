#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace vj::engine::cpp {

struct ComponentTransfer;
class ComponentOperationPlan;

// Internal machine ABI only. Storage and helper context cannot escape a lease.
enum class ComponentNativeHelperStatus : std::uint32_t { Success, Rejected, Exception, Handoff, Activation, CallActivation };
struct ComponentNativeCursor {
    std::uint32_t block = 0;
    std::uint32_t instruction = 0;
    std::uint32_t predecessor = UINT32_MAX;
    std::uint32_t entered = 0;
};
enum class ComponentNativeExit : std::uint32_t {
    Handoff, Yield, Return, Await, Uninitialized, InvalidCursor, HelperRejected, Continue
};
enum class ComponentNativeHandoffReason : std::uint32_t {
    Unknown = 0, Operation = 1, DirectCall = 2, Terminator = 3, Budget = 4,
    RecordProjection = 5
};
struct ComponentNativeControl {
    std::uint64_t remaining;
    ComponentNativeExit exit = ComponentNativeExit::InvalidCursor;
    std::uint32_t reserved = 0;
    std::uint64_t trace_suffix = 0;
    // Per-entry accounting owned by the native invocation.  This is separate
    // from `reserved`, which is overwritten by handoff reasons.
    std::uint64_t trace_completed_instructions = 0;
};
struct ComponentNativeFrame {
    using PublishReference = ComponentNativeHelperStatus (*)(void*, std::uint32_t, std::uint64_t) noexcept;
    using ParallelTransfer = ComponentNativeHelperStatus (*)(void*, const ComponentTransfer*, std::uint64_t) noexcept;
    using SynchronousOperation = ComponentNativeHelperStatus (*)(void*, const ComponentOperationPlan*) noexcept;
    using SynchronousOperationBatch = ComponentNativeHelperStatus (*)(void*, const ComponentOperationPlan*, std::uint64_t) noexcept;
    using HostOperation = ComponentNativeHelperStatus (*)(void*, const ComponentOperationPlan*) noexcept;
    using DirectCall = ComponentNativeHelperStatus (*)(void*, std::uint32_t, std::uint32_t) noexcept;
    using IndirectCall = ComponentNativeHelperStatus (*)(void*, std::uint32_t) noexcept;
    using ClosureOperation = ComponentNativeHelperStatus (*)(void*, std::uint32_t) noexcept;
    using GlobalOperation = ComponentNativeHelperStatus (*)(void*, std::uint32_t) noexcept;
    std::uint64_t* words;
    std::uint8_t* initialized;
    std::uint64_t* staging;
    std::uint8_t* destinations;
    std::uint64_t word_count;
    std::uint64_t value_count;
    void* helper_context;
    PublishReference publish_reference;
    ParallelTransfer parallel_transfer;
    SynchronousOperation synchronous_operation;
    SynchronousOperationBatch synchronous_operation_batch;
    HostOperation host_operation;
    DirectCall direct_call;
    IndirectCall indirect_call;
    ClosureOperation closure_operation;
    GlobalOperation global_operation;
    void (*trace_attempt)(void*) noexcept = nullptr;
    void (*trace_exit)(void*, ComponentNativeExit) noexcept = nullptr;
    void (*trace_completed)(void*, std::uint64_t) noexcept = nullptr;
};
static_assert(std::is_standard_layout_v<ComponentNativeCursor> && std::is_trivially_copyable_v<ComponentNativeCursor>);
static_assert(sizeof(ComponentNativeCursor) == 16);
static_assert(offsetof(ComponentNativeCursor, instruction) == 4 && offsetof(ComponentNativeCursor, entered) == 12);
static_assert(std::is_standard_layout_v<ComponentNativeFrame> && std::is_trivially_copyable_v<ComponentNativeFrame>);

} // namespace vj::engine::cpp

static_assert(std::is_standard_layout_v<vj::engine::cpp::ComponentNativeControl> && sizeof(vj::engine::cpp::ComponentNativeControl) == 32);
