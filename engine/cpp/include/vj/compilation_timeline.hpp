#pragma once

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif
#if defined(__APPLE__)
#include <mach/mach_time.h>
#endif

namespace vj::engine::cpp {

// Only the runtime owner admits and retires rows. Detached worker observations
// travel with the existing completion queue; no observer lock or load-time I/O
// is added to publication. Enabled diagnostics are never benchmark scores.
class CompilationTimeline final {
public:
    enum class Outcome : unsigned {
        Published = 1, CompileFailed, Redundant, AdmissionRejected,
        SubsetFailed, PromotionIneligible, Shutdown, InstallationFailed
    };
    struct Row {
        std::uint64_t id = 0;
        std::uint32_t root = 0, functions = 0, publication_attempts = 0;
        bool promotion = false;
        std::uint64_t prepare_start = 0, prepare_end = 0;
        std::uint64_t queued = 0, worker_start = 0, worker_end = 0;
        std::uint64_t publication_start = 0, publication_end = 0;
        std::uint64_t prepare_cpu_start = 0, prepare_cpu_end = 0, worker_cpu = 0;
        std::uint64_t publication_cpu = 0;
        Outcome outcome = Outcome::Published;
    };

    explicit CompilationTimeline(const char* environment_variable = "VJ_CPP_COMPILATION_TIMELINE_FILE",
        bool runtime_thread = false) : runtime_thread_(runtime_thread) {
        const char* path = std::getenv(environment_variable);
        if (path == nullptr || *path == '\0') return;
#if defined(_WIN32)
        invalid("enabled observation is not qualified on Windows");
#else
        rows_.reserve(capacity);
        // One compiler owner creates a fresh file. Reuse and competing owners
        // fail admission rather than interleave buffered records.
        const int fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NONBLOCK, 0600);
        struct stat status{};
        if (fd < 0 || ::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode))
            invalid("timeline requires a fresh exclusively owned regular file");
        file_ = ::fdopen(fd, "a");
        if (file_ == nullptr) invalid("timeline stream creation failed");
        pid_ = static_cast<long>(::getpid());
        static std::atomic<std::uint64_t> next{1};
        epoch_ = next.fetch_add(1, std::memory_order_relaxed);
        if (epoch_ == 0 || epoch_ == UINT64_MAX) invalid("epoch exhausted");
        if (std::fprintf(file_,
                "{\"schema\":2,\"event\":\"compiler_open\",\"pid\":%ld,\"epoch\":%llu,\"executionThread\":\"%s\",\"clock\":\"%s\",\"clockNs\":%llu,\"capacity\":%zu}\n",
                pid_, u(epoch_), runtime_thread_ ? "runtime" : "background", clock_name(), u(monotonic()), capacity) < 0 ||
            std::fflush(file_) != 0) invalid("opening record write failed");
#endif
    }
    ~CompilationTimeline() noexcept {
        if (!enabled()) return;
        for (const auto& r : rows_) {
            if (std::fprintf(file_,
                    "{\"schema\":2,\"event\":\"compilation\",\"pid\":%ld,\"epoch\":%llu,\"id\":%llu,\"root\":%u,\"promotion\":%s,\"functions\":%u,\"prepareStartNs\":%llu,\"prepareEndNs\":%llu,\"queuedNs\":%llu,\"compilationStartNs\":%llu,\"compilationEndNs\":%llu,\"publicationStartNs\":%llu,\"publicationEndNs\":%llu,\"prepareCpuNs\":%llu,\"compilationCpuNs\":%llu,\"publicationCpuNs\":%llu,\"publicationAttempts\":%u,\"outcome\":%u}\n",
                    pid_, u(epoch_), u(r.id), r.root, r.promotion ? "true" : "false", r.functions,
                    u(r.prepare_start), u(r.prepare_end), u(r.queued),
                    u(r.worker_start), u(r.worker_end), u(r.publication_start), u(r.publication_end),
                    u(r.prepare_cpu_end - r.prepare_cpu_start), u(r.worker_cpu),
                    u(r.publication_cpu), r.publication_attempts, static_cast<unsigned>(r.outcome)) < 0)
                invalid("row write failed");
        }
        if (std::fprintf(file_,
                "{\"schema\":2,\"event\":\"compiler_complete\",\"pid\":%ld,\"epoch\":%llu,\"admitted\":%llu,\"retired\":%llu,\"recorded\":%zu,\"dropped\":%llu,\"complete\":%s}\n",
                pid_, u(epoch_), u(admitted_), u(retired_), rows_.size(), u(dropped_),
                admitted_ == retired_ && dropped_ == 0 ? "true" : "false") < 0 ||
            std::fclose(file_) != 0) invalid("completion write failed");
    }
    CompilationTimeline(const CompilationTimeline&) = delete;
    CompilationTimeline& operator=(const CompilationTimeline&) = delete;

    [[nodiscard]] bool enabled() const noexcept { return file_ != nullptr; }
    Row admit(std::uint32_t root, bool promotion = false) noexcept {
        Row row{};
        if (!enabled()) return row;
        if (admitted_ == UINT64_MAX) invalid("admission counter overflow");
        row.id = ++admitted_;
        row.root = root;
        row.promotion = promotion;
        row.prepare_start = monotonic();
        row.prepare_cpu_start = thread_cpu();
        return row;
    }
    void prepared(Row& row, std::uint32_t functions) const noexcept {
        if (row.id == 0) return;
        row.functions = functions;
        row.prepare_cpu_end = thread_cpu();
        row.prepare_end = monotonic();
    }
    void retire(Row row, Outcome outcome) noexcept {
        if (row.id == 0) return;
        if (!row.prepare_start || !row.prepare_end || row.prepare_cpu_end < row.prepare_cpu_start)
            invalid("incomplete preparation");
        auto previous = row.prepare_start;
        for (auto time : {row.prepare_end, row.queued, row.worker_start, row.worker_end,
                         row.publication_start, row.publication_end}) {
            if (!time) continue;
            if (time < previous) invalid("timestamps are not ordered");
            previous = time;
        }
        if ((row.worker_start == 0) != (row.worker_end == 0) ||
            (row.worker_start && !row.queued) ||
            (row.publication_start == 0) != (row.publication_end == 0) ||
            (row.publication_start && !row.worker_end)) invalid("incomplete lifecycle");
        row.outcome = outcome;
        if (retired_ == UINT64_MAX) invalid("retirement counter overflow");
        ++retired_;
        if (rows_.size() < capacity) rows_.push_back(row);
        else ++dropped_;
    }
    static std::uint64_t monotonic() noexcept { return clock(false); }
    static std::uint64_t thread_cpu() noexcept { return clock(true); }

private:
    [[noreturn]] static void invalid(const char* message) noexcept {
        std::fprintf(stderr, "C++ compilation timeline invalid: %s\n", message);
        std::abort();
    }
    static unsigned long long u(std::uint64_t value) noexcept {
        return static_cast<unsigned long long>(value);
    }
    static const char* clock_name() noexcept {
#if defined(__APPLE__)
        return "mach_continuous_time_ns";
#else
        return "CLOCK_MONOTONIC";
#endif
    }
    static std::uint64_t clock(bool cpu) noexcept {
#if defined(_WIN32)
        (void)cpu;
        invalid("clock is not qualified on Windows");
#else
#if defined(__APPLE__)
        if (!cpu) {
            // Node 24.14.1's libuv uses this shared cross-process clock too.
            static const auto scale = [] {
                mach_timebase_info_data_t value{};
                if (::mach_timebase_info(&value) != KERN_SUCCESS || !value.numer || !value.denom)
                    invalid("timebase read failed");
                return value;
            }();
            const auto ticks = ::mach_continuous_time();
            if (ticks / scale.denom > UINT64_MAX / scale.numer)
                invalid("continuous clock overflow");
            const auto whole = (ticks / scale.denom) * scale.numer;
            const auto remainder = (ticks % scale.denom) * static_cast<std::uint64_t>(scale.numer) / scale.denom;
            if (whole > UINT64_MAX - remainder) invalid("continuous clock addition overflow");
            return whole + remainder;
        }
#endif
        timespec time{};
        if (::clock_gettime(cpu ? CLOCK_THREAD_CPUTIME_ID : CLOCK_MONOTONIC, &time) != 0 ||
            time.tv_sec < 0 || time.tv_nsec < 0 || time.tv_nsec >= 1000000000 ||
            static_cast<std::uint64_t>(time.tv_sec) > (UINT64_MAX - time.tv_nsec) / 1000000000)
            invalid("clock read failed");
        return static_cast<std::uint64_t>(time.tv_sec) * 1000000000 + time.tv_nsec;
#endif
    }
    static constexpr std::size_t capacity = 65536;
    std::FILE* file_ = nullptr;
    long pid_ = 0;
    bool runtime_thread_ = false;
    std::vector<Row> rows_;
    std::uint64_t epoch_ = 0, admitted_ = 0, retired_ = 0, dropped_ = 0;
};

} // namespace vj::engine::cpp
