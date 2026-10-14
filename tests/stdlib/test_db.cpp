/**
 * @file test_db.cpp
 * @brief Tests for VJ Database Module
 */

#include <sys/unistd.h>
#include <cstdint>
#include "../test.h"
#include "vj/db.hpp"
#include "vj/db_view.hpp"
#include "vj/db_sqlite.hpp"

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>


// ============================================================================
// Test Utilities
// ============================================================================

static void cleanup_test_db(const char* path) {
    if (path && access(path, F_OK) == 0) {
        unlink(path);
    }
}

static void sqlite_test_double(int argc, VjDbValue* argv, VjDbValue* result) {
    result->type = argc == 1 && argv[0].type == VJ_DB_TYPE_INT
                       ? VJ_DB_TYPE_INT
                       : VJ_DB_TYPE_NULL;
    if (result->type == VJ_DB_TYPE_INT) result->int_val = argv[0].int_val * 2;
}

static void sqlite_test_value_size(int argc, VjDbValue* argv, VjDbValue* result) {
    result->type = VJ_DB_TYPE_INT;
    if (argc != 1 || argv[0].type == VJ_DB_TYPE_NULL) {
        result->int_val = -1;
    } else if (argv[0].type == VJ_DB_TYPE_STRING) {
        result->int_val = (int64_t)argv[0].string_val.length;
    } else if (argv[0].type == VJ_DB_TYPE_BLOB) {
        result->int_val = (int64_t)argv[0].blob_val.length;
    } else {
        result->int_val = 0;
    }
}

static void sqlite_test_echo(int argc, VjDbValue* argv, VjDbValue* result) {
    result->type = argc == 1 ? argv[0].type : VJ_DB_TYPE_NULL;
    if (result->type == VJ_DB_TYPE_STRING) result->string_val = argv[0].string_val;
    if (result->type == VJ_DB_TYPE_BLOB) result->blob_val = argv[0].blob_val;
    if (result->type == VJ_DB_TYPE_INT) result->int_val = argv[0].int_val;
}

namespace {

typedef struct SqliteTestSumContext {
    int64_t total;
} SqliteTestSumContext;

void sqlite_test_sum_step(void* context, int argc, VjDbValue* argv) {
    SqliteTestSumContext* sum = static_cast<SqliteTestSumContext*>(context);
    if (argc == 1 && argv[0].type == VJ_DB_TYPE_INT) sum->total += argv[0].int_val;
}

void sqlite_test_sum_final(void* context, VjDbValue* result) {
    result->type = VJ_DB_TYPE_INT;
    result->int_val = context ? static_cast<SqliteTestSumContext*>(context)->total : 0;
}

// ============================================================================
// Connection Tests
// ============================================================================

TEST(test_db_sqlite_driver_register) {
    vj_db_sqlite_register();

    VjDbDriver const* driver = vj_db_sqlite_driver();
    ASSERT(driver != nullptr, "SQLite driver should not be nullptr");
    ASSERT(strcmp(driver->name, "sqlite") == 0, "Driver name should be 'sqlite'");
    TEST_PASS();
}

TEST(test_db_connect_memory) {
    vj_db_sqlite_register();
    
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    ASSERT(vj_db_ping(conn), "Ping should succeed");
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_connect_file) {
    const char* db_path = "/tmp/test_vj_db.db";
    cleanup_test_db(db_path);
    
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite:/tmp/test_vj_db.db");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    ASSERT(vj_db_ping(conn), "Ping should succeed");
    ASSERT(access(db_path, F_OK) == 0, "Database file should exist");
    
    vj_db_close(conn);
    cleanup_test_db(db_path);
    TEST_PASS();
}

TEST(test_db_connect_invalid_driver) {
    VjDbConnection const* conn = vj_db_connect("unknown:foo");
    ASSERT(conn == nullptr, "Connection with unknown driver should be nullptr");
    TEST_PASS();
}

void assert_pool_transaction_reset(VjDbPool* pool) {
    VjDbConnection* first = vj_db_pool_acquire(pool);
    ASSERT(first != nullptr, "First pooled connection should be acquired");
    ASSERT(vj_db_execute(first, "CREATE TABLE pooled (value INTEGER)") >= 0,
           "Pooled connection should execute SQL");
    ASSERT(vj_db_begin(first), "Pooled connection should begin a transaction");
    ASSERT(vj_db_execute(first, "INSERT INTO pooled (value) VALUES (7)") >= 0,
           "Pooled transaction should execute SQL");
    vj_db_pool_release(pool, first);

    VjDbConnection* second = vj_db_pool_acquire(pool);
    ASSERT(second == first, "Sequential acquires should reuse the physical connection");
    VjDbResult* result = vj_db_query(second, "SELECT COUNT(*) FROM pooled");
    ASSERT(result != nullptr, "Pooled connection should remain queryable");
    ASSERT(vj_db_next(result), "Pooled query should return a row");
    ASSERT(vj_db_get_int(result, 0) == 0, "Uncommitted transaction should be rolled back");
    vj_db_result_free(result);
    vj_db_pool_release(pool, second);
}

void assert_pool_cached_statements(VjDbPool* pool) {
    VjDbConnection* third = vj_db_pool_acquire(pool);
    VjDbStatement* cached_first = vj_db_pool_prepare_cached(
        pool, third, "INSERT INTO pooled (value) VALUES (?)");
    ASSERT(cached_first != nullptr, "Pool should prepare a cached statement");
    vj_db_bind_int(cached_first, 1, 9);
    ASSERT(vj_db_execute_stmt(cached_first) >= 0, "Cached statement should execute");
    vj_db_pool_release_cached_statement(pool, cached_first);
    VjDbStatement* cached_second = vj_db_pool_prepare_cached(
        pool, third, "INSERT INTO pooled (value) VALUES (?)");
    ASSERT(cached_second == cached_first, "Pool should reuse prepared statement memory");
    vj_db_bind_int(cached_second, 1, 10);
    ASSERT(vj_db_execute_stmt(cached_second) >= 0, "Reused statement should execute");
    vj_db_pool_release_cached_statement(pool, cached_second);
    vj_db_pool_release(pool, third);
}

void assert_pool_statistics(VjDbPool* pool) {
    VjDbPoolStats const stats = vj_db_pool_stats(pool);
    ASSERT(stats.total_connections == 1, "Pool should retain one physical connection");
    ASSERT(stats.total_acquired == 3, "Pool should record three acquires");
    ASSERT(stats.total_released == 3, "Pool should record three releases");
}

TEST(test_db_pool_reuses_connection_and_resets_transaction) {
    vj_db_sqlite_register();
    vj::DbPoolGuard pool(vj_db_pool_create("sqlite::memory:", 1, 2));
    ASSERT(pool, "Pool should be created");
    assert_pool_transaction_reset(pool.get());
    assert_pool_cached_statements(pool.get());
    assert_pool_statistics(pool.get());
    TEST_PASS();
}

TEST(test_db_ping) {
    vj_db_sqlite_register();
    vj::DbConnectionGuard conn(vj_db_connect("sqlite::memory:"));
    ASSERT(conn, "Connection should not be nullptr");
    ASSERT(vj::DbConnectionView(conn.get()).connected(), "Connection should be connected");
    ASSERT(vj_db_ping(conn.get()), "Ping should return true");
    TEST_PASS();
}

// ============================================================================
// Basic Execution Tests
// ============================================================================

TEST(test_db_execute_create) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");

    int64_t const result =
        vj_db_execute(conn, "CREATE TABLE test (id INTEGER PRIMARY KEY, name TEXT)");
    ASSERT(result >= 0, "CREATE TABLE should succeed");
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_execute_insert) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (id INTEGER PRIMARY KEY, name TEXT)");

    bool const ok = vj_db_execute(conn, "INSERT INTO test (name) VALUES ('Alice')") != 0;
    ASSERT(ok, "INSERT should succeed");

    int64_t const last_id = vj_db_last_insert_id(conn);
    ASSERT(last_id == 1, "Last insert ID should be 1");
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_execute_invalid) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");

    int64_t const result = vj_db_execute(conn, "INVALID SQL STATEMENT");
    ASSERT(result < 0, "Invalid SQL should fail");
    
    const char* err = vj_db_error(conn);
    ASSERT(err != nullptr, "Error message should not be nullptr");
    ASSERT(strlen(err) > 0, "Error message should not be empty");
    
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Prepared Statement Tests
// ============================================================================

TEST(test_db_prepare) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT ? + ?");
    ASSERT(stmt != nullptr, "Statement should not be nullptr");
    
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_bind_int) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT ? * 2");
    ASSERT(stmt != nullptr, "Statement should not be nullptr");
    
    vj_db_bind_int(stmt, 1, 21);
    
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(result != nullptr, "Result should not be nullptr");
    
    ASSERT(vj_db_next(result), "Should have a row");
    int64_t const val = vj_db_get_int(result, 0);
    ASSERT(val == 42, "21 * 2 should be 42");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_bind_string) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (name TEXT)");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO test VALUES (?)");
    ASSERT(stmt != nullptr, "Statement should not be nullptr");
    
    vj_db_bind_string(stmt, 1, "Hello World");
    int64_t const rows = vj_db_execute_stmt(stmt);
    ASSERT(rows >= 0, "Execute should succeed");
    
    vj_db_statement_free(stmt);
    
    VjDbStatement* select_stmt = vj_db_prepare(conn, "SELECT name FROM test");
    VjDbResult* result = vj_db_query_stmt(select_stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    
    char* name = vj_db_get_string(result, 0);
    ASSERT(name != nullptr, "Name should not be nullptr");
    ASSERT(strcmp(name, "Hello World") == 0, "Name should be 'Hello World'");
    free(name);
    
    vj_db_result_free(result);
    vj_db_statement_free(select_stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_get_string_view_preserves_bytes) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");

    VjDbStatement* stmt = vj_db_prepare(conn,
        "SELECT CAST(X'610062' AS TEXT), '', NULL");
    ASSERT(stmt != nullptr, "Statement should not be nullptr");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(result != nullptr && vj_db_next(result), "Query should return a row");

    size_t length = 0;
    const char* embedded = vj_db_get_string_view(result, 0, &length);
    ASSERT(embedded != nullptr && length == 3, "Borrowed view should retain embedded NUL length");
    ASSERT(memcmp(embedded, "a\0b", 3) == 0, "Borrowed view should retain embedded NUL bytes");

    const char* empty = vj_db_get_string_view(result, 1, &length);
    ASSERT(empty != nullptr && length == 0, "Borrowed view should represent empty text");
    const char* null_value = vj_db_get_string_view(result, 2, &length);
    ASSERT(null_value == nullptr && length == 0, "Borrowed view should preserve SQL NULL");

    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_bind_double) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT ? + 0.5");
    ASSERT(stmt != nullptr, "Statement should not be nullptr");
    
    vj_db_bind_double(stmt, 1, 3.14);
    
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(vj_db_next(result), "Should have a row");

    double const val = vj_db_get_double(result, 0);
    ASSERT(val > 3.6 && val < 3.7, "3.14 + 0.5 should be ~3.64");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_bind_null) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (val INTEGER)");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO test VALUES (?)");
    vj_db_bind_null(stmt, 1);
    vj_db_execute_stmt(stmt);
    vj_db_statement_free(stmt);
    
    VjDbStatement* select_stmt = vj_db_prepare(conn, "SELECT val FROM test");
    VjDbResult* result = vj_db_query_stmt(select_stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    ASSERT(vj_db_is_null(result, 0), "Value should be nullptr");
    
    vj_db_result_free(result);
    vj_db_statement_free(select_stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_bind_blob) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (data BLOB)");
    
    unsigned char data[] = {0x00, 0x01, 0x02, 0xFF, 0xFE};
    
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO test VALUES (?)");
    vj_db_bind_blob(stmt, 1, data, sizeof(data));
    vj_db_execute_stmt(stmt);
    vj_db_statement_free(stmt);
    
    VjDbStatement* select_stmt = vj_db_prepare(conn, "SELECT data FROM test");
    VjDbResult* result = vj_db_query_stmt(select_stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    
    size_t size;
    void* blob = vj_db_get_blob(result, 0, &size);
    ASSERT(blob != nullptr, "Blob should not be nullptr");
    ASSERT(size == sizeof(data), "Blob size should match");
    ASSERT(memcmp(blob, data, size) == 0, "Blob data should match");
    free(blob);
    
    vj_db_result_free(result);
    vj_db_statement_free(select_stmt);
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Transaction Tests
// ============================================================================

TEST(test_db_transaction_commit) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (n INTEGER)");
    ASSERT(!vj_db_in_transaction(conn), "Fresh SQLite connection should not be in a transaction");
    
    ASSERT(vj_db_begin(conn), "BEGIN should succeed");
    ASSERT(vj_db_in_transaction(conn), "BEGIN should report an active transaction");
    vj_db_execute(conn, "INSERT INTO test VALUES (1)");
    vj_db_execute(conn, "INSERT INTO test VALUES (2)");
    ASSERT(vj_db_commit(conn), "COMMIT should succeed");
    ASSERT(!vj_db_in_transaction(conn), "COMMIT should clear the transaction state");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT COUNT(*) FROM test");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    int64_t const count = vj_db_get_int(result, 0);
    ASSERT(count == 2, "Should have 2 rows after commit");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_transaction_rollback) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (n INTEGER)");
    vj_db_execute(conn, "INSERT INTO test VALUES (1)");
    
    ASSERT(vj_db_begin(conn), "BEGIN should succeed");
    ASSERT(vj_db_in_transaction(conn), "BEGIN should report an active transaction");
    vj_db_execute(conn, "INSERT INTO test VALUES (2)");
    vj_db_execute(conn, "INSERT INTO test VALUES (3)");
    ASSERT(vj_db_rollback(conn), "ROLLBACK should succeed");
    ASSERT(!vj_db_in_transaction(conn), "ROLLBACK should clear the transaction state");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT COUNT(*) FROM test");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    int64_t const count = vj_db_get_int(result, 0);
    ASSERT(count == 1, "Should have 1 row after rollback");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Query Tests
// ============================================================================

TEST(test_db_query_multiple_rows) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE nums (n INTEGER)");
    vj_db_execute(conn, "INSERT INTO nums VALUES (1), (2), (3), (4), (5)");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT n FROM nums ORDER BY n");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(result != nullptr, "Result should not be nullptr");
    
    int count = 0;
    while (vj_db_next(result)) {
        count++;
    }
    ASSERT(count == 5, "Should have 5 rows");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_column_info) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT 1 AS num, 'hello' AS str");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(result != nullptr, "Result should not be nullptr");
    
    ASSERT(vj_db_column_count(result) == 2, "Should have 2 columns");
    ASSERT(strcmp(vj_db_column_name(result, 0), "num") == 0, "First column should be 'num'");
    ASSERT(strcmp(vj_db_column_name(result, 1), "str") == 0, "Second column should be 'str'");
    
    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// SQLite-Specific Tests
// ============================================================================

TEST(test_db_sqlite_version) {
    const char* version = vj_db_sqlite_version();
    ASSERT(version != nullptr, "Version should not be nullptr");
    ASSERT(strlen(version) > 0, "Version should not be empty");

    int const version_num = vj_db_sqlite_version_number();
    ASSERT(version_num > 3000000, "Version number should be at least 3.x");
    TEST_PASS();
}

TEST(test_db_sqlite_foreign_keys) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    ASSERT(vj_db_sqlite_set_foreign_keys(conn, true), "Enable FK should succeed");
    ASSERT(vj_db_sqlite_set_foreign_keys(conn, false), "Disable FK should succeed");
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_sqlite_journal_mode) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    ASSERT(vj_db_sqlite_set_journal_mode(conn, "MEMORY"), "Set journal mode should succeed");
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_sqlite_vacuum) {
    const char* db_path = "/tmp/test_vacuum.db";
    cleanup_test_db(db_path);
    
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite:/tmp/test_vacuum.db");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (data TEXT)");
    for (int i = 0; i < 10; i++) {
        vj_db_execute(conn, "INSERT INTO test VALUES ('some data here')");
    }
    vj_db_execute(conn, "DELETE FROM test");
    
    ASSERT(vj_db_sqlite_vacuum(conn), "VACUUM should succeed");
    
    vj_db_close(conn);
    cleanup_test_db(db_path);
    TEST_PASS();
}

void assert_sqlite_scalar_results(VjDbConnection* conn) {
    ASSERT(vj_db_sqlite_create_function(conn, "vjDouble", 1, sqlite_test_double),
           "Scalar registration should succeed");
    ASSERT(vj_db_sqlite_create_function(conn, "vjValueSize", 1, sqlite_test_value_size),
           "Value-size registration should succeed");
    ASSERT(vj_db_sqlite_create_function(conn, "vjEcho", 1, sqlite_test_echo),
           "String registration should succeed");

    VjDbResult* result = vj_db_query(
        conn, "SELECT vjDouble(21), vjValueSize(X'0001FF'), vjValueSize(NULL), vjEcho('hello')");
    ASSERT(result != nullptr, "Custom scalar query should succeed");
    ASSERT(vj_db_next(result), "Custom scalar query should return a row");
    ASSERT(vj_db_get_int(result, 0) == 42, "Integer callback should return doubled value");
    ASSERT(vj_db_get_int(result, 1) == 3, "Blob callback should receive exact byte length");
    ASSERT(vj_db_get_int(result, 2) == -1, "NULL callback input should remain NULL");
    char* echoed = vj_db_get_string(result, 3);
    ASSERT(echoed != nullptr && strcmp(echoed, "hello") == 0,
           "SQLite should copy callback string results");
    free(echoed);
    vj_db_result_free(result);
}

void assert_sqlite_scalar_rejections(VjDbConnection* conn) {
    ASSERT(!vj_db_sqlite_create_function(conn, "", 1, sqlite_test_double),
           "Empty scalar name should fail");
    ASSERT(!vj_db_sqlite_create_function(conn, "invalid", -2, sqlite_test_double),
           "Invalid scalar arity should fail");
    ASSERT(!vj_db_sqlite_create_function(conn, "invalid", 1, nullptr),
           "Null scalar callback should fail");
}

TEST(test_db_sqlite_custom_scalar_functions) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    assert_sqlite_scalar_results(conn);
    assert_sqlite_scalar_rejections(conn);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_sqlite_custom_aggregate_function) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    ASSERT(vj_db_sqlite_create_aggregate(conn, "vjSum", 1, sizeof(SqliteTestSumContext),
                                          sqlite_test_sum_step, sqlite_test_sum_final),
           "Aggregate registration should succeed");
    ASSERT(vj_db_execute(conn, "CREATE TABLE numbers (value INTEGER)") >= 0,
           "Aggregate table creation should succeed");
    ASSERT(vj_db_execute(conn, "INSERT INTO numbers VALUES (3), (5), (8)") >= 0,
           "Aggregate input insertion should succeed");

    VjDbResult* result = vj_db_query(conn, "SELECT vjSum(value) FROM numbers");
    ASSERT(result != nullptr, "Aggregate query should succeed");
    ASSERT(vj_db_next(result), "Aggregate query should return a row");
    ASSERT(vj_db_get_int(result, 0) == 16, "Aggregate context should preserve row state");
    vj_db_result_free(result);

    ASSERT(!vj_db_sqlite_create_aggregate(conn, "invalid", 1, 0,
                                           sqlite_test_sum_step, sqlite_test_sum_final),
           "Zero aggregate context size should fail");
    ASSERT(!vj_db_sqlite_create_aggregate(conn, "invalid", 1, sizeof(SqliteTestSumContext),
                                           nullptr, sqlite_test_sum_final),
           "Null aggregate step should fail");
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Schema Tests
// ============================================================================

TEST(test_db_get_tables) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE alpha (id INTEGER)");
    vj_db_execute(conn, "CREATE TABLE beta (id INTEGER)");
    vj_db_execute(conn, "CREATE TABLE gamma (id INTEGER)");
    
    int count = 0;
    VjDbTableInfo* tables = vj_db_get_tables(conn, &count);
    
    ASSERT(tables != nullptr, "Tables should not be nullptr");
    ASSERT(count == 3, "Should have 3 tables");
    
    // Free tables
    for (int i = 0; i < count; i++) {
        free(tables[i].name);
        free(tables[i].type);
    }
    free(tables);
    
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_get_columns) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, 
        "CREATE TABLE users ("
        "  id INTEGER PRIMARY KEY,"
        "  name TEXT NOT NULL,"
        "  email TEXT,"
        "  age INTEGER"
        ")");
    
    int count = 0;
    VjDbColumnInfo* columns = vj_db_get_columns(conn, "users", &count);
    
    ASSERT(columns != nullptr, "Columns should not be nullptr");
    ASSERT(count == 4, "Should have 4 columns");
    ASSERT(strcmp(columns[0].name, "id") == 0, "First column should be 'id'");
    
    // Free columns
    for (int i = 0; i < count; i++) {
        free(columns[i].name);
        free(columns[i].type);
        free(columns[i].default_value);
    }
    free(columns);
    
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(test_db_null_safety) {
    // All functions should handle nullptr gracefully
    vj_db_close(nullptr);
    ASSERT(!vj_db_ping(nullptr), "Ping on nullptr should return false");
    ASSERT(vj_db_execute(nullptr, "SELECT 1") < 0, "Execute on nullptr should fail");
    ASSERT(vj_db_prepare(nullptr, "SELECT 1") == nullptr, "Prepare on nullptr should return nullptr");
    vj_db_statement_free(nullptr);
    vj_db_result_free(nullptr);
    ASSERT(!vj_db_begin(nullptr), "Begin on nullptr should return false");
    ASSERT(!vj_db_commit(nullptr), "Commit on nullptr should return false");
    ASSERT(!vj_db_rollback(nullptr), "Rollback on nullptr should return false");
    TEST_PASS();
}

TEST(test_db_special_characters) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (val TEXT)");
    
    const char* special = "Hello\nWorld\t\"Test\"'Quote'";
    
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO test VALUES (?)");
    vj_db_bind_string(stmt, 1, special);
    vj_db_execute_stmt(stmt);
    vj_db_statement_free(stmt);
    
    VjDbStatement* select_stmt = vj_db_prepare(conn, "SELECT val FROM test");
    VjDbResult* result = vj_db_query_stmt(select_stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    
    char* val = vj_db_get_string(result, 0);
    ASSERT(strcmp(val, special) == 0, "Special characters should be preserved");
    free(val);
    
    vj_db_result_free(result);
    vj_db_statement_free(select_stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_db_unicode) {
    vj_db_sqlite_register();
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "Connection should not be nullptr");
    
    vj_db_execute(conn, "CREATE TABLE test (val TEXT)");
    
    const char* unicode = "Hello 世界";  // Simplified for test
    
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO test VALUES (?)");
    vj_db_bind_string(stmt, 1, unicode);
    vj_db_execute_stmt(stmt);
    vj_db_statement_free(stmt);
    
    VjDbStatement* select_stmt = vj_db_prepare(conn, "SELECT val FROM test");
    VjDbResult* result = vj_db_query_stmt(select_stmt);
    ASSERT(vj_db_next(result), "Should have a row");
    
    char* val = vj_db_get_string(result, 0);
    ASSERT(strcmp(val, unicode) == 0, "Unicode should be preserved");
    free(val);
    
    vj_db_result_free(result);
    vj_db_statement_free(select_stmt);
    vj_db_close(conn);
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

} // namespace

int main(void) {
    TEST_SUITE_BEGIN("VJ Database Module Tests");
    
    // Connection tests
    RUN_TEST(test_db_sqlite_driver_register);
    RUN_TEST(test_db_connect_memory);
    RUN_TEST(test_db_connect_file);
    RUN_TEST(test_db_connect_invalid_driver);
    RUN_TEST(test_db_pool_reuses_connection_and_resets_transaction);
    RUN_TEST(test_db_ping);
    
    // Execution tests
    RUN_TEST(test_db_execute_create);
    RUN_TEST(test_db_execute_insert);
    RUN_TEST(test_db_execute_invalid);
    
    // Prepared statement tests
    RUN_TEST(test_db_prepare);
    RUN_TEST(test_db_bind_int);
    RUN_TEST(test_db_bind_string);
    RUN_TEST(test_db_get_string_view_preserves_bytes);
    RUN_TEST(test_db_bind_double);
    RUN_TEST(test_db_bind_null);
    RUN_TEST(test_db_bind_blob);
    
    // Transaction tests
    RUN_TEST(test_db_transaction_commit);
    RUN_TEST(test_db_transaction_rollback);
    
    // Query tests
    RUN_TEST(test_db_query_multiple_rows);
    RUN_TEST(test_db_column_info);
    
    // SQLite-specific tests
    RUN_TEST(test_db_sqlite_version);
    RUN_TEST(test_db_sqlite_foreign_keys);
    RUN_TEST(test_db_sqlite_journal_mode);
    RUN_TEST(test_db_sqlite_vacuum);
    RUN_TEST(test_db_sqlite_custom_scalar_functions);
    RUN_TEST(test_db_sqlite_custom_aggregate_function);
    
    // Schema tests
    RUN_TEST(test_db_get_tables);
    RUN_TEST(test_db_get_columns);
    
    // Edge cases
    RUN_TEST(test_db_null_safety);
    RUN_TEST(test_db_special_characters);
    RUN_TEST(test_db_unicode);
    
    TEST_SUITE_END();
}
