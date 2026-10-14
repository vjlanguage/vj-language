#include "vj/sqlite_connection.hpp"
#include "sqlite3.h"
#include <array>
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <string_view>

static std::atomic<long> fail_after{-1};
static sqlite3_mem_methods sqlite_allocator{};
static std::atomic<long> sqlite_live_allocations{0};

// Observe SQLite ownership independently of its optional global statistics.
// Only this test executable installs these callbacks; product allocation is unchanged.
static void* tracked_sqlite_malloc(int size) {
    void* result = sqlite_allocator.xMalloc(size);
    if (result) sqlite_live_allocations.fetch_add(1, std::memory_order_relaxed);
    return result;
}
static void tracked_sqlite_free(void* pointer) {
    if (pointer) {
        const auto previous = sqlite_live_allocations.fetch_sub(1, std::memory_order_relaxed);
        assert(previous > 0);
    }
    sqlite_allocator.xFree(pointer);
}
static void* tracked_sqlite_realloc(void* pointer, int size) {
    // SQLite handles zero-size reallocations through xFree instead.
    assert(size > 0);
    void* result = sqlite_allocator.xRealloc(pointer, size);
    if (!pointer && result) sqlite_live_allocations.fetch_add(1, std::memory_order_relaxed);
    return result;
}
static void install_sqlite_allocation_ledger() {
    assert(sqlite3_config(SQLITE_CONFIG_GETMALLOC, &sqlite_allocator) == SQLITE_OK);
    auto tracked = sqlite_allocator;
    tracked.xMalloc = tracked_sqlite_malloc;
    tracked.xFree = tracked_sqlite_free;
    tracked.xRealloc = tracked_sqlite_realloc;
    assert(sqlite3_config(SQLITE_CONFIG_MALLOC, &tracked) == SQLITE_OK);
    assert(sqlite3_config(SQLITE_CONFIG_MEMSTATUS, 0) == SQLITE_OK);
}
void* operator new(std::size_t size) {
    const long remaining = fail_after.load();
    if (remaining >= 0 && fail_after.fetch_sub(1) == 0) {
        fail_after = -1;
        throw std::bad_alloc();
    }
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

using namespace vj::engine::cpp;

static void expect_value(SqliteConnection& db, const std::string& sql, std::int64_t expected) {
    SqliteError error;
    auto rows = db.query(sql, {}, error);
    assert(rows && rows->size() == 1 && rows->at(0).size() == 1);
    assert(std::get<std::int64_t>(rows->at(0).at(0)) == expected);
}

static void setup_allocation_failures() {
    assert(sqlite3_initialize() == SQLITE_OK);
    int failures = 0;
    bool success = false;
    for (long stage = 0; stage < 32; ++stage) {
        SqliteError error;
        const auto allocations_before = sqlite_live_allocations.load();
        fail_after = stage;
        try {
            auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull,100}, error);
            assert(db && db->effective_storage().synchronous == 2);
            assert(sqlite_live_allocations.load() > allocations_before);
            fail_after = -1;
            assert(db->close_code() == SQLITE_OK);
            success = true;
        } catch (const std::bad_alloc&) {
            ++failures;
        }
        fail_after = -1;
        assert(sqlite_live_allocations.load() == allocations_before);
        if (success) break;
    }
    assert(success && failures >= 2);
    std::cout << "SETUP_ALLOCATION_FAILURE_STAGES=" << failures << '\n';
}

static void allocation_failures() {
    constexpr const char* sql = "CREATE TABLE owned(n INTEGER)";
    int failures = 0;
    bool reached_success = false;
    for (long stage = 0; stage < 16; ++stage) {
        SqliteError error;
        auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
        bool caught = false;
        fail_after = stage;
        try { assert(db->execute(sql, {}, error) == 0); }
        catch (const std::bad_alloc&) { caught = true; }
        fail_after = -1;
        expect_value(*db, "SELECT COUNT(*) FROM sqlite_master WHERE name='owned'", caught ? 0 : 1);
        if (caught) {
            ++failures;
            assert(db->execute(sql, {}, error) == 0);
        } else reached_success = true;
        assert(db->execute("INSERT INTO owned VALUES(10)", {}, error) == 1);
        expect_value(*db, "SELECT n FROM owned", 10);
        assert(db->close_code() == SQLITE_OK);
        if (reached_success) break;
    }
    assert(reached_success && failures >= 3);
    std::cout << "ALLOCATION_FAILURE_STAGES=" << failures << '\n';
}

static void count_budget() {
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    for (int i = 0; i < 64; ++i) expect_value(*db, "SELECT " + std::to_string(i), i);
    expect_value(*db, "SELECT 0", 0);
    expect_value(*db, "SELECT 64", 64);
    expect_value(*db, "SELECT 0", 0);
    expect_value(*db, "SELECT 1", 1);
    assert(db->close_code() == SQLITE_OK);
}

static std::string large_sql(char key) {
    return "SELECT 0 /*" + std::string(120000, 'x') + key + "*/";
}

static void byte_budget() {
    sqlite3* probe = nullptr;
    assert(sqlite3_open_v2(":memory:", &probe,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr) == SQLITE_OK);
    const auto sql = large_sql('A');
    sqlite3_stmt* statement = nullptr;
    assert(sqlite3_prepare_v2(probe, sql.data(), static_cast<int>(sql.size()), &statement, nullptr) == SQLITE_OK);
    assert(sqlite3_step(statement) == SQLITE_ROW);
    assert(sqlite3_step(statement) == SQLITE_DONE);
    assert(sqlite3_reset(statement) == SQLITE_OK);
    assert(sqlite3_clear_bindings(statement) == SQLITE_OK);
    const int memory = sqlite3_stmt_status(statement, SQLITE_STMTSTATUS_MEMUSED, 0);
    assert(memory > 0);
    const auto charge = sql.size() + static_cast<std::size_t>(memory);
    const auto fit = (2 * 1024 * 1024) / charge;
    assert(fit > 1 && fit < 26);
    assert(sqlite3_finalize(statement) == SQLITE_OK);
    assert(sqlite3_close(probe) == SQLITE_OK);
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    for (std::size_t i = 0; i <= fit; ++i)
        expect_value(*db, large_sql(static_cast<char>('A' + i)), 0);
    expect_value(*db, large_sql(static_cast<char>('A' + fit)), 0);
    expect_value(*db, large_sql('A'), 0);
    assert(db->close_code() == SQLITE_OK);
    std::cout << "BYTE_BUDGET_FIT=" << fit << '\n';
}

static void oversized() {
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    const auto sql = "SELECT 0 /*" + std::string(2 * 1024 * 1024, 'x') + "*/";
    expect_value(*db, sql, 0); expect_value(*db, sql, 0);
    assert(db->close_code() == SQLITE_OK);
}

static void binding_failure() {
    SqliteError error;
    auto db = SqliteConnection::open(":memory:", {SqliteStorageProfile::RollbackFull, 100}, error); assert(db);
    const std::array<SqliteValue, 1> first{std::int64_t{1}}, second{std::int64_t{2}};
    assert(std::get<std::int64_t>(db->query("SELECT ?", first, error)->at(0).at(0)) == 1);
    assert(!db->query("SELECT ?", {}, error) && error.code == SQLITE_RANGE);
    assert(std::get<std::int64_t>(db->query("SELECT ?", second, error)->at(0).at(0)) == 2);
    assert(db->close_code() == SQLITE_OK);
}

int main(int argc, char** argv) {
    install_sqlite_allocation_ledger();
    if (argc == 1) { setup_allocation_failures(); allocation_failures(); return 0; }
    assert(argc == 2);
    const std::string_view scenario(argv[1]);
    if (scenario == "countBudget") count_budget();
    else if (scenario == "byteBudget") byte_budget();
    else if (scenario == "oversized") oversized();
    else if (scenario == "bindingFailure") binding_failure();
    else { std::cerr << "Unknown statement-owner test scenario\n"; return 1; }
}
