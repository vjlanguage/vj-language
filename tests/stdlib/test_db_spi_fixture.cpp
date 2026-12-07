/**
 * @file test_db_spi_fixture.cpp
 * @brief Fictional out-of-tree driver SPI fixture for VJLANG-STDLIB-LAYER-003.3
 *
 * This test proves that a non-SQLite driver can satisfy the VjDbDriver SPI
 * (vj_db_register_driver + the full vtable) without forking engine/vj/cpp/std/db.vj.
 *
 * The driver named "fictional" uses VJ_DB_POSTGRES as its type slot to prove
 * that the URL type can be filled by an out-of-tree package.  It is NOT a
 * PostgreSQL implementation — it is a minimal in-memory stub.
 */

#include <cstdint>
#include <_string.h>
#include "../test.h"
#include "vj/db.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>

// ============================================================================
// Fictional driver — minimal in-memory implementation
// ============================================================================

namespace {

struct FictionalConnection {
    VjDbDriver* driver;          // must be first — matches VjDbConnection header
    char error_message[256];
    int error_code;
    bool connected;
    char last_sql[512];
    int64_t last_insert_id;
};

struct FictionalStatement {
    VjDbConnection* conn;        // must be first — matches VjDbStatement header
    char* sql;
    int64_t bound_int;
    char* bound_string;
    bool has_bound_int;
    bool has_bound_string;
    bool has_bound_null;
};

struct FictionalResult {
    VjDbStatement* stmt;         // must be first — matches VjDbResult header
    int row_index;
    bool finished;
};

static VjDbConnection* fictional_connect(const VjDbConnectionInfo* /*info*/);
static void fictional_close(VjDbConnection* /*c*/);
static bool fictional_ping(VjDbConnection* /*c*/);
static const char* fictional_error(VjDbConnection* /*c*/);
static int fictional_error_code(VjDbConnection* /*c*/);
static VjDbStatement* fictional_prepare(VjDbConnection* /*c*/, const char* /*sql*/);
static void fictional_stmt_free(VjDbStatement* /*s*/);
static void fictional_clear_bindings(VjDbStatement* /*s*/);
static void fictional_reset(VjDbStatement* /*s*/);
static bool fictional_bind_null(VjDbStatement* /*s*/, int /*unused*/);
static bool fictional_bind_int(VjDbStatement* /*s*/, int /*unused*/, int64_t /*value*/);
static bool fictional_bind_double(VjDbStatement* /*unused*/, int /*unused*/, double /*unused*/);
static bool fictional_bind_string(VjDbStatement* /*s*/, int /*unused*/, const char* /*value*/,
                                  size_t /*len*/);
static bool fictional_bind_blob(VjDbStatement* /*unused*/, int /*unused*/, const void* /*unused*/,
                                size_t /*unused*/);
static int64_t fictional_execute(VjDbStatement* /*s*/);
static VjDbResult* fictional_query(VjDbStatement* /*s*/);
static int64_t fictional_last_insert_id(VjDbConnection* /*c*/);
static void fictional_result_free(VjDbResult* /*r*/);
static bool fictional_next(VjDbResult* /*r*/);
static int fictional_column_count(VjDbResult* /*unused*/);
static const char* fictional_column_name(VjDbResult* /*unused*/, int /*index*/);
static VjDbValueType fictional_column_type(VjDbResult* /*unused*/, int /*index*/);
static bool fictional_is_null(VjDbResult* /*unused*/, int /*unused*/);
static int64_t fictional_get_int(VjDbResult* /*unused*/, int /*unused*/);
static double fictional_get_double(VjDbResult* /*unused*/, int /*unused*/);
static char* fictional_get_string(VjDbResult* /*unused*/, int /*unused*/, size_t* /*length*/);
static void* fictional_get_blob(VjDbResult* /*unused*/, int /*unused*/, size_t* /*length*/);
static bool fictional_begin(VjDbConnection* /*unused*/);
static bool fictional_commit(VjDbConnection* /*unused*/);
static bool fictional_rollback(VjDbConnection* /*unused*/);
static VjDbTableInfo* fictional_get_tables(VjDbConnection* /*unused*/, int* /*count*/);
static VjDbColumnInfo* fictional_get_columns(VjDbConnection* /*unused*/, const char* /*unused*/,
                                             int* /*count*/);
static char* fictional_escape_string(VjDbConnection* /*unused*/, const char* /*str*/);
static char* fictional_quote_identifier(VjDbConnection* /*unused*/, const char* /*id*/);
static const char* fictional_version(VjDbConnection* /*unused*/);

VjDbDriver g_fictional_driver = {
    .name = "fictional",
    .type = VJ_DB_POSTGRES,
    .connect = fictional_connect,
    .close = fictional_close,
    .ping = fictional_ping,
    .error = fictional_error,
    .error_code = fictional_error_code,
    .prepare = fictional_prepare,
    .stmt_free = fictional_stmt_free,
    .clear_bindings = fictional_clear_bindings,
    .reset = fictional_reset,
    .bind_null = fictional_bind_null,
    .bind_int = fictional_bind_int,
    .bind_double = fictional_bind_double,
    .bind_string = fictional_bind_string,
    .bind_blob = fictional_bind_blob,
    .execute = fictional_execute,
    .query = fictional_query,
    .last_insert_id = fictional_last_insert_id,
    .result_free = fictional_result_free,
    .next = fictional_next,
    .column_count = fictional_column_count,
    .column_name = fictional_column_name,
    .column_type = fictional_column_type,
    .is_null = fictional_is_null,
    .get_int = fictional_get_int,
    .get_double = fictional_get_double,
    .get_string = fictional_get_string,
    .get_blob = fictional_get_blob,
    .begin = fictional_begin,
    .commit = fictional_commit,
    .rollback = fictional_rollback,
    .get_tables = fictional_get_tables,
    .get_columns = fictional_get_columns,
    .escape_string = fictional_escape_string,
    .quote_identifier = fictional_quote_identifier,
    .version = fictional_version,
};

// ============================================================================
// Fictional driver function implementations
// ============================================================================

VjDbConnection* fictional_connect(const VjDbConnectionInfo* info) {
    if (!info) return nullptr;
    auto* conn = static_cast<FictionalConnection*>(calloc(1, sizeof(FictionalConnection)));
    if (!conn) return nullptr;
    conn->driver = &g_fictional_driver;
    conn->connected = true;
    conn->error_code = 0;
    conn->error_message[0] = '\0';
    return (VjDbConnection*)conn;
}

void fictional_close(VjDbConnection* c) {
    auto* conn = (FictionalConnection*)c;
    if (!conn) return;
    conn->connected = false;
    free(conn);
}

bool fictional_ping(VjDbConnection* c) {
    auto* conn = (FictionalConnection*)c;
    return (conn != nullptr) && conn->connected;
}

const char* fictional_error(VjDbConnection* c) {
    auto* conn = (FictionalConnection*)c;
    return conn ? conn->error_message : "null";
}

int fictional_error_code(VjDbConnection* c) {
    auto* conn = (FictionalConnection*)c;
    return conn ? conn->error_code : -1;
}

VjDbStatement* fictional_prepare(VjDbConnection* c, const char* sql) {
    if (!c || !sql) return nullptr;
    auto* stmt = static_cast<FictionalStatement*>(calloc(1, sizeof(FictionalStatement)));
    if (!stmt) return nullptr;
    stmt->conn = c;
    stmt->sql = strdup(sql);
    return (VjDbStatement*)stmt;
}

void fictional_stmt_free(VjDbStatement* s) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt) return;
    free(stmt->sql);
    free(stmt->bound_string);
    free(stmt);
}

void fictional_clear_bindings(VjDbStatement* s) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt) return;
    stmt->has_bound_int = false;
    stmt->has_bound_string = false;
    stmt->has_bound_null = false;
    free(stmt->bound_string);
    stmt->bound_string = nullptr;
}

void fictional_reset(VjDbStatement* s) {
    (void)s;
}

bool fictional_bind_null(VjDbStatement* s, int /*unused*/) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt) return false;
    stmt->has_bound_null = true;
    return true;
}

bool fictional_bind_int(VjDbStatement* s, int /*unused*/, int64_t value) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt) return false;
    stmt->bound_int = value;
    stmt->has_bound_int = true;
    return true;
}

bool fictional_bind_double(VjDbStatement* /*unused*/, int /*unused*/, double /*unused*/) {
    return true;
}

bool fictional_bind_string(VjDbStatement* s, int /*unused*/, const char* value, size_t len) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt) return false;
    free(stmt->bound_string);
    stmt->bound_string = static_cast<char*>(malloc(len + 1));
    if (stmt->bound_string) {
        memcpy(stmt->bound_string, value, len);
        stmt->bound_string[len] = '\0';
    }
    stmt->has_bound_string = true;
    return true;
}

bool fictional_bind_blob(VjDbStatement* /*unused*/, int /*unused*/, const void* /*unused*/,
                         size_t /*unused*/) {
    return true;
}

int64_t fictional_execute(VjDbStatement* s) {
    auto* stmt = (FictionalStatement*)s;
    if (!stmt || !stmt->conn) return -1;
    auto* conn = (FictionalConnection*)stmt->conn;
    if (stmt->sql) {
        snprintf(conn->last_sql, sizeof(conn->last_sql), "%s", stmt->sql);
    }
    conn->last_insert_id = 42;
    return 1;
}

VjDbResult* fictional_query(VjDbStatement* s) {
    if (!s) return nullptr;
    auto* result = static_cast<FictionalResult*>(calloc(1, sizeof(FictionalResult)));
    if (!result) return nullptr;
    result->stmt = s;
    result->row_index = -1;
    result->finished = false;
    return (VjDbResult*)result;
}

int64_t fictional_last_insert_id(VjDbConnection* c) {
    auto* conn = (FictionalConnection*)c;
    return conn ? conn->last_insert_id : 0;
}

void fictional_result_free(VjDbResult* r) {
    free(r);
}

bool fictional_next(VjDbResult* r) {
    auto* result = (FictionalResult*)r;
    if (!result || result->finished) return false;
    result->row_index++;
    if (result->row_index >= 1) {
        result->finished = true;
        return false;
    }
    return true;
}

int fictional_column_count(VjDbResult* /*unused*/) {
    return 2;
}

const char* fictional_column_name(VjDbResult* /*unused*/, int index) {
    return index == 0 ? "id" : "name";
}

VjDbValueType fictional_column_type(VjDbResult* /*unused*/, int index) {
    return index == 0 ? VJ_DB_TYPE_INT : VJ_DB_TYPE_STRING;
}

bool fictional_is_null(VjDbResult* /*unused*/, int /*unused*/) {
    return false;
}

int64_t fictional_get_int(VjDbResult* /*unused*/, int /*unused*/) {
    return 99;
}

double fictional_get_double(VjDbResult* /*unused*/, int /*unused*/) {
    return 0.0;
}

char* fictional_get_string(VjDbResult* /*unused*/, int /*unused*/, size_t* length) {
    const char* val = "fictional_row";
    if (length) *length = strlen(val);
    return strdup(val);
}

void* fictional_get_blob(VjDbResult* /*unused*/, int /*unused*/, size_t* length) {
    if (length) *length = 0;
    return nullptr;
}

bool fictional_begin(VjDbConnection* /*unused*/) {
    return true;
}
bool fictional_commit(VjDbConnection* /*unused*/) {
    return true;
}
bool fictional_rollback(VjDbConnection* /*unused*/) {
    return true;
}

VjDbTableInfo* fictional_get_tables(VjDbConnection* /*unused*/, int* count) {
    if (count) *count = 0;
    return nullptr;
}

VjDbColumnInfo* fictional_get_columns(VjDbConnection* /*unused*/, const char* /*unused*/,
                                      int* count) {
    if (count) *count = 0;
    return nullptr;
}

char* fictional_escape_string(VjDbConnection* /*unused*/, const char* str) {
    return str ? strdup(str) : nullptr;
}

char* fictional_quote_identifier(VjDbConnection* /*unused*/, const char* id) {
    if (!id) return nullptr;
    size_t const len = strlen(id);
    char* q = static_cast<char*>(malloc(len + 3));
    snprintf(q, len + 3, "\"%s\"", id);
    return q;
}

const char* fictional_version(VjDbConnection* /*unused*/) {
    return "fictional-1.0";
}

// ============================================================================
// Tests
// ============================================================================

TEST(test_spi_sqlite_only_at_init) {
    vj_db_cleanup();
    vj_db_init();
    ASSERT(vj_db_get_driver(VJ_DB_SQLITE) != nullptr,
           "SQLite must be registered by vj_db_init");
    ASSERT(vj_db_get_driver(VJ_DB_POSTGRES) == nullptr,
           "PostgreSQL slot must be empty after vj_db_init");
    ASSERT(vj_db_get_driver(VJ_DB_MYSQL) == nullptr,
           "MySQL slot must be empty after vj_db_init");
    TEST_PASS();
}

TEST(test_spi_register_fictional_driver) {
    vj_db_register_driver(&g_fictional_driver);
    VjDbDriver const* drv = vj_db_get_driver(VJ_DB_POSTGRES);
    ASSERT(drv != nullptr, "Fictional driver should be retrievable");
    ASSERT(strcmp(drv->name, "fictional") == 0, "Driver name should be 'fictional'");
    ASSERT(drv->type == VJ_DB_POSTGRES, "Driver type slot should be VJ_DB_POSTGRES");
    TEST_PASS();
}

TEST(test_spi_fictional_connect_via_url) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Fictional driver connect should succeed");
    ASSERT(vj_db_ping(conn), "Fictional connection should be pingable");
    const char* ver = vj_db_version(conn);
    ASSERT(ver != nullptr && strcmp(ver, "fictional-1.0") == 0,
           "Version should come from fictional driver");
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_spi_fictional_prepare_exec) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Connect should succeed");

    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO t VALUES (?)");
    ASSERT(stmt != nullptr, "Prepare should succeed on fictional driver");
    ASSERT(vj_db_bind_int(stmt, 1, 77), "bind_int should succeed");
    int64_t const rows = vj_db_execute_stmt(stmt);
    ASSERT(rows >= 0, "execute should succeed");
    ASSERT(vj_db_last_insert_id(conn) == 42,
           "last_insert_id should come from fictional driver");
    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

void assert_spi_query_result(VjDbConnection* conn) {
    VjDbStatement* stmt = vj_db_prepare(conn, "SELECT id, name FROM t");
    ASSERT(stmt != nullptr, "Prepare should succeed");
    VjDbResult* result = vj_db_query_stmt(stmt);
    ASSERT(result != nullptr, "query should succeed");

    ASSERT(vj_db_column_count(result) == 2, "Should have 2 columns");
    ASSERT(strcmp(vj_db_column_name(result, 0), "id") == 0, "Column 0 should be 'id'");
    ASSERT(strcmp(vj_db_column_name(result, 1), "name") == 0, "Column 1 should be 'name'");

    ASSERT(vj_db_next(result), "First next() should return true");
    ASSERT(vj_db_get_int(result, 0) == 99, "get_int should return fictional value");
    char* str = vj_db_get_string(result, 1);
    ASSERT(str != nullptr && strcmp(str, "fictional_row") == 0,
           "get_string should return fictional value");
    free(str);

    ASSERT(!vj_db_next(result), "Second next() should return false");

    vj_db_result_free(result);
    vj_db_statement_free(stmt);
    vj_db_close(conn);
}

TEST(test_spi_fictional_query_result) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Connect should succeed");
    assert_spi_query_result(conn);
    TEST_PASS();
}

TEST(test_spi_fictional_transactions) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Connect should succeed");
    ASSERT(vj_db_begin(conn), "begin should succeed on fictional driver");
    ASSERT(vj_db_commit(conn), "commit should succeed on fictional driver");
    ASSERT(vj_db_begin(conn), "begin again should succeed");
    ASSERT(vj_db_rollback(conn), "rollback should succeed on fictional driver");
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_spi_fictional_bind_variants) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Connect should succeed");
    VjDbStatement* stmt = vj_db_prepare(conn, "INSERT INTO t VALUES (?,?,?,?)");
    ASSERT(stmt != nullptr, "Prepare should succeed");

    ASSERT(vj_db_bind_null(stmt, 1), "bind_null should succeed");
    ASSERT(vj_db_bind_int(stmt, 2, 100), "bind_int should succeed");
    ASSERT(vj_db_bind_string(stmt, 3, "hello"), "bind_string should succeed");
    ASSERT(vj_db_bind_double(stmt, 4, 3.14), "bind_double should succeed");
    vj_db_clear_bindings(stmt);
    vj_db_reset(stmt);

    vj_db_statement_free(stmt);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_spi_fictional_error) {
    VjDbConnection* conn = vj_db_connect("postgres://fictional/demo");
    ASSERT(conn != nullptr, "Connect should succeed");
    const char* err = vj_db_error(conn);
    ASSERT(err != nullptr, "error should return non-null");
    int const code = vj_db_error_code(conn);
    ASSERT(code == 0, "error_code on fresh connection should be 0");
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_spi_sqlite_still_works_after_fictional) {
    VjDbConnection* conn = vj_db_connect("sqlite::memory:");
    ASSERT(conn != nullptr, "SQLite connect should still work");
    ASSERT(vj_db_ping(conn), "SQLite ping should succeed");
    int64_t r = vj_db_execute(conn, "CREATE TABLE spi_test (v INTEGER)");
    ASSERT(r >= 0, "SQLite execute should still work");
    r = vj_db_execute(conn, "INSERT INTO spi_test VALUES (7)");
    ASSERT(r >= 0, "SQLite insert should work");
    VjDbResult* result = vj_db_query(conn, "SELECT v FROM spi_test");
    ASSERT(result != nullptr, "SQLite query should work");
    ASSERT(vj_db_next(result), "SQLite query should return a row");
    ASSERT(vj_db_get_int(result, 0) == 7, "SQLite value should be correct");
    vj_db_result_free(result);
    vj_db_close(conn);
    TEST_PASS();
}

TEST(test_spi_no_stdlib_db_vj_modified) {
    FILE* f = fopen("engine/vj/cpp/std/db.vj", "r");
    ASSERT(f != nullptr, "engine/vj/cpp/std/db.vj must exist");
    char buf[8192];
    size_t const n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    ASSERT(strstr(buf, "fictional") == nullptr,
           "engine/vj/cpp/std/db.vj must not reference the fictional driver");
    ASSERT(strstr(buf, "FictionalConnection") == nullptr,
           "engine/vj/cpp/std/db.vj must not reference FictionalConnection");
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

} // namespace

int main(void) {
    TEST_SUITE_BEGIN("VJ Database SPI Fixture Tests (VJLANG-STDLIB-LAYER-003.3)");

    RUN_TEST(test_spi_sqlite_only_at_init);
    RUN_TEST(test_spi_register_fictional_driver);
    RUN_TEST(test_spi_fictional_connect_via_url);
    RUN_TEST(test_spi_fictional_prepare_exec);
    RUN_TEST(test_spi_fictional_query_result);
    RUN_TEST(test_spi_fictional_transactions);
    RUN_TEST(test_spi_fictional_bind_variants);
    RUN_TEST(test_spi_fictional_error);
    RUN_TEST(test_spi_sqlite_still_works_after_fictional);
    RUN_TEST(test_spi_no_stdlib_db_vj_modified);

    TEST_SUITE_END();
}
