#include "doctest/doctest.h"

#include "vj/sqlite_connection.hpp"
#include "sqlite3.h"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <spawn.h>
#include <string>
#include <thread>
#include <vector>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

extern char** environ;
using namespace vj::engine::cpp;

namespace {

constexpr SqliteStorageConfig storage{SqliteStorageProfile::RollbackPersistFull, 100};
constexpr int row_count = 2000;
constexpr const char* child_mode_variable = "VJ_SQLITE_PERSIST_RECOVERY_CHILD_MODE";
constexpr const char* child_file_variable = "VJ_SQLITE_PERSIST_RECOVERY_CHILD_FILE";
constexpr const char* case_name = "SQLite persistent rollback journal recovers child exits";

void abrupt_child(const char* filename, bool commit) {
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error);
    REQUIRE(db);
    REQUIRE(db->control(SqliteTransactionControl::Begin, error));
    // Exceed SQLite's default pager cache so an unfinished transaction writes
    // real database pages and leaves a nonempty hot rollback journal.
    const std::array<SqliteValue, 1> payload{std::string(16384, 'x')};
    REQUIRE(db->execute("UPDATE saved SET revision=1, payload=?", payload, error) == row_count);
    if (commit) REQUIRE(db->control(SqliteTransactionControl::Commit, error));
    std::_Exit(0); // Deliberately bypass connection and pool destructors.
}

class ChildProcess final {
public:
    pid_t pid = -1;
    int status = 0;
    bool reaped = false;
    ~ChildProcess() { if (pid > 0 && !reaped) (void)retire(); }
    int poll() noexcept {
        pid_t result;
        do { result = waitpid(pid, &status, WNOHANG); } while (result < 0 && errno == EINTR);
        if (result == pid) { reaped = true; return 1; }
        if (result < 0) {
            const int code = errno;
            if (code == ECHILD) reaped = true;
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
        const bool done = wait(std::chrono::seconds(5));
        return done;
    }
};

std::string executable_path() {
#if defined(__APPLE__)
    std::uint32_t size = 0;
    (void)_NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size);
    REQUIRE(_NSGetExecutablePath(buffer.data(), &size) == 0);
    return std::filesystem::canonical(buffer.data()).string();
#else
    std::array<char, 4096> buffer{};
    const auto length = ::readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    REQUIRE(length > 0);
    return std::string(buffer.data(), static_cast<std::size_t>(length));
#endif
}

bool run_child(const std::string& executable, const std::string& filename, bool commit) {
    std::string mode = std::string(child_mode_variable) + "=" + (commit ? "commit" : "rollback");
    std::string file = std::string(child_file_variable) + "=" + filename;
    std::vector<std::string> environment;
    for (char** item = environ; item && *item; ++item) {
        const std::string_view entry(*item);
        if (entry.starts_with(std::string(child_mode_variable) + "=") ||
            entry.starts_with(std::string(child_file_variable) + "=")) continue;
        environment.emplace_back(entry);
    }
    environment.push_back(std::move(mode));
    environment.push_back(std::move(file));
    std::vector<char*> environment_pointers;
    environment_pointers.reserve(environment.size() + 1);
    for (auto& item : environment) environment_pointers.push_back(item.data());
    environment_pointers.push_back(nullptr);

    std::string filter = std::string("--test-case=") + case_name;
    std::array<char*, 3> arguments{const_cast<char*>(executable.c_str()), filter.data(), nullptr};
    ChildProcess child;
    const int code = posix_spawn(&child.pid, executable.c_str(), nullptr, nullptr,
        arguments.data(), environment_pointers.data());
    if (code != 0 || child.pid <= 0 || !child.wait(std::chrono::seconds(10))) {
        (void)child.retire();
        return false;
    }
    return WIFEXITED(child.status) && WEXITSTATUS(child.status) == 0;
}

void verify(const std::string& filename, int revision, int payload_size) {
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error);
    REQUIRE(db);
    const auto rows = db->query("SELECT COUNT(*), MIN(revision), MAX(revision), MIN(length(payload)), MAX(length(payload)) FROM saved", {}, error);
    REQUIRE(rows.has_value());
    REQUIRE(rows->size() == 1);
    REQUIRE(rows->at(0).size() == 5);
    const auto& row = rows->at(0);
    CHECK(std::get<std::int64_t>(row[0]) == row_count);
    CHECK(std::get<std::int64_t>(row[1]) == revision);
    CHECK(std::get<std::int64_t>(row[2]) == revision);
    CHECK(std::get<std::int64_t>(row[3]) == payload_size);
    CHECK(std::get<std::int64_t>(row[4]) == payload_size);
    REQUIRE(db->close(error));
    // Independent native reopen verifies integrity without relaxing the VJ SQL
    // authorizer that disallows application PRAGMAs.
    sqlite3* raw = nullptr;
    REQUIRE(sqlite3_open_v2(filename.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK);
    sqlite3_stmt* check = nullptr;
    REQUIRE(sqlite3_prepare_v2(raw, "PRAGMA integrity_check", -1, &check, nullptr) == SQLITE_OK);
    REQUIRE(sqlite3_step(check) == SQLITE_ROW);
    CHECK(std::string(reinterpret_cast<const char*>(sqlite3_column_text(check, 0))) == "ok");
    CHECK(sqlite3_step(check) == SQLITE_DONE);
    CHECK(sqlite3_finalize(check) == SQLITE_OK);
    CHECK(sqlite3_close(raw) == SQLITE_OK);
}

} // namespace

TEST_CASE(case_name) {
    if (const char* mode = std::getenv(child_mode_variable)) {
        const char* filename = std::getenv(child_file_variable);
        REQUIRE(filename != nullptr);
        abrupt_child(filename, std::string_view(mode) == "commit");
    }

    std::random_device random;
    std::filesystem::path folder;
    do { folder = std::filesystem::temp_directory_path() / ("vj-persist-recovery-" + std::to_string(random())); }
    while (!std::filesystem::create_directory(folder));
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{folder};
    const auto filename = (folder / "data.sqlite").string();
    const auto executable = executable_path();
    SqliteError error;
    auto db = SqliteConnection::open(filename, storage, error);
    REQUIRE(db);
    REQUIRE(db->execute("CREATE TABLE saved(id INTEGER PRIMARY KEY, revision INTEGER NOT NULL, payload TEXT NOT NULL)", {}, error) == 0);
    REQUIRE(db->control(SqliteTransactionControl::Begin, error));
    for (int n = 0; n < row_count; ++n) {
        const std::array<SqliteValue, 2> values{std::int64_t(n), std::string(512, 'o')};
        REQUIRE(db->execute("INSERT INTO saved VALUES(?,0,?)", values, error) == 1);
    }
    REQUIRE(db->control(SqliteTransactionControl::Commit, error));
    REQUIRE(db->close(error));
    db.reset();
    const auto original_size = std::filesystem::file_size(filename);
    REQUIRE(run_child(executable, filename, false));
    CHECK(std::filesystem::file_size(filename) > original_size);
    std::array<char, 8> header{};
    std::ifstream journal(filename + "-journal", std::ios::binary);
    REQUIRE(journal.read(header.data(), header.size()).good());
    CHECK(header != (std::array<char, 8>{}));
    journal.close();
    verify(filename, 0, 512);
    REQUIRE(run_child(executable, filename, true));
    verify(filename, 1, 16384);
}
