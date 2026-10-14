#pragma once
/**
 * @file opt_pass_view.hpp
 * @brief C++20 callable adapters for optimization pass callbacks.
 */

#include "vj/opt_pass.hpp"

#include <functional>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace vj {

class PassManagerGuard {
   public:
    explicit PassManagerGuard(PassManager* manager = nullptr) noexcept : manager_(manager) {}
    ~PassManagerGuard() noexcept { reset(); }

    PassManagerGuard(const PassManagerGuard&) = delete;
    PassManagerGuard& operator=(const PassManagerGuard&) = delete;
    PassManagerGuard(PassManagerGuard&& other) noexcept : manager_(other.release()) {}
    PassManagerGuard& operator=(PassManagerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] PassManager* raw() const noexcept { return manager_; }
    [[nodiscard]] PassManager* release() noexcept {
        PassManager* result = manager_;
        manager_ = nullptr;
        return result;
    }
    void reset(PassManager* manager = nullptr) noexcept {
        if (manager_) pass_manager_destroy(manager_);
        manager_ = manager;
    }

   private:
    PassManager* manager_;
};

class OptPassGuard {
   public:
    explicit OptPassGuard(OptPass* pass = nullptr) noexcept : pass_(pass) {}
    ~OptPassGuard() noexcept { reset(); }

    OptPassGuard(const OptPassGuard&) = delete;
    OptPassGuard& operator=(const OptPassGuard&) = delete;
    OptPassGuard(OptPassGuard&& other) noexcept : pass_(other.release()) {}
    OptPassGuard& operator=(OptPassGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] OptPass* raw() const noexcept { return pass_; }
    [[nodiscard]] OptPass* release() noexcept {
        OptPass* result = pass_;
        pass_ = nullptr;
        return result;
    }
    void reset(OptPass* pass = nullptr) noexcept {
        if (pass_) opt_pass_destroy(pass_);
        pass_ = pass;
    }

   private:
    OptPass* pass_;
};

enum class PassKind : uint8_t {
    Module = PASS_TYPE_MODULE,
    Function = PASS_TYPE_FUNCTION,
    Block = PASS_TYPE_BLOCK,
    Instruction = PASS_TYPE_INSTRUCTION,
};

enum class PassId : int {
    None = OPT_PASS_NONE,
    Dce = OPT_PASS_DCE,
    Cse = OPT_PASS_CSE,
    CopyProp = OPT_PASS_COPY_PROP,
    ConstFold = OPT_PASS_CONST_FOLD,
    ConstProp = OPT_PASS_CONST_PROP,
    Algebraic = OPT_PASS_ALGEBRAIC,
    StrengthReduce = OPT_PASS_STRENGTH_REDUCE,
    Mem2Reg = OPT_PASS_MEM2REG,
    Inline = OPT_PASS_INLINE,
    LoopOpt = OPT_PASS_LOOP_OPT,
    Custom = OPT_PASS_CUSTOM,
    Count = OPT_PASS_COUNT,
};

enum class OptimizationLevel : int {
    O0 = OPT_LEVEL_O0,
    O1 = OPT_LEVEL_O1,
    O2 = OPT_LEVEL_O2,
    O3 = OPT_LEVEL_O3,
    Size = OPT_LEVEL_Os,
    MinSize = OPT_LEVEL_Oz,
};

[[nodiscard]] constexpr PassType to_c(PassKind kind) noexcept {
    return static_cast<PassType>(kind);
}

[[nodiscard]] constexpr OptPassId to_c(PassId id) noexcept {
    return static_cast<OptPassId>(id);
}

[[nodiscard]] constexpr OptLevel to_c(OptimizationLevel level) noexcept {
    return static_cast<OptLevel>(level);
}

/** Non-owning typed facade over a PassManager. */
class PassManagerView final {
   public:
    explicit PassManagerView(PassManager* manager = nullptr) noexcept : manager_(manager) {}

    [[nodiscard]] explicit operator bool() const noexcept { return manager_ != nullptr; }
    [[nodiscard]] PassManager* raw() const noexcept { return manager_; }
    [[nodiscard]] bool register_pass(OptPass* pass) const noexcept {
        return manager_ && pass_manager_register(manager_, pass);
    }
    [[nodiscard]] OptPass* find(PassId id) const noexcept {
        return manager_ ? pass_manager_find_pass(manager_, to_c(id)) : nullptr;
    }
    void set_enabled(PassId id, bool enabled) const noexcept {
        if (manager_) pass_manager_set_pass_enabled(manager_, to_c(id), enabled);
    }
    [[nodiscard]] bool run_level(OptimizationLevel level, IRModule* module) const noexcept {
        return manager_ && pass_manager_run_level(manager_, to_c(level), module);
    }

   private:
    PassManager* manager_;
};

static_assert(std::is_trivially_copy_constructible_v<PassManagerView>);

template <typename Result, typename Target>
class OptPassCallback {
   public:
    using Function = std::function<Result(Target*)>;
    using CFunction = Result(Target*, void*);

    explicit OptPassCallback(Function function) : function_(std::move(function)) {}

    OptPassCallback(const OptPassCallback&) = delete;
    OptPassCallback& operator=(const OptPassCallback&) = delete;
    OptPassCallback(OptPassCallback&&) noexcept = default;
    OptPassCallback& operator=(OptPassCallback&&) noexcept = default;

    [[nodiscard]] CFunction* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept { return const_cast<OptPassCallback*>(this); }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static Result bridge(Target* target, void* context) {
        auto* callback = static_cast<OptPassCallback*>(context);
        return callback->function_(target);
    }

    Function function_;
};

using ModulePassCallback = OptPassCallback<bool, IRModule>;
using FunctionPassCallback = OptPassCallback<bool, IRFunction>;
using BlockPassCallback = OptPassCallback<bool, IRBasicBlock>;
using InstructionPassCallback = OptPassCallback<bool, IRInstruction>;

class OptPassCleanupCallback {
   public:
    using Function = std::function<void()>;

    explicit OptPassCleanupCallback(Function function) : function_(std::move(function)) {}

    OptPassCleanupCallback(const OptPassCleanupCallback&) = delete;
    OptPassCleanupCallback& operator=(const OptPassCleanupCallback&) = delete;
    OptPassCleanupCallback(OptPassCleanupCallback&&) noexcept = default;
    OptPassCleanupCallback& operator=(OptPassCleanupCallback&&) noexcept = default;

    [[nodiscard]] PassCleanupFn* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<OptPassCleanupCallback*>(this);
    }

   private:
    static void bridge(void* context) {
        static_cast<OptPassCleanupCallback*>(context)->function_();
    }

    Function function_;
};

inline void bind_module_pass(OptPass* pass, ModulePassCallback& callback) noexcept {
    if (!pass) return;
    opt_pass_set_module_fn(pass, callback.c_function());
    pass->context = callback.user_data();
}

inline void bind_function_pass(OptPass* pass, FunctionPassCallback& callback) noexcept {
    if (!pass) return;
    opt_pass_set_function_fn(pass, callback.c_function());
    pass->context = callback.user_data();
}

inline void bind_block_pass(OptPass* pass, BlockPassCallback& callback) noexcept {
    if (!pass) return;
    opt_pass_set_block_fn(pass, callback.c_function());
    pass->context = callback.user_data();
}

inline void bind_instruction_pass(OptPass* pass, InstructionPassCallback& callback) noexcept {
    if (!pass) return;
    opt_pass_set_instruction_fn(pass, callback.c_function());
    pass->context = callback.user_data();
}

inline void bind_cleanup(OptPass* pass, OptPassCleanupCallback& callback) noexcept {
    if (!pass) return;
    pass->cleanup = callback.c_function();
    pass->context = callback.user_data();
}

static_assert(!std::is_copy_constructible_v<ModulePassCallback>);
static_assert(std::is_move_constructible_v<ModulePassCallback>);
static_assert(!std::is_copy_constructible_v<PassManagerGuard>);
static_assert(std::is_move_constructible_v<PassManagerGuard>);
static_assert(!std::is_copy_constructible_v<OptPassGuard>);
static_assert(std::is_move_constructible_v<OptPassGuard>);

}  // namespace vj
