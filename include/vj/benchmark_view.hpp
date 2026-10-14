#pragma once

/**
 * @file benchmark_view.hpp
 * @brief C++20 views and ownership contracts for benchmark results.
 */

#include "vj/benchmark.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class BenchFormat : int {
    Text = VJ_BENCH_FORMAT_TEXT,
    Json = VJ_BENCH_FORMAT_JSON,
    Csv = VJ_BENCH_FORMAT_CSV,
    Markdown = VJ_BENCH_FORMAT_MARKDOWN,
};

enum class BenchResultStatus : int {
    Ok = VJ_BENCH_RESULT_OK,
    Improved = VJ_BENCH_RESULT_IMPROVED,
    Regressed = VJ_BENCH_RESULT_REGRESSED,
    NoBaseline = VJ_BENCH_RESULT_NO_BASELINE,
};

class BenchResultView {
   public:
    explicit BenchResultView(const VJBenchResult* result) noexcept : result_(result) {}

    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] std::string_view name() const noexcept {
        return result_ ? std::string_view(result_->name) : std::string_view{};
    }
    [[nodiscard]] std::uint64_t total_time_ns() const noexcept {
        return result_ ? result_->total_time_ns : 0;
    }
    [[nodiscard]] std::uint64_t min_time_ns() const noexcept {
        return result_ ? result_->min_time_ns : 0;
    }
    [[nodiscard]] std::uint64_t max_time_ns() const noexcept {
        return result_ ? result_->max_time_ns : 0;
    }
    [[nodiscard]] double mean_time_ns() const noexcept {
        return result_ ? result_->mean_time_ns : 0.0;
    }
    [[nodiscard]] double ops_per_sec() const noexcept {
        return result_ ? result_->ops_per_sec : 0.0;
    }
    [[nodiscard]] std::size_t bytes_processed() const noexcept {
        return result_ ? result_->bytes_processed : 0;
    }
    [[nodiscard]] double throughput_mbps() const noexcept {
        return result_ ? result_->throughput_mbps : 0.0;
    }
    [[nodiscard]] std::size_t iterations() const noexcept {
        return result_ ? result_->iterations : 0;
    }
    [[nodiscard]] BenchResultStatus status() const noexcept {
        return result_ ? static_cast<BenchResultStatus>(result_->status)
                       : BenchResultStatus::NoBaseline;
    }
    [[nodiscard]] double baseline_mean_ns() const noexcept {
        return result_ ? result_->baseline_mean_ns : 0.0;
    }
    [[nodiscard]] double change_percent() const noexcept {
        return result_ ? result_->change_percent : 0.0;
    }
    [[nodiscard]] const VJBenchResult* raw() const noexcept { return result_; }

   private:
    const VJBenchResult* result_;
};

class BenchmarkGuard {
   public:
    explicit BenchmarkGuard(VJBenchmark* benchmark = nullptr) noexcept : benchmark_(benchmark) {}
    ~BenchmarkGuard() noexcept { reset(); }

    BenchmarkGuard(const BenchmarkGuard&) = delete;
    BenchmarkGuard& operator=(const BenchmarkGuard&) = delete;
    BenchmarkGuard(BenchmarkGuard&& other) noexcept : benchmark_(other.release()) {}
    BenchmarkGuard& operator=(BenchmarkGuard&& other) noexcept {
        if (this != &other) {
            reset();
            benchmark_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return benchmark_ != nullptr; }
    [[nodiscard]] VJBenchmark* get() const noexcept { return benchmark_; }
    [[nodiscard]] VJBenchmark* release() noexcept { return std::exchange(benchmark_, nullptr); }
    void reset(VJBenchmark* benchmark = nullptr) noexcept {
        if (benchmark_) vj_benchmark_destroy(benchmark_);
        benchmark_ = benchmark;
    }

   private:
    VJBenchmark* benchmark_;
};

class BenchmarkView {
   public:
    explicit BenchmarkView(const VJBenchmark* benchmark) noexcept : benchmark_(benchmark) {}

    [[nodiscard]] explicit operator bool() const noexcept { return benchmark_ != nullptr; }
    [[nodiscard]] std::size_t count() const noexcept {
        return benchmark_ ? vj_benchmark_count(benchmark_) : 0;
    }
    [[nodiscard]] BenchResultView at(std::size_t index) const noexcept {
        return BenchResultView(benchmark_ ? vj_benchmark_get_result(benchmark_, index) : nullptr);
    }
    [[nodiscard]] bool has_regression() const noexcept {
        return benchmark_ && vj_benchmark_has_regression(benchmark_);
    }
    [[nodiscard]] const VJBenchmark* raw() const noexcept { return benchmark_; }

   private:
    const VJBenchmark* benchmark_;
};

static_assert(!std::is_copy_constructible_v<BenchmarkGuard>);
static_assert(std::is_trivially_copyable_v<BenchResultView>);
static_assert(std::is_trivially_copyable_v<BenchmarkView>);

}  // namespace vj
