#pragma once
#include <sqlite3.h>
#include <cassert>
#include <chrono>
#include <mutex>
#include <thread>
#include <condition_variable>

// This fixture uses SQLite's public extension/trace interfaces. The retained
// statement makes the first native close return BUSY; the retry releases it.
struct NativeCloseFailure {
    sqlite3_stmt* statement = nullptr;
    std::mutex mutex;
    std::condition_variable changed;
    int closes = 0;
    bool pause = false, entered = false, resume = false;
    std::thread::id close_thread;
    static inline NativeCloseFailure* installed = nullptr;
    static int trace(unsigned, void* context, void*, void*) {
        auto& self = *static_cast<NativeCloseFailure*>(context);
        std::unique_lock lock(self.mutex);
        self.close_thread = std::this_thread::get_id();
        ++self.closes;
        if (self.closes == 1 && self.pause) {
            self.entered = true; self.changed.notify_all();
            assert(self.changed.wait_for(lock, std::chrono::seconds(5), [&] { return self.resume; }));
        }
        if (self.closes == 2) {
            assert(sqlite3_finalize(self.statement) == SQLITE_OK);
            self.statement = nullptr;
        }
        return 0;
    }
    static int extension(sqlite3* db, char**, const sqlite3_api_routines*) {
        assert(installed);
        int code = sqlite3_prepare_v2(db, "SELECT 1", -1, &installed->statement, nullptr);
        if (code != SQLITE_OK) return code;
        return sqlite3_trace_v2(db, SQLITE_TRACE_CLOSE, trace, installed);
    }
    NativeCloseFailure() {
        assert(!installed); installed = this;
        assert(sqlite3_auto_extension(reinterpret_cast<void(*)()>(extension)) == SQLITE_OK);
    }
    ~NativeCloseFailure() {
        assert(sqlite3_cancel_auto_extension(reinterpret_cast<void(*)()>(extension)) == 1);
        assert(!statement); installed = nullptr;
    }
};
