/**
 * @file db_sqlite.cpp
 * @brief SQLite Database Driver Implementation
 *
 * Implements the VjDbDriver interface for SQLite databases.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/db_sqlite_stdlib_impl.hpp"

#include <sqlite3.h>
#include <cstdlib>
#include <cstdint>
#include <climits>

#include <cstring>
#include <cstdio>

#define vj_db_sqlite_driver vj_db_sqlite_driver_impl
#define vj_db_sqlite_register vj_db_sqlite_register_impl
#define vj_db_sqlite_set_foreign_keys vj_db_sqlite_set_foreign_keys_impl
#define vj_db_sqlite_set_journal_mode vj_db_sqlite_set_journal_mode_impl
#define vj_db_sqlite_set_synchronous vj_db_sqlite_set_synchronous_impl
#define vj_db_sqlite_set_busy_timeout vj_db_sqlite_set_busy_timeout_impl
#define vj_db_sqlite_changes vj_db_sqlite_changes_impl
#define vj_db_sqlite_total_changes vj_db_sqlite_total_changes_impl
#define vj_db_sqlite_interrupt vj_db_sqlite_interrupt_impl
#define vj_db_sqlite_vacuum vj_db_sqlite_vacuum_impl
#define vj_db_sqlite_backup vj_db_sqlite_backup_impl
#define vj_db_sqlite_version vj_db_sqlite_version_impl
#define vj_db_sqlite_version_number vj_db_sqlite_version_number_impl
#define vj_db_sqlite_create_function vj_db_sqlite_create_function_impl
#define vj_db_sqlite_create_aggregate vj_db_sqlite_create_aggregate_impl
#define vj_db_sqlite_get_handle vj_db_sqlite_get_handle_impl
#define vj_db_sqlite_stmt_get_handle vj_db_sqlite_stmt_get_handle_impl
#define vj_db_sqlite_has_option vj_db_sqlite_has_option_impl

namespace vj::stdlib {

static bool sqlite_debug_enabled() {
    const char* value = std::getenv("VJ_DB_DEBUG");
    return value && value[0] != '\0' && std::strcmp(value, "0") != 0;
}


// ============================================================================
// Forward Declarations
// ============================================================================

static VjDbConnection* sqlite_connect(const VjDbConnectionInfo* info);
static void sqlite_close(VjDbConnection* conn);
static bool sqlite_ping(VjDbConnection* conn);
static const char* sqlite_error(VjDbConnection* conn);
static int sqlite_error_code(VjDbConnection* conn);
static VjDbStatement* sqlite_prepare(VjDbConnection* conn, const char* sql);
static void sqlite_stmt_free(VjDbStatement* stmt);
static void sqlite_clear_bindings(VjDbStatement* stmt);
static void sqlite_reset(VjDbStatement* stmt);
static bool sqlite_bind_null(VjDbStatement* stmt, int index);
static bool sqlite_bind_int(VjDbStatement* stmt, int index, int64_t value);
static bool sqlite_bind_double(VjDbStatement* stmt, int index, double value);
static bool sqlite_bind_string(VjDbStatement* stmt, int index, const char* value, size_t length);
static bool sqlite_bind_blob(VjDbStatement* stmt, int index, const void* data, size_t length);
static int64_t sqlite_execute(VjDbStatement* stmt);
static VjDbResult* sqlite_query(VjDbStatement* stmt);
static int64_t sqlite_last_insert_id(VjDbConnection* conn);
static void sqlite_result_free(VjDbResult* result);
static bool sqlite_next(VjDbResult* result);
static int sqlite_column_count(VjDbResult* result);
static const char* sqlite_column_name(VjDbResult* result, int index);
static VjDbValueType sqlite_column_type(VjDbResult* result, int index);
static bool sqlite_is_null(VjDbResult* result, int column);
static int64_t sqlite_get_int(VjDbResult* result, int column);
static double sqlite_get_double(VjDbResult* result, int column);
static char* sqlite_get_string(VjDbResult* result, int column, size_t* length);
static const char* sqlite_get_string_view(VjDbResult* result, int column, size_t* length);
static void* sqlite_get_blob(VjDbResult* result, int column, size_t* length);
static bool sqlite_begin(VjDbConnection* conn);
static bool sqlite_commit(VjDbConnection* conn);
static bool sqlite_rollback(VjDbConnection* conn);
static VjDbTableInfo* sqlite_get_tables(VjDbConnection* conn, int* count);
static VjDbColumnInfo* sqlite_get_columns(VjDbConnection* conn, const char* table, int* count);
static char* sqlite_escape_string_func(VjDbConnection* conn, const char* str);
static char* sqlite_quote_identifier(VjDbConnection* conn, const char* id);
static const char* sqlite_version(VjDbConnection* conn);

// ============================================================================
// Driver Instance
// ============================================================================

static VjDbDriver g_sqlite_driver = {
    .name = "sqlite",
    .type = VJ_DB_SQLITE,
    .connect = sqlite_connect,
    .close = sqlite_close,
    .ping = sqlite_ping,
    .error = sqlite_error,
    .error_code = sqlite_error_code,
    .prepare = sqlite_prepare,
    .stmt_free = sqlite_stmt_free,
    .clear_bindings = sqlite_clear_bindings,
    .reset = sqlite_reset,
    .bind_null = sqlite_bind_null,
    .bind_int = sqlite_bind_int,
    .bind_double = sqlite_bind_double,
    .bind_string = sqlite_bind_string,
    .bind_blob = sqlite_bind_blob,
    .execute = sqlite_execute,
    .query = sqlite_query,
    .last_insert_id = sqlite_last_insert_id,
    .result_free = sqlite_result_free,
    .next = sqlite_next,
    .column_count = sqlite_column_count,
    .column_name = sqlite_column_name,
    .column_type = sqlite_column_type,
    .is_null = sqlite_is_null,
    .get_int = sqlite_get_int,
    .get_double = sqlite_get_double,
    .get_string = sqlite_get_string,
    .get_string_view = sqlite_get_string_view,
    .get_blob = sqlite_get_blob,
    .begin = sqlite_begin,
    .commit = sqlite_commit,
    .rollback = sqlite_rollback,
    .get_tables = sqlite_get_tables,
    .get_columns = sqlite_get_columns,
    .escape_string = sqlite_escape_string_func,
    .quote_identifier = sqlite_quote_identifier,
    .version = sqlite_version,
};

VjDbDriver* vj_db_sqlite_driver(void) {
    return &g_sqlite_driver;
}

void vj_db_sqlite_register(void) {
    vj_db_register_driver(&g_sqlite_driver);
}

// ============================================================================
// Helper to cast to header types
// ============================================================================

static inline VjDbSqliteConnection* to_sqlite_conn(VjDbConnection* conn) {
    return (VjDbSqliteConnection*)conn;
}

static inline VjDbSqliteStatement* to_sqlite_stmt(VjDbStatement* stmt) {
    return (VjDbSqliteStatement*)stmt;
}

static inline VjDbSqliteResult* to_sqlite_result(VjDbResult* result) {
    return (VjDbSqliteResult*)result;
}

static inline VjDbSqliteStatement* result_sqlite_stmt(VjDbSqliteResult* sr) {
    return to_sqlite_stmt(sr->stmt);
}

static inline sqlite3* get_db(VjDbSqliteConnection* sc) {
    return (sqlite3*)sc->sqlite_handle;
}

static inline sqlite3_stmt* get_stmt(VjDbSqliteStatement* ss) {
    return (sqlite3_stmt*)ss->sqlite_stmt;
}

// ============================================================================
// Connection Implementation
// ============================================================================

static VjDbConnection* sqlite_connect(const VjDbConnectionInfo* info) {
    if (!info || !info->database) return nullptr;

    VjDbSqliteConnection* conn = static_cast<VjDbSqliteConnection*>(vj_heap_calloc(1, sizeof(VjDbSqliteConnection)));
    if (!conn) return nullptr;

    conn->driver = &g_sqlite_driver;
    conn->database_path = vj_heap_strdup(info->database);
    conn->busy_timeout_ms = 5000;

    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;

    // Handle :memory: database
    const char* db_path = info->database;
    if (strcmp(db_path, ":memory:") == 0) {
        flags |= SQLITE_OPEN_MEMORY;
    }

    sqlite3* db = nullptr;
    int const rc = sqlite3_open_v2(db_path, &db, flags, nullptr);
    if (rc != SQLITE_OK) {
        if (db) {
            snprintf(conn->error_message, sizeof(conn->error_message),
                     "%s", sqlite3_errmsg(db));
            sqlite3_close(db);
        }
        conn->error_code = rc;
        conn->sqlite_handle = nullptr;
        if (sqlite_debug_enabled()) {
            std::fprintf(stderr, "[vj-db] open failed path=%s rc=%d error=%s\n",
                         db_path, rc, conn->error_message);
        }
        return (VjDbConnection*)conn;
    }

    conn->sqlite_handle = db;

    // Set defaults
    sqlite3_busy_timeout(db, conn->busy_timeout_ms);
    sqlite3_exec(db, "PRAGMA foreign_keys = ON", nullptr, nullptr, nullptr);

    if (sqlite_debug_enabled()) {
        std::fprintf(stderr, "[vj-db] open path=%s handle=%p\n", db_path,
                     static_cast<void*>(db));
    }

    return (VjDbConnection*)conn;
}

static void sqlite_close(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc) return;

    if (sc->sqlite_handle) {
        sqlite3_close(get_db(sc));
        sc->sqlite_handle = nullptr;
    }
    vj_heap_free(sc->database_path);
    vj_heap_free(sc->version_string);
    vj_heap_free(sc);
}

static bool sqlite_ping(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    int const rc = sqlite3_exec(get_db(sc), "SELECT 1", nullptr, nullptr, nullptr);
    return rc == SQLITE_OK;
}

static const char* sqlite_error(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc) return "nullptr connection";
    if (sc->sqlite_handle) {
        return sqlite3_errmsg(get_db(sc));
    }
    return sc->error_message;
}

static int sqlite_error_code(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc) return -1;
    return sc->error_code;
}

// ============================================================================
// Statement Implementation
// ============================================================================

static VjDbStatement* sqlite_prepare(VjDbConnection* conn, const char* sql) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle || !sql) return nullptr;

    VjDbSqliteStatement* stmt = static_cast<VjDbSqliteStatement*>(vj_heap_calloc(1, sizeof(VjDbSqliteStatement)));
    if (!stmt) return nullptr;

    stmt->conn = (VjDbConnection*)sc;
    stmt->sql = vj_heap_strdup(sql);

    sqlite3_stmt* sqlite_stmt = nullptr;
    int const rc = sqlite3_prepare_v2(get_db(sc), sql, -1, &sqlite_stmt, nullptr);
    if (rc != SQLITE_OK) {
        if (sqlite_debug_enabled()) {
            std::fprintf(stderr, "[vj-db] prepare failed path=%s rc=%d error=%s sql=%s\n",
                         sc->database_path ? sc->database_path : "", rc,
                         sqlite3_errmsg(get_db(sc)), sql);
        }
        vj_heap_free(stmt->sql);
        vj_heap_free(stmt);
        return nullptr;
    }

    stmt->sqlite_stmt = sqlite_stmt;
    stmt->param_count = sqlite3_bind_parameter_count(sqlite_stmt);

    return (VjDbStatement*)stmt;
}

static void sqlite_stmt_free(VjDbStatement* stmt) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss) return;

    if (ss->sqlite_stmt) {
        sqlite3_finalize(get_stmt(ss));
    }
    vj_heap_free(ss->sql);
    vj_heap_free(ss);
}

static void sqlite_clear_bindings(VjDbStatement* stmt) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return;
    sqlite3_clear_bindings(get_stmt(ss));
}

static void sqlite_reset(VjDbStatement* stmt) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return;
    sqlite3_reset(get_stmt(ss));
}

// ============================================================================
// Parameter Binding
// ============================================================================

static bool sqlite_bind_null(VjDbStatement* stmt, int index) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return false;
    return sqlite3_bind_null(get_stmt(ss), index) == SQLITE_OK;
}

static bool sqlite_bind_int(VjDbStatement* stmt, int index, int64_t value) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return false;
    return sqlite3_bind_int64(get_stmt(ss), index, value) == SQLITE_OK;
}

static bool sqlite_bind_double(VjDbStatement* stmt, int index, double value) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return false;
    return sqlite3_bind_double(get_stmt(ss), index, value) == SQLITE_OK;
}

static bool sqlite_bind_string(VjDbStatement* stmt, int index, const char* value, size_t length) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return false;

    if (!value) {
        return sqlite3_bind_null(get_stmt(ss), index) == SQLITE_OK;
    }

    return sqlite3_bind_text(get_stmt(ss), index, value, (int)length, SQLITE_TRANSIENT) == SQLITE_OK; // NOLINT(performance-no-int-to-ptr)
}

static bool sqlite_bind_blob(VjDbStatement* stmt, int index, const void* data, size_t length) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return false;

    if (!data || length == 0) {
        return sqlite3_bind_null(get_stmt(ss), index) == SQLITE_OK;
    }

    return sqlite3_bind_blob(get_stmt(ss), index, data, (int)length, SQLITE_TRANSIENT) == SQLITE_OK; // NOLINT(performance-no-int-to-ptr)
}

// ============================================================================
// Execution
// ============================================================================

static int64_t sqlite_execute(VjDbStatement* stmt) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt || !ss->conn) return -1;

    int const rc = sqlite3_step(get_stmt(ss));
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        return -1;
    }

    sqlite3_reset(get_stmt(ss));
    return sqlite3_changes(get_db(to_sqlite_conn(ss->conn)));
}

static VjDbResult* sqlite_query(VjDbStatement* stmt) {
    VjDbSqliteStatement* ss = to_sqlite_stmt(stmt);
    if (!ss || !ss->sqlite_stmt) return nullptr;

    VjDbSqliteResult* result = static_cast<VjDbSqliteResult*>(vj_heap_calloc(1, sizeof(VjDbSqliteResult)));
    if (!result) return nullptr;

    result->stmt = (VjDbStatement*)ss;
    result->column_count = sqlite3_column_count(get_stmt(ss));
    result->has_row = false;
    result->finished = false;

    return (VjDbResult*)result;
}

static int64_t sqlite_last_insert_id(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return 0;
    return sqlite3_last_insert_rowid(get_db(sc));
}

// ============================================================================
// Result Set
// ============================================================================

static void sqlite_result_free(VjDbResult* result) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    if (!sr) return;

    // Statement ownership belongs to caller (see vj_db_query/vj_db_query_stmt contract).
    sr->stmt = nullptr;

    if (sr->column_names) {
        for (int i = 0; i < sr->column_count; i++) {
            vj_heap_free(sr->column_names[i]);
        }
        vj_heap_free(sr->column_names);
    }

    vj_heap_free(sr);
}

static bool sqlite_next(VjDbResult* result) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return false;

    if (sr->finished) return false;

    int const rc = sqlite3_step(get_stmt(ss));

    if (rc == SQLITE_ROW) {
        to_sqlite_conn(ss->conn)->error_code = SQLITE_OK;
        sr->has_row = true;
        if (sqlite_debug_enabled()) {
            std::fprintf(stderr, "[vj-db] row path=%s sql=%s columns=%d values=",
                         to_sqlite_conn(ss->conn)->database_path
                             ? to_sqlite_conn(ss->conn)->database_path : "",
                         ss->sql ? ss->sql : "", sqlite3_column_count(get_stmt(ss)));
            const int column_count = sqlite3_column_count(get_stmt(ss));
            for (int column = 0; column < column_count; ++column) {
                if (column != 0) std::fputc(',', stderr);
                if (sqlite3_column_type(get_stmt(ss), column) == SQLITE_NULL) {
                    std::fputs("null", stderr);
                } else {
                    std::fprintf(stderr, "%lld",
                                 static_cast<long long>(sqlite3_column_int64(
                                     get_stmt(ss), column)));
                }
            }
            std::fputc('\n', stderr);
        }
        return true;
    }

    VjDbSqliteConnection* const connection = to_sqlite_conn(ss->conn);
    connection->error_code = rc == SQLITE_DONE ? SQLITE_OK : rc;
    if (rc != SQLITE_DONE) {
        std::snprintf(connection->error_message, sizeof(connection->error_message), "%s",
                      sqlite3_errmsg(get_db(connection)));
        if (sqlite_debug_enabled()) {
            std::fprintf(stderr, "[vj-db] step failed path=%s rc=%d error=%s sql=%s\n",
                         connection->database_path ? connection->database_path : "", rc,
                         connection->error_message, ss->sql ? ss->sql : "");
        }
    }

    sr->has_row = false;
    sr->finished = true;
    return false;
}

static int sqlite_column_count(VjDbResult* result) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return 0;
    return sqlite3_column_count(get_stmt(ss));
}

static const char* sqlite_column_name(VjDbResult* result, int index) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return nullptr;
    return sqlite3_column_name(get_stmt(ss), index);
}

static VjDbValueType sqlite_column_type(VjDbResult* result, int index) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return VJ_DB_TYPE_NULL;

    int const type = sqlite3_column_type(get_stmt(ss), index);
    switch (type) {
        case SQLITE_INTEGER: return VJ_DB_TYPE_INT;
        case SQLITE_FLOAT:   return VJ_DB_TYPE_FLOAT;
        case SQLITE_TEXT:    return VJ_DB_TYPE_STRING;
        case SQLITE_BLOB:    return VJ_DB_TYPE_BLOB;
        case SQLITE_NULL:
        default:             return VJ_DB_TYPE_NULL;
    }
}

static bool sqlite_is_null(VjDbResult* result, int column) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return true;
    return sqlite3_column_type(get_stmt(ss), column) == SQLITE_NULL;
}

static int64_t sqlite_get_int(VjDbResult* result, int column) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return 0;
    return sqlite3_column_int64(get_stmt(ss), column);
}

static double sqlite_get_double(VjDbResult* result, int column) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) return 0.0;
    return sqlite3_column_double(get_stmt(ss), column);
}

static char* sqlite_get_string(VjDbResult* result, int column, size_t* length) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) {
        if (length) *length = 0;
        return nullptr;
    }

    const unsigned char* text = sqlite3_column_text(get_stmt(ss), column);
    if (!text) {
        if (length) *length = 0;
        return nullptr;
    }

    int const bytes = sqlite3_column_bytes(get_stmt(ss), column);
    if (length) *length = bytes;

    char* copy = static_cast<char*>(vj_heap_alloc(bytes + 1));
    if (copy) {
        memcpy(copy, text, bytes);
        copy[bytes] = '\0';
    }
    return copy;
}

static const char* sqlite_get_string_view(VjDbResult* result, int column, size_t* length) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) {
        if (length) *length = 0;
        return nullptr;
    }

    const unsigned char* text = sqlite3_column_text(get_stmt(ss), column);
    if (!text) {
        if (length) *length = 0;
        return nullptr;
    }

    int const bytes = sqlite3_column_bytes(get_stmt(ss), column);
    if (length) *length = static_cast<size_t>(bytes);
    return reinterpret_cast<const char*>(text);
}

static void* sqlite_get_blob(VjDbResult* result, int column, size_t* length) {
    VjDbSqliteResult* sr = to_sqlite_result(result);
    VjDbSqliteStatement* ss = sr ? result_sqlite_stmt(sr) : nullptr;
    if (!ss || !ss->sqlite_stmt) {
        if (length) *length = 0;
        return nullptr;
    }

    const void* blob = sqlite3_column_blob(get_stmt(ss), column);
    int const bytes = sqlite3_column_bytes(get_stmt(ss), column);

    if (length) *length = bytes;

    if (!blob || bytes == 0) return nullptr;

    void* copy = vj_heap_alloc(bytes);
    if (copy) {
        memcpy(copy, blob, bytes);
    }
    return copy;
}

// ============================================================================
// Transactions
// ============================================================================

static bool sqlite_begin(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;
    bool const ok = sqlite3_exec(get_db(sc), "BEGIN", nullptr, nullptr, nullptr) == SQLITE_OK;
    if (ok) sc->in_transaction = true;
    return ok;
}

static bool sqlite_commit(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;
    bool const ok = sqlite3_exec(get_db(sc), "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK;
    if (ok) sc->in_transaction = false;
    return ok;
}

static bool sqlite_rollback(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;
    bool const ok = sqlite3_exec(get_db(sc), "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK;
    if (ok) sc->in_transaction = false;
    return ok;
}

// ============================================================================
// Schema
// ============================================================================

static VjDbTableInfo* sqlite_get_tables(VjDbConnection* conn, int* count) {
    if (!count) return nullptr;
    *count = 0;

    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return nullptr;

    const char* sql = "SELECT name, type FROM sqlite_master WHERE type IN ('table', 'view') "
                      "AND name NOT LIKE 'sqlite_%' ORDER BY name";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(get_db(sc), sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return nullptr;
    }

    int capacity = 16;
    VjDbTableInfo* tables = static_cast<VjDbTableInfo*>(vj_heap_calloc(capacity, sizeof(VjDbTableInfo)));
    int n = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (n >= capacity) {
            capacity *= 2;
            tables = static_cast<VjDbTableInfo*>(vj_heap_realloc(tables, capacity * sizeof(VjDbTableInfo)));
        }

        tables[n].name = vj_heap_strdup((const char*)sqlite3_column_text(stmt, 0));
        tables[n].type = vj_heap_strdup((const char*)sqlite3_column_text(stmt, 1));
        n++;
    }

    sqlite3_finalize(stmt);
    *count = n;
    return tables;
}

static VjDbColumnInfo* sqlite_get_columns(VjDbConnection* conn, const char* table, int* count) {
    if (!count || !table) return nullptr;
    *count = 0;

    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return nullptr;

    char sql[256];
    snprintf(sql, sizeof(sql), "PRAGMA table_info(%s)", table);

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(get_db(sc), sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return nullptr;
    }

    int capacity = 16;
    VjDbColumnInfo* columns = static_cast<VjDbColumnInfo*>(vj_heap_calloc(capacity, sizeof(VjDbColumnInfo)));
    int n = 0;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (n >= capacity) {
            capacity *= 2;
            columns = static_cast<VjDbColumnInfo*>(vj_heap_realloc(columns, capacity * sizeof(VjDbColumnInfo)));
        }

        columns[n].name = vj_heap_strdup((const char*)sqlite3_column_text(stmt, 1));

        const char* type = (const char*)sqlite3_column_text(stmt, 2);
        columns[n].type = type ? vj_heap_strdup(type) : nullptr;

        columns[n].nullable = sqlite3_column_int(stmt, 3) == 0;
        columns[n].primary_key = sqlite3_column_int(stmt, 5) > 0;

        const char* dflt = (const char*)sqlite3_column_text(stmt, 4);
        columns[n].default_value = dflt ? vj_heap_strdup(dflt) : nullptr;

        n++;
    }

    sqlite3_finalize(stmt);
    *count = n;
    return columns;
}

// ============================================================================
// Utility
// ============================================================================

static char* sqlite_escape_string_func(VjDbConnection* conn, const char* str) {
    (void)conn;
    if (!str) return nullptr;

    size_t const len = strlen(str);
    size_t quotes = 0;
    for (size_t i = 0; i < len; i++) {
        if (str[i] == '\'') quotes++;
    }

    char* escaped = static_cast<char*>(vj_heap_alloc(len + quotes + 1));
    if (!escaped) return nullptr;

    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        if (str[i] == '\'') {
            escaped[j++] = '\'';
        }
        escaped[j++] = str[i];
    }
    escaped[j] = '\0';

    return escaped;
}

static char* sqlite_quote_identifier(VjDbConnection* conn, const char* id) {
    (void)conn;
    if (!id) return nullptr;

    size_t const len = strlen(id);
    char* quoted = static_cast<char*>(vj_heap_alloc(len + 3));
    if (!quoted) return nullptr;

    snprintf(quoted, len + 3, "\"%s\"", id);
    return quoted;
}

static const char* sqlite_version(VjDbConnection* conn) {
    (void)conn;
    return sqlite3_libversion();
}

// ============================================================================
// SQLite-specific Public Functions
// ============================================================================

bool vj_db_sqlite_set_foreign_keys(VjDbConnection* conn, bool enabled) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    const char* sql = enabled ? "PRAGMA foreign_keys = ON" : "PRAGMA foreign_keys = OFF";
    return sqlite3_exec(get_db(sc), sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool vj_db_sqlite_set_journal_mode(VjDbConnection* conn, const char* mode) {
    if (!mode) return false;

    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    char sql[64];
    snprintf(sql, sizeof(sql), "PRAGMA journal_mode = %s", mode);
    return sqlite3_exec(get_db(sc), sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool vj_db_sqlite_set_synchronous(VjDbConnection* conn, const char* mode) {
    if (!mode) return false;

    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    char sql[64];
    snprintf(sql, sizeof(sql), "PRAGMA synchronous = %s", mode);
    return sqlite3_exec(get_db(sc), sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool vj_db_sqlite_set_busy_timeout(VjDbConnection* conn, int timeout_ms) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    sc->busy_timeout_ms = timeout_ms;
    return sqlite3_busy_timeout(get_db(sc), timeout_ms) == SQLITE_OK;
}

int64_t vj_db_sqlite_changes(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return 0;
    return sqlite3_changes(get_db(sc));
}

int64_t vj_db_sqlite_total_changes(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return 0;
    return sqlite3_total_changes(get_db(sc));
}

void vj_db_sqlite_interrupt(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return;
    sqlite3_interrupt(get_db(sc));
}

bool vj_db_sqlite_vacuum(VjDbConnection* conn) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;
    return sqlite3_exec(get_db(sc), "VACUUM", nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool vj_db_sqlite_backup(VjDbConnection* conn, const char* dest_path) {
    if (!dest_path) return false;

    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle) return false;

    // Use SQL VACUUM INTO for backup (SQLite 3.27+)
    char sql[512];
    snprintf(sql, sizeof(sql), "VACUUM INTO '%s'", dest_path);
    return sqlite3_exec(get_db(sc), sql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

const char* vj_db_sqlite_version(void) {
    return sqlite3_libversion();
}

int vj_db_sqlite_version_number(void) {
    return sqlite3_libversion_number();
}

// ============================================================================
// Custom Function Registration
// ============================================================================

struct VjDbSqliteScalarBinding {
    VjDbSqliteFuncCallback* callback;
};

struct VjDbSqliteAggregateBinding {
    size_t context_size;
    VjDbSqliteAggregateStep* step;
    VjDbSqliteAggregateFinal* final;
};

static void sqlite_custom_function_destroy(void* binding) {
    vj_heap_free(binding);
}

static void sqlite_custom_value_from_sqlite(sqlite3_value* source, VjDbValue* target) {
    memset(target, 0, sizeof(*target));
    switch (sqlite3_value_type(source)) {
        case SQLITE_INTEGER:
            target->type = VJ_DB_TYPE_INT;
            target->int_val = sqlite3_value_int64(source);
            break;
        case SQLITE_FLOAT:
            target->type = VJ_DB_TYPE_FLOAT;
            target->float_val = sqlite3_value_double(source);
            break;
        case SQLITE_TEXT:
            target->type = VJ_DB_TYPE_STRING;
            target->string_val.data = (char*)sqlite3_value_text(source);
            target->string_val.length = (size_t)sqlite3_value_bytes(source);
            break;
        case SQLITE_BLOB:
            target->type = VJ_DB_TYPE_BLOB;
            target->blob_val.data = (uint8_t*)sqlite3_value_blob(source);
            target->blob_val.length = (size_t)sqlite3_value_bytes(source);
            break;
        case SQLITE_NULL:
        default:
            target->type = VJ_DB_TYPE_NULL;
            break;
    }
}

static void sqlite_custom_result_to_sqlite(sqlite3_context* context, const VjDbValue* value) {
    if (!value) {
        sqlite3_result_null(context);
        return;
    }
    switch (value->type) {
        case VJ_DB_TYPE_NULL:
            sqlite3_result_null(context);
            break;
        case VJ_DB_TYPE_INT:
            sqlite3_result_int64(context, value->int_val);
            break;
        case VJ_DB_TYPE_FLOAT:
            sqlite3_result_double(context, value->float_val);
            break;
        case VJ_DB_TYPE_BOOL:
            sqlite3_result_int(context, value->bool_val ? 1 : 0);
            break;
        case VJ_DB_TYPE_STRING:
            if (!value->string_val.data) {
                sqlite3_result_null(context);
            } else if (value->string_val.length > (size_t)INT_MAX) {
                sqlite3_result_error_toobig(context);
            } else {
                sqlite3_result_text(context, value->string_val.data,
                                    (int)value->string_val.length, SQLITE_TRANSIENT); // NOLINT(performance-no-int-to-ptr)
            }
            break;
        case VJ_DB_TYPE_BLOB:
            if (!value->blob_val.data) {
                sqlite3_result_null(context);
            } else if (value->blob_val.length > (size_t)INT_MAX) {
                sqlite3_result_error_toobig(context);
            } else {
                sqlite3_result_blob(context, value->blob_val.data,
                                    (int)value->blob_val.length, SQLITE_TRANSIENT); // NOLINT(performance-no-int-to-ptr)
            }
            break;
        default:
            sqlite3_result_error(context, "unsupported VJ database result type", -1);
            break;
    }
}

static bool sqlite_custom_build_args(sqlite3_context* context, int argc, sqlite3_value** argv,
                                     VjDbValue** out_args) {
    *out_args = nullptr;
    if (argc == 0) return true;
    VjDbValue* args = static_cast<VjDbValue*>(vj_heap_calloc((size_t)argc, sizeof(VjDbValue)));
    if (!args) {
        sqlite3_result_error_nomem(context);
        return false;
    }
    for (int i = 0; i < argc; i++) sqlite_custom_value_from_sqlite(argv[i], &args[i]);
    *out_args = args;
    return true;
}

static void sqlite_custom_scalar_callback(sqlite3_context* context, int argc, sqlite3_value** argv) {
    VjDbSqliteScalarBinding const* binding =
        static_cast<VjDbSqliteScalarBinding*>(sqlite3_user_data(context));
    if (!binding || !binding->callback) {
        sqlite3_result_error(context, "VJ SQLite scalar callback is unavailable", -1);
        return;
    }
    VjDbValue* args = nullptr;
    if (!sqlite_custom_build_args(context, argc, argv, &args)) return;
    VjDbValue result{};
    result.type = VJ_DB_TYPE_NULL;
    binding->callback(argc, args, &result);
    vj_heap_free(args);
    sqlite_custom_result_to_sqlite(context, &result);
}

static void sqlite_custom_aggregate_step(sqlite3_context* context, int argc, sqlite3_value** argv) {
    VjDbSqliteAggregateBinding const* binding =
        static_cast<VjDbSqliteAggregateBinding*>(sqlite3_user_data(context));
    if (!binding || !binding->step) {
        sqlite3_result_error(context, "VJ SQLite aggregate step is unavailable", -1);
        return;
    }
    void* aggregate_context = sqlite3_aggregate_context(context, (int)binding->context_size);
    if (!aggregate_context) {
        sqlite3_result_error_nomem(context);
        return;
    }
    VjDbValue* args = nullptr;
    if (!sqlite_custom_build_args(context, argc, argv, &args)) return;
    binding->step(aggregate_context, argc, args);
    vj_heap_free(args);
}

static void sqlite_custom_aggregate_final(sqlite3_context* context) {
    VjDbSqliteAggregateBinding const* binding =
        static_cast<VjDbSqliteAggregateBinding*>(sqlite3_user_data(context));
    if (!binding || !binding->final) {
        sqlite3_result_error(context, "VJ SQLite aggregate final is unavailable", -1);
        return;
    }
    VjDbValue result{};
    result.type = VJ_DB_TYPE_NULL;
    binding->final(sqlite3_aggregate_context(context, 0), &result);
    sqlite_custom_result_to_sqlite(context, &result);
}

bool vj_db_sqlite_create_function(
    VjDbConnection* conn,
    const char* name,
    int argc,
    VjDbSqliteFuncCallback* callback
) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle || !name || name[0] == '\0' || argc < -1 || !callback) {
        return false;
    }
    VjDbSqliteScalarBinding* binding =
        static_cast<VjDbSqliteScalarBinding*>(vj_heap_alloc(sizeof(VjDbSqliteScalarBinding)));
    if (!binding) return false;
    binding->callback = callback;
    return sqlite3_create_function_v2(get_db(sc), name, argc, SQLITE_UTF8, binding,
                                      sqlite_custom_scalar_callback, nullptr, nullptr,
                                      sqlite_custom_function_destroy) == SQLITE_OK;
}

bool vj_db_sqlite_create_aggregate(
    VjDbConnection* conn,
    const char* name,
    int argc,
    size_t context_size,
    VjDbSqliteAggregateStep* step,
    VjDbSqliteAggregateFinal* final
) {
    VjDbSqliteConnection* sc = to_sqlite_conn(conn);
    if (!sc || !sc->sqlite_handle || !name || name[0] == '\0' || argc < -1 ||
        context_size == 0 || context_size > (size_t)INT_MAX || !step || !final) {
        return false;
    }
    VjDbSqliteAggregateBinding* binding = static_cast<VjDbSqliteAggregateBinding*>(
        vj_heap_alloc(sizeof(VjDbSqliteAggregateBinding)));
    if (!binding) return false;
    binding->context_size = context_size;
    binding->step = step;
    binding->final = final;
    return sqlite3_create_function_v2(get_db(sc), name, argc, SQLITE_UTF8, binding, nullptr,
                                      sqlite_custom_aggregate_step,
                                      sqlite_custom_aggregate_final,
                                      sqlite_custom_function_destroy) == SQLITE_OK;
}

void* vj_db_sqlite_get_handle(VjDbConnection* conn) {
    VjDbSqliteConnection const* sc = to_sqlite_conn(conn);
    if (!sc) return nullptr;
    return sc->sqlite_handle;
}

void* vj_db_sqlite_stmt_get_handle(VjDbStatement* stmt) {
    VjDbSqliteStatement const* ss = to_sqlite_stmt(stmt);
    if (!ss) return nullptr;
    return ss->sqlite_stmt;
}

bool vj_db_sqlite_has_option(const char* option) {
    return sqlite3_compileoption_used(option) != 0;
}

} // namespace vj::stdlib

#undef vj_db_sqlite_driver
#undef vj_db_sqlite_register
#undef vj_db_sqlite_set_foreign_keys
#undef vj_db_sqlite_set_journal_mode
#undef vj_db_sqlite_set_synchronous
#undef vj_db_sqlite_set_busy_timeout
#undef vj_db_sqlite_changes
#undef vj_db_sqlite_total_changes
#undef vj_db_sqlite_interrupt
#undef vj_db_sqlite_vacuum
#undef vj_db_sqlite_backup
#undef vj_db_sqlite_version
#undef vj_db_sqlite_version_number
#undef vj_db_sqlite_create_function
#undef vj_db_sqlite_create_aggregate
#undef vj_db_sqlite_get_handle
#undef vj_db_sqlite_stmt_get_handle
#undef vj_db_sqlite_has_option
