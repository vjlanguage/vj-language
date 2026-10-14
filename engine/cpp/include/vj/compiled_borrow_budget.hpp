#pragma once

#include <cstddef>

namespace vj::engine::cpp {

// The emitter and runtime agree on the saved argument/register area and the
// variable parallel-phi scratch area, including the native caller frame record.
inline constexpr std::size_t continuation_argument_bytes = 72;
inline constexpr unsigned continuation_bound_count = 5;
inline constexpr std::size_t continuation_phi_offset =
    continuation_argument_bytes + continuation_bound_count * 8;
constexpr std::size_t continuation_stack_allocation(std::size_t phis) noexcept {
    return (continuation_phi_offset + phis * 8 + 15) & ~std::size_t{15};
}
constexpr std::size_t continuation_native_frame_bytes(std::size_t phis) noexcept {
    return continuation_stack_allocation(phis) + 16;
}

class CompiledBorrowBudget final {
    std::size_t depth_ = 0;
    std::size_t bytes_ = 0;
public:
    CompiledBorrowBudget() = default;
    CompiledBorrowBudget(const CompiledBorrowBudget&) = delete;
    CompiledBorrowBudget& operator=(const CompiledBorrowBudget&) = delete;
    static constexpr std::size_t maximum_depth = 8;
    static constexpr std::size_t maximum_bytes = 128 * 1024;
    static constexpr std::size_t maximum_frame_bytes = 64 * 1024;
    static constexpr std::size_t unwind_reserve = 64 * 1024;
    static constexpr std::size_t runtime_allowance = 16 * 1024;
    [[nodiscard]] std::size_t depth() const noexcept { return depth_; }
    [[nodiscard]] std::size_t bytes() const noexcept { return bytes_; }
private:
    friend class CompiledBorrowGuard;
    [[nodiscard]] bool enter(std::size_t frame_bytes, std::size_t stack_remaining) noexcept {
        if (depth_ >= maximum_depth || frame_bytes == 0 || frame_bytes > maximum_frame_bytes ||
            frame_bytes > maximum_bytes - bytes_ ||
            stack_remaining < frame_bytes + unwind_reserve + runtime_allowance)
            return false;
        ++depth_;
        bytes_ += frame_bytes;
        return true;
    }
    void leave(std::size_t frame_bytes) noexcept {
        --depth_;
        bytes_ -= frame_bytes;
    }
};

class CompiledBorrowGuard final {
    CompiledBorrowBudget& owner_;
    const std::size_t bytes_;
    const bool entered_;
public:
    CompiledBorrowGuard(CompiledBorrowBudget& owner, std::size_t bytes,
        std::size_t remaining) noexcept
        : owner_(owner), bytes_(bytes), entered_(owner.enter(bytes, remaining)) {}
    ~CompiledBorrowGuard() { if (entered_) owner_.leave(bytes_); }
    CompiledBorrowGuard(const CompiledBorrowGuard&) = delete;
    CompiledBorrowGuard& operator=(const CompiledBorrowGuard&) = delete;
    [[nodiscard]] bool entered() const noexcept { return entered_; }
};

} // namespace vj::engine::cpp
