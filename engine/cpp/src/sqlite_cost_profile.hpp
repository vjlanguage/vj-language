#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string_view>
#include "sqlite3.h"
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {

class SqliteCostProfile final {
public:
    enum class Phase : std::size_t { Prepare, Bind, Step, Decode, Finalize, Query, Execute, Reset, Close, Count };
    class Scope final {
    public:
        Scope(SqliteCostProfile* owner, Phase phase) noexcept
            : owner_(owner && owner->enabled() ? owner : nullptr), phase_(phase),
              start_(owner_ ? cpu_time() : 0) {}
        ~Scope() noexcept {
            if (!owner_) return;
            const auto end = cpu_time();
            if (end < start_) invalid("thread CPU clock decreased");
            owner_->add(phase_, end - start_);
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    private:
        SqliteCostProfile* owner_;
        Phase phase_;
        std::uint64_t start_;
    };

    SqliteCostProfile() noexcept {
        const char* path = std::getenv("VJ_CPP_SQLITE_COST_PROFILE_FILE");
        if (!path || !*path) return;
#if defined(_WIN32)
        invalid("thread CPU observation is not qualified on this platform");
#else
        descriptor_ = ::open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NONBLOCK, 0600);
        struct stat status{};
        if (descriptor_ < 0 || ::fstat(descriptor_, &status) != 0 || !S_ISREG(status.st_mode))
            invalid("profile requires an available regular file");
        static std::atomic<std::uint64_t> next_epoch{1};
        epoch_ = next_epoch.fetch_add(1, std::memory_order_relaxed);
        if (epoch_ == 0 || epoch_ == std::numeric_limits<std::uint64_t>::max())
            invalid("connection epoch exhausted");
        (void)cpu_time();
        char record[192];
        const int length = std::snprintf(record, sizeof(record),
            "{\"schema\":2,\"event\":\"connection_open\",\"pid\":%ld,\"epoch\":%llu}\n",
            static_cast<long>(::getpid()), static_cast<unsigned long long>(epoch_));
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record))
            invalid("opening record is invalid");
        write_record(record, static_cast<std::size_t>(length));
#endif
    }
    ~SqliteCostProfile() noexcept {
        if (!enabled()) return;
#if !defined(_WIN32)
        constexpr std::array names{"prepare", "bind", "step", "decode", "finalize", "query", "execute", "reset", "close"};
        char record[16384];
        int length = std::snprintf(record, sizeof(record),
            "{\"schema\":2,\"event\":\"connection_complete\",\"pid\":%ld,\"epoch\":%llu,\"phases\":{",
            static_cast<long>(::getpid()), static_cast<unsigned long long>(epoch_));
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record))
            invalid("completion record is invalid");
        std::size_t used = static_cast<std::size_t>(length);
        for (std::size_t i = 0; i < names.size(); ++i) {
            length = std::snprintf(record + used, sizeof(record) - used,
                "%s\"%s\":{\"calls\":%llu,\"cpuNs\":%llu}", i ? "," : "", names[i],
                static_cast<unsigned long long>(calls_[i]), static_cast<unsigned long long>(cpu_[i]));
            if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record) - used)
                invalid("completion record is too large");
            used += static_cast<std::size_t>(length);
        }
        length = std::snprintf(record + used, sizeof(record) - used,
            "},\"statementWork\":{\"runs\":%llu,\"reprepares\":%llu,\"fullScanSteps\":%llu,\"sorts\":%llu,\"vmSteps\":%llu},\"statementShapes\":[",
            static_cast<unsigned long long>(work_[0]), static_cast<unsigned long long>(work_[1]),
            static_cast<unsigned long long>(work_[2]), static_cast<unsigned long long>(work_[3]),
            static_cast<unsigned long long>(work_[4]));
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record) - used)
            invalid("statement work record is too large");
        used += static_cast<std::size_t>(length);
        for (std::size_t i = 0; i < shape_count_; ++i) {
            const auto& shape = shapes_[i];
            length = std::snprintf(record + used, sizeof(record) - used,
                "%s{\"hash\":%llu,\"runs\":%llu,\"reprepares\":%llu,\"fullScanSteps\":%llu,\"sorts\":%llu,\"vmSteps\":%llu}",
                i ? "," : "", static_cast<unsigned long long>(shape.hash),
                static_cast<unsigned long long>(shape.work[0]),
                static_cast<unsigned long long>(shape.work[1]),
                static_cast<unsigned long long>(shape.work[2]),
                static_cast<unsigned long long>(shape.work[3]),
                static_cast<unsigned long long>(shape.work[4]));
            if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record) - used)
                invalid("statement shape record is too large");
            used += static_cast<std::size_t>(length);
        }
        length = std::snprintf(record + used, sizeof(record) - used,
            "],\"statementShapesDropped\":%llu}\n",
            static_cast<unsigned long long>(shapes_dropped_));
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof(record) - used)
            invalid("statement shape trailer is too large");
        used += static_cast<std::size_t>(length);
        write_record(record, used);
        if (::close(descriptor_) != 0) invalid("profile close failed");
#endif
    }
    SqliteCostProfile(const SqliteCostProfile&) = delete;
    SqliteCostProfile& operator=(const SqliteCostProfile&) = delete;
    [[nodiscard]] bool enabled() const noexcept { return descriptor_ >= 0; }
    void observe_statement(sqlite3_stmt* statement) noexcept {
        if (!enabled() || !statement) return;
        constexpr std::array counters{SQLITE_STMTSTATUS_RUN, SQLITE_STMTSTATUS_REPREPARE,
            SQLITE_STMTSTATUS_FULLSCAN_STEP, SQLITE_STMTSTATUS_SORT, SQLITE_STMTSTATUS_VM_STEP};
        std::array<std::uint64_t, counters.size()> observed{};
        for (std::size_t i=0; i<counters.size(); ++i) {
            const int value=sqlite3_stmt_status(statement,counters[i],1);
            if (value<0 || static_cast<std::uint64_t>(value)>std::numeric_limits<std::uint64_t>::max()-work_[i])
                invalid("statement work counter overflow");
            observed[i] = static_cast<std::uint64_t>(value);
            work_[i] += observed[i];
        }
        const auto* sql = sqlite3_sql(statement);
        const auto hash = sql_shape_hash(sql ? std::string_view(sql) : std::string_view{});
        std::size_t slot = shape_count_;
        for (std::size_t i = 0; i < shape_count_; ++i)
            if (shapes_[i].hash == hash) { slot = i; break; }
        if (slot == shape_count_) {
            if (shape_count_ == shapes_.size()) {
                if (shapes_dropped_ == std::numeric_limits<std::uint64_t>::max())
                    invalid("statement shape drop counter overflow");
                ++shapes_dropped_;
                return;
            }
            shapes_[shape_count_].hash = hash;
            ++shape_count_;
        }
        for (std::size_t i = 0; i < counters.size(); ++i) {
            if (observed[i] > std::numeric_limits<std::uint64_t>::max() - shapes_[slot].work[i])
                invalid("statement shape counter overflow");
            shapes_[slot].work[i] += observed[i];
        }
    }
private:
    struct StatementShape {
        std::uint64_t hash = 0;
        std::array<std::uint64_t, 5> work{};
    };
    static constexpr std::size_t max_statement_shapes = 64;
    static std::uint64_t sql_shape_hash(std::string_view sql) noexcept {
        // Bounded diagnostic identity only; SQL text is never emitted.
        std::uint64_t hash = 1469598103934665603ULL;
        for (const unsigned char byte : sql) { hash ^= byte; hash *= 1099511628211ULL; }
        return hash;
    }
#if !defined(_WIN32)
    void write_record(const char* data, std::size_t size) noexcept {
        const auto written = ::write(descriptor_, data, size);
        if (written < 0 || static_cast<std::size_t>(written) != size)
            invalid("profile record write failed or was incomplete");
    }
#endif
    [[noreturn]] static void invalid(const char* message) noexcept {
        std::fprintf(stderr, "C++ SQLite cost profile invalid: %s\n", message);
        std::abort();
    }
    static std::uint64_t cpu_time() noexcept {
#if defined(_WIN32)
        invalid("thread CPU observation is not qualified on this platform");
#else
        struct timespec time{};
        if (::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) != 0 || time.tv_sec < 0 ||
            time.tv_nsec < 0 || time.tv_nsec >= 1000000000 ||
            static_cast<std::uint64_t>(time.tv_sec) >
                (std::numeric_limits<std::uint64_t>::max() - time.tv_nsec) / 1000000000)
            invalid("thread CPU clock failed");
        return static_cast<std::uint64_t>(time.tv_sec) * 1000000000 + time.tv_nsec;
#endif
    }
    void add(Phase phase, std::uint64_t elapsed) noexcept {
        const auto i = static_cast<std::size_t>(phase);
        if (calls_[i] == std::numeric_limits<std::uint64_t>::max() ||
            elapsed > std::numeric_limits<std::uint64_t>::max() - cpu_[i])
            invalid("profile counter overflow");
        ++calls_[i]; cpu_[i] += elapsed;
    }
    int descriptor_ = -1;
    std::uint64_t epoch_ = 0;
    std::array<std::uint64_t, static_cast<std::size_t>(Phase::Count)> calls_{};
    std::array<std::uint64_t, static_cast<std::size_t>(Phase::Count)> cpu_{};
    std::array<std::uint64_t,5> work_{};
    std::array<StatementShape, max_statement_shapes> shapes_{};
    std::size_t shape_count_ = 0;
    std::uint64_t shapes_dropped_ = 0;
};

} // namespace vj::engine::cpp
