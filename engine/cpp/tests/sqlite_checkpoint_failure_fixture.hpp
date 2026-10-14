#pragma once
#include <sqlite3.h>
#include <atomic>
#include <cassert>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#if defined(__APPLE__) && defined(__aarch64__)
#include <sys/stat.h>
#include <unistd.h>

// SQLite's native Unix VFS exposes this substitution hook for I/O fault tests.
// Install before workers start; restore only after every SQLite worker joins.
struct CheckpointWriteFailure {
    using Write = ssize_t(*)(int, const void*, size_t, off_t);
    sqlite3_vfs* vfs = nullptr;
    sqlite3_syscall_ptr saved = nullptr;
    Write original = nullptr;
    dev_t device{};
    ino_t inode{};
    std::atomic<bool> armed{false};
    std::atomic<unsigned> failures{0}, classification_failures{0};
    std::mutex mutex;
    std::condition_variable changed;
    bool pause = false, entered = false, resume = false;
    std::thread::id failure_thread;
    static inline CheckpointWriteFailure* installed = nullptr;

    static ssize_t write(int fd, const void* bytes, size_t count, off_t offset) {
        assert(installed);
        auto& self = *installed;
        const int incoming_errno = errno;
        if (self.armed.load(std::memory_order_acquire)) {
            struct stat status{};
            const bool classified = ::fstat(fd, &status) == 0;
            if (!classified) ++self.classification_failures;
            errno = incoming_errno;
            bool expected = true;
            if (classified && status.st_dev == self.device && status.st_ino == self.inode &&
                self.armed.compare_exchange_strong(expected, false)) {
                ++self.failures;
                std::unique_lock lock(self.mutex);
                self.failure_thread = std::this_thread::get_id();
                self.entered = true; self.changed.notify_all();
                if (self.pause)
                    assert(self.changed.wait_for(lock, std::chrono::seconds(5), [&] { return self.resume; }));
                errno = EIO;
                return -1;
            }
        }
        errno = incoming_errno;
        return self.original(fd, bytes, count, offset);
    }
    CheckpointWriteFailure() {
        assert(!installed);
        vfs = sqlite3_vfs_find("unix");
        assert(vfs && vfs->iVersion >= 3 && vfs->xGetSystemCall && vfs->xSetSystemCall);
        saved = vfs->xGetSystemCall(vfs, "pwrite"); assert(saved);
        original = reinterpret_cast<Write>(saved);
        installed = this;
        assert(vfs->xSetSystemCall(vfs, "pwrite",
            reinterpret_cast<sqlite3_syscall_ptr>(write)) == SQLITE_OK);
    }
    void arm(const char* filename) {
        assert(!armed.load() && failures.load() == 0);
        struct stat status{}; assert(::stat(filename, &status) == 0 && S_ISREG(status.st_mode));
        device = status.st_dev; inode = status.st_ino;
        armed.store(true, std::memory_order_release);
    }
    ~CheckpointWriteFailure() {
        assert(installed == this && !armed.load());
        assert(vfs->xSetSystemCall(vfs, "pwrite", saved) == SQLITE_OK);
        assert(vfs->xGetSystemCall(vfs, "pwrite") == saved);
        installed = nullptr;
    }
};
#endif
