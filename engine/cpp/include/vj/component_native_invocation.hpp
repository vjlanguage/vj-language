#pragma once

#include <cstddef>
#include <cstdint>
#include <atomic>
#include <type_traits>

namespace vj::engine::cpp {

struct ComponentTransfer;
class ComponentOperationPlan;

// Internal machine ABI only. Storage and helper context cannot escape a lease.
enum class ComponentNativeHelperStatus : std::uint32_t { Success, Rejected, Exception, Handoff, Activation, CallActivation };
enum class ComponentNativeEntryTier : std::uint32_t { Baseline, Optimized, Trace };
struct ComponentNativeCursor {
    std::uint32_t block = 0;
    std::uint32_t instruction = 0;
    std::uint32_t predecessor = UINT32_MAX;
    std::uint32_t entered = 0;
};
// Scheduler-owned cursor state, not part of the machine ABI. An ordinary
// instruction handoff waits for checked progress; deoptimization does not
// authorize this activation to reenter its failed native version.
class ComponentNativeFallback final {
    enum class Kind : std::uint8_t { None, Instruction, Deoptimized };
    Kind kind_ = Kind::None;
    ComponentNativeCursor checkpoint_{};
public:
    bool blocked() const noexcept { return kind_ != Kind::None; }
    bool awaiting_checked_progress() const noexcept { return kind_ == Kind::Instruction; }
    void handoff(ComponentNativeCursor position) noexcept {
        if (kind_ == Kind::Deoptimized) return;
        kind_ = Kind::Instruction; checkpoint_ = position;
    }
    void deoptimize() noexcept { kind_ = Kind::Deoptimized; }
    bool resume_after_checked_progress(ComponentNativeCursor position) noexcept {
        if (kind_ != Kind::Instruction ||
            (position.block == checkpoint_.block && position.instruction == checkpoint_.instruction &&
             position.predecessor == checkpoint_.predecessor && position.entered == checkpoint_.entered)) return false;
        kind_ = Kind::None; return true;
    }
};
enum class ComponentNativeExit : std::uint32_t {
    Handoff, Yield, Return, Await, Uninitialized, InvalidCursor, HelperRejected, Continue
};
enum class ComponentNativeHandoffReason : std::uint32_t {
    Unknown = 0, Operation = 1, DirectCall = 2, Terminator = 3, Budget = 4,
    RecordProjection = 5, OperationHelperMissing = 6, HostHelperMissing = 7,
    UnsupportedInstruction = 8, Capacity = 9, HostDeferred = 10,
    IndirectCall = 11, ClosureDeferred = 12, GlobalDeferred = 13, PlanMismatch = 14,
    TraceBudget = 15, BaselineUnavailable = 16
};
struct ComponentNativeControl {
    std::uint64_t remaining;
    ComponentNativeExit exit = ComponentNativeExit::InvalidCursor;
    std::uint32_t reserved = 0;
    std::uint64_t trace_suffix = 0;
    // Per-entry accounting owned by the native invocation.  This is separate
    // from `reserved`, which is overwritten by handoff reasons.
    std::uint64_t trace_completed_instructions = 0;
    // Region-local attribution excludes optimized continuation instructions
    // emitted in the same trace-selected function version.
    std::uint64_t trace_opcode_attempts = 0;
    std::uint64_t trace_region_completed_instructions = 0;
    // Optional opcode-attempt accounting. Native budget control steps such as
    // CFG terminators are not opcodes and do not increment this counter.
    std::uint64_t native_opcode_attempts = 0;
    bool count_native_opcode_attempts = false;
    std::uint32_t native_yield_poll_count = 0;
    const std::atomic<bool>* yield_requested = nullptr;
    bool should_yield_on_backedge() noexcept {
        // Poll infrequently on the native hot path while bounding the
        // scheduler handoff delay to 64 verified CFG backedges.
        if (!yield_requested) return false;
        constexpr std::uint32_t poll_interval = 64;
        if (++native_yield_poll_count % poll_interval != 0) return false;
        return yield_requested->load(std::memory_order_acquire);
    }
    // Committed non-trace opcodes and completed trace suffixes share this
    // per-entry total; trace callbacks separately attribute the trace tier.
    std::uint64_t native_opcode_completion_count() const noexcept { return trace_completed_instructions; }
    std::uint64_t non_trace_opcode_attempt_count() const noexcept {
        return native_opcode_attempts - trace_opcode_attempts;
    }
    std::uint64_t non_trace_opcode_completion_count() const noexcept {
        return trace_completed_instructions - trace_region_completed_instructions;
    }
};
static_assert(std::atomic<bool>::is_always_lock_free && sizeof(std::atomic<bool>) == sizeof(bool));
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
    using ObserveBackedge = bool (*)(void*, std::uint32_t, std::uint32_t) noexcept;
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
    // Native branches report compiler-proved CFG backedges. The checked owner
    // validates each edge, records advisory trace feedback, and may request a
    // yield when a host wake is pending.
    ObserveBackedge observe_backedge = nullptr;
    void (*trace_attempt)(void*) noexcept = nullptr;
    void (*trace_exit)(void*, ComponentNativeExit) noexcept = nullptr;
    void (*trace_completed)(void*, std::uint64_t) noexcept = nullptr;
    // Optional aliases for authenticated synchronous parameters. Indexed by
    // checked value id; a null entry uses the owned frame words. A callee may
    // clear its entry on first write to detach that slot from the caller.
    const std::uint64_t** borrowed_values = nullptr;
};
static_assert(std::is_standard_layout_v<ComponentNativeCursor> && std::is_trivially_copyable_v<ComponentNativeCursor>);
static_assert(sizeof(ComponentNativeCursor) == 16);
static_assert(offsetof(ComponentNativeCursor, instruction) == 4 && offsetof(ComponentNativeCursor, entered) == 12);
static_assert(std::is_standard_layout_v<ComponentNativeFrame> && std::is_trivially_copyable_v<ComponentNativeFrame>);

} // namespace vj::engine::cpp

static_assert(std::is_standard_layout_v<vj::engine::cpp::ComponentNativeControl> && sizeof(vj::engine::cpp::ComponentNativeControl) == 72);
