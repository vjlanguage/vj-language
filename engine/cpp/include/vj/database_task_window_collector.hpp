#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <type_traits>

namespace vj::engine::cpp {

// Rows are detached numeric observations. This collector reads no clocks,
// touches no files and has no access to tasks, values, leases or workers.
template <class Row>
class DatabaseTaskWindowCollector final {
    static_assert(std::is_trivially_copyable_v<Row> && std::is_nothrow_copy_assignable_v<Row>,
                  "Window observations require detached, nonthrowing numeric rows");
public:
    static constexpr std::size_t max_windows = 4096;
    static constexpr std::uint64_t slow_threshold_ns = 20'000'000;
    enum class Error { None, InvalidConfiguration, InvalidRow, CounterOverflow, HorizonExhausted };
    struct Statistics {
        std::uint64_t samples = 0, sum_ns = 0, minimum_ns = 0, maximum_ns = 0, slow_samples = 0;
        Row maximum_job{};
    };
    struct Counts {
        std::uint64_t jobs = 0, worker_jobs = 0, published = 0, settlement_failures = 0, worker_errors = 0;
        std::array<std::uint64_t, 10> outcomes{};
    };
    struct Window {
        Counts counts{};
        // Total job, service lease, worker queue, worker execution, owner
        // handoff, settlement, worker CPU. Missing worker phases are absent.
        std::array<Statistics, 7> statistics{};
    };

    DatabaseTaskWindowCollector(std::uint64_t origin_ns, std::uint64_t width_ns,
                                std::size_t window_count) : origin_(origin_ns), width_(width_ns) {
        if (!origin_ns || !width_ns || !window_count || window_count > max_windows ||
            width_ns > (UINT64_MAX - origin_ns) / window_count) {
            error_ = Error::InvalidConfiguration;
            return;
        }
        count_ = window_count;
        windows_ = std::make_unique<Window[]>(count_);
    }
    DatabaseTaskWindowCollector(const DatabaseTaskWindowCollector&) = delete;
    DatabaseTaskWindowCollector& operator=(const DatabaseTaskWindowCollector&) = delete;
    DatabaseTaskWindowCollector(DatabaseTaskWindowCollector&&) = delete;
    DatabaseTaskWindowCollector& operator=(DatabaseTaskWindowCollector&&) = delete;

    Error observe(const Row& row) noexcept {
        if (error_ != Error::None && error_ != Error::HorizonExhausted) return error_;
        const std::array times{row.admitted, row.submit_attempt, row.worker.start,
                               row.worker.end, row.taken, row.settlement_end};
        const auto outcome = static_cast<unsigned>(row.outcome);
        if (!row.id || row.admitted < origin_ || !row.settlement_end || outcome < 1 || outcome > 10 ||
            row.published != (outcome == 1)) return fail(Error::InvalidRow);
        auto previous = row.admitted;
        for (auto time : times) {
            if (!time) continue;
            if (time < previous) return fail(Error::InvalidRow);
            previous = time;
        }
        if ((row.worker.start != 0) != (row.worker.end != 0) ||
            (row.worker.start && (!row.submit_attempt || !row.taken || !row.queue_accepted)) ||
            (!row.worker.start && (row.worker.cpu || row.taken || row.queue_accepted)))
            return fail(Error::InvalidRow);
        const auto index = (row.settlement_end - origin_) / width_;
        if (!can_count(global_, row, outcome)) return fail(Error::CounterOverflow);
        if (index >= count_) {
            if (overflow_jobs_ == UINT64_MAX) return fail(Error::CounterOverflow);
            add_counts(global_, row, outcome);
            ++overflow_jobs_;
            error_ = Error::HorizonExhausted;
            return error_;
        }
        auto& window = windows_[index];
        if (!can_count(window.counts, row, outcome)) return fail(Error::CounterOverflow);
        std::array<std::uint64_t, 7> durations{};
        durations[0] = row.settlement_end - row.admitted;
        if (row.queue_accepted) {
            for (std::size_t i = 0; i < 5; ++i) durations[i + 1] = times[i + 1] - times[i];
            durations[6] = row.worker.cpu;
        }
        const auto eligible = row.queue_accepted ? 7u : 1u;
        for (std::size_t i = 0; i < eligible; ++i) {
            const auto& stats = window.statistics[i];
            if (stats.samples == UINT64_MAX || durations[i] > UINT64_MAX - stats.sum_ns ||
                (durations[i] >= slow_threshold_ns && stats.slow_samples == UINT64_MAX))
                return fail(Error::CounterOverflow);
        }
        // Validate all arithmetic before changing any counter or exemplar.
        add_counts(global_, row, outcome);
        add_counts(window.counts, row, outcome);
        for (std::size_t i = 0; i < eligible; ++i) {
            auto& stats = window.statistics[i];
            const auto value = durations[i];
            if (!stats.samples || value < stats.minimum_ns) stats.minimum_ns = value;
            if (!stats.samples || value > stats.maximum_ns ||
                (value == stats.maximum_ns && row.id < stats.maximum_job.id)) {
                stats.maximum_ns = value;
                stats.maximum_job = row;
            }
            ++stats.samples;
            stats.sum_ns += value;
            stats.slow_samples += value >= slow_threshold_ns;
        }
        return Error::None;
    }

    std::span<const Window> windows() const noexcept { return {windows_.get(), count_}; }
    const Counts& global_counts() const noexcept { return global_; }
    std::uint64_t overflow_jobs() const noexcept { return overflow_jobs_; }
    Error error() const noexcept { return error_; }
    std::uint64_t origin_ns() const noexcept { return origin_; }
    std::uint64_t width_ns() const noexcept { return width_; }
    std::size_t payload_bytes() const noexcept { return count_ * sizeof(Window); }

private:
    Error fail(Error error) noexcept { error_ = error; return error; }
    static bool can_count(const Counts& counts, const Row& row, unsigned outcome) noexcept {
        return counts.jobs != UINT64_MAX && counts.outcomes[outcome - 1] != UINT64_MAX &&
            (!row.queue_accepted || counts.worker_jobs != UINT64_MAX) &&
            (!row.published || counts.published != UINT64_MAX) &&
            (row.settlement_ok || counts.settlement_failures != UINT64_MAX) &&
            (!row.worker_error || counts.worker_errors != UINT64_MAX);
    }
    static void add_counts(Counts& counts, const Row& row, unsigned outcome) noexcept {
        ++counts.jobs;
        ++counts.outcomes[outcome - 1];
        counts.worker_jobs += row.queue_accepted;
        counts.published += row.published;
        counts.settlement_failures += !row.settlement_ok;
        counts.worker_errors += row.worker_error != 0;
    }
    std::unique_ptr<Window[]> windows_;
    std::size_t count_ = 0;
    std::uint64_t origin_ = 0, width_ = 0, overflow_jobs_ = 0;
    Counts global_{};
    Error error_ = Error::None;
};
}
