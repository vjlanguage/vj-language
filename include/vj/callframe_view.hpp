/**
 * @file callframe_view.hpp
 * @brief C++20 type-safe view wrappers for the VJ VM call frame / call stack.
 *
 * Phase 7 of the VJ C++20 migration.
 *
 * Provides:
 * - `VjFrameFlagsEnum` — strongly-typed mirror of VjFrameFlags
 * - `CallFrameView` — read-only non-owning view over VjCallFrame*
 * - `CallStackGuard` — RAII wrapper that owns a VjCallStack (creates and
 *   destroys via the C API)
 *
 * @code
 *   vj::CallStackGuard cs{vj_callstack_create(1024)};
 *   assert(cs && cs.empty());
 *   assert(cs.depth() == 0);
 * @endcode
 */

#include "vj/value.hpp"
#include <cstdint>
// callframe.h already has proper extern "C" guards
#include "vj/callframe.hpp"

#include <cassert>
#include <cstddef>
#include <string_view>

namespace vj {

// ============================================================================
// VjFrameFlagsEnum — strongly-typed mirror of VjFrameFlags
// ============================================================================

/**
 * @brief C++20 enum class mirroring VjFrameFlags bitmask.
 */
enum class VjFrameFlagsEnum : int {
    None = VJ_FRAME_NONE,
    Native = VJ_FRAME_NATIVE,
    TailCall = VJ_FRAME_TAIL_CALL,
    Generator = VJ_FRAME_GENERATOR,
    Coroutine = VJ_FRAME_COROUTINE,
    ErrorHandler = VJ_FRAME_ERROR_HANDLER,
    NativeTailCall = VJ_FRAME_NATIVE | VJ_FRAME_TAIL_CALL,
    All = VJ_FRAME_NATIVE | VJ_FRAME_TAIL_CALL | VJ_FRAME_GENERATOR |
        VJ_FRAME_COROUTINE | VJ_FRAME_ERROR_HANDLER,
};

// Bitwise helpers for VjFrameFlagsEnum
[[nodiscard]] inline VjFrameFlagsEnum operator|(VjFrameFlagsEnum a, VjFrameFlagsEnum b) noexcept {
    return static_cast<VjFrameFlagsEnum>(static_cast<int>(a) | static_cast<int>(b));
}
[[nodiscard]] inline VjFrameFlagsEnum operator&(VjFrameFlagsEnum a, VjFrameFlagsEnum b) noexcept {
    return static_cast<VjFrameFlagsEnum>(static_cast<int>(a) & static_cast<int>(b));
}
[[nodiscard]] inline bool has_flag(VjFrameFlagsEnum flags, VjFrameFlagsEnum flag) noexcept {
    return (static_cast<int>(flags) & static_cast<int>(flag)) != 0;
}

// ============================================================================
// CallFrameView — read-only non-owning view over a VjCallFrame*
// ============================================================================

/**
 * @brief Read-only, non-owning view over a VjCallFrame pointer.
 *
 * The caller retains ownership of the frame.  This view is only valid as long
 * as the pointed-to frame is alive.
 */
class CallFrameView {
   public:
    /// Construct from a raw pointer (may be null → empty view).
    explicit constexpr CallFrameView(const VjCallFrame* f) noexcept : frame_(f) {}

    /// Returns true if the view refers to a valid (non-null) frame.
    [[nodiscard]] explicit operator bool() const noexcept {
        return frame_ != nullptr;
    }

    /// Raw pointer access.
    [[nodiscard]] const VjCallFrame* raw() const noexcept {
        return frame_;
    }

    // ---------------------------------------------------------------- fields --

    /**
     * @brief Closure executing in this frame (may be null for native frames).
     */
    [[nodiscard]] const VjClosure* closure() const noexcept {
        assert(frame_ && "CallFrameView::closure() on null frame");
        return frame_->closure;
    }

    /**
     * @brief Current instruction pointer.
     */
    [[nodiscard]] const uint8_t* ip() const noexcept {
        assert(frame_ && "CallFrameView::ip() on null frame");
        return frame_->ip;
    }

    /**
     * @brief First value slot for this frame.
     */
    [[nodiscard]] const VjValue* slots() const noexcept {
        assert(frame_ && "CallFrameView::slots() on null frame");
        return frame_->slots;
    }

    /**
     * @brief Read a local variable slot at the given index.
     *        Bounds checking is caller's responsibility.
     */
    [[nodiscard]] VjValue slot_at(size_t idx) const noexcept {
        assert(frame_ && "CallFrameView::slot_at() on null frame");
        return frame_->slots[idx];
    }

    /**
     * @brief Function name as string_view (empty if closure/function is null).
     */
    [[nodiscard]] std::string_view function_name() const noexcept {
        if (!frame_ || !frame_->closure) {
            return {};
        }
        const VjFunction* fn = frame_->closure->function;
        if (!fn || !fn->name) {
            return {};
        }
        return {fn->name->chars, fn->name->length};
    }

    /**
     * @brief Function arity (parameter count).  Returns 0 if unavailable.
     */
    [[nodiscard]] uint32_t arity() const noexcept {
        if (!frame_ || !frame_->closure || !frame_->closure->function) {
            return 0;
        }
        return frame_->closure->function->arity;
    }

   private:
    const VjCallFrame* frame_ = nullptr;
};

// ============================================================================
// CallStackGuard — RAII owner of a VjCallStack*
// ============================================================================

/**
 * @brief RAII wrapper that owns a heap-allocated VjCallStack.
 *
 * On construction: calls `vj_callstack_create(max_depth)`.
 * On destruction: calls `vj_callstack_destroy()`.
 * Move-only (not copyable).
 *
 * @code
 *   vj::CallStackGuard cs{vj_callstack_create(256)};
 *   if (!cs) return false;          // allocation failed
 *   cs.depth();                     // 0
 * @endcode
 *
 * @note This guard wraps a pre-allocated `VjCallStack*`.  If you already hold
 *       a pointer from elsewhere, wrap it with `CallStackGuard{ptr}` — the
 *       guard will take ownership and destroy it on scope exit.
 */
class CallStackGuard {
   public:
    /// Take ownership of an existing stack (may be null).
    explicit CallStackGuard(VjCallStack* cs) noexcept : cs_(cs) {}

    /// Non-copyable
    CallStackGuard(const CallStackGuard&) = delete;
    CallStackGuard& operator=(const CallStackGuard&) = delete;

    /// Move-constructible
    CallStackGuard(CallStackGuard&& other) noexcept : cs_(other.cs_) {
        other.cs_ = nullptr;
    }

    /// Move-assignable
    CallStackGuard& operator=(CallStackGuard&& other) noexcept {
        if (this != &other) {
            reset();
            cs_ = other.cs_;
            other.cs_ = nullptr;
        }
        return *this;
    }

    ~CallStackGuard() noexcept {
        reset();
    }

    /// Returns true if the guard holds a non-null stack.
    [[nodiscard]] explicit operator bool() const noexcept {
        return cs_ != nullptr;
    }

    /// Raw pointer access.
    [[nodiscard]] VjCallStack* raw() const noexcept {
        return cs_;
    }

    // --------------------------------------------------------- introspection --

    [[nodiscard]] size_t depth() const noexcept {
        return cs_ ? vj_callstack_depth(cs_) : 0;
    }

    [[nodiscard]] bool empty() const noexcept {
        return cs_ ? vj_callstack_empty(cs_) : true;
    }

    [[nodiscard]] size_t capacity() const noexcept {
        return cs_ ? cs_->capacity : 0;
    }

    [[nodiscard]] size_t max_depth() const noexcept {
        return cs_ ? cs_->max_depth : 0;
    }

    // ----------------------------------------------------------- frame access --

    /**
     * @brief Get the current top frame (view, non-owning).
     */
    [[nodiscard]] CallFrameView current() const noexcept {
        return CallFrameView{cs_ ? vj_callstack_current(cs_) : nullptr};
    }

    /**
     * @brief Get frame at depth from top (0 = current).
     */
    [[nodiscard]] CallFrameView at(size_t d) const noexcept {
        return CallFrameView{cs_ ? vj_callstack_get(cs_, d) : nullptr};
    }

    // --------------------------------------------------------------- mutators --

    /**
     * @brief Push a new call frame.
     * @return View of new frame (empty view if overflow).
     */
    [[nodiscard]] CallFrameView push(VjClosure* closure, VjValue* slots) noexcept {
        assert(cs_ && "CallStackGuard::push() on null stack");
        return CallFrameView{vj_callstack_push(cs_, closure, slots)};
    }

    /**
     * @brief Pop the current frame.
     * @return View of the popped frame (null if stack was empty).
     */
    [[nodiscard]] CallFrameView pop() noexcept {
        assert(cs_ && "CallStackGuard::pop() on null stack");
        return CallFrameView{vj_callstack_pop(cs_)};
    }

    /**
     * @brief Reset stack to empty state without reallocating.
     */
    void clear() noexcept {
        if (cs_) {
            vj_callstack_reset(cs_);
        }
    }

    /**
     * @brief Release ownership and return raw pointer.
     */
    [[nodiscard]] VjCallStack* release() noexcept {
        VjCallStack* p = cs_;
        cs_ = nullptr;
        return p;
    }

   private:
    void reset() noexcept {
        if (cs_) {
            vj_callstack_destroy(cs_);
            cs_ = nullptr;
        }
    }

    VjCallStack* cs_ = nullptr;
};

}  // namespace vj
