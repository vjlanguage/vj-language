#pragma once
/**
 * @file vm_result.hpp
 * @brief C++20 type-safe wrapper for VJ VM result codes.
 *
 * Phase 7 of the VJ C++20 migration.
 *
 * Provides:
 * - `VmResultEnum` — strongly-typed mirror of VjResult
 * - `VmResultView` — thin value wrapper with category predicates
 *
 * @code
 *   vj::VmResultView r{VJ_RESULT_OK};
 *   assert(r.is_ok());
 *
 *   vj::VmResultView e{VJ_RESULT_TYPE_ERROR};
 *   assert(e.is_runtime_error());
 *   assert(e.is_error());
 * @endcode
 */

// vm.h already has proper extern "C" guards
#include "vj/vm.hpp"

#include <string_view>

namespace vj {

// ============================================================================
// VmResultEnum — strongly-typed mirror of VjResult
// ============================================================================

/**
 * @brief C++20 enum class mirroring VjResult.
 */
enum class VmResultEnum : int {
    Ok = VJ_RESULT_OK,
    CompileError = VJ_RESULT_COMPILE_ERROR,
    RuntimeError = VJ_RESULT_RUNTIME_ERROR,
    StackOverflow = VJ_RESULT_STACK_OVERFLOW,
    StackUnderflow = VJ_RESULT_STACK_UNDERFLOW,
    OutOfMemory = VJ_RESULT_OUT_OF_MEMORY,
    InvalidOpcode = VJ_RESULT_INVALID_OPCODE,
    TypeError = VJ_RESULT_TYPE_ERROR,
    UndefinedVar = VJ_RESULT_UNDEFINED_VAR,
    ArityError = VJ_RESULT_ARITY_ERROR,
    DivideByZero = VJ_RESULT_DIVIDE_BY_ZERO,
    IndexError = VJ_RESULT_INDEX_ERROR,
    TaskTimeout = VJ_RESULT_TASK_TIMEOUT,
    Halted = VJ_RESULT_HALTED,
    Exception = VJ_RESULT_EXCEPTION,
    UncaughtException = VJ_RESULT_UNCAUGHT_EXCEPTION,
    FrameReturn = VJ_RESULT_FRAME_RETURN,
    AwaitSuspended = VJ_RESULT_AWAIT_SUSPENDED,
    InvalidArgument = VJ_RESULT_INVALID_ARGUMENT,
    WrongThread = VJ_RESULT_WRONG_THREAD,
};

// ============================================================================
// VmResultView — value wrapper with category predicates
// ============================================================================

/**
 * @brief Thin wrapper around a VjResult code.
 *
 * Exposes the result as a strongly-typed enum and provides boolean predicates
 * grouped by semantic category:
 * - Successful termination : is_ok(), is_halted()
 * - Compile-time errors    : is_compile_error()
 * - Runtime errors         : is_runtime_error() (covers all runtime codes)
 * - Any error              : is_error()
 */
class VmResultView {
   public:
    /// Construct from raw VjResult.
    explicit constexpr VmResultView(VjResult r) noexcept
        : r_(static_cast<VmResultEnum>(static_cast<int>(r))) {}

    /// Construct from typed enum.
    explicit constexpr VmResultView(VmResultEnum r) noexcept : r_(r) {}

    /// Raw C enum accessor.
    [[nodiscard]] VjResult raw() const noexcept {
        return static_cast<VjResult>(static_cast<int>(r_));
    }

    /// Typed enum accessor.
    [[nodiscard]] VmResultEnum code() const noexcept {
        return r_;
    }

    // ----------------------------------------- successful-termination group --

    /// True when execution completed normally.
    [[nodiscard]] bool is_ok() const noexcept {
        return r_ == VmResultEnum::Ok;
    }

    /// True when the VM reached a HALT instruction (normal exit for scripts).
    [[nodiscard]] bool is_halted() const noexcept {
        return r_ == VmResultEnum::Halted;
    }

    /// True when no further work is needed (ok or halted).
    [[nodiscard]] bool is_success() const noexcept {
        return is_ok() || is_halted();
    }

    /// True for non-error interpreter control-flow statuses.
    [[nodiscard]] bool is_control_flow() const noexcept {
        return r_ == VmResultEnum::FrameReturn || r_ == VmResultEnum::AwaitSuspended;
    }

    // -------------------------------------------------- compile-error group --

    [[nodiscard]] bool is_compile_error() const noexcept {
        return r_ == VmResultEnum::CompileError;
    }

    // --------------------------------------------------- runtime-error group --

    /**
     * @brief True for any runtime-side error code.
     *
     * Covers: RuntimeError, StackOverflow, StackUnderflow, OutOfMemory,
     * InvalidOpcode, TypeError, UndefinedVar, ArityError, DivideByZero,
     * IndexError, Exception, UncaughtException, InvalidArgument, WrongThread.
     */
    [[nodiscard]] bool is_runtime_error() const noexcept {
        switch (r_) {
            case VmResultEnum::RuntimeError:
            case VmResultEnum::StackOverflow:
            case VmResultEnum::StackUnderflow:
            case VmResultEnum::OutOfMemory:
            case VmResultEnum::InvalidOpcode:
            case VmResultEnum::TypeError:
            case VmResultEnum::UndefinedVar:
            case VmResultEnum::ArityError:
            case VmResultEnum::DivideByZero:
            case VmResultEnum::IndexError:
            case VmResultEnum::TaskTimeout:
            case VmResultEnum::Exception:
            case VmResultEnum::UncaughtException:
            case VmResultEnum::InvalidArgument:
            case VmResultEnum::WrongThread:
                return true;
            default:
                return false;
        }
    }

    /// True for any error (compile or runtime).
    [[nodiscard]] bool is_error() const noexcept {
        return !is_success() && !is_control_flow();
    }

    // --------------------------------------------------- specific predicates --

    [[nodiscard]] bool is_stack_overflow() const noexcept {
        return r_ == VmResultEnum::StackOverflow;
    }
    [[nodiscard]] bool is_stack_underflow() const noexcept {
        return r_ == VmResultEnum::StackUnderflow;
    }
    [[nodiscard]] bool is_out_of_memory() const noexcept {
        return r_ == VmResultEnum::OutOfMemory;
    }
    [[nodiscard]] bool is_type_error() const noexcept {
        return r_ == VmResultEnum::TypeError;
    }
    [[nodiscard]] bool is_undefined_var() const noexcept {
        return r_ == VmResultEnum::UndefinedVar;
    }
    [[nodiscard]] bool is_arity_error() const noexcept {
        return r_ == VmResultEnum::ArityError;
    }
    [[nodiscard]] bool is_divide_by_zero() const noexcept {
        return r_ == VmResultEnum::DivideByZero;
    }
    [[nodiscard]] bool is_index_error() const noexcept {
        return r_ == VmResultEnum::IndexError;
    }
    [[nodiscard]] bool is_task_timeout() const noexcept {
        return r_ == VmResultEnum::TaskTimeout;
    }
    [[nodiscard]] bool is_exception() const noexcept {
        return r_ == VmResultEnum::Exception;
    }
    [[nodiscard]] bool is_uncaught_exception() const noexcept {
        return r_ == VmResultEnum::UncaughtException;
    }
    [[nodiscard]] bool is_invalid_argument() const noexcept {
        return r_ == VmResultEnum::InvalidArgument;
    }
    [[nodiscard]] bool is_wrong_thread() const noexcept {
        return r_ == VmResultEnum::WrongThread;
    }
    // --------------------------------------------------- human-readable name --

    /**
     * @brief Return a short static string describing the result code.
     */
    [[nodiscard]] std::string_view name() const noexcept {
        switch (r_) {
            case VmResultEnum::Ok:
                return "ok";
            case VmResultEnum::CompileError:
                return "compile_error";
            case VmResultEnum::RuntimeError:
                return "runtime_error";
            case VmResultEnum::StackOverflow:
                return "stack_overflow";
            case VmResultEnum::StackUnderflow:
                return "stack_underflow";
            case VmResultEnum::OutOfMemory:
                return "out_of_memory";
            case VmResultEnum::InvalidOpcode:
                return "invalid_opcode";
            case VmResultEnum::TypeError:
                return "type_error";
            case VmResultEnum::UndefinedVar:
                return "undefined_var";
            case VmResultEnum::ArityError:
                return "arity_error";
            case VmResultEnum::DivideByZero:
                return "divide_by_zero";
            case VmResultEnum::IndexError:
                return "index_error";
            case VmResultEnum::TaskTimeout:
                return "task_timeout";
            case VmResultEnum::Halted:
                return "halted";
            case VmResultEnum::Exception:
                return "exception";
            case VmResultEnum::UncaughtException:
                return "uncaught_exception";
            case VmResultEnum::FrameReturn:
                return "frame_return";
            case VmResultEnum::AwaitSuspended:
                return "await_suspended";
            case VmResultEnum::InvalidArgument:
                return "invalid_argument";
            case VmResultEnum::WrongThread:
                return "wrong_thread";
        }
        return "unknown";
    }

    // ---------------------------------------------------------------- compare --

    bool operator==(VmResultView o) const noexcept {
        return r_ == o.r_;
    }
    bool operator!=(VmResultView o) const noexcept {
        return r_ != o.r_;
    }
    bool operator==(VmResultEnum e) const noexcept {
        return r_ == e;
    }
    bool operator!=(VmResultEnum e) const noexcept {
        return r_ != e;
    }

   private:
    VmResultEnum r_;
};

}  // namespace vj
