#pragma once

#include <atomic>
#include <stop_token>
#include <utility>

namespace vj::engine::cpp {

// A non-owning cancellation view keeps candidate work's cancellation state
// inside its existing task owner. Other callers may still supply a standard
// stop token.
class ComponentCandidateCancellation final {
    using StopPredicate = bool (*)(const void*) noexcept;
    std::stop_token token_;
    const std::atomic<bool>* requested_ = nullptr;
    const void* predicate_context_ = nullptr;
    StopPredicate predicate_ = nullptr;

public:
    ComponentCandidateCancellation() noexcept = default;
    ComponentCandidateCancellation(std::stop_token token) noexcept : token_(std::move(token)) {}
    explicit ComponentCandidateCancellation(const std::atomic<bool>* requested) noexcept
        : requested_(requested) {}
    ComponentCandidateCancellation(const std::atomic<bool>* requested,
        const void* predicate_context, StopPredicate predicate) noexcept
        : requested_(requested), predicate_context_(predicate_context), predicate_(predicate) {}

    [[nodiscard]] bool stop_requested() const noexcept {
        return (requested_ && requested_->load(std::memory_order_acquire)) ||
            (predicate_ && predicate_(predicate_context_)) || token_.stop_requested();
    }
};

} // namespace vj::engine::cpp
