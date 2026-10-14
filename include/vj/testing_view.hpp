#pragma once

/**
 * @file testing_view.hpp
 * @brief C++20 views and ownership contracts for the testing framework.
 */

#include "vj/testing.hpp"

#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class TestStatus : int {
    Pending = static_cast<int>(VjTestStatus::Pending),
    Running = static_cast<int>(VjTestStatus::Running),
    Passed = static_cast<int>(VjTestStatus::Passed),
    Failed = static_cast<int>(VjTestStatus::Failed),
    Skipped = static_cast<int>(VjTestStatus::Skipped),
    Error = static_cast<int>(VjTestStatus::Error),
};

enum class AssertType : int {
    True = static_cast<int>(VjAssertType::True),
    False = static_cast<int>(VjAssertType::False),
    Equal = static_cast<int>(VjAssertType::Equal),
    NotEqual = static_cast<int>(VjAssertType::NotEqual),
    Less = static_cast<int>(VjAssertType::Less),
    LessEqual = static_cast<int>(VjAssertType::LessEqual),
    Greater = static_cast<int>(VjAssertType::Greater),
    GreaterEqual = static_cast<int>(VjAssertType::GreaterEqual),
    Null = static_cast<int>(VjAssertType::Null),
    NotNull = static_cast<int>(VjAssertType::NotNull),
    StringEqual = static_cast<int>(VjAssertType::StringEqual),
    StringNotEqual = static_cast<int>(VjAssertType::StringNotEqual),
    StringContains = static_cast<int>(VjAssertType::StringContains),
    StringStartsWith = static_cast<int>(VjAssertType::StringStartsWith),
    StringEndsWith = static_cast<int>(VjAssertType::StringEndsWith),
    MemoryEqual = static_cast<int>(VjAssertType::MemoryEqual),
    FloatEqual = static_cast<int>(VjAssertType::FloatEqual),
    FloatNotEqual = static_cast<int>(VjAssertType::FloatNotEqual),
    Throws = static_cast<int>(VjAssertType::Throws),
    NoThrow = static_cast<int>(VjAssertType::NoThrow),
};

class TestContextView {
   public:
    explicit TestContextView(VjTestContext* context) noexcept : context_(context) {}

    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] VjTestContext* raw() const noexcept { return context_; }
    [[nodiscard]] void* data() const noexcept {
        return context_ ? vj_test_ctx_get_data(context_) : nullptr;
    }
    void set_data(void* data) const noexcept {
        if (context_) vj_test_ctx_set_data(context_, data);
    }
    [[nodiscard]] void* parameter() const noexcept {
        return context_ ? vj_test_ctx_get_param(context_) : nullptr;
    }
    [[nodiscard]] std::string_view name() const noexcept {
        const char* value = context_ ? vj_test_ctx_get_name(context_) : nullptr;
        return value ? std::string_view(value) : std::string_view{};
    }
    [[nodiscard]] const VjTestContext* raw_const() const noexcept { return context_; }

   private:
    VjTestContext* context_;
};

template <typename T, void (*Destroy)(T*)>
class TestingHandleGuard {
   public:
    explicit TestingHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~TestingHandleGuard() noexcept { reset(); }

    TestingHandleGuard(const TestingHandleGuard&) = delete;
    TestingHandleGuard& operator=(const TestingHandleGuard&) = delete;
    TestingHandleGuard(TestingHandleGuard&& other) noexcept : handle_(other.release()) {}
    TestingHandleGuard& operator=(TestingHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }
    void reset(T* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    T* handle_;
};

using TestSuiteGuard = TestingHandleGuard<VjTestSuite, &vj_test_suite_free>;
using TestResultsGuard = TestingHandleGuard<VjTestResults, &vj_test_results_free>;
using MockGuard = TestingHandleGuard<VjMock, &vj_mock_free>;

class TestCaseInfoView {
   public:
    explicit TestCaseInfoView(const VjTestCaseInfo* info) noexcept : info_(info) {}

    [[nodiscard]] explicit operator bool() const noexcept { return info_ != nullptr; }
    [[nodiscard]] std::string_view name() const noexcept {
        return info_ && info_->name ? std::string_view(info_->name) : std::string_view{};
    }
    [[nodiscard]] std::string_view description() const noexcept {
        return info_ && info_->description ? std::string_view(info_->description)
                                           : std::string_view{};
    }
    [[nodiscard]] TestStatus status() const noexcept {
        return info_ ? static_cast<TestStatus>(info_->status) : TestStatus::Pending;
    }
    [[nodiscard]] double duration_ms() const noexcept { return info_ ? info_->duration_ms : 0.0; }
    [[nodiscard]] int assertion_count() const noexcept { return info_ ? info_->assertion_count : 0; }
    [[nodiscard]] int assertion_passed() const noexcept { return info_ ? info_->assertion_passed : 0; }
    [[nodiscard]] const VjTestCaseInfo* raw() const noexcept { return info_; }

   private:
    const VjTestCaseInfo* info_;
};

class TestStatsView {
   public:
    explicit TestStatsView(const VjTestStats& stats) noexcept : stats_(stats) {}
    [[nodiscard]] int total() const noexcept { return stats_.total; }
    [[nodiscard]] int passed() const noexcept { return stats_.passed; }
    [[nodiscard]] int failed() const noexcept { return stats_.failed; }
    [[nodiscard]] int skipped() const noexcept { return stats_.skipped; }
    [[nodiscard]] int errors() const noexcept { return stats_.errors; }
    [[nodiscard]] double duration_ms() const noexcept { return stats_.total_duration_ms; }

   private:
    VjTestStats stats_;
};

class TestResultsView {
   public:
    explicit TestResultsView(VjTestResults* results) noexcept : results_(results) {}

    [[nodiscard]] explicit operator bool() const noexcept { return results_ != nullptr; }
    [[nodiscard]] int count() const noexcept { return results_ ? vj_test_results_count(results_) : 0; }
    [[nodiscard]] bool all_passed() const noexcept {
        return results_ && vj_test_results_all_passed(results_);
    }
    [[nodiscard]] TestStatsView stats() const noexcept {
        return TestStatsView(results_ ? vj_test_results_stats(results_) : VjTestStats{});
    }
    [[nodiscard]] TestCaseInfoView at(int index) const noexcept {
        return TestCaseInfoView(results_ ? vj_test_results_get(results_, index) : nullptr);
    }
    [[nodiscard]] VjTestResults* raw() const noexcept { return results_; }

   private:
    VjTestResults* results_;
};

static_assert(!std::is_copy_constructible_v<TestSuiteGuard>);
static_assert(!std::is_copy_constructible_v<TestResultsGuard>);
static_assert(!std::is_copy_constructible_v<MockGuard>);
static_assert(std::is_trivially_copyable_v<TestContextView>);
static_assert(std::is_trivially_copyable_v<TestCaseInfoView>);

}  // namespace vj
