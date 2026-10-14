// Qualify external observation semantics; no timing is a VJ performance result.
#include <cerrno>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>

struct ConcurrentSync {
    int fd;
    std::atomic<bool> go{false};
    std::atomic<int> failures{0};
};
void* sync_worker(void* pointer) {
    auto& state = *static_cast<ConcurrentSync*>(pointer);
    while (!state.go.load(std::memory_order_acquire)) sched_yield();
    for (int i = 0; i < 50; ++i)
        if (fsync(state.fd)) state.failures.fetch_add(1, std::memory_order_relaxed);
    return nullptr;
}

int main() {
    const char* root = std::getenv("VJBLOG_ROOT");
    if (!root) return 1;
    char path[PATH_MAX]{};
    const int n = std::snprintf(path, sizeof(path), "%s/data/vjblog.db", root);
    if (n < 0 || static_cast<std::size_t>(n) >= sizeof(path)) return 2;
    const int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return 3;
    errno = EDOM;
    const auto written = pwrite(fd, "VJIO", 4, 0);
    const int write_error = errno;
    errno = ERANGE;
    const int synced = fsync(fd);
    const int sync_error = errno;
    char data[4]{};
    const auto read = pread(fd, data, sizeof(data), 0);
    if (close(fd)) return 4;
    const int readonly = open(path, O_RDONLY);
    if (readonly < 0) return 5;
    errno = 0;
    const auto rejected = pwrite(readonly, "BAD!", 4, 0);
    const int rejected_error = errno;
    if (close(readonly)) return 6;
    const int shared = open(path, O_RDWR);
    if (shared < 0) return 8;
    ConcurrentSync concurrent{shared};
    pthread_t workers[4];
    for (auto& worker : workers)
        if (pthread_create(&worker, nullptr, sync_worker, &concurrent)) std::abort();
    concurrent.go.store(true, std::memory_order_release);
    for (auto& worker : workers)
        if (pthread_join(worker, nullptr)) std::abort();
    char after[4]{};
    const auto after_read = pread(shared, after, sizeof(after), 0);
    if (close(shared)) return 9;
    const bool matches = read == 4 && !std::memcmp(data, "VJIO", 4) &&
        after_read == 4 && !std::memcmp(after, "VJIO", 4);
    std::printf("{\"writeResult\":%lld,\"writeErrno\":%d,\"syncResult\":%d,\"syncErrno\":%d,"
                "\"rejectedResult\":%lld,\"rejectedErrno\":%d,\"contentMatches\":%s,\"concurrentFailures\":%d}\n",
                static_cast<long long>(written), write_error, synced, sync_error,
                static_cast<long long>(rejected), rejected_error,
                matches ? "true" : "false", concurrent.failures.load());
    return written == 4 && synced == 0 && rejected == -1 && rejected_error == EBADF &&
           matches && concurrent.failures.load() == 0 ? 0 : 7;
}
