#pragma once
/**
 * @file test_runner_view.hpp
 * @brief C++20 ownership and read-only views for the test runner API.
 */

#include "vj/test_runner.hpp"

#include <cstddef>
#include <string_view>
#include <type_traits>

namespace vj {

enum class TestRunnerState : int {
    Idle = VJ_RUNNER_IDLE,
    Discovering = VJ_RUNNER_DISCOVERING,
    Running = VJ_RUNNER_RUNNING,
    Finished = VJ_RUNNER_FINISHED,
    Cancelled = VJ_RUNNER_CANCELLED,
};

class TestRunnerConfigView {
   public:
    explicit TestRunnerConfigView(const VjTestRunnerConfig* config) noexcept : config_(config) {}

    [[nodiscard]] bool valid() const noexcept { return config_ != nullptr; }
    [[nodiscard]] bool verbose() const noexcept { return config_ && config_->verbose; }
    [[nodiscard]] bool parallel() const noexcept { return config_ && config_->parallel; }
    [[nodiscard]] int thread_count() const noexcept { return config_ ? config_->num_threads : 0; }
    [[nodiscard]] int timeout_ms() const noexcept { return config_ ? config_->timeout_ms : 0; }
    [[nodiscard]] std::string_view filter() const noexcept {
        const char* value = config_ ? config_->filter_pattern : nullptr;
        return value ? std::string_view(value) : std::string_view{};
    }
    [[nodiscard]] const VjTestRunnerConfig* raw() const noexcept { return config_; }

   private:
    const VjTestRunnerConfig* config_;
};

class TestRunnerGuard {
   public:
    explicit TestRunnerGuard(VjTestRunner* runner = nullptr) noexcept : runner_(runner) {}
    ~TestRunnerGuard() noexcept { reset(); }

    TestRunnerGuard(const TestRunnerGuard&) = delete;
    TestRunnerGuard& operator=(const TestRunnerGuard&) = delete;
    TestRunnerGuard(TestRunnerGuard&& other) noexcept : runner_(other.release()) {}

    TestRunnerGuard& operator=(TestRunnerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return runner_ != nullptr; }
    [[nodiscard]] TestRunnerState state() const noexcept {
        return runner_ ? static_cast<TestRunnerState>(vj_test_runner_get_state(runner_))
                       : TestRunnerState::Idle;
    }
    [[nodiscard]] VjTestRunner* raw() const noexcept { return runner_; }
    [[nodiscard]] VjTestRunner* release() noexcept {
        VjTestRunner* result = runner_;
        runner_ = nullptr;
        return result;
    }
    void reset(VjTestRunner* runner = nullptr) noexcept {
        if (runner_) vj_test_runner_destroy(runner_);
        runner_ = runner;
    }

   private:
    VjTestRunner* runner_;
};

static_assert(!std::is_copy_constructible_v<TestRunnerGuard>);
static_assert(std::is_move_constructible_v<TestRunnerGuard>);

}  // namespace vj
