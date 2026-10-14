#pragma once

/**
 * @file ir_utils_view.hpp
 * @brief C++20 typed mappings for IR utility results.
 */

#include "vj/ir_utils.hpp"

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class IrHandleGuard final {
   public:
    explicit IrHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~IrHandleGuard() noexcept { reset(); }

    IrHandleGuard(const IrHandleGuard&) = delete;
    IrHandleGuard& operator=(const IrHandleGuard&) = delete;
    IrHandleGuard(IrHandleGuard&& other) noexcept : handle_(other.release()) {}
    IrHandleGuard& operator=(IrHandleGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] Handle* raw() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept {
        Handle* result = handle_;
        handle_ = nullptr;
        return result;
    }

    void reset(Handle* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    Handle* handle_ = nullptr;
};

using IrValidatorGuard = IrHandleGuard<::IRValidator, &ir_validator_destroy>;
using IrInterpreterGuard = IrHandleGuard<::IRInterpreter, &ir_interpreter_destroy>;
using IrDebugSessionGuard = IrHandleGuard<::IRDebugSession, &ir_debug_destroy>;

static_assert(!std::is_copy_constructible_v<IrValidatorGuard>);
static_assert(std::is_move_constructible_v<IrValidatorGuard>);
static_assert(!std::is_copy_constructible_v<IrInterpreterGuard>);
static_assert(!std::is_copy_constructible_v<IrDebugSessionGuard>);

enum class IRInterpreterStatus : int {
    Ok = IR_INTERP_OK,
    Halted = IR_INTERP_HALTED,
    Error = IR_INTERP_ERROR,
    Stepped = IR_INTERP_STEPPED,
};

enum class IRValidationErrorKind : int {
    Ok = IR_VALID_OK,
    NullPointer = IR_VALID_NULL_PTR,
    BadOpcode = IR_VALID_BAD_OPCODE,
    TypeMismatch = IR_VALID_TYPE_MISMATCH,
    MissingOperand = IR_VALID_MISSING_OPERAND,
    InvalidOperand = IR_VALID_INVALID_OPERAND,
    OrphanInstruction = IR_VALID_ORPHAN_INSTRUCTION,
    OrphanBlock = IR_VALID_ORPHAN_BLOCK,
    MissingTerminator = IR_VALID_MISSING_TERMINATOR,
    InvalidBranch = IR_VALID_INVALID_BRANCH,
    InvalidPhi = IR_VALID_INVALID_PHI,
    UseBeforeDefinition = IR_VALID_USE_BEFORE_DEF,
    UnreachableBlock = IR_VALID_UNREACHABLE_BLOCK,
    DuplicateName = IR_VALID_DUPLICATE_NAME,
    InvalidCfg = IR_VALID_INVALID_CFG,
    SsaViolation = IR_VALID_SSA_VIOLATION,
    DominanceViolation = IR_VALID_DOM_VIOLATION,
};

class IRValidationResultView {
   public:
    explicit IRValidationResultView(const IRValidationResult* result) noexcept
        : result_(result) {}

    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] IRValidationErrorKind error() const noexcept {
        return result_ ? static_cast<IRValidationErrorKind>(result_->error)
                       : IRValidationErrorKind::Ok;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return result_ && result_->message ? std::string_view(result_->message)
                                           : std::string_view{};
    }
    [[nodiscard]] const IRInstruction* instruction() const noexcept {
        return result_ ? result_->instruction : nullptr;
    }
    [[nodiscard]] const IRBasicBlock* block() const noexcept {
        return result_ ? result_->block : nullptr;
    }
    [[nodiscard]] const IRFunction* function() const noexcept {
        return result_ ? result_->function : nullptr;
    }
    [[nodiscard]] std::uint32_t line() const noexcept { return result_ ? result_->line : 0; }
    [[nodiscard]] const IRValidationResult* raw() const noexcept { return result_; }

   private:
    const IRValidationResult* result_;
};

[[nodiscard]] constexpr IRInterpreterStatus ir_interpreter_status(IRInterpResult result) noexcept {
    return static_cast<IRInterpreterStatus>(result);
}

static_assert(static_cast<int>(IRInterpreterStatus::Ok) == IR_INTERP_OK);
static_assert(std::is_trivially_copyable_v<IRInterpreterStatus>);
static_assert(std::is_trivially_copyable_v<IRValidationResultView>);

}  // namespace vj
