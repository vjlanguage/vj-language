#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <cstring>
#include "vj/database_task_window_collector.hpp"
#include "vj/database_observation_key.hpp"
#include "vj/task_observation_key.hpp"
#include "vj/database_statement_registry.hpp"
#include <vector>
#include <array>
#include <mutex>
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
struct DatabaseWorkerTiming {
    std::uint64_t start = 0, end = 0, cpu = 0;
};

// Numeric observations borrow the existing job lifecycle. Workers never access
// this owner; detached timestamps cross the authoritative result queue.
class DatabaseTaskTimeline final {
public:
    enum class ContinuationDecision : unsigned { Offered, NoWaiter, NoCredit, PoolBlocked,
        QueueBlocked, FairnessBlocked, GrantRejected, Granted, Failure, Count };
    void observe_continuation(ContinuationDecision decision) noexcept {
        if (enabled()) ++continuations_[static_cast<unsigned>(decision)];
    }
    enum class Outcome : unsigned { Published = 1, WorkerRejected, ServiceRejected, Shutdown,
        PublicationFailed, QueueRejected, TransactionRetired, NoLease, DispatchFailed, CloseRejected };
    struct Row {
        std::uint64_t id = 0;
        std::uint32_t operation = 0;
        std::uint64_t admitted = 0, submit_attempt = 0;
        DatabaseWorkerTiming worker{};
        std::uint64_t taken = 0, settlement_end = 0;
        int worker_error = 0;
        unsigned worker_error_phase = 0;
        bool published = false, settlement_ok = true, queue_accepted = false;
        Outcome outcome = Outcome::Published;
        DatabaseWorkerTiming classification{};
        std::uint64_t classification_submit = 0;
        DatabaseObservationKey pool{}, transaction{};
        TaskObservationKey origin{};
        std::uint64_t lease_slot = 0, lease_generation = 0;
        std::uint64_t classification_lease_slot = 0, classification_lease_generation = 0;
        std::uint64_t statement_id = 0, parameter_count = 0;
        std::uint64_t native_attempt_count = 0, native_active_wall_ns = 0,
            native_active_cpu_ns = 0, parked_ns = 0;
        std::uint64_t admission_turn=0, admission_deadline_remaining=0, admission_occupancy_remaining=0;
        std::uint64_t completion_turn=0, completion_deadline_remaining=0, completion_occupancy_remaining=0;
        std::uint64_t offered_turn=0;
        unsigned admission_phase=0, admission_decision=0, completion_phase=0;
        bool admission_episode=false;
        unsigned pool_block_mask=0;
        bool pool_sampled=false;
        std::size_t pool_available=0, pool_leased=0, pool_cleanup_pending=0;
    };
    explicit DatabaseTaskTimeline(std::size_t capacity = 262144) {
        const char* path = std::getenv("VJ_CPP_DATABASE_TASK_TIMELINE_FILE");
        if (!path || !*path) return;
#if defined(_WIN32)
        invalid("enabled observation is not qualified on Windows");
#else
        if (!capacity || capacity > 1048576) invalid("invalid record capacity");
        const char* mode = std::getenv("VJ_CPP_DATABASE_TASK_TIMELINE_MODE");
        if (mode && *mode && std::strcmp(mode, "full") && std::strcmp(mode, "windows"))
            invalid("invalid observation mode");
        const auto origin = monotonic();
        if (mode && !std::strcmp(mode, "windows")) {
            windows_ = std::make_unique<WindowCollector>(origin, 1'000'000'000, WindowCollector::max_windows);
            if (windows_->error() != WindowCollector::Error::None) invalid("invalid window configuration");
        } else { rows_.reserve(capacity); capacity_ = capacity; }
        const int fd = ::open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NONBLOCK, 0600);
        struct stat status{};
        if (fd < 0 || ::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode))
            invalid("timeline requires an available regular file");
        file_ = ::fdopen(fd, "a");
        if (!file_) invalid("timeline stream creation failed");
        static std::atomic<std::uint64_t> next{1};
        epoch_ = next.fetch_add(1, std::memory_order_relaxed);
        if (!epoch_ || epoch_ == UINT64_MAX) invalid("epoch exhausted");
        std::lock_guard output_lock(output_mutex());
        if (windows_) {
            if (std::fprintf(file_, "{\"schema\":6,\"event\":\"service_open\",\"pid\":%ld,\"epoch\":%llu,\"clockNs\":%llu,\"windowWidthNs\":%llu,\"windowCount\":%zu,\"payloadBytes\":%zu,\"slowThresholdNs\":%llu,\"bucketBy\":\"settlementEndNs\",\"fullJobLedger\":false,\"workerCpuScope\":\"finalNativeAttempt\"}\n",
                static_cast<long>(::getpid()), u(epoch_), u(origin), u(windows_->width_ns()),
                windows_->windows().size(), windows_->payload_bytes(), u(WindowCollector::slow_threshold_ns)) < 0 || std::fflush(file_) != 0)
                invalid("opening window record write failed");
            return;
        }
        if (std::fprintf(file_, "{\"schema\":5,\"event\":\"service_open\",\"pid\":%ld,\"epoch\":%llu,\"clockNs\":%llu,\"capacity\":%zu}\n",
            static_cast<long>(::getpid()), u(epoch_), u(origin), capacity_) < 0 || std::fflush(file_) != 0)
            invalid("opening record write failed");
#endif
    }
    ~DatabaseTaskTimeline() noexcept {
        if (!enabled()) return;
        std::lock_guard output_lock(output_mutex());
        if (std::fprintf(file_, "{\"schema\":%u,\"event\":\"owner_retirement_complete\",\"scope\":\"observed acknowledgements; cleanup success unknown\",\"epoch\":%llu,\"admitted\":%llu,\"retired\":%llu,\"complete\":%s}\n",
            windows_ ? 6u : 5u, u(epoch_), u(retirement_admitted_), u(retirement_retired_),
            retirement_admitted_ == retirement_retired_ ? "true" : "false") < 0)
            invalid("retirement completion write failed");
        write_statements();
        if (windows_) { write_windows(); return; }
        for (const auto& r : rows_) {
            if (std::fprintf(file_, "{\"schema\":5,\"event\":\"job\",\"epoch\":%llu,\"id\":%llu,\"operation\":%u,\"admittedNs\":%llu,\"submitAttemptNs\":%llu,\"workerStartNs\":%llu,\"workerEndNs\":%llu,\"workerCpuNs\":%llu,\"resultTakenNs\":%llu,\"settlementEndNs\":%llu,\"workerError\":%d,\"outcome\":%u,\"queueAccepted\":%s,\"phaseMask\":%u,\"published\":%s,\"settlementOk\":%s,\"classificationSubmitAttemptNs\":%llu,\"classificationStartNs\":%llu,\"classificationEndNs\":%llu,\"classificationCpuNs\":%llu",
                u(epoch_), u(r.id), r.operation, u(r.admitted), u(r.submit_attempt),
                u(r.worker.start), u(r.worker.end), u(r.worker.cpu), u(r.taken),
                u(r.settlement_end), r.worker_error, static_cast<unsigned>(r.outcome),
                r.queue_accepted ? "true" : "false", mask(r), r.published ? "true" : "false",
                r.settlement_ok ? "true" : "false", u(r.classification_submit), u(r.classification.start), u(r.classification.end), u(r.classification.cpu)) < 0) invalid("job record write failed");
            write_identity(r);
            if(std::fprintf(file_,",\"poolObservationSchema\":1,\"poolObservationSampled\":%s,\"poolBlockMask\":%u,\"poolAvailable\":%zu,\"poolLeased\":%zu,\"poolCleanupPending\":%zu",
                r.pool_sampled?"true":"false",r.pool_block_mask,r.pool_available,r.pool_leased,r.pool_cleanup_pending)<0)
                invalid("pool observation write failed");
            if (std::fprintf(file_, ",\"admissionObservationSchema\":2,\"admissionEpisode\":%s,\"admissionTurnId\":%llu,\"admissionPhase\":%u,\"admissionDecision\":%u,\"admissionDeadlineRemainingNs\":%llu,\"admissionOccupancyRemainingNs\":%llu,\"completionTurnId\":%llu,\"completionPhase\":%u,\"completionDeadlineRemainingNs\":%llu,\"completionOccupancyRemainingNs\":%llu,\"offeredTurnId\":%llu",
                r.admission_episode?"true":"false",u(r.admission_turn),r.admission_phase,r.admission_decision,u(r.admission_deadline_remaining),
                u(r.admission_occupancy_remaining),u(r.completion_turn),r.completion_phase,
                u(r.completion_deadline_remaining),u(r.completion_occupancy_remaining),u(r.offered_turn)) < 0)
                invalid("admission observation write failed");
            if (std::fprintf(file_, "}\n") < 0) invalid("job closure write failed");
        }
        if (std::fprintf(file_, "{\"schema\":5,\"event\":\"service_complete\",\"epoch\":%llu,\"admitted\":%llu,\"retired\":%llu,\"recorded\":%zu,\"dropped\":%llu,\"continuationDecisionSchema\":1,\"continuationDecisions\":[%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu],\"complete\":%s}\n",
            u(epoch_), u(admitted_), u(retired_), rows_.size(), u(dropped_),
            u(continuations_[0]),u(continuations_[1]),u(continuations_[2]),u(continuations_[3]),
            u(continuations_[4]),u(continuations_[5]),u(continuations_[6]),u(continuations_[7]),u(continuations_[8]),
            admitted_ == retired_ && !dropped_ && !settlement_failures_ && !registry_failed_ && retirement_admitted_ == retirement_retired_ ? "true" : "false") < 0 || std::fclose(file_) != 0)
            invalid("completion record write failed");
    }
    DatabaseTaskTimeline(const DatabaseTaskTimeline&) = delete;
    DatabaseTaskTimeline& operator=(const DatabaseTaskTimeline&) = delete;
    bool enabled() const noexcept { return file_ != nullptr; }
    DatabaseObservationKey accepted_identity(const Row& row) const noexcept {
        return enabled() && row.id ? DatabaseObservationKey{epoch_, row.id} : DatabaseObservationKey{};
    }
    std::optional<DatabaseStatementRegistry::Reservation> prepare_statement(std::string_view sql) noexcept {
        if (!enabled()) return {};
        DatabaseStatementRegistry::Error error{};
        auto candidate = statements_.prepare(sql, error);
        if (!candidate) registry_failed_ = true;
        return candidate;
    }
    void admit_retirement() noexcept { if (enabled()) increment(retirement_admitted_); }
    template<class Owner>
    void retire_owner(const Owner& owner, std::uint64_t observed) noexcept {
        if (!enabled() || !owner.observation.available()) invalid("retirement observation has no accepted owner");
        if (!observed || !owner.cleanup_requested || owner.cleanup_requested > observed)
            invalid("retirement observation has invalid cleanup interval");
        if ((owner.lease_generation != 0) != (owner.lease_bound != 0) ||
            (owner.lease_bound && (!owner.writer_granted || owner.writer_granted > owner.lease_bound)) ||
            (owner.writer_granted && (!owner.writer_requested || owner.writer_requested > owner.writer_granted)))
            invalid("writer observation phases are inconsistent");
        // The permit is already released. Stream I/O is opt-in diagnostic cost.
        std::lock_guard output_lock(output_mutex());
        if (std::fprintf(file_, "{\"schema\":%u,\"event\":\"owner_retirement_observed\",\"cleanupOutcome\":\"unobserved\",\"epoch\":%llu,\"ownerEpoch\":%llu,\"ownerJobId\":%llu,\"ownerOperation\":%u,\"poolEpoch\":%llu,\"poolJobId\":%llu,\"writerRequestedNs\":%llu,\"writerGrantObservedNs\":%llu,\"leaseBoundNs\":%llu,\"leaseSlot\":%llu,\"leaseGeneration\":%llu,\"cleanupRequestedNs\":%llu,\"nativeRetirementObservedNs\":%llu,\"hadNativeLease\":%s}\n",
            windows_ ? 6u : 5u, u(epoch_), u(owner.observation.epoch), u(owner.observation.job), owner.observed_operation,
            u(owner.observed_pool.epoch), u(owner.observed_pool.job), u(owner.writer_requested),
            u(owner.writer_granted), u(owner.lease_bound), u(owner.lease_slot), u(owner.lease_generation),
            u(owner.cleanup_requested), u(observed), owner.receipt ? "true" : "false") < 0)
            invalid("owner retirement record write failed");
        if (std::fflush(file_) != 0) invalid("owner retirement record flush failed");
        increment(retirement_retired_);
    }
    void stamp(std::uint64_t& target) const noexcept { if (enabled()) target = monotonic(); }
    void admit(Row& row, std::uint64_t id, std::uint32_t operation) noexcept {
        if (!enabled()) return;
        row.id = id; row.operation = operation; row.admitted = monotonic(); increment(admitted_);
    }
    void retire(const Row& row) noexcept {
        if (!enabled()) return;
        if (!row.id || !row.admitted || !row.settlement_end) invalid("missing terminal identity/time");
        std::uint64_t previous = row.admitted;
        for (auto time : {row.submit_attempt, row.worker.start, row.worker.end, row.taken, row.settlement_end}) {
            if (!time) continue;
            if (time < previous) invalid("job timestamps are not ordered");
            previous = time;
        }
        if ((row.worker.start != 0) != (row.worker.end != 0) ||
            (row.worker.start && (!row.submit_attempt || !row.taken || !row.queue_accepted)) ||
            (!row.worker.start && (row.worker.cpu || row.taken || row.queue_accepted))) invalid("incomplete worker interval");
        increment(retired_);
        if (!row.settlement_ok) increment(settlement_failures_);
        if (windows_) {
            const auto error = windows_->observe(row);
            if (error != WindowCollector::Error::None && error != WindowCollector::Error::HorizonExhausted)
                invalid("window observation rejected");
            return;
        }
        if (rows_.size() < capacity_) rows_.push_back(row);
        else increment(dropped_);
    }
    static std::uint64_t monotonic() noexcept { return clock(false); }
    static std::uint64_t thread_cpu() noexcept { return clock(true); }
    [[noreturn]] static void invalid(const char* message) noexcept {
        std::fprintf(stderr, "C++ database task timeline invalid: %s\n", message); std::abort();
    }
private:
    std::array<std::uint64_t, static_cast<unsigned>(ContinuationDecision::Count)> continuations_{};
    // Timelines can share an append file through distinct FILE streams. Hold
    // this process-wide lock through a complete record/batch and its flush.
    static std::mutex& output_mutex() noexcept { static std::mutex mutex; return mutex; }
    using WindowCollector = DatabaseTaskWindowCollector<Row>;
    void write_statements() const noexcept {
        if (!statements_.complete()) invalid("SQL registry has an active admission");
        const unsigned schema = windows_ ? 6 : 5;
        for (const auto& [sql, id] : statements_.entries()) {
            if (std::fprintf(file_, "{\"schema\":%u,\"event\":\"statement\",\"epoch\":%llu,\"id\":%llu,\"sqlHex\":\"",
                schema, u(epoch_), u(id)) < 0) invalid("SQL registry record write failed");
            for (unsigned char byte : sql)
                if (std::fprintf(file_, "%02x", static_cast<unsigned>(byte)) < 0)
                    invalid("SQL registry bytes write failed");
            if (std::fprintf(file_, "\"}\n") < 0) invalid("SQL registry record closure failed");
        }
        if (std::fprintf(file_, "{\"schema\":%u,\"event\":\"statement_registry_complete\",\"epoch\":%llu,\"statements\":%zu,\"sqlBytes\":%zu,\"statementLimit\":4096,\"byteLimit\":8388608,\"complete\":%s}\n",
            schema, u(epoch_), statements_.entries().size(), statements_.bytes(),
            registry_failed_ ? "false" : "true") < 0) invalid("SQL registry completion write failed");
    }
    void write_identity(const Row& r) const noexcept {
        if (std::fprintf(file_, ",\"requestOriginSchema\":1,\"requestOwner\":%llu,\"requestId\":%llu",
            u(r.origin.owner), u(r.origin.request)) < 0) invalid("request origin write failed");
        if (std::fprintf(file_, ",\"workerAttemptsSchema\":1,\"nativeAttemptCount\":%llu,\"nativeActiveWallNs\":%llu,\"nativeActiveCpuNs\":%llu,\"parkedNs\":%llu",
            u(r.native_attempt_count), u(r.native_active_wall_ns), u(r.native_active_cpu_ns), u(r.parked_ns)) < 0)
            invalid("worker attempt totals write failed");
        if (std::fprintf(file_, ",\"identitySchema\":1,\"poolEpoch\":%llu,\"poolJobId\":%llu,\"transactionEpoch\":%llu,\"transactionJobId\":%llu,\"leaseSlot\":%llu,\"leaseGeneration\":%llu,\"classificationLeaseSlot\":%llu,\"classificationLeaseGeneration\":%llu",
            u(r.pool.epoch), u(r.pool.job), u(r.transaction.epoch), u(r.transaction.job),
            u(r.lease_slot), u(r.lease_generation), u(r.classification_lease_slot),
            u(r.classification_lease_generation)) < 0) invalid("job identity write failed");
        if (std::fprintf(file_, ",\"statementId\":%llu,\"parameterCount\":%llu",
            u(r.statement_id), u(r.parameter_count)) < 0) invalid("job SQL identity write failed");
        // Optional extension to full rows and window exemplars; zero is unknown.
        if (std::fprintf(file_, ",\"nativeErrorPhaseSchema\":1,\"workerErrorPhase\":%u",
            r.worker_error_phase) < 0) invalid("native error phase write failed");
    }

    void write_counts(const WindowCollector::Counts& counts) const noexcept {
        if (std::fprintf(file_, "\"jobs\":%llu,\"workerJobs\":%llu,\"published\":%llu,\"settlementFailures\":%llu,\"workerErrors\":%llu,\"outcomes\":[",
            u(counts.jobs), u(counts.worker_jobs), u(counts.published), u(counts.settlement_failures), u(counts.worker_errors)) < 0)
            invalid("window counts write failed");
        for (std::size_t i = 0; i < counts.outcomes.size(); ++i)
            if (std::fprintf(file_, "%s%llu", i ? "," : "", u(counts.outcomes[i])) < 0)
                invalid("window outcomes write failed");
        if (std::fprintf(file_, "]") < 0) invalid("window counts closure failed");
    }
    void write_windows() noexcept {
        const auto windows = windows_->windows();
        for (std::size_t index = 0; index < windows.size(); ++index) {
            const auto& window = windows[index];
            if (!window.counts.jobs) continue; // Empty windows are implicit in the declared horizon.
            if (std::fprintf(file_, "{\"schema\":6,\"event\":\"window\",\"epoch\":%llu,\"index\":%zu,", u(epoch_), index) < 0)
                invalid("window record write failed");
            write_counts(window.counts);
            if (std::fprintf(file_, ",\"statistics\":[") < 0) invalid("window statistics write failed");
            for (std::size_t phase = 0; phase < window.statistics.size(); ++phase) {
                const auto& stats = window.statistics[phase];
                const auto& r = stats.maximum_job;
                if (std::fprintf(file_, "%s{\"samples\":%llu,\"sumNs\":%llu,\"minimumNs\":%llu,\"maximumNs\":%llu,\"slowSamples\":%llu,\"maximumJob\":",
                    phase ? "," : "", u(stats.samples), u(stats.sum_ns), u(stats.minimum_ns), u(stats.maximum_ns), u(stats.slow_samples)) < 0)
                    invalid("window statistics write failed");
                if (!stats.samples) {
                    if (std::fprintf(file_, "null}") < 0) invalid("empty statistic write failed");
                    continue;
                }
                if (std::fprintf(file_, "{\"id\":%llu,\"operation\":%u,\"admittedNs\":%llu,\"submitAttemptNs\":%llu,\"workerStartNs\":%llu,\"workerEndNs\":%llu,\"workerCpuNs\":%llu,\"resultTakenNs\":%llu,\"settlementEndNs\":%llu,\"workerError\":%d,\"outcome\":%u,\"queueAccepted\":%s,\"published\":%s,\"settlementOk\":%s,\"classificationSubmitAttemptNs\":%llu,\"classificationStartNs\":%llu,\"classificationEndNs\":%llu,\"classificationCpuNs\":%llu",
                    u(r.id), r.operation, u(r.admitted), u(r.submit_attempt), u(r.worker.start), u(r.worker.end), u(r.worker.cpu), u(r.taken), u(r.settlement_end), r.worker_error,
                    static_cast<unsigned>(r.outcome), r.queue_accepted ? "true" : "false", r.published ? "true" : "false", r.settlement_ok ? "true" : "false", u(r.classification_submit), u(r.classification.start), u(r.classification.end), u(r.classification.cpu)) < 0)
                    invalid("maximum job write failed");
                write_identity(r);
                if (std::fprintf(file_, "}}") < 0) invalid("maximum job closure failed");
            }
            if (std::fprintf(file_, "]}\n") < 0) invalid("window closure write failed");
        }
        const bool counted = admitted_ == retired_ && windows_->global_counts().jobs == retired_;
        const bool retained = windows_->error() == WindowCollector::Error::None;
        if (std::fprintf(file_, "{\"schema\":6,\"event\":\"service_complete\",\"epoch\":%llu,\"admitted\":%llu,\"retired\":%llu,\"overflowJobs\":%llu,\"allJobsCounted\":%s,\"allWindowsRetained\":%s,\"fullJobLedger\":false,\"complete\":%s,",
            u(epoch_), u(admitted_), u(retired_), u(windows_->overflow_jobs()), counted ? "true" : "false", retained ? "true" : "false",
            counted && retained && !settlement_failures_ && !registry_failed_ && retirement_admitted_ == retirement_retired_ ? "true" : "false") < 0)
            invalid("window completion write failed");
        write_counts(windows_->global_counts());
        if (std::fprintf(file_, "}\n") < 0 || std::fclose(file_) != 0) invalid("window completion closure failed");
    }
    static unsigned mask(const Row& r) noexcept {
        return (r.admitted ? 1u : 0u) | (r.submit_attempt ? 2u : 0u) |
            (r.worker.start ? 4u : 0u) | (r.worker.end ? 8u : 0u) |
            (r.taken ? 16u : 0u) | (r.settlement_end ? 32u : 0u);
    }
    static unsigned long long u(std::uint64_t value) noexcept { return static_cast<unsigned long long>(value); }
    static void increment(std::uint64_t& value) noexcept {
        if (value == UINT64_MAX) invalid("counter overflow");
        ++value;
    }
    static std::uint64_t clock(bool cpu) noexcept {
#if defined(_WIN32)
        (void)cpu; invalid("clock is not qualified on Windows");
#else
        timespec t{};
        if (::clock_gettime(cpu ? CLOCK_THREAD_CPUTIME_ID : CLOCK_MONOTONIC, &t) != 0 ||
            t.tv_sec < 0 || t.tv_nsec < 0 || t.tv_nsec >= 1000000000 ||
            static_cast<std::uint64_t>(t.tv_sec) > (UINT64_MAX - t.tv_nsec) / 1000000000)
            invalid("clock read failed");
        return static_cast<std::uint64_t>(t.tv_sec) * 1000000000 + t.tv_nsec;
#endif
    }
    FILE* file_ = nullptr;
    std::vector<Row> rows_;
    std::unique_ptr<WindowCollector> windows_;
    std::size_t capacity_ = 0;
    std::uint64_t epoch_ = 0, admitted_ = 0, retired_ = 0, dropped_ = 0, settlement_failures_ = 0;
    DatabaseStatementRegistry statements_;
    bool registry_failed_ = false;
    std::uint64_t retirement_admitted_ = 0, retirement_retired_ = 0;
};
}
