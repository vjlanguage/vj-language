#pragma once
/**
 * @file sandbox_view.hpp
 * @brief C++20 ownership guards and callable adapters for the sandbox ABI.
 */

#include "vj/sandbox.hpp"

#include <functional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

class SandboxPolicyGuard {
   public:
    explicit SandboxPolicyGuard(VjSandboxPolicy policy = {}) noexcept : policy_(policy) {}
    ~SandboxPolicyGuard() noexcept { reset(); }

    SandboxPolicyGuard(const SandboxPolicyGuard&) = delete;
    SandboxPolicyGuard& operator=(const SandboxPolicyGuard&) = delete;
    SandboxPolicyGuard(SandboxPolicyGuard&& other) noexcept : policy_(other.release()) {}
    SandboxPolicyGuard& operator=(SandboxPolicyGuard&& other) noexcept {
        if (this != &other) {
            reset();
            policy_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] VjSandboxPolicy* raw() noexcept { return &policy_; }
    [[nodiscard]] const VjSandboxPolicy* raw() const noexcept { return &policy_; }
    [[nodiscard]] VjSandboxPolicy release() noexcept {
        VjSandboxPolicy result = policy_;
        policy_ = {};
        return result;
    }
    void reset(VjSandboxPolicy policy = {}) noexcept {
        vj_sandbox_policy_free(&policy_);
        policy_ = policy;
    }

   private:
    VjSandboxPolicy policy_{};
};

class SandboxGuard {
   public:
    explicit SandboxGuard(VjSandbox* sandbox = nullptr) noexcept : sandbox_(sandbox) {}
    ~SandboxGuard() noexcept { reset(); }

    SandboxGuard(const SandboxGuard&) = delete;
    SandboxGuard& operator=(const SandboxGuard&) = delete;
    SandboxGuard(SandboxGuard&& other) noexcept : sandbox_(other.release()) {}
    SandboxGuard& operator=(SandboxGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VjSandbox* raw() const noexcept { return sandbox_; }
    [[nodiscard]] VjSandbox* release() noexcept {
        VjSandbox* result = sandbox_;
        sandbox_ = nullptr;
        return result;
    }
    void reset(VjSandbox* sandbox = nullptr) noexcept {
        if (sandbox_) vj_sandbox_destroy(sandbox_);
        sandbox_ = sandbox;
    }

   private:
    VjSandbox* sandbox_;
};

class SandboxViolationCallback {
   public:
    using Function = std::function<void(VjSandbox*, VjViolationType, std::string_view)>;
    using CFunction = VjViolationHandler*;

    explicit SandboxViolationCallback(Function function) : function_(std::move(function)) {}

    SandboxViolationCallback(const SandboxViolationCallback&) = delete;
    SandboxViolationCallback& operator=(const SandboxViolationCallback&) = delete;
    SandboxViolationCallback(SandboxViolationCallback&&) = delete;
    SandboxViolationCallback& operator=(SandboxViolationCallback&&) = delete;

    [[nodiscard]] CFunction c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() noexcept { return this; }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static void bridge(VjSandbox* sandbox, VjViolationType type, const char* details,
                       void* user_data) {
        auto* self = static_cast<SandboxViolationCallback*>(user_data);
        if (self->function_) self->function_(sandbox, type, details ? details : "");
    }

    Function function_;
};

static_assert(!std::is_copy_constructible_v<SandboxPolicyGuard>);
static_assert(std::is_move_constructible_v<SandboxPolicyGuard>);
static_assert(!std::is_copy_constructible_v<SandboxGuard>);
static_assert(std::is_move_constructible_v<SandboxGuard>);
static_assert(!std::is_move_constructible_v<SandboxViolationCallback>);

}  // namespace vj
