// Qualify external observation semantics; no timing is a VJ performance result.
#include <cerrno>
#include <sqlite3.h>
#include <spawn.h>
#include <sys/wait.h>
#include <mach-o/dyld.h>
#include <chrono>
#include <thread>
#include <cstdint>
#include <initializer_list>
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

std::uint64_t monotonic_ns() {
    timespec now{};
    if (clock_gettime(CLOCK_MONOTONIC, &now)) std::abort();
    return static_cast<std::uint64_t>(now.tv_sec) * 1000000000 + now.tv_nsec;
}
using Fcntl = int(*)(int, int, ...);
struct LockQuery {
    Fcntl call;
    int fd;
    std::atomic<bool> go{false};
    std::atomic<int> failures{0};
};
void* query_worker(void* pointer) {
    auto& state = *static_cast<LockQuery*>(pointer);
    while (!state.go.load(std::memory_order_acquire)) sched_yield();
    for (int i = 0; i < 25; ++i) {
        struct flock query{};
        query.l_type = F_WRLCK; query.l_whence = SEEK_SET; query.l_start = 100; query.l_len = 10;
        errno = EDOM;
        if (state.call(state.fd, F_GETLK, &query) || query.l_type != F_UNLCK || errno != EDOM)
            state.failures.fetch_add(1, std::memory_order_relaxed);
    }
    return nullptr;
}
void qualify_fcntl(int fd, const char* path) {
    auto* vfs = sqlite3_vfs_find(nullptr);
    if (!vfs || vfs->iVersion < 3 || !vfs->xGetSystemCall) std::abort();
    const auto call = reinterpret_cast<Fcntl>(vfs->xGetSystemCall(vfs, "fcntl"));
    if (!call) std::abort();
    const int before = call(fd, F_GETFD, 0);
    if (before < 0 || call(fd, F_SETFD, before | FD_CLOEXEC)) std::abort();
    const int changed = call(fd, F_GETFD, 0);
    if (changed != (before | FD_CLOEXEC) || call(fd, F_SETFD, before)) std::abort();
    struct flock query{};
    query.l_type = F_WRLCK; query.l_whence = SEEK_SET; query.l_start = 100; query.l_len = 10;
    errno = EDOM;
    const int queried = call(fd, F_GETLK, &query); const int query_error = errno;
    if (queried || query.l_type != F_UNLCK || query.l_whence != SEEK_SET || query.l_start != 100 ||
        query.l_len != 10 || query.l_pid != 0) std::abort();
    const struct flock query_output = query;
    struct flock lock{};
    lock.l_type = F_WRLCK; lock.l_whence = SEEK_SET; lock.l_start = 100; lock.l_len = 10;
    if (call(fd, F_SETLK, &lock)) std::abort();
    lock.l_type = F_UNLCK;
    if (call(fd, F_SETLK, &lock)) std::abort();
    lock.l_type = 12345;
    errno = 0;
    const int rejected = call(fd, F_SETLK, &lock); const int rejection_error = errno;
    if (rejected != -1 || rejection_error != EINVAL) std::abort();
    errno = ERANGE;
    const int synced = call(fd, F_FULLFSYNC, 0); const int sync_error = errno;
    if (synced) std::abort();
    lock.l_type = F_WRLCK;
    if (call(fd, F_SETLKW, &lock)) std::abort();
    lock.l_type = F_UNLCK;
    if (call(fd, F_SETLK, &lock)) std::abort();
    char unrelated[PATH_MAX]{};
    const int n = std::snprintf(unrelated, sizeof(unrelated), "%s.unrelated", path);
    if (n<0 || static_cast<std::size_t>(n)>=sizeof(unrelated)) std::abort();
    const int unrelated_fd=open(unrelated, O_RDWR|O_CREAT|O_EXCL, 0600);
    if (unrelated_fd<0) std::abort();
    struct flock unrelated_query{};
    unrelated_query.l_type=F_WRLCK; unrelated_query.l_whence=SEEK_SET; unrelated_query.l_start=100; unrelated_query.l_len=10;
    errno=EDOM;
    const int unrelated_result=call(unrelated_fd, F_GETLK, &unrelated_query);
    const int unrelated_error=errno;
    if (unrelated_result || unrelated_error!=EDOM || unrelated_query.l_type!=F_UNLCK ||
        unrelated_query.l_whence!=SEEK_SET || unrelated_query.l_start!=100 || unrelated_query.l_len!=10 ||
        unrelated_query.l_pid!=0 || close(unrelated_fd) || unlink(unrelated)) std::abort();
    LockQuery state{call, fd};
    pthread_t workers[4];
    for (auto& worker : workers) if (pthread_create(&worker, nullptr, query_worker, &state)) std::abort();
    state.go.store(true, std::memory_order_release);
    for (auto& worker : workers) if (pthread_join(worker, nullptr)) std::abort();
    if (state.failures.load()) std::abort();

    // A fresh, uninstrumented child owns the conflicting POSIX process lock.
    int ready[2], release[2];
    if (pipe(ready) || pipe(release)) std::abort();
    char executable[PATH_MAX]{}; std::uint32_t size = sizeof(executable);
    if (_NSGetExecutablePath(executable, &size)) std::abort();
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) ||
        posix_spawn_file_actions_adddup2(&actions, release[0], STDIN_FILENO) ||
        posix_spawn_file_actions_adddup2(&actions, ready[1], STDOUT_FILENO)) std::abort();
    for (int pipe_fd : {ready[0], ready[1], release[0], release[1]})
        if (posix_spawn_file_actions_addclose(&actions, pipe_fd)) std::abort();
    if (posix_spawn_file_actions_addclose(&actions, fd)) std::abort();
    char hold[] = "--hold";
    char* child_argv[] = {executable, hold, const_cast<char*>(path), nullptr};
    char* child_env[] = {nullptr};
    pid_t child = -1;
    if (posix_spawn(&child, executable, &actions, nullptr, child_argv, child_env) ||
        posix_spawn_file_actions_destroy(&actions)) std::abort();
    if (close(ready[1]) || close(release[0])) std::abort();
    char signal = 0;
    if (read(ready[0], &signal, 1) != 1 || signal != 'R') std::abort();
    lock.l_type = F_WRLCK;
    errno = 0;
    const int contended = call(fd, F_SETLK, &lock); const int contention_error = errno;
    if (contended != -1 || (contention_error != EAGAIN && contention_error != EACCES)) std::abort();
    query.l_type = F_WRLCK;
    if (call(fd, F_GETLK, &query) || query.l_type != F_WRLCK || query.l_pid != child) std::abort();
    std::atomic<bool> started{false}, done{false};
    int blocking_result = -2, blocking_error = 0;
    std::uint64_t blocking_start = 0, blocking_end = 0;
    std::thread blocking([&] {
        started.store(true, std::memory_order_release);
        blocking_start = monotonic_ns();
        errno = EDOM;
        blocking_result = call(fd, F_SETLKW, &lock);
        blocking_error = errno;
        blocking_end = monotonic_ns();
        done.store(true, std::memory_order_release);
    });
    while (!started.load(std::memory_order_acquire)) sched_yield();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const bool waited = !done.load(std::memory_order_acquire);
    const auto release_clock = monotonic_ns();
    if (write(release[1], "U", 1) != 1) std::abort();
    blocking.join();
    int status = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
        !waited || blocking_result != 0 || blocking_error != EDOM ||
        !(blocking_start < release_clock && release_clock <= blocking_end)) std::abort();
    lock.l_type = F_UNLCK;
    if (call(fd, F_SETLK, &lock) || close(ready[0]) || close(release[1])) std::abort();
    std::printf("{\"fcntlGetFlags\":%d,\"fcntlSetFlags\":%d,\"queryResult\":%d,\"queryErrno\":%d,"
                "\"rejectedResult\":%d,\"rejectedErrno\":%d,\"fullSyncResult\":%d,\"fullSyncErrno\":%d,"
                "\"concurrentFailures\":%d,\"contendedResult\":%d,\"contendedErrno\":%d,\"blockingWaited\":%s,\"blockingResult\":%d,\"blockingErrno\":%d,\"releaseClockNs\":%llu,"
                "\"queryType\":%d,\"queryWhence\":%d,\"queryStart\":%lld,\"queryLength\":%lld,\"queryPid\":%d,\"unrelatedQueryResult\":%d,\"unrelatedQueryErrno\":%d}\n",
                before, changed, queried, query_error, rejected, rejection_error, synced, sync_error,
                state.failures.load(), contended, contention_error, waited ? "true" : "false", blocking_result, blocking_error,
                static_cast<unsigned long long>(release_clock), query_output.l_type, query_output.l_whence,
                static_cast<long long>(query_output.l_start), static_cast<long long>(query_output.l_len), query_output.l_pid, unrelated_result, unrelated_error);
}
int main(int argc, char** argv) {
    if (argc == 3 && !std::strcmp(argv[1], "--hold")) {
        const int fd = open(argv[2], O_RDWR);
        struct flock lock{}; lock.l_type = F_WRLCK; lock.l_whence = SEEK_SET; lock.l_start = 100; lock.l_len = 10;
        char signal = 0;
        if (fd < 0 || fcntl(fd, F_SETLK, &lock) || write(STDOUT_FILENO, "R", 1) != 1 ||
            read(STDIN_FILENO, &signal, 1) != 1 || signal != 'U') return 90;
        lock.l_type = F_UNLCK;
        return fcntl(fd, F_SETLK, &lock) || close(fd) ? 91 : 0;
    }

    if (argc == 2 && !std::strcmp(argv[1], "--unsupported")) {
        const char* root = std::getenv("VJBLOG_ROOT");
        char path[PATH_MAX]{};
        if (!root || std::snprintf(path, sizeof(path), "%s/data/vjblog.db", root) >= static_cast<int>(sizeof(path))) return 92;
        const int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
        auto* vfs = sqlite3_vfs_find(nullptr);
        if (fd < 0 || !vfs || vfs->iVersion < 3 || !vfs->xGetSystemCall) return 93;
        const auto call = reinterpret_cast<Fcntl>(vfs->xGetSystemCall(vfs, "fcntl"));
        if (!call) return 94;
        call(fd, 777777, 0);
        return 95; // Injected observer must reject before guessing an ABI.
    }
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
    errno = 0;
    const int truncate_rejected = ftruncate(readonly, 0);
    const int truncate_rejected_error = errno;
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
    errno = EDOM;
    const int truncated = ftruncate(shared, 4);
    const int truncate_error = errno;
    qualify_fcntl(shared, path);
    if (close(shared)) return 9;
    char journal[PATH_MAX]{};
    // Exercise parent normalization while retaining the final unlink component.
    const int jn = std::snprintf(journal, sizeof(journal), "%s/data/../data/vjblog.db-journal", root);
    if (jn < 0 || static_cast<std::size_t>(jn) >= sizeof(journal)) return 10;
    const int journal_fd = open(journal, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (journal_fd < 0 || pwrite(journal_fd, "LOG", 3, 0) != 3 || close(journal_fd)) return 11;
    errno = ERANGE;
    const int deleted = unlink(journal);
    const int delete_error = errno;
    errno = 0;
    const int delete_rejected = unlink(journal);
    const int delete_rejected_error = errno;
    int pipe_fds[2];
    if (pipe(pipe_fds) || close(pipe_fds[0]) || close(pipe_fds[1])) return 12;
    char unrelated[PATH_MAX]{};
    const int un = std::snprintf(unrelated, sizeof(unrelated), "%s/data/unrelated.tmp", root);
    if (un < 0 || static_cast<std::size_t>(un) >= sizeof(unrelated)) return 13;
    const int unrelated_fd = open(unrelated, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (unrelated_fd < 0) return 14;
    errno = E2BIG;
    const int unrelated_closed = close(unrelated_fd);
    const int unrelated_close_error = errno;
    errno = ENOSPC;
    const int unrelated_deleted = unlink(unrelated);
    const int unrelated_delete_error = errno;
    char directory[PATH_MAX]{};
    const int dn = std::snprintf(directory, sizeof(directory), "%s/data/../data", root);
    if (dn < 0 || static_cast<std::size_t>(dn) >= sizeof(directory)) return 15;
    const int directory_fd = open(directory, O_RDONLY | O_DIRECTORY);
    if (directory_fd < 0) return 16;
    errno = EDOM;
    const int directory_synced = fsync(directory_fd);
    const int directory_sync_error = errno;
    errno = 0;
    const auto directory_written = pwrite(directory_fd, "BAD", 3, 0);
    const int directory_write_error = errno;
    errno = 0;
    const int directory_truncated = ftruncate(directory_fd, 0);
    const int directory_truncate_error = errno;
    errno = ERANGE;
    const int directory_closed = close(directory_fd);
    const int directory_close_error = errno;
    // The root is a valid but unrelated directory; preserve sentinel errno too.
    const int other_directory_fd = open(root, O_RDONLY | O_DIRECTORY);
    if (other_directory_fd < 0) return 17;
    errno = E2BIG;
    const int other_directory_synced = fsync(other_directory_fd);
    const int other_directory_sync_error = errno;
    errno = ENOSPC;
    const int other_directory_closed = close(other_directory_fd);
    const int other_directory_close_error = errno;
    std::printf("{\"directorySyncResult\":%d,\"directorySyncErrno\":%d,"
                "\"directoryWriteResult\":%lld,\"directoryWriteErrno\":%d,"
                "\"directoryTruncateResult\":%d,\"directoryTruncateErrno\":%d,"
                "\"directoryCloseResult\":%d,\"directoryCloseErrno\":%d,"
                "\"otherDirectorySyncResult\":%d,\"otherDirectorySyncErrno\":%d,"
                "\"otherDirectoryCloseResult\":%d,\"otherDirectoryCloseErrno\":%d}\n",
                directory_synced, directory_sync_error, static_cast<long long>(directory_written),
                directory_write_error, directory_truncated, directory_truncate_error,
                directory_closed, directory_close_error, other_directory_synced,
                other_directory_sync_error, other_directory_closed, other_directory_close_error);
    if (directory_synced || directory_written != -1 || directory_write_error != EBADF ||
        directory_truncated != -1 || directory_truncate_error != EINVAL || directory_closed ||
        other_directory_synced || other_directory_closed) return 18;
    const bool matches = read == 4 && !std::memcmp(data, "VJIO", 4) &&
        after_read == 4 && !std::memcmp(after, "VJIO", 4);
    std::printf("{\"writeResult\":%lld,\"writeErrno\":%d,\"syncResult\":%d,\"syncErrno\":%d,"
                "\"rejectedResult\":%lld,\"rejectedErrno\":%d,\"contentMatches\":%s,\"concurrentFailures\":%d,"
                "\"truncateResult\":%d,\"truncateErrno\":%d,\"truncateRejected\":%d,\"truncateRejectedErrno\":%d,"
                "\"deleteResult\":%d,\"deleteErrno\":%d,\"deleteRejected\":%d,\"deleteRejectedErrno\":%d,"
                "\"unrelatedCloseResult\":%d,\"unrelatedCloseErrno\":%d,\"unrelatedDeleteResult\":%d,\"unrelatedDeleteErrno\":%d}\n",
                static_cast<long long>(written), write_error, synced, sync_error,
                static_cast<long long>(rejected), rejected_error,
                matches ? "true" : "false", concurrent.failures.load(),
                truncated, truncate_error, truncate_rejected, truncate_rejected_error,
                deleted, delete_error, delete_rejected, delete_rejected_error,
                unrelated_closed, unrelated_close_error, unrelated_deleted, unrelated_delete_error);
    return written == 4 && synced == 0 && rejected == -1 && rejected_error == EBADF &&
           matches && concurrent.failures.load() == 0 && truncated == 0 && truncate_rejected == -1 &&
           truncate_rejected_error == EINVAL && deleted == 0 && delete_rejected == -1 &&
           delete_rejected_error == ENOENT && unrelated_closed == 0 && unrelated_deleted == 0 ? 0 : 7;
}
