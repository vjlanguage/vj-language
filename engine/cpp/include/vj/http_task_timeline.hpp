#pragma once
#include "vj/task_observation_key.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <string_view>
#include <string>
#include <optional>
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
// Optional owner-thread diagnostics. Response handoff is not client receipt.
class HttpTaskTimeline final {
public:
    HttpTaskTimeline() {
        const char* path = std::getenv("VJ_CPP_HTTP_TASK_TIMELINE_FILE");
        if (!path || !*path) return;
#if defined(_WIN32)
        invalid("enabled HTTP observation is not qualified on Windows");
#else
        std::lock_guard lock(output_mutex());
        // First use creates a fresh file. Later dispatchers in this process may
        // share only that same inode, never a previous process's appended ledger.
        static std::optional<LedgerIdentity> ledger;
        if (ledger && ledger->path != path) invalid("HTTP timeline path changed within this process");
        const int flags = O_WRONLY | O_APPEND | O_CLOEXEC | O_NONBLOCK;
        const int fd = ::open(path, flags | (ledger ? 0 : O_CREAT | O_EXCL), 0600);
        struct ScopedFd {
            int value;
            ~ScopedFd() { if (value >= 0) ::close(value); }
        } fd_owner{fd};
        struct stat status{};
        if (fd < 0 || ::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode)) invalid("HTTP timeline requires a fresh regular file");
        if (ledger && (ledger->device != status.st_dev || ledger->inode != status.st_ino))
            invalid("HTTP timeline inode changed within this process");
        if (!ledger) ledger.emplace(LedgerIdentity{path, status.st_dev, status.st_ino});
        file_ = ::fdopen(fd, "a");
        if (!file_) invalid("HTTP timeline stream creation failed");
        fd_owner.value = -1;
        static std::atomic<std::uint64_t> next{1};
        epoch_ = next.fetch_add(1, std::memory_order_relaxed);
        if (!epoch_ || epoch_ == UINT64_MAX) invalid("HTTP epoch exhausted");
        if (std::fprintf(file_, "{\"schema\":1,\"event\":\"dispatch_open\",\"pid\":%ld,\"epoch\":%llu,\"clockNs\":%llu}\n",
            static_cast<long>(::getpid()), u(epoch_), u(now())) < 0) invalid("HTTP opening write failed");
        flush();
#endif
    }
    ~HttpTaskTimeline() {
        if (!enabled()) return;
        std::lock_guard lock(output_mutex());
        if (std::fprintf(file_, "{\"schema\":1,\"event\":\"dispatch_complete\",\"epoch\":%llu,\"accepted\":%llu,\"retired\":%llu,\"complete\":%s}\n",
            u(epoch_), u(accepted_), u(retired_), accepted_ == retired_ ? "true" : "false") < 0 || std::fclose(file_) != 0)
            invalid("HTTP completion write failed");
    }
    HttpTaskTimeline(const HttpTaskTimeline&) = delete;
    HttpTaskTimeline& operator=(const HttpTaskTimeline&) = delete;
    bool enabled() const noexcept { return file_ != nullptr; }
    TaskObservationKey origin(std::uint64_t request) const noexcept {
        return enabled() ? TaskObservationKey{epoch_, request} : TaskObservationKey{};
    }
    std::uint64_t stamp() const noexcept { return enabled() ? now() : 0; }
    void begin(std::uint64_t request, std::uint64_t started, std::string_view method, std::string_view path) noexcept {
        if (!enabled()) return;
        if (!request || !started) invalid("HTTP admission has no identity or clock");
        std::lock_guard lock(output_mutex());
        if (std::fprintf(file_, "{\"schema\":1,\"event\":\"request_begin\",\"epoch\":%llu,\"requestId\":%llu,\"startedNs\":%llu,\"admittedNs\":%llu,\"methodHex\":\"",
            u(epoch_), u(request), u(started), u(now())) < 0) invalid("HTTP admission write failed");
        hex(method);
        if (std::fputs("\",\"pathHex\":\"", file_) < 0) invalid("HTTP path write failed");
        hex(path);
        if (std::fputs("\"}\n", file_) < 0) invalid("HTTP admission closure failed");
        increment(accepted_); flush();
    }
    void end(std::uint64_t request, unsigned status, bool aborted) noexcept {
        if (!enabled()) return;
        std::lock_guard lock(output_mutex());
        if (std::fprintf(file_, "{\"schema\":1,\"event\":\"request_end\",\"epoch\":%llu,\"requestId\":%llu,\"endedNs\":%llu,\"status\":%u,\"aborted\":%s,\"boundary\":\"handler retirement or successful transport handoff\"}\n",
            u(epoch_), u(request), u(now()), status, aborted ? "true" : "false") < 0) invalid("HTTP retirement write failed");
        increment(retired_); flush();
    }
private:
#if !defined(_WIN32)
    struct LedgerIdentity { std::string path; dev_t device; ino_t inode; };
#endif
    static unsigned long long u(std::uint64_t value) noexcept { return static_cast<unsigned long long>(value); }
    static std::mutex& output_mutex() noexcept { static std::mutex mutex; return mutex; }
    static void increment(std::uint64_t& value) noexcept {
        if (value == UINT64_MAX) invalid("HTTP counter exhausted");
        ++value;
    }
    [[noreturn]] static void invalid(const char* reason) noexcept {
        std::fprintf(stderr, "C++ HTTP task timeline invalid: %s\n", reason); std::abort();
    }
    static std::uint64_t now() noexcept {
#if defined(_WIN32)
        invalid("HTTP observation clock unavailable");
#else
        timespec time{};
        if (::clock_gettime(CLOCK_MONOTONIC, &time) != 0 || time.tv_sec < 0 || time.tv_nsec < 0 || time.tv_nsec >= 1'000'000'000)
            invalid("HTTP observation clock failed");
        const auto seconds = static_cast<std::uint64_t>(time.tv_sec);
        const auto nanos = static_cast<std::uint64_t>(time.tv_nsec);
        if (seconds > (UINT64_MAX - nanos) / 1'000'000'000) invalid("HTTP clock overflow");
        return seconds * 1'000'000'000 + nanos;
#endif
    }
    void hex(std::string_view value) noexcept {
        constexpr char digits[] = "0123456789abcdef";
        for (const unsigned char byte : value) {
            if (std::fputc(digits[byte >> 4], file_) == EOF || std::fputc(digits[byte & 15], file_) == EOF)
                invalid("HTTP string write failed");
        }
    }
    void flush() noexcept { if (std::fflush(file_) != 0) invalid("HTTP timeline flush failed"); }
    FILE* file_ = nullptr;
    std::uint64_t epoch_ = 0, accepted_ = 0, retired_ = 0;
};
} // namespace vj::engine::cpp
