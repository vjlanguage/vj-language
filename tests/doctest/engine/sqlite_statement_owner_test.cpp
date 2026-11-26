#include "doctest/doctest.h"

#include "vj/sqlite_connection.hpp"
#include "sqlite3.h"

#include <array>
#include <atomic>
#include <cstdlib>
#include <new>
#include <string_view>

using namespace vj::engine::cpp;

namespace {

std::atomic<long> fail_after{-1};
sqlite3_mem_methods sqlite_allocator{};
std::atomic<long> sqlite_live_allocations{0};
std::atomic<long> sqlite_allocator_errors{0};

void* tracked_sqlite_malloc(int size) {
    void* result = sqlite_allocator.xMalloc(size);
    if (result) sqlite_live_allocations.fetch_add(1, std::memory_order_relaxed);
    return result;
}

void tracked_sqlite_free(void* pointer) {
    if (pointer) {
        const auto previous = sqlite_live_allocations.fetch_sub(1, std::memory_order_relaxed);
        if (previous <= 0) sqlite_allocator_errors.fetch_add(1, std::memory_order_relaxed);
    }
    sqlite_allocator.xFree(pointer);
}

void* tracked_sqlite_realloc(void* pointer, int size) {
    // SQLite handles zero-size reallocations through xFree instead.
    if (size <= 0) sqlite_allocator_errors.fetch_add(1, std::memory_order_relaxed);
    void* result = sqlite_allocator.xRealloc(pointer, size);
    if (!pointer && result) sqlite_live_allocations.fetch_add(1, std::memory_order_relaxed);
    return result;
}

bool install_sqlite_allocation_ledger() {
    if (sqlite3_config(SQLITE_CONFIG_GETMALLOC, &sqlite_allocator) != SQLITE_OK) return false;
    auto tracked = sqlite_allocator;
    tracked.xMalloc = tracked_sqlite_malloc;
    tracked.xFree = tracked_sqlite_free;
    tracked.xRealloc = tracked_sqlite_realloc;
    return sqlite3_config(SQLITE_CONFIG_MALLOC, &tracked) == SQLITE_OK &&
        sqlite3_config(SQLITE_CONFIG_MEMSTATUS, 0) == SQLITE_OK;
}

void* operator_new(std::size_t size) {
    const long remaining = fail_after.load(std::memory_order_relaxed);
    if (remaining >= 0 && fail_after.fetch_sub(1, std::memory_order_relaxed) == 0) {
        fail_after = -1;
        throw std::bad_alloc();
    }
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}

void expect_value(SqliteConnection& db, const std::string& sql, std::int64_t expected) {
    SqliteError error;
    auto rows = db.query(sql, {}, error);
    REQUIRE(rows.has_value());
    REQUIRE(rows->size() == 1);
    REQUIRE(rows->at(0).size() == 1);
    CHECK(std::get<std::int64_t>(rows->at(0).at(0)) == expected);
}

std::string large_sql(char key) {
    return "SELECT 0 /*" + std::string(120000, 'x') + key + "*/";
}

struct RawDatabase {
    sqlite3* value = nullptr;
    ~RawDatabase() { if (value) (void)sqlite3_close(value); }
};

struct RawStatement {
    sqlite3_stmt* value = nullptr;
    ~RawStatement() { if (value) (void)sqlite3_finalize(value); }
};

} // namespace

void* operator new(std::size_t size) { return operator_new(size); }
void* operator new[](std::size_t size) { return operator_new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

TEST_CASE("SQLite statement owner setup allocation failures release all allocations") {
    REQUIRE(install_sqlite_allocation_ledger());
    REQUIRE(sqlite3_initialize() == SQLITE_OK);
    int failures = 0;
    bool success = false;
    for (long stage = 0; stage < 32; ++stage) {
        SqliteError error;
        const auto allocations_before = sqlite_live_allocations.load();
        bool opened = false;
        bool storage_configured = false;
        bool closed = false;
        bool caught = false;
        long allocations_after_open = allocations_before;
        fail_after = stage;
        try {
            {
                auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
                opened = static_cast<bool>(db);
                if (db) {
                    storage_configured = db->effective_storage().synchronous == 2;
                    allocations_after_open = sqlite_live_allocations.load();
                    fail_after = -1;
                    closed = db->close_code() == SQLITE_OK;
                }
            }
        } catch (const std::bad_alloc&) {
            caught = true;
        }
        fail_after = -1;
        CHECK(sqlite_live_allocations.load() == allocations_before);
        if (caught) {
            ++failures;
            continue;
        }
        REQUIRE(opened);
        CHECK(storage_configured);
        CHECK(allocations_after_open > allocations_before);
        CHECK(closed);
        success = true;
        break;
    }
    CHECK(sqlite_allocator_errors.load() == 0);
    CHECK(success);
    CHECK(failures >= 2);
}

TEST_CASE("SQLite statement owner execution allocation failures leave the connection usable") {
    REQUIRE(install_sqlite_allocation_ledger());
    constexpr const char* sql = "CREATE TABLE owned(n INTEGER)";
    int failures = 0;
    bool reached_success = false;
    for (long stage = 0; stage < 16; ++stage) {
        SqliteError error;
        auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
        REQUIRE(db);
        bool caught = false;
        std::optional<std::int64_t> execute_result;
        fail_after = stage;
        try { execute_result = db->execute(sql, {}, error); }
        catch (const std::bad_alloc&) { caught = true; }
        fail_after = -1;
        if (!caught) {
            REQUIRE(execute_result.has_value());
            CHECK(*execute_result == 0);
        }
        expect_value(*db, "SELECT COUNT(*) FROM sqlite_master WHERE name='owned'", caught ? 0 : 1);
        if (caught) {
            ++failures;
            CHECK(db->execute(sql, {}, error) == 0);
        } else reached_success = true;
        CHECK(db->execute("INSERT INTO owned VALUES(10)", {}, error) == 1);
        expect_value(*db, "SELECT n FROM owned", 10);
        CHECK(db->close_code() == SQLITE_OK);
        if (reached_success) break;
    }
    CHECK(sqlite_allocator_errors.load() == 0);
    CHECK(reached_success);
    CHECK(failures >= 3);
}

TEST_CASE("SQLite statement owner respects the prepared statement count budget") {
    REQUIRE(install_sqlite_allocation_ledger());
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    for (int i = 0; i < 64; ++i) expect_value(*db, "SELECT " + std::to_string(i), i);
    expect_value(*db, "SELECT 0", 0);
    expect_value(*db, "SELECT 64", 64);
    expect_value(*db, "SELECT 0", 0);
    expect_value(*db, "SELECT 1", 1);
    CHECK(db->close_code() == SQLITE_OK);
    CHECK(sqlite_allocator_errors.load() == 0);
}

TEST_CASE("SQLite statement owner respects the prepared statement byte budget") {
    REQUIRE(install_sqlite_allocation_ledger());
    RawDatabase probe;
    REQUIRE(sqlite3_open_v2(":memory:", &probe.value,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr) == SQLITE_OK);
    const auto sql = large_sql('A');
    RawStatement statement;
    REQUIRE(sqlite3_prepare_v2(probe.value, sql.data(), static_cast<int>(sql.size()), &statement.value, nullptr) == SQLITE_OK);
    REQUIRE(sqlite3_step(statement.value) == SQLITE_ROW);
    CHECK(sqlite3_step(statement.value) == SQLITE_DONE);
    CHECK(sqlite3_reset(statement.value) == SQLITE_OK);
    CHECK(sqlite3_clear_bindings(statement.value) == SQLITE_OK);
    const int memory = sqlite3_stmt_status(statement.value, SQLITE_STMTSTATUS_MEMUSED, 0);
    REQUIRE(memory > 0);
    const auto charge = sql.size() + static_cast<std::size_t>(memory);
    const auto fit = (2 * 1024 * 1024) / charge;
    CHECK(fit > 1);
    CHECK(fit < 26);
    REQUIRE(sqlite3_finalize(statement.value) == SQLITE_OK);
    statement.value = nullptr;
    REQUIRE(sqlite3_close(probe.value) == SQLITE_OK);
    probe.value = nullptr;

    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    for (std::size_t i = 0; i <= fit; ++i)
        expect_value(*db, large_sql(static_cast<char>('A' + i)), 0);
    expect_value(*db, large_sql(static_cast<char>('A' + fit)), 0);
    expect_value(*db, large_sql('A'), 0);
    CHECK(db->close_code() == SQLITE_OK);
    CHECK(sqlite_allocator_errors.load() == 0);
}

TEST_CASE("SQLite statement owner handles statements larger than its cache budget") {
    REQUIRE(install_sqlite_allocation_ledger());
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    const auto sql = "SELECT 0 /*" + std::string(2 * 1024 * 1024, 'x') + "*/";
    expect_value(*db, sql, 0);
    expect_value(*db, sql, 0);
    CHECK(db->close_code() == SQLITE_OK);
    CHECK(sqlite_allocator_errors.load() == 0);
}

TEST_CASE("SQLite execute allows ALTER TABLE check validation and preserves RETURNING rejection") {
    REQUIRE(install_sqlite_allocation_ledger());
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    REQUIRE(db->execute("CREATE TABLE posts (id INTEGER PRIMARY KEY)", {}, error) == 0);
    REQUIRE(db->execute("INSERT INTO posts VALUES (1)", {}, error) == 1);
    CHECK(db->execute(
        " /* schema upgrade */ ALTER TABLE posts ADD COLUMN visible INTEGER NOT NULL DEFAULT 0 "
        "CHECK(visible IN (0,1))", {}, error) == 0);
    expect_value(*db, "SELECT visible FROM posts WHERE id = 1", 0);

    REQUIRE(db->execute("CREATE TABLE legacy_rows (value INTEGER)", {}, error) == 0);
    REQUIRE(db->execute("INSERT INTO legacy_rows VALUES (7)", {}, error) == 1);
    CHECK(!db->execute(
        "ALTER TABLE legacy_rows ADD COLUMN checked INTEGER NOT NULL DEFAULT 0 CHECK(checked = 1)",
        {}, error));
    CHECK(db->execute(
        "ALTER TABLE legacy_rows ADD COLUMN checked INTEGER NOT NULL DEFAULT 0 CHECK(checked IN (0,1))",
        {}, error) == 0);
    expect_value(*db, "SELECT checked FROM legacy_rows", 0);

    CHECK(!db->execute("INSERT INTO posts (id) VALUES (2) RETURNING id", {}, error));
    expect_value(*db, "SELECT COUNT(*) FROM posts", 1);
    CHECK(db->close_code() == SQLITE_OK);
    CHECK(sqlite_allocator_errors.load() == 0);
}

TEST_CASE("SQLite request authorizer rejects caller-issued quick_check pragmas") {
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    REQUIRE(db->execute("CREATE TABLE values_table (value INTEGER)", {}, error) == 0);

    CHECK(!db->query("PRAGMA quick_check(values_table)", {}, error));
    CHECK(!db->execute("PRAGMA quick_check(values_table)", {}, error));
    CHECK(db->close_code() == SQLITE_OK);
}

TEST_CASE("SQLite statement owner clears bindings after a failed parameter bind") {
    REQUIRE(install_sqlite_allocation_ledger());
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error);
    REQUIRE(db);
    const std::array<SqliteValue, 1> first{std::int64_t{1}};
    const std::array<SqliteValue, 1> second{std::int64_t{2}};
    auto initial = db->query("SELECT ?", first, error);
    REQUIRE(initial.has_value());
    CHECK(std::get<std::int64_t>(initial->at(0).at(0)) == 1);
    CHECK_FALSE(db->query("SELECT ?", {}, error));
    CHECK(error.code == SQLITE_RANGE);
    auto final = db->query("SELECT ?", second, error);
    REQUIRE(final.has_value());
    CHECK(std::get<std::int64_t>(final->at(0).at(0)) == 2);
    CHECK(db->close_code() == SQLITE_OK);
    CHECK(sqlite_allocator_errors.load() == 0);
}
