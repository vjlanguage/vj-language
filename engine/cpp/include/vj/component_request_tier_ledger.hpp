#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <string_view>
#include <thread>

namespace vj::engine::cpp {

enum class DatabaseDrainOrigin : std::uint8_t { NonWake, WakeHandler, PostHandler, Count };
struct DatabaseDrainAttribution {
    std::uint64_t calls = 0;
    std::uint64_t late_publications = 0;
    std::uint64_t split_samples = 0;
    std::uint64_t publish_to_boundary_ns = 0;
    std::uint64_t boundary_to_coordinator_ns = 0;
    std::uint64_t wake_callback_samples = 0;
    std::uint64_t late_wake_publications = 0;
    std::uint64_t publish_to_wake_callback_ns = 0;
    std::uint64_t wake_callback_to_handler_ns = 0;
    std::array<std::uint64_t, 5> native_wake_blocker_types{};
};

enum class CheckedNativeCallFallbackReason : std::uint8_t {
    EligibilityRejected = 0,
    ContextUnavailable = 1,
    AdmissionResourceFailure = 2,
    TargetUnavailable = 3,
    QuantumTooSmall = 4,
    NativeMachineUnavailable = 5,
    Count = 6,
};

enum class ComponentTierPromotionEvent : std::uint8_t {
    NativePromotion = 0,
    JitFeedbackThreshold = 1,
    OptimizedFeedbackThreshold = 2,
    TraceFeedbackThreshold = 3,
    TraceBackedgeThreshold = 4,
    TraceAsyncResumeThreshold = 5,
    Count = 6,
};

inline constexpr const char* component_tier_promotion_event_name(
        ComponentTierPromotionEvent event) noexcept {
    switch (event) {
    case ComponentTierPromotionEvent::NativePromotion: return "nativePromotion";
    case ComponentTierPromotionEvent::JitFeedbackThreshold: return "jitFeedbackThreshold";
    case ComponentTierPromotionEvent::OptimizedFeedbackThreshold: return "optimizedFeedbackThreshold";
    case ComponentTierPromotionEvent::TraceFeedbackThreshold: return "traceFeedbackThreshold";
    case ComponentTierPromotionEvent::TraceBackedgeThreshold: return "traceBackedgeThreshold";
    case ComponentTierPromotionEvent::TraceAsyncResumeThreshold: return "traceAsyncResumeThreshold";
    case ComponentTierPromotionEvent::Count: break;
    }
    return "unknown";
}

struct ComponentTierRequestIdentity final {
    std::uint64_t request = 0;
    std::uint32_t owner = 0;
    std::size_t slot = 0;
    std::uint64_t generation = 0;
    bool operator==(const ComponentTierRequestIdentity&) const = default;
};

enum class ComponentAsyncJitState : std::uint8_t {
    Pending,
    Running,
    RetryableFailure,
    SettledFailure,
    Published,
    Retired,
    Superseded,
    Count,
};

enum class ComponentJitFailureCategory : std::uint8_t {
    Allocation,
    BaselineUnavailable,
    NoProfitableVersion,
    EncoderRejected,
    IdentityRejected,
    RetiredOwner,
    Unknown,
    Submission,
    Count,
};

inline constexpr ComponentJitFailureCategory component_jit_failure_category(
        std::string_view error) noexcept {
    if (error == "std::bad_alloc" || error.find("allocation") != std::string_view::npos ||
        error.find("out of memory") != std::string_view::npos)
        return ComponentJitFailureCategory::Allocation;
    if (error.find("assembler") != std::string_view::npos ||
        error.find("encoding") != std::string_view::npos)
        return ComponentJitFailureCategory::EncoderRejected;
    if (error.find("retired") != std::string_view::npos)
        return ComponentJitFailureCategory::RetiredOwner;
    if (error.find("outside") != std::string_view::npos ||
        error.find("generation") != std::string_view::npos)
        return ComponentJitFailureCategory::IdentityRejected;
    if (error.find("profitable") != std::string_view::npos)
        return ComponentJitFailureCategory::NoProfitableVersion;
    if (error.find("baseline") != std::string_view::npos)
        return ComponentJitFailureCategory::BaselineUnavailable;
    return ComponentJitFailureCategory::Unknown;
}

inline constexpr const char* component_async_jit_state_name(ComponentAsyncJitState state) noexcept {
    switch (state) {
    case ComponentAsyncJitState::Pending: return "pending";
    case ComponentAsyncJitState::Running: return "running";
    case ComponentAsyncJitState::RetryableFailure: return "retryable-failure";
    case ComponentAsyncJitState::SettledFailure: return "settled-failure";
    case ComponentAsyncJitState::Published: return "published";
    case ComponentAsyncJitState::Retired: return "retired";
    case ComponentAsyncJitState::Superseded: return "superseded";
    case ComponentAsyncJitState::Count: break;
    }
    return "unknown";
}

inline constexpr const char* component_jit_failure_category_name(
        ComponentJitFailureCategory category) noexcept {
    switch (category) {
    case ComponentJitFailureCategory::Allocation: return "allocation";
    case ComponentJitFailureCategory::BaselineUnavailable: return "baseline-unavailable";
    case ComponentJitFailureCategory::NoProfitableVersion: return "no-profitable-version";
    case ComponentJitFailureCategory::EncoderRejected: return "encoder-rejected";
    case ComponentJitFailureCategory::IdentityRejected: return "identity-rejected";
    case ComponentJitFailureCategory::RetiredOwner: return "retired-owner";
    case ComponentJitFailureCategory::Unknown: return "unknown";
    case ComponentJitFailureCategory::Submission: return "submission";
    case ComponentJitFailureCategory::Count: break;
    }
    return "unknown";
}

// Shared with an async compiler task. Identity is immutable; only the atomic
// completion counters cross threads, so the request ledger remains owner-thread
// affine while retaining an exact causal link to its HTTP request.
struct ComponentAsyncJitTicket final {
    ComponentTierRequestIdentity identity{};
    bool request_attributed = false;
    std::uint32_t function = 0;
    std::atomic<std::uint64_t> attempts{0};
    std::atomic<std::uint64_t> failures{0};
    std::array<std::atomic<std::uint64_t>,
        static_cast<std::size_t>(ComponentJitFailureCategory::Count)> failure_categories{};
    std::atomic<ComponentAsyncJitState> state{ComponentAsyncJitState::Pending};
    std::atomic<bool> overflow{false};

    static void increment(std::atomic<std::uint64_t>& value, std::atomic<bool>& overflow_flag) noexcept {
        auto current = value.load(std::memory_order_relaxed);
        while (current != std::numeric_limits<std::uint64_t>::max()) {
            if (value.compare_exchange_weak(current, current + 1,
                    std::memory_order_relaxed, std::memory_order_relaxed)) return;
        }
        overflow_flag.store(true, std::memory_order_relaxed);
    }
    void mark_running() noexcept {
        increment(attempts, overflow);
        state.store(ComponentAsyncJitState::Running, std::memory_order_release);
    }
    void mark_failure(ComponentJitFailureCategory category, bool retryable) noexcept {
        increment(failures, overflow);
        const auto index = static_cast<std::size_t>(category);
        if (index < failure_categories.size()) increment(failure_categories[index], overflow);
        state.store(retryable ? ComponentAsyncJitState::RetryableFailure :
                                ComponentAsyncJitState::SettledFailure,
                    std::memory_order_release);
    }
    void mark_published() noexcept { state.store(ComponentAsyncJitState::Published, std::memory_order_release); }
    void mark_retired() noexcept { state.store(ComponentAsyncJitState::Retired, std::memory_order_release); }
    void mark_superseded() noexcept { state.store(ComponentAsyncJitState::Superseded, std::memory_order_release); }
};

// Bounded diagnostic data only. The caller owns the admission and causal
// identity proof; this ledger never infers it from a cancellation scope.
template <std::size_t Capacity>
class ComponentRequestTierLedger final {
public:
    static constexpr std::size_t SchedulerReadyQueueCapacity = Capacity * 8;
    struct UnattributedTierEvents {
        std::array<std::uint64_t, 3> tier_entries{};
        std::array<std::uint64_t, 3> tier_instructions{};
        std::array<std::uint64_t, 3> borrowed_tier_entries{};
        std::array<std::uint64_t, 3> borrowed_tier_instructions{};
        std::array<std::uint64_t, 4> opcode_attempts{};
        std::array<std::uint64_t, 4> opcode_completions{};
        std::uint64_t trace_attempts = 0;
        std::uint64_t trace_completed_instructions = 0;
        std::uint64_t trace_exits = 0;
        std::array<std::uint64_t, 8> trace_exit_reasons{};
        std::uint64_t native_handoffs = 0;
        std::uint64_t deoptimizations = 0;
        std::uint64_t direct_fallbacks = 0;
        std::uint64_t indirect_fallbacks = 0;
        std::uint64_t checked_native_call_fallbacks = 0;
        std::array<std::uint64_t, static_cast<std::size_t>(CheckedNativeCallFallbackReason::Count)>
            checked_native_call_fallback_reasons{};
        std::array<std::uint64_t, static_cast<std::size_t>(ComponentTierPromotionEvent::Count)>
            promotion_events{};
    };

    using Identity = ComponentTierRequestIdentity;
    struct Entry {
        Identity identity;
        std::uint32_t function;
        std::array<std::uint64_t, 3> instructions{};
        std::array<std::uint64_t, 3> borrowed_instructions{};
        bool abort_captured = false;
        std::array<std::uint64_t, 3> abort_instructions{};
        std::array<std::uint64_t, 3> abort_borrowed_instructions{};
    };
    struct TransferEntry {
        Identity identity;
        bool optimized_candidate = false;
        std::array<std::uint64_t, 3> tier_entries{};
        std::array<std::uint64_t, 3> tier_instructions{};
        std::array<std::uint64_t, 3> borrowed_tier_entries{};
        std::array<std::uint64_t, 3> borrowed_tier_instructions{};
        std::array<std::uint32_t, 32> borrowed_entry_functions{};
        std::size_t borrowed_entry_function_count = 0;
        std::array<std::uint64_t, 4> opcode_attempts{};
        std::array<std::uint64_t, 4> opcode_completions{};
        std::uint64_t trace_attempts = 0;
        std::uint64_t trace_completed_instructions = 0;
        std::uint64_t trace_exits = 0;
        std::array<std::uint64_t, 8> trace_exit_reasons{};
        std::uint64_t native_handoffs = 0;
        std::uint64_t deoptimizations = 0;
        std::uint64_t direct_fallbacks = 0;
        std::uint64_t indirect_fallbacks = 0;
        std::uint64_t checked_native_call_fallbacks = 0;
        std::array<std::uint64_t, static_cast<std::size_t>(CheckedNativeCallFallbackReason::Count)>
            checked_native_call_fallback_reasons{};
        std::array<std::uint64_t, static_cast<std::size_t>(ComponentTierPromotionEvent::Count)>
            promotion_events{};
        std::uint64_t cpu_ns = 0;
        std::uint64_t calls = 0;
        std::uint64_t abort_cpu_ns = 0;
        std::uint64_t abort_calls = 0;
        std::uint64_t scheduler_advance_cpu_ns = 0;
        std::uint64_t scheduler_advances = 0;
        std::uint64_t abort_scheduler_advance_cpu_ns = 0;
        std::uint64_t abort_scheduler_advances = 0;
        std::uint64_t scheduler_ready_queue_wait_ns = 0;
        std::uint64_t scheduler_ready_queue_waits = 0;
        std::uint64_t abort_scheduler_ready_queue_wait_ns = 0;
        std::uint64_t abort_scheduler_ready_queue_waits = 0;
        std::uint64_t scheduler_await_suspended_ns = 0;
        std::uint64_t scheduler_await_suspensions = 0;
        std::uint64_t abort_scheduler_await_suspended_ns = 0;
        std::uint64_t abort_scheduler_await_suspensions = 0;
        std::uint64_t database_calls = 0;
        std::uint64_t database_queue_ns = 0;
        std::uint64_t database_acquire_ns = 0;
        std::uint64_t database_worker_ns = 0;
        std::uint64_t database_queue_publish_ns = 0;
        std::uint64_t database_publish_to_coordinator_drain_ns = 0;
        std::uint64_t database_coordinator_to_owner_drain_ns = 0;
        std::uint64_t database_publish_to_drain_ns = 0;
        std::uint64_t database_owner_accept_ns = 0;
        std::array<DatabaseDrainAttribution, static_cast<std::size_t>(DatabaseDrainOrigin::Count)>
            database_drain_attribution{};
        std::uint64_t abort_database_calls = 0;
        std::uint64_t abort_database_queue_ns = 0;
        std::uint64_t abort_database_acquire_ns = 0;
        std::uint64_t abort_database_worker_ns = 0;
        std::uint64_t abort_database_queue_publish_ns = 0;
        std::uint64_t abort_database_publish_to_coordinator_drain_ns = 0;
        std::uint64_t abort_database_coordinator_to_owner_drain_ns = 0;
        std::uint64_t abort_database_publish_to_drain_ns = 0;
        std::uint64_t abort_database_owner_accept_ns = 0;
        std::array<DatabaseDrainAttribution, static_cast<std::size_t>(DatabaseDrainOrigin::Count)>
            abort_database_drain_attribution{};
        std::uint64_t sequence = 0;
        bool retirement_pending = false;
        bool completed = false;
        bool abort_captured = false;
        bool abandoned = false;
    };
    struct SchedulerReadyQueueEntry {
        Identity request_identity{};
        std::size_t scheduler_slot = 0;
        std::uint64_t scheduler_generation = 0;
        std::uint64_t enqueued_at_ns = 0;
        std::uint64_t unlinked_at_ns = 0;
        std::size_t enqueue_depth = 0;
        std::size_t unlink_depth = 0;
        bool dequeued = false;
    };

private:
    std::thread::id thread_ = std::this_thread::get_id();
    std::array<Entry, Capacity> entries_{};
    std::size_t size_ = 0;
    std::array<TransferEntry, Capacity> transfer_entries_{};
    std::size_t transfer_size_ = 0;
    std::array<std::shared_ptr<ComponentAsyncJitTicket>, Capacity> async_jit_tickets_{};
    std::size_t async_jit_ticket_size_ = 0;
    std::uint64_t dropped_async_jit_tickets_ = 0;
    bool async_jit_ticket_incomplete_ = false;
    std::uint64_t transfer_sequence_ = 0;
    std::uint64_t dropped_transfer_entries_ = 0;
    std::uint64_t retired_requests_ = 0;
    std::uint64_t preserved_aborted_requests_ = 0;
    const Identity* current_ = nullptr;
    TransferEntry* current_transfer_ = nullptr;
    bool incomplete_ = false;
    bool transfer_incomplete_ = false;
    bool tier_event_incomplete_ = false;
    UnattributedTierEvents unattributed_tier_events_{};
    UnattributedTierEvents evicted_tier_events_{};
    bool evicted_tier_aggregate_incomplete_ = false;
    std::array<std::uint64_t, static_cast<std::size_t>(ComponentTierPromotionEvent::Count)>
            process_promotion_events_{};
    std::array<SchedulerReadyQueueEntry, SchedulerReadyQueueCapacity> scheduler_ready_queue_entries_{};
    std::size_t scheduler_ready_queue_size_ = 0;
    std::uint64_t dropped_scheduler_ready_queue_events_ = 0;
    bool scheduler_ready_queue_incomplete_ = false;

    void aggregate_evicted(const TransferEntry& entry) noexcept {
        auto add = [&](std::uint64_t& value, std::uint64_t amount) {
            if (amount > std::numeric_limits<std::uint64_t>::max() - value) {
                evicted_tier_aggregate_incomplete_ = true;
                value = std::numeric_limits<std::uint64_t>::max();
            } else value += amount;
        };
        auto rows = [&](auto& target, const auto& source) {
            for (std::size_t i = 0; i < target.size(); ++i) add(target[i], source[i]);
        };
        auto& aggregate = evicted_tier_events_;
        rows(aggregate.tier_entries, entry.tier_entries);
        rows(aggregate.tier_instructions, entry.tier_instructions);
        rows(aggregate.borrowed_tier_entries, entry.borrowed_tier_entries);
        rows(aggregate.borrowed_tier_instructions, entry.borrowed_tier_instructions);
        rows(aggregate.opcode_attempts, entry.opcode_attempts);
        rows(aggregate.opcode_completions, entry.opcode_completions);
        rows(aggregate.trace_exit_reasons, entry.trace_exit_reasons);
        rows(aggregate.checked_native_call_fallback_reasons, entry.checked_native_call_fallback_reasons);
        rows(aggregate.promotion_events, entry.promotion_events);
        add(aggregate.trace_attempts, entry.trace_attempts);
        add(aggregate.trace_completed_instructions, entry.trace_completed_instructions);
        add(aggregate.trace_exits, entry.trace_exits);
        add(aggregate.native_handoffs, entry.native_handoffs);
        add(aggregate.deoptimizations, entry.deoptimizations);
        add(aggregate.direct_fallbacks, entry.direct_fallbacks);
        add(aggregate.indirect_fallbacks, entry.indirect_fallbacks);
        add(aggregate.checked_native_call_fallbacks, entry.checked_native_call_fallbacks);
    }

    void check_thread() const noexcept {
        if (thread_ != std::this_thread::get_id()) std::terminate();
    }
    void increment(std::uint64_t& value) noexcept {
        if (value == std::numeric_limits<std::uint64_t>::max()) {
            incomplete_ = true;
            return;
        }
        ++value;
    }
    TransferEntry* find_transfer(Identity identity) noexcept {
        for (auto& entry : transfer_entries_)
            if (entry.sequence && entry.identity == identity) return &entry;
        return nullptr;
    }
    const TransferEntry* find_transfer(Identity identity) const noexcept {
        for (const auto& entry : transfer_entries_)
            if (entry.sequence && entry.identity == identity) return &entry;
        return nullptr;
    }
    bool add_unattributed(std::uint64_t UnattributedTierEvents::*field,
            std::uint64_t count = 1) noexcept {
        auto& value = unattributed_tier_events_.*field;
        if (count > std::numeric_limits<std::uint64_t>::max() - value) {
            tier_event_incomplete_ = true;
            return false;
        }
        value += count;
        return true;
    }


public:
    std::shared_ptr<ComponentAsyncJitTicket> register_async_jit_ticket(std::uint32_t function) noexcept {
        check_thread();
        if (async_jit_ticket_size_ == Capacity) {
            async_jit_ticket_incomplete_ = true;
            if (dropped_async_jit_tickets_ != std::numeric_limits<std::uint64_t>::max())
                ++dropped_async_jit_tickets_;
            return {};
        }
        if (current_ && (!current_transfer_ || current_transfer_->identity != *current_ ||
                         current_transfer_->completed || current_transfer_->abandoned)) {
            async_jit_ticket_incomplete_ = true;
            return {};
        }
        try {
            auto ticket = std::make_shared<ComponentAsyncJitTicket>();
            if (current_) {
                ticket->identity = *current_;
                ticket->request_attributed = true;
            }
            ticket->function = function;
            async_jit_tickets_[async_jit_ticket_size_++] = ticket;
            return ticket;
        } catch (...) {
            async_jit_ticket_incomplete_ = true;
            return {};
        }
    }

    std::size_t async_jit_ticket_size() const noexcept { check_thread(); return async_jit_ticket_size_; }
    std::uint64_t dropped_async_jit_tickets() const noexcept { check_thread(); return dropped_async_jit_tickets_; }
    bool async_jit_ticket_incomplete() const noexcept { check_thread(); return async_jit_ticket_incomplete_; }
    const std::shared_ptr<ComponentAsyncJitTicket>& async_jit_ticket(std::size_t index) const noexcept {
        check_thread();
        if (index >= async_jit_ticket_size_) std::terminate();
        return async_jit_tickets_[index];
    }
    class Scope final {
        ComponentRequestTierLedger& ledger_;
        Identity identity_;
        const Identity* previous_;
        TransferEntry* previous_transfer_;
    public:
        Scope(ComponentRequestTierLedger& ledger, Identity identity) noexcept
            : ledger_(ledger), identity_(identity), previous_(ledger.current_),
              previous_transfer_(ledger.current_transfer_) {
            ledger_.check_thread();
            if (!identity.request || !identity.owner || !identity.generation)
                ledger_.incomplete_ = true;
            ledger_.current_ = &identity_;
            ledger_.current_transfer_ = ledger_.find_transfer(identity_);
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        ~Scope() {
            ledger_.check_thread();
            if (ledger_.current_ != &identity_) std::terminate();
            ledger_.current_ = previous_;
            ledger_.current_transfer_ = previous_transfer_;
        }
    };
    class Suspend final {
        ComponentRequestTierLedger& ledger_;
        const Identity* previous_;
        TransferEntry* previous_transfer_;
    public:
        explicit Suspend(ComponentRequestTierLedger& ledger) noexcept
            : ledger_(ledger), previous_(ledger.current_), previous_transfer_(ledger.current_transfer_) {
            ledger_.check_thread();
            ledger_.current_ = nullptr;
            ledger_.current_transfer_ = nullptr;
        }
        Suspend(const Suspend&) = delete;
        Suspend& operator=(const Suspend&) = delete;
        ~Suspend() {
            ledger_.check_thread();
            if (ledger_.current_ != nullptr) std::terminate();
            ledger_.current_ = previous_;
            ledger_.current_transfer_ = previous_transfer_;
        }
    };

    void record(std::uint32_t function, unsigned tier, std::uint64_t count, bool borrowed = false) noexcept {
        check_thread();
        if (!count) return;
        if (!current_ || !current_->request || !current_->owner || !current_->generation || tier >= 3) {
            incomplete_ = true;
            return;
        }
        for (std::size_t i = 0; i < size_; ++i) {
            auto& entry = entries_[i];
            if (entry.identity == *current_ && entry.function == function) {
                auto& value = borrowed ? entry.borrowed_instructions[tier] : entry.instructions[tier];
                if (count > std::numeric_limits<std::uint64_t>::max() - value) {
                    incomplete_ = true;
                    return;
                }
                value += count;
                return;
            }
        }
        if (size_ == Capacity) {
            incomplete_ = true;
            return;
        }
        auto& entry = entries_[size_++];
        entry.identity = *current_;
        entry.function = function;
        (borrowed ? entry.borrowed_instructions : entry.instructions)[tier] = count;
    }

    // Registration happens at the authenticated HTTP-root binding boundary.
    // A fixed-capacity slot is retained through completion so profiling can
    // correlate transfer CPU with the coordinator's internal request ID.
    bool register_transfer_request(Identity identity, bool optimized_candidate = false) noexcept {
        check_thread();
        if (!identity.request || !identity.owner || !identity.generation || find_transfer(identity)) {
            transfer_incomplete_ = true;
            tier_event_incomplete_ = true;
            return false;
        }
        if (transfer_sequence_ == std::numeric_limits<std::uint64_t>::max()) {
            transfer_incomplete_ = true;
            tier_event_incomplete_ = true;
            return false;
        }
        TransferEntry* target = nullptr;
        for (auto& entry : transfer_entries_) {
            if (!entry.sequence) { target = &entry; break; }
            if ((entry.completed || entry.abandoned) &&
                (!target || entry.sequence < target->sequence)) target = &entry;
        }
        if (!target) {
            transfer_incomplete_ = true;
            tier_event_incomplete_ = true;
            return false;
        }
        if (target->sequence) {
            if (dropped_transfer_entries_ == std::numeric_limits<std::uint64_t>::max()) {
                transfer_incomplete_ = true;
                tier_event_incomplete_ = true;
                return false;
            }
            aggregate_evicted(*target);
            ++dropped_transfer_entries_;
        }
        *target = TransferEntry{};
        target->identity = identity;
        target->optimized_candidate = optimized_candidate;
        target->sequence = ++transfer_sequence_;
        if (transfer_size_ < Capacity) ++transfer_size_;
        return true;
    }

    void record_transfer(std::uint64_t cpu_ns) noexcept {
        check_thread();
        if (!current_) return; // Startup and non-HTTP execution have no request identity.
        auto* entry = current_transfer_;
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned) {
            transfer_incomplete_ = true;
            return;
        }
        if (entry->calls == std::numeric_limits<std::uint64_t>::max() ||
            cpu_ns > std::numeric_limits<std::uint64_t>::max() - entry->cpu_ns) {
            transfer_incomplete_ = true;
            return;
        }
        ++entry->calls;
        entry->cpu_ns += cpu_ns;
    }

    bool record_tier_event(std::uint64_t TransferEntry::*field,
            std::uint64_t UnattributedTierEvents::*unattributed_field,
            std::uint64_t count = 1, unsigned trace_exit_reason = UINT32_MAX) noexcept {
        check_thread();
        if (!count) return true;
        auto* entry = current_transfer_;
        if (!current_) {
            if (trace_exit_reason != UINT32_MAX) {
                auto& reason_count = unattributed_tier_events_.trace_exit_reasons[trace_exit_reason];
                if (reason_count == std::numeric_limits<std::uint64_t>::max()) {
                    tier_event_incomplete_ = true;
                    return false;
                }
                ++reason_count;
            }
            return add_unattributed(unattributed_field, count);
        }
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned) {
            tier_event_incomplete_ = true;
            return false;
        }
        if (count > std::numeric_limits<std::uint64_t>::max() - (entry->*field)) {
            tier_event_incomplete_ = true;
            return false;
        }
        entry->*field += count;
        return true;
    }

    bool record_tier_event(unsigned tier, bool borrowed, bool entry, std::uint64_t instructions,
                           std::uint32_t function = UINT32_MAX) noexcept {
        check_thread();
        if (tier >= 3) { tier_event_incomplete_ = true; return false; }
        auto* request = current_transfer_;
        if (!current_) {
            auto& entries = borrowed ? unattributed_tier_events_.borrowed_tier_entries
                                     : unattributed_tier_events_.tier_entries;
            auto& work = borrowed ? unattributed_tier_events_.borrowed_tier_instructions
                                  : unattributed_tier_events_.tier_instructions;
            if ((entry && entries[tier] == std::numeric_limits<std::uint64_t>::max()) ||
                instructions > std::numeric_limits<std::uint64_t>::max() - work[tier]) {
                tier_event_incomplete_ = true;
                return false;
            }
            if (entry) ++entries[tier];
            work[tier] += instructions;
            return true;
        }
        if (!request || request->identity != *current_ || request->completed || request->abandoned) {
            tier_event_incomplete_ = true;
            return false;
        }
        auto& entries = borrowed ? request->borrowed_tier_entries : request->tier_entries;
        auto& work = borrowed ? request->borrowed_tier_instructions : request->tier_instructions;
        if ((entry && entries[tier] == std::numeric_limits<std::uint64_t>::max()) ||
            instructions > std::numeric_limits<std::uint64_t>::max() - work[tier]) {
            tier_event_incomplete_ = true;
            return false;
        }
        if (entry) ++entries[tier];
        if (borrowed && entry && function != UINT32_MAX &&
            request->borrowed_entry_function_count < request->borrowed_entry_functions.size()) {
            request->borrowed_entry_functions[request->borrowed_entry_function_count++] = function;
        }
        work[tier] += instructions;
        return true;
    }

    bool record_opcode_event(unsigned tier, std::uint64_t count, bool completed) noexcept {
        check_thread();
        if (!count) return true;
        if (tier >= 4) { tier_event_incomplete_ = true; return false; }
        auto* request = current_transfer_;
        if (!current_) {
            auto& value = completed ? unattributed_tier_events_.opcode_completions[tier]
                                    : unattributed_tier_events_.opcode_attempts[tier];
            if (count > std::numeric_limits<std::uint64_t>::max() - value) {
                tier_event_incomplete_ = true;
                return false;
            }
            value += count;
            return true;
        }
        if (!request || request->identity != *current_ || request->completed || request->abandoned) {
            tier_event_incomplete_ = true;
            return false;
        }
        auto& value = completed ? request->opcode_completions[tier] : request->opcode_attempts[tier];
        if (count > std::numeric_limits<std::uint64_t>::max() - value) {
            tier_event_incomplete_ = true;
            return false;
        }
        value += count;
        return true;
    }

    bool record_trace_attempt() noexcept {
        return record_tier_event(&TransferEntry::trace_attempts,
                &UnattributedTierEvents::trace_attempts);
    }
    bool record_trace_exit(unsigned reason) noexcept {
        if (reason >= 8) { tier_event_incomplete_ = true; return false; }
        if (!current_) return record_tier_event(&TransferEntry::trace_exits,
                &UnattributedTierEvents::trace_exits, 1, reason);
        if (!record_tier_event(&TransferEntry::trace_exits,
                &UnattributedTierEvents::trace_exits)) return false;
        auto* entry = current_transfer_;
        if (entry->trace_exit_reasons[reason] == std::numeric_limits<std::uint64_t>::max()) {
            tier_event_incomplete_ = true;
            return false;
        }
        ++entry->trace_exit_reasons[reason];
        return true;
    }
    bool record_trace_completion(std::uint64_t count) noexcept {
        if (!current_) {
            if (!record_tier_event(&TransferEntry::trace_completed_instructions,
                    &UnattributedTierEvents::trace_completed_instructions, count)) return false;
            return record_opcode_event(3, count, true);
        }
        if (!record_tier_event(&TransferEntry::trace_completed_instructions,
                &UnattributedTierEvents::trace_completed_instructions, count)) return false;
        return record_opcode_event(3, count, true);
    }
    bool record_native_handoff() noexcept {
        return record_tier_event(&TransferEntry::native_handoffs,
                &UnattributedTierEvents::native_handoffs);
    }
    bool record_deoptimization() noexcept {
        return record_tier_event(&TransferEntry::deoptimizations,
                &UnattributedTierEvents::deoptimizations);
    }
    bool record_direct_fallback() noexcept {
        return record_tier_event(&TransferEntry::direct_fallbacks,
                &UnattributedTierEvents::direct_fallbacks);
    }
    bool record_indirect_fallback() noexcept {
        return record_tier_event(&TransferEntry::indirect_fallbacks,
                &UnattributedTierEvents::indirect_fallbacks);
    }
    bool record_checked_native_call_fallback(CheckedNativeCallFallbackReason reason) noexcept {
        const auto index = static_cast<std::size_t>(reason);
        if (index >= static_cast<std::size_t>(CheckedNativeCallFallbackReason::Count)) {
            transfer_incomplete_ = true;
            return false;
        }
        const bool recorded = record_tier_event(&TransferEntry::checked_native_call_fallbacks,
                &UnattributedTierEvents::checked_native_call_fallbacks);
        if (!current_) {
            auto& value = unattributed_tier_events_.checked_native_call_fallback_reasons[index];
            if (value == std::numeric_limits<std::uint64_t>::max()) {
                transfer_incomplete_ = true;
                return false;
            }
            ++value;
            return recorded;
        }
        auto* entry = current_transfer_;
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned) {
            transfer_incomplete_ = true;
            return false;
        }
        auto& value = entry->checked_native_call_fallback_reasons[index];
        if (value == std::numeric_limits<std::uint64_t>::max()) {
            transfer_incomplete_ = true;
            return false;
        }
        ++value;
        return recorded;
    }

    bool record_promotion_event(ComponentTierPromotionEvent event) noexcept {
        check_thread();
        const auto index = static_cast<std::size_t>(event);
        if (index >= static_cast<std::size_t>(ComponentTierPromotionEvent::Count)) {
            tier_event_incomplete_ = true;
            return false;
        }
        auto increment = [&](auto& events) noexcept {
            auto& value = events[index];
            if (value == std::numeric_limits<std::uint64_t>::max()) {
                tier_event_incomplete_ = true;
                return false;
            }
            ++value;
            return true;
        };
        if (!increment(process_promotion_events_)) return false;
        if (!current_) return increment(unattributed_tier_events_.promotion_events);
        auto* entry = current_transfer_;
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned) {
            tier_event_incomplete_ = true;
            return false;
        }
        return increment(entry->promotion_events);
    }

    void record_scheduler_advance_cpu(std::uint64_t cpu_ns) noexcept {
        check_thread();
        if (!current_) return;
        auto* entry = current_transfer_;
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned) {
            transfer_incomplete_ = true;
            return;
        }
        if (entry->scheduler_advances == std::numeric_limits<std::uint64_t>::max() ||
            cpu_ns > std::numeric_limits<std::uint64_t>::max() - entry->scheduler_advance_cpu_ns) {
            transfer_incomplete_ = true;
            return;
        }
        ++entry->scheduler_advances;
        entry->scheduler_advance_cpu_ns += cpu_ns;
    }

    void record_scheduler_ready_queue_wait(std::uint64_t wait_ns, std::uint64_t waits) noexcept {
        check_thread();
        if (!current_ || !waits) return;
        auto* entry = current_transfer_;
        if (!entry || entry->identity != *current_ || entry->completed || entry->abandoned ||
            waits > std::numeric_limits<std::uint64_t>::max() - entry->scheduler_ready_queue_waits ||
            wait_ns > std::numeric_limits<std::uint64_t>::max() - entry->scheduler_ready_queue_wait_ns) {
            transfer_incomplete_ = true;
            return;
        }
        entry->scheduler_ready_queue_waits += waits;
        entry->scheduler_ready_queue_wait_ns += wait_ns;
    }

    bool record_scheduler_ready_queue_interval(Identity request_identity,
            std::size_t scheduler_slot, std::uint64_t scheduler_generation,
            std::uint64_t enqueued_at_ns, std::uint64_t unlinked_at_ns,
            std::size_t enqueue_depth, std::size_t unlink_depth, bool dequeued) noexcept {
        check_thread();
        if (!request_identity.request || !request_identity.owner || !request_identity.generation ||
            !scheduler_generation || !enqueued_at_ns || unlinked_at_ns < enqueued_at_ns ||
            !enqueue_depth || !unlink_depth) {
            scheduler_ready_queue_incomplete_ = true;
            return false;
        }
        if (scheduler_ready_queue_size_ == scheduler_ready_queue_entries_.size()) {
            scheduler_ready_queue_incomplete_ = true;
            if (dropped_scheduler_ready_queue_events_ != std::numeric_limits<std::uint64_t>::max())
                ++dropped_scheduler_ready_queue_events_;
            return false;
        }
        auto& entry = scheduler_ready_queue_entries_[scheduler_ready_queue_size_++];
        entry.request_identity = request_identity;
        entry.scheduler_slot = scheduler_slot;
        entry.scheduler_generation = scheduler_generation;
        entry.enqueued_at_ns = enqueued_at_ns;
        entry.unlinked_at_ns = unlinked_at_ns;
        entry.enqueue_depth = enqueue_depth;
        entry.unlink_depth = unlink_depth;
        entry.dequeued = dequeued;
        return true;
    }

    std::size_t scheduler_ready_queue_size() const noexcept {
        check_thread();
        return scheduler_ready_queue_size_;
    }
    static constexpr std::size_t scheduler_ready_queue_capacity() noexcept {
        return SchedulerReadyQueueCapacity;
    }
    std::uint64_t dropped_scheduler_ready_queue_events() const noexcept {
        check_thread();
        return dropped_scheduler_ready_queue_events_;
    }
    bool scheduler_ready_queue_incomplete() const noexcept {
        check_thread();
        return scheduler_ready_queue_incomplete_;
    }
    const SchedulerReadyQueueEntry& scheduler_ready_queue_entry(std::size_t index) const noexcept {
        check_thread();
        if (index >= scheduler_ready_queue_size_) std::terminate();
        return scheduler_ready_queue_entries_[index];
    }

    void record_scheduler_await_suspension(Identity identity, std::uint64_t wait_ns) noexcept {
        check_thread();
        auto* entry = find_transfer(identity);
        if (!entry || entry->completed || entry->abandoned ||
            entry->scheduler_await_suspensions == std::numeric_limits<std::uint64_t>::max() ||
            wait_ns > std::numeric_limits<std::uint64_t>::max() - entry->scheduler_await_suspended_ns) {
            transfer_incomplete_ = true;
            return;
        }
        ++entry->scheduler_await_suspensions;
        entry->scheduler_await_suspended_ns += wait_ns;
    }

    // Database timings are reported by the owner thread when its async
    // completion is accepted. Correlate by the admitted transport id, never
    // by a recycled scheduler slot or by completion order.
    bool record_database_profile(std::uint64_t request, std::uint64_t queue_ns,
            std::uint64_t acquire_ns, std::uint64_t worker_ns,
            std::uint64_t queue_publish_ns, std::uint64_t publish_to_coordinator_drain_ns,
            std::uint64_t coordinator_to_owner_drain_ns, std::uint64_t publish_to_drain_ns,
            std::uint64_t owner_accept_ns, DatabaseDrainOrigin drain_origin,
            bool publication_after_handler, std::uint64_t publish_to_handler_ns,
            std::uint64_t handler_to_coordinator_ns, bool publication_after_wake_callback,
            std::uint64_t publish_to_wake_callback_ns,
             std::uint64_t wake_callback_to_handler_ns,
             int native_wake_blocker_type = -1) noexcept {
        check_thread();
        if (!request) { transfer_incomplete_ = true; return false; }
        TransferEntry* entry = nullptr;
        for (auto& candidate : transfer_entries_) {
            if (!candidate.sequence || candidate.identity.request != request) continue;
            if (entry) { transfer_incomplete_ = true; return false; }
            entry = &candidate;
        }
        if (!entry || entry->completed || entry->abandoned) {
            transfer_incomplete_ = true;
            return false;
        }
        const auto drain_index = static_cast<std::size_t>(drain_origin);
        if (drain_index >= entry->database_drain_attribution.size()) {
            transfer_incomplete_ = true;
            return false;
        }
        auto& drain_attribution = entry->database_drain_attribution[drain_index];
        const auto blocker_index = native_wake_blocker_type < 0
            ? std::size_t{0} : static_cast<std::size_t>(native_wake_blocker_type) + 1;
        const bool record_wake_blocker = drain_origin == DatabaseDrainOrigin::WakeHandler;
        if (record_wake_blocker &&
            (native_wake_blocker_type < -1 || blocker_index >= drain_attribution.native_wake_blocker_types.size())) {
            transfer_incomplete_ = true;
            return false;
        }
        if (entry->database_calls == std::numeric_limits<std::uint64_t>::max() ||
            queue_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_queue_ns ||
            acquire_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_acquire_ns ||
            worker_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_worker_ns ||
            queue_publish_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_queue_publish_ns ||
            publish_to_coordinator_drain_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_publish_to_coordinator_drain_ns ||
            coordinator_to_owner_drain_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_coordinator_to_owner_drain_ns ||
            publish_to_drain_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_publish_to_drain_ns ||
            owner_accept_ns > std::numeric_limits<std::uint64_t>::max() - entry->database_owner_accept_ns ||
            drain_attribution.calls == std::numeric_limits<std::uint64_t>::max() ||
            (publication_after_handler && drain_attribution.late_publications == std::numeric_limits<std::uint64_t>::max()) ||
            (drain_origin != DatabaseDrainOrigin::NonWake && !publication_after_handler &&
                drain_attribution.split_samples == std::numeric_limits<std::uint64_t>::max()) ||
            (drain_origin == DatabaseDrainOrigin::WakeHandler && publication_after_wake_callback &&
                drain_attribution.late_wake_publications == std::numeric_limits<std::uint64_t>::max()) ||
            (drain_origin == DatabaseDrainOrigin::WakeHandler && !publication_after_wake_callback &&
                drain_attribution.wake_callback_samples == std::numeric_limits<std::uint64_t>::max()) ||
            publish_to_handler_ns > std::numeric_limits<std::uint64_t>::max() - drain_attribution.publish_to_boundary_ns ||
            (!publication_after_handler && handler_to_coordinator_ns >
                std::numeric_limits<std::uint64_t>::max() - drain_attribution.boundary_to_coordinator_ns) ||
            (drain_origin == DatabaseDrainOrigin::WakeHandler && !publication_after_wake_callback &&
                publish_to_wake_callback_ns > std::numeric_limits<std::uint64_t>::max() - drain_attribution.publish_to_wake_callback_ns) ||
            (drain_origin == DatabaseDrainOrigin::WakeHandler && !publication_after_wake_callback &&
                wake_callback_to_handler_ns > std::numeric_limits<std::uint64_t>::max() - drain_attribution.wake_callback_to_handler_ns)) {
            transfer_incomplete_ = true;
            return false;
        }
        if (record_wake_blocker && drain_attribution.native_wake_blocker_types[blocker_index] ==
                std::numeric_limits<std::uint64_t>::max()) {
            transfer_incomplete_ = true;
            return false;
        }
        ++entry->database_calls;
        entry->database_queue_ns += queue_ns;
        entry->database_acquire_ns += acquire_ns;
        entry->database_worker_ns += worker_ns;
        entry->database_queue_publish_ns += queue_publish_ns;
        entry->database_publish_to_coordinator_drain_ns += publish_to_coordinator_drain_ns;
        entry->database_coordinator_to_owner_drain_ns += coordinator_to_owner_drain_ns;
        entry->database_publish_to_drain_ns += publish_to_drain_ns;
        entry->database_owner_accept_ns += owner_accept_ns;
        ++drain_attribution.calls;
        if (publication_after_handler) ++drain_attribution.late_publications;
        if (drain_origin != DatabaseDrainOrigin::NonWake && !publication_after_handler)
            ++drain_attribution.split_samples;
        drain_attribution.publish_to_boundary_ns += publish_to_handler_ns;
        if (!publication_after_handler)
            drain_attribution.boundary_to_coordinator_ns += handler_to_coordinator_ns;
        if (drain_origin == DatabaseDrainOrigin::WakeHandler) {
            ++drain_attribution.native_wake_blocker_types[blocker_index];
            if (publication_after_wake_callback) {
                ++drain_attribution.late_wake_publications;
            } else {
                ++drain_attribution.wake_callback_samples;
                drain_attribution.publish_to_wake_callback_ns += publish_to_wake_callback_ns;
                drain_attribution.wake_callback_to_handler_ns += wake_callback_to_handler_ns;
            }
        }
        return true;
    }

    bool incomplete() const noexcept { check_thread(); return incomplete_; }
    bool transfer_incomplete() const noexcept { check_thread(); return transfer_incomplete_; }
    bool tier_event_incomplete() const noexcept { check_thread(); return tier_event_incomplete_; }
    void mark_incomplete() noexcept { check_thread(); incomplete_ = true; }
    void mark_transfer_incomplete() noexcept { check_thread(); transfer_incomplete_ = true; }
    void capture_abort(Identity identity) noexcept {
        check_thread();
        if (!identity.request || !identity.owner || !identity.generation) {
            incomplete_ = true;
            return;
        }
        bool captured = false;
        for (std::size_t i = 0; i < size_; ++i) {
            auto& item = entries_[i];
            if (item.identity != identity) continue;
            if (item.abort_captured) { incomplete_ = true; continue; }
            item.abort_captured = true;
            item.abort_instructions = item.instructions;
            item.abort_borrowed_instructions = item.borrowed_instructions;
            captured = true;
        }
        if (auto* transfer = find_transfer(identity)) {
            if (transfer->abort_captured) {
                transfer_incomplete_ = true;
            } else {
                transfer->abort_captured = true;
                transfer->abort_cpu_ns = transfer->cpu_ns;
                transfer->abort_calls = transfer->calls;
                transfer->abort_scheduler_advance_cpu_ns = transfer->scheduler_advance_cpu_ns;
                transfer->abort_scheduler_advances = transfer->scheduler_advances;
                transfer->abort_scheduler_ready_queue_wait_ns = transfer->scheduler_ready_queue_wait_ns;
                transfer->abort_scheduler_ready_queue_waits = transfer->scheduler_ready_queue_waits;
                transfer->abort_scheduler_await_suspended_ns = transfer->scheduler_await_suspended_ns;
                transfer->abort_scheduler_await_suspensions = transfer->scheduler_await_suspensions;
                transfer->abort_database_calls = transfer->database_calls;
                transfer->abort_database_queue_ns = transfer->database_queue_ns;
                transfer->abort_database_acquire_ns = transfer->database_acquire_ns;
                transfer->abort_database_worker_ns = transfer->database_worker_ns;
                transfer->abort_database_queue_publish_ns = transfer->database_queue_publish_ns;
                transfer->abort_database_publish_to_coordinator_drain_ns = transfer->database_publish_to_coordinator_drain_ns;
                transfer->abort_database_coordinator_to_owner_drain_ns = transfer->database_coordinator_to_owner_drain_ns;
                transfer->abort_database_publish_to_drain_ns = transfer->database_publish_to_drain_ns;
                transfer->abort_database_owner_accept_ns = transfer->database_owner_accept_ns;
                transfer->abort_database_drain_attribution = transfer->database_drain_attribution;
            }
        }
        if (captured) increment(preserved_aborted_requests_);
    }
    void defer_retirement(Identity identity) noexcept {
        check_thread();
        if (auto* transfer = find_transfer(identity)) transfer->retirement_pending = true;
    }
    bool retirement_pending(Identity identity) const noexcept {
        check_thread();
        const auto* transfer = find_transfer(identity);
        return transfer && transfer->retirement_pending;
    }
    // Keep transfer summaries until a later registration needs their slots.
    void retire(Identity identity) noexcept {
        check_thread();
        if (!identity.request || !identity.owner || !identity.generation) {
            incomplete_ = true;
            return;
        }
        bool preserve = false;
        for (std::size_t i = 0; i < size_; ++i) {
            const auto& item = entries_[i];
            if (item.identity == identity && item.abort_captured) preserve = true;
        }
        if (auto* transfer = find_transfer(identity)) {
            transfer->retirement_pending = false;
            transfer->completed = true;
        }
        if (preserve) {
            increment(retired_requests_);
            return;
        }
        std::size_t write = 0;
        for (std::size_t read = 0; read < size_; ++read) {
            if (entries_[read].identity == identity) continue;
            if (write != read) entries_[write] = entries_[read];
            ++write;
        }
        size_ = write;
        increment(retired_requests_);
    }
    void abandon(Identity identity) noexcept {
        check_thread();
        if (!identity.request || !identity.owner || !identity.generation) {
            incomplete_ = true;
            return;
        }
        incomplete_ = true;
        if (auto* transfer = find_transfer(identity)) transfer->abandoned = true;
        std::size_t write = 0;
        for (std::size_t read = 0; read < size_; ++read) {
            if (entries_[read].identity == identity) continue;
            if (write != read) entries_[write] = entries_[read];
            ++write;
        }
        size_ = write;
    }
    bool active() const noexcept { check_thread(); return current_ != nullptr; }
    std::size_t size() const noexcept { check_thread(); return size_; }
    std::uint64_t retired_requests() const noexcept { check_thread(); return retired_requests_; }
    std::uint64_t preserved_aborted_requests() const noexcept { check_thread(); return preserved_aborted_requests_; }
    std::uint64_t dropped_transfer_entries() const noexcept { check_thread(); return dropped_transfer_entries_; }
    std::size_t transfer_size() const noexcept { check_thread(); return transfer_size_; }
    static constexpr std::size_t transfer_capacity() noexcept { return Capacity; }
    const UnattributedTierEvents& unattributed_tier_events() const noexcept {
        check_thread();
        return unattributed_tier_events_;
    }
    const UnattributedTierEvents& evicted_tier_events() const noexcept {
        check_thread(); return evicted_tier_events_;
    }
    bool evicted_tier_aggregate_incomplete() const noexcept {
        check_thread(); return evicted_tier_aggregate_incomplete_;
    }
    const auto& process_promotion_events() const noexcept {
        check_thread();
        return process_promotion_events_;
    }
    const TransferEntry& transfer_entry(std::size_t index) const noexcept {
        check_thread();
        if (index >= Capacity) std::terminate();
        return transfer_entries_[index];
    }
    const Entry& entry(std::size_t index) const noexcept {
        check_thread();
        if (index >= size_) std::terminate();
        return entries_[index];
    }
};

} // namespace vj::engine::cpp
