#include "vj/sqlite_connection.hpp"
#include "vj/sqlite_pool.hpp"
#include "sqlite_checkpoint_failure_fixture.hpp"
#include <array>
#include <barrier>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <random>
#include <thread>
#if defined(__APPLE__) && defined(__aarch64__)
#include <cerrno>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;

using namespace vj::engine::cpp;
static constexpr SqliteStorageConfig storage{SqliteStorageProfile::WalFullLocal,100};
static constexpr std::size_t committed_rows = 32;
static const std::string payload(8192, 'v');

static void prepare(SqliteConnection& db) {
    SqliteError error;
    assert(db.execute("CREATE TABLE saved(n INTEGER PRIMARY KEY, payload TEXT)", {}, error) == 0);
    assert(db.control(SqliteTransactionControl::Begin, error));
    for (std::size_t i = 1; i <= committed_rows; ++i) {
        const std::array<SqliteValue,2> values{static_cast<std::int64_t>(i), payload};
        assert(db.execute("INSERT INTO saved VALUES(?,?)", values, error) == 1);
    }
    assert(db.control(SqliteTransactionControl::Commit, error));
}
static void integrity(const std::string& filename) {
    sqlite3* raw = nullptr;
    assert(sqlite3_open(filename.c_str(), &raw) == SQLITE_OK);
    sqlite3_stmt* statement = nullptr;
    assert(sqlite3_prepare_v2(raw, "PRAGMA integrity_check", -1, &statement, nullptr) == SQLITE_OK);
    assert(sqlite3_step(statement) == SQLITE_ROW);
    assert(std::string_view(reinterpret_cast<const char*>(sqlite3_column_text(statement,0))) == "ok");
    assert(sqlite3_step(statement) == SQLITE_DONE);
    assert(sqlite3_finalize(statement) == SQLITE_OK && sqlite3_close(raw) == SQLITE_OK);
}
static void verify_saved(const std::string& filename) {
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error); assert(db);
    auto rows = db->query("SELECT n,payload FROM saved ORDER BY n", {}, error);
    assert(rows && rows->size() == committed_rows);
    for (std::size_t i = 0; i != rows->size(); ++i) {
        assert(std::get<std::int64_t>(rows->at(i).at(0)) == static_cast<std::int64_t>(i+1));
        assert(std::get<std::string>(rows->at(i).at(1)) == payload);
    }
    assert(db->close(error)); db.reset(); integrity(filename);
}
[[noreturn]] static void ready_and_wait() {
    ssize_t sent;
    do { sent = ::write(STDOUT_FILENO, "R", 1); } while (sent < 0 && errno == EINTR);
    assert(sent == 1);
    for (;;) ::pause();
}
static void crash_child(const std::string& filename, std::string_view mode) {
    if (mode == "checkpoint") {
        CheckpointWriteFailure fixture;
        fixture.pause = true;
        SqliteCleanupQueue cleanup;
        SqliteError error;
        auto pool = SqlitePool::open(filename,1,storage,cleanup,error); assert(pool);
        auto lease = pool->try_acquire(error); assert(lease);
        assert(lease->execute("CREATE TABLE saved(n INTEGER PRIMARY KEY, payload TEXT)", {}, error) == 0);
        assert(lease->control(SqliteTransactionControl::Begin,error));
        for (std::size_t i = 1; i <= committed_rows; ++i) {
            const std::array<SqliteValue,2> values{static_cast<std::int64_t>(i),payload};
            assert(lease->execute("INSERT INTO saved VALUES(?,?)", values,error) == 1);
        }
        assert(lease->control(SqliteTransactionControl::Commit,error));
        lease.reset(); fixture.arm(filename.c_str());
        pool->begin_close(SqlitePool::OutcomeOwner::CloseTask);
        {
            std::unique_lock lock(fixture.mutex);
            assert(fixture.changed.wait_for(lock,std::chrono::seconds(5),[&] {return fixture.entered;}));
            assert(fixture.failures == 1 && fixture.classification_failures == 0);
            assert(!pool->status().closed);
        }
        // The parent kills this process while the cleanup worker remains paused.
        // The injected callback has not returned its synthetic I/O error.
        ready_and_wait();
    }
    SqliteError error;
    auto db = SqliteConnection::open(filename,storage,error); assert(db);
    prepare(*db);
    if (mode == "transaction") {
        const auto before = std::filesystem::file_size(filename+"-wal");
        assert(db->control(SqliteTransactionControl::Begin,error));
        for (std::size_t i = 0; i != 512; ++i) {
            const std::array<SqliteValue,2> values{static_cast<std::int64_t>(1000+i),payload};
            assert(db->execute("INSERT INTO saved VALUES(?,?)",values,error) == 1);
        }
        assert(db->transaction_active());
        assert(std::filesystem::file_size(filename+"-wal") > before);
    } else assert(mode == "commit");
    ready_and_wait();
}
static void kill_and_reap(pid_t pid, int& status) {
    assert(pid > 0);
    const int killed = ::kill(pid,SIGKILL);
    const int kill_errno = errno;
    pid_t reaped;
    do { reaped = ::waitpid(pid,&status,0); } while (reaped < 0 && errno == EINTR);
    assert((killed == 0 || kill_errno == ESRCH) && reaped == pid);
}
static bool await_ready(int fd) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count();
        if (remaining <= 0) return false;
        pollfd channel{fd,POLLIN,0};
        const int observed = ::poll(&channel,1,static_cast<int>(remaining));
        if (observed < 0 && errno == EINTR) continue;
        if (observed != 1 || !(channel.revents & POLLIN)) return false;
        char ready = 0;
        ssize_t received;
        do { received = ::read(fd,&ready,1); } while (received < 0 && errno == EINTR);
        return received == 1 && ready == 'R';
    }
    return false;
}
static void crash_recovery(const std::string& executable, const std::filesystem::path& folder) {
    for (const std::string mode : {"commit","transaction","checkpoint"}) {
        const auto filename = (folder / (mode+".sqlite")).string();
        int channels[2]{}; assert(::pipe(channels) == 0);
        assert(channels[0] > STDERR_FILENO && channels[1] > STDERR_FILENO);
        posix_spawn_file_actions_t actions;
        assert(posix_spawn_file_actions_init(&actions) == 0);
        assert(posix_spawn_file_actions_adddup2(&actions,channels[1],STDOUT_FILENO) == 0);
        assert(posix_spawn_file_actions_addclose(&actions,channels[0]) == 0);
        assert(posix_spawn_file_actions_addclose(&actions,channels[1]) == 0);
        std::array<char*,5> arguments{const_cast<char*>(executable.c_str()),
            const_cast<char*>("--crash-child"),const_cast<char*>(filename.c_str()),
            const_cast<char*>(mode.c_str()),nullptr};
        pid_t child = 0;
        const int spawned = posix_spawn(&child,executable.c_str(),&actions,nullptr,arguments.data(),environ);
        const int actions_closed = posix_spawn_file_actions_destroy(&actions);
        const int writer_closed = ::close(channels[1]);
        if (spawned != 0) { ::close(channels[0]); assert(spawned == 0); }
        const bool qualified = actions_closed == 0 && writer_closed == 0 && await_ready(channels[0]);
        const int closed = ::close(channels[0]);
        int status = 0;
        // Cleanup precedes all parent assertions about the handshake.
        kill_and_reap(child,status);
        assert(closed == 0 && qualified && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
        assert(std::filesystem::file_size(filename+"-wal") > 0);
        verify_saved(filename);
        std::printf("Recovered committed rows after SIGKILL at %s boundary\n",mode.c_str());
    }
}
static std::int64_t count(SqliteConnection& db) {
    SqliteError error;
    const auto rows = db.query("SELECT COUNT(*) FROM saved",{},error);
    assert(rows && rows->size() == 1);
    return std::get<std::int64_t>(rows->at(0).at(0));
}
static void concurrent_checkpoint(const std::filesystem::path& folder) {
    const auto filename = (folder/"concurrent.sqlite").string();
    SqliteError error;
    auto writer = SqliteConnection::open(filename,storage,error); assert(writer);
    prepare(*writer);
    auto reader = SqliteConnection::open(filename,storage,error); assert(reader);
    auto contender = SqliteConnection::open(filename,storage,error); assert(contender);
    auto checkpointer = SqliteConnection::open(filename,storage,error); assert(checkpointer);
    assert(reader->control(SqliteTransactionControl::Begin,error));
    assert(count(*reader) == 32);
    assert(writer->control(SqliteTransactionControl::Begin,error));
    assert(writer->execute("INSERT INTO saved VALUES(33,'committed')",{},error) == 1);
    assert(!contender->execute("INSERT INTO saved VALUES(34,'blocked')",{},error));
    assert((error.code & 0xff) == SQLITE_BUSY);
    assert(writer->control(SqliteTransactionControl::Commit,error));
    assert(count(*reader) == 32 && count(*contender) == 33);
    assert(!reader->execute("INSERT INTO saved VALUES(34,'stale')",{},error));
    assert(error.code == SQLITE_BUSY_SNAPSHOT);
    std::barrier<> ready(2), finished(2);
    SqliteCheckpointResult checkpoint;
    std::thread write_thread([&] {
        SqliteError local;
        assert(writer->control(SqliteTransactionControl::Begin,local));
        assert(writer->execute("INSERT INTO saved VALUES(34,'concurrent')",{},local) == 1);
        ready.arrive_and_wait(); finished.arrive_and_wait();
        assert(writer->control(SqliteTransactionControl::Commit,local));
    });
    std::thread checkpoint_thread([&] {
        ready.arrive_and_wait();
        checkpoint = checkpointer->passive_checkpoint();
        finished.arrive_and_wait();
    });
    write_thread.join(); checkpoint_thread.join();
    assert(checkpoint.attempted && (checkpoint.code == SQLITE_OK || (checkpoint.code & 0xff) == SQLITE_BUSY));
    assert(checkpoint.pending());
    assert(count(*reader) == 32);
    assert(reader->control(SqliteTransactionControl::Rollback,error));
    assert(count(*reader) == 34);
    assert(writer->control(SqliteTransactionControl::Begin,error));
    assert(writer->execute("DELETE FROM saved",{},error) == 34);
    assert(writer->control(SqliteTransactionControl::Rollback,error));
    assert(count(*contender) == 34);
    const auto complete = checkpointer->passive_checkpoint();
    assert(complete.attempted && complete.code == SQLITE_OK && !complete.pending());
    assert(complete.log_frames > 0 && complete.log_frames == complete.checkpointed_frames);
    const auto rows = contender->query("SELECT n,payload FROM saved ORDER BY n",{},error);
    assert(rows && rows->size() == 34);
    for (std::size_t i = 0; i != rows->size(); ++i) {
        assert(std::get<std::int64_t>(rows->at(i).at(0)) == static_cast<std::int64_t>(i+1));
        const auto expected = i < committed_rows ? payload : i == 32 ? "committed" : "concurrent";
        assert(std::get<std::string>(rows->at(i).at(1)) == expected);
    }
    for (auto* db : {writer.get(),reader.get(),contender.get(),checkpointer.get()}) assert(db->close(error));
    integrity(filename);
    std::puts("Verified reader snapshots, writer exclusion, rollback and concurrent PASSIVE checkpoint");
}
#endif
int main(int argc, char** argv) {
#if defined(__APPLE__) && defined(__aarch64__)
    if (argc == 4 && std::string_view(argv[1]) == "--crash-child") {
        crash_child(argv[2],argv[3]); return 1;
    }
    assert(argc == 1);
    std::random_device random;
    std::filesystem::path folder;
    do { folder = std::filesystem::temp_directory_path() / ("vj-wal-lifecycle-"+std::to_string(random())); }
    while (!std::filesystem::create_directory(folder));
    crash_recovery(std::filesystem::canonical(argv[0]).string(),folder);
    concurrent_checkpoint(folder);
    std::filesystem::remove_all(folder);
    return 0;
#else
    (void)argc; (void)argv;
    std::fputs("Unqualified: WAL lifecycle fixture requires macOS ARM64/local APFS\n",stderr);
    return 77;
#endif
}
