#include "vj/sqlite_connection.hpp"
#include "sqlite3.h"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>
#include <spawn.h>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>

extern char** environ;
using namespace vj::engine::cpp;

static constexpr SqliteStorageConfig storage{SqliteStorageProfile::RollbackPersistFull, 100};
static constexpr int row_count = 2000;

static void abrupt_child(const char* filename, bool commit) {
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error); assert(db);
    assert(db->control(SqliteTransactionControl::Begin, error));
    // Exceed SQLite's default pager cache so an unfinished transaction writes
    // real database pages and leaves a nonempty hot rollback journal.
    const std::array<SqliteValue, 1> payload{std::string(16384, 'x')};
    assert(db->execute("UPDATE saved SET revision=1, payload=?", payload, error) == row_count);
    if (commit) assert(db->control(SqliteTransactionControl::Commit, error));
    std::_Exit(0); // Deliberately bypass connection and pool destructors.
}

class ChildProcess final {
public:
    pid_t pid = -1;
    int status = 0;
    bool reaped = false;
    ~ChildProcess() { if (pid > 0 && !reaped) (void)retire(); }
    ChildProcess() = default;
    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;
    int poll() noexcept {
        pid_t result;
        do { result = waitpid(pid, &status, WNOHANG); } while (result < 0 && errno == EINTR);
        if (result == pid) { reaped = true; return 1; }
        if (result < 0) {
            const int code = errno;
            if (code == ECHILD) reaped = true;
            std::fprintf(stderr, "Child wait failed: pid=%d errno=%d\n", int(pid), code);
            return -1;
        }
        return 0;
    }
    bool wait(std::chrono::seconds limit) noexcept {
        const auto deadline = std::chrono::steady_clock::now() + limit;
        do {
            const int result = poll();
            if (result) return result > 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    }
    bool retire() noexcept {
        if (reaped || pid <= 0) return true;
        int result;
        do { result = kill(pid, SIGKILL); } while (result < 0 && errno == EINTR);
        if (result < 0 && errno != ESRCH) {
            std::fprintf(stderr, "Child termination failed: pid=%d errno=%d\n", int(pid), errno);
        }
        const bool done = wait(std::chrono::seconds(5));
        if (!done) std::fprintf(stderr, "Child could not be reaped within cleanup deadline: pid=%d\n", int(pid));
        return done;
    }
};

static bool run_child(const std::string& executable, const std::string& filename, bool commit) {
    const char* mode = commit ? "--exit-after-commit" : "--exit-before-commit";
    std::array<char*, 4> arguments{const_cast<char*>(executable.c_str()),
        const_cast<char*>(mode), const_cast<char*>(filename.c_str()), nullptr};
    ChildProcess child;
    const int code = posix_spawn(&child.pid, executable.c_str(), nullptr, nullptr, arguments.data(), environ);
    if (code != 0 || child.pid <= 0) {
        std::fprintf(stderr, "Child spawn failed: code=%d\n", code);
        return false;
    }
    if (!child.wait(std::chrono::seconds(10))) {
        (void)child.retire();
        return false;
    }
    return WIFEXITED(child.status) && WEXITSTATUS(child.status) == 0;
}

static void verify(const std::string& filename, int revision, int payload_size) {
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error); assert(db);
    const auto rows = db->query("SELECT COUNT(*), MIN(revision), MAX(revision), MIN(length(payload)), MAX(length(payload)) FROM saved", {}, error);
    assert(rows && rows->size() == 1 && rows->at(0).size() == 5);
    const auto& row = rows->at(0);
    assert(std::get<std::int64_t>(row[0]) == row_count);
    assert(std::get<std::int64_t>(row[1]) == revision && std::get<std::int64_t>(row[2]) == revision);
    assert(std::get<std::int64_t>(row[3]) == payload_size && std::get<std::int64_t>(row[4]) == payload_size);
    assert(db->close(error));
    // Independent native reopen verifies integrity without relaxing the VJ SQL
    // authorizer that disallows application PRAGMAs.
    sqlite3* raw = nullptr;
    assert(sqlite3_open_v2(filename.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK);
    sqlite3_stmt* check = nullptr;
    assert(sqlite3_prepare_v2(raw, "PRAGMA integrity_check", -1, &check, nullptr) == SQLITE_OK);
    assert(sqlite3_step(check) == SQLITE_ROW);
    assert(std::string(reinterpret_cast<const char*>(sqlite3_column_text(check, 0))) == "ok");
    assert(sqlite3_step(check) == SQLITE_DONE);
    assert(sqlite3_finalize(check) == SQLITE_OK && sqlite3_close(raw) == SQLITE_OK);
}

int main(int argc, char** argv) {
    if (argc == 3) {
        const std::string mode(argv[1]);
        assert(mode == "--exit-before-commit" || mode == "--exit-after-commit");
        abrupt_child(argv[2], mode == "--exit-after-commit");
    }
    assert(argc == 1);
    std::random_device random;
    std::filesystem::path folder;
    do { folder = std::filesystem::temp_directory_path() / ("vj-persist-recovery-" + std::to_string(random())); }
    while (!std::filesystem::create_directory(folder));
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{folder};
    const auto filename = (folder / "data.sqlite").string();
    const auto executable = std::filesystem::absolute(argv[0]).string();
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error); assert(db);
    assert(db->execute("CREATE TABLE saved(id INTEGER PRIMARY KEY, revision INTEGER NOT NULL, payload TEXT NOT NULL)", {}, error) == 0);
    assert(db->control(SqliteTransactionControl::Begin, error));
    for (int n = 0; n < row_count; ++n) {
        const std::array<SqliteValue, 2> values{std::int64_t(n), std::string(512, 'o')};
        assert(db->execute("INSERT INTO saved VALUES(?,0,?)", values, error) == 1);
    }
    assert(db->control(SqliteTransactionControl::Commit, error) && db->close(error));
    db.reset();
    const auto original_size = std::filesystem::file_size(filename);
    assert(run_child(executable, filename, false));
    assert(std::filesystem::file_size(filename) > original_size);
    std::array<char, 8> header{};
    std::ifstream journal(filename + "-journal", std::ios::binary);
    assert(journal.read(header.data(), header.size()));
    assert(header != (std::array<char, 8>{}));
    journal.close();
    verify(filename, 0, 512);
    assert(run_child(executable, filename, true));
    verify(filename, 1, 16384);
}
