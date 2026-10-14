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
