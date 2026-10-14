/**
 * @file db.cpp
 * @brief VJ Database Abstraction Layer - Core Implementation
 * 
 * Provides driver registration, connection string parsing, and wrapper
 * functions that delegate to the appropriate driver.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/db_stdlib_impl.hpp"
#include "vj/db.hpp"
#include "vj/db_sqlite.hpp"

#include <cstdlib>
#include <cstdint>

#include <cstring>
#include <cstdio>
#include <cctype>

// ============================================================================
// Driver Registry
// ============================================================================

void vj_db_sqlite_register(void);

#define vj_db_init vj_db_init_impl
#define vj_db_cleanup vj_db_cleanup_impl
#define vj_db_register_driver vj_db_register_driver_impl
#define vj_db_get_driver vj_db_get_driver_impl
#define vj_db_parse_connection_string vj_db_parse_connection_string_impl
#define vj_db_connection_info_free vj_db_connection_info_free_impl
#define vj_db_connect vj_db_connect_impl
#define vj_db_connection_string_is_private_memory vj_db_connection_string_is_private_memory_impl
#define vj_db_close vj_db_close_impl
#define vj_db_ping vj_db_ping_impl
#define vj_db_error vj_db_error_impl
#define vj_db_error_code vj_db_error_code_impl
#define vj_db_last_insert_id vj_db_last_insert_id_impl
#define vj_db_prepare vj_db_prepare_impl
#define vj_db_statement_free vj_db_statement_free_impl
#define vj_db_clear_bindings vj_db_clear_bindings_impl
#define vj_db_reset vj_db_reset_impl
#define vj_db_bind_null vj_db_bind_null_impl
#define vj_db_bind_int vj_db_bind_int_impl
#define vj_db_bind_double vj_db_bind_double_impl
#define vj_db_bind_string vj_db_bind_string_impl
#define vj_db_bind_string_n vj_db_bind_string_n_impl
#define vj_db_bind_blob vj_db_bind_blob_impl
#define vj_db_bind_bool vj_db_bind_bool_impl
#define vj_db_execute_stmt vj_db_execute_stmt_impl
#define vj_db_query_stmt vj_db_query_stmt_impl
#define vj_db_execute vj_db_execute_impl
#define vj_db_query vj_db_query_impl
#define vj_db_result_free vj_db_result_free_impl
#define vj_db_next vj_db_next_impl
#define vj_db_column_count vj_db_column_count_impl
#define vj_db_column_name vj_db_column_name_impl
#define vj_db_column_type vj_db_column_type_impl
#define vj_db_is_null vj_db_is_null_impl
#define vj_db_get_int vj_db_get_int_impl
#define vj_db_get_double vj_db_get_double_impl
#define vj_db_get_string vj_db_get_string_impl
#define vj_db_get_string_n vj_db_get_string_n_impl
#define vj_db_get_string_view vj_db_get_string_view_impl
#define vj_db_get_blob vj_db_get_blob_impl
#define vj_db_get_bool vj_db_get_bool_impl
#define vj_db_begin vj_db_begin_impl
#define vj_db_commit vj_db_commit_impl
#define vj_db_rollback vj_db_rollback_impl
#define vj_db_savepoint vj_db_savepoint_impl
#define vj_db_release_savepoint vj_db_release_savepoint_impl
#define vj_db_rollback_to_savepoint vj_db_rollback_to_savepoint_impl
#define vj_db_get_tables vj_db_get_tables_impl
#define vj_db_get_columns vj_db_get_columns_impl
#define vj_db_table_exists vj_db_table_exists_impl
#define vj_db_escape_string vj_db_escape_string_impl
#define vj_db_quote_identifier vj_db_quote_identifier_impl
#define vj_db_driver_version vj_db_driver_version_impl
#define vj_db_version vj_db_version_impl
#define vj_db_get_int_by_name vj_db_get_int_by_name_impl
#define vj_db_get_double_by_name vj_db_get_double_by_name_impl
#define vj_db_get_string_by_name vj_db_get_string_by_name_impl
#define vj_db_get_blob_by_name vj_db_get_blob_by_name_impl
#define vj_db_is_null_by_name vj_db_is_null_by_name_impl
#define vj_db_value_null vj_db_value_null_impl
#define vj_db_value_int vj_db_value_int_impl
#define vj_db_value_float vj_db_value_float_impl
#define vj_db_value_string vj_db_value_string_impl
#define vj_db_value_blob vj_db_value_blob_impl
#define vj_db_value_bool vj_db_value_bool_impl

namespace vj::stdlib {

#define VJ_DB_MAX_DRIVERS 8

static VjDbDriver* g_drivers[VJ_DB_MAX_DRIVERS];
static int g_driver_count = 0;
static bool g_initialized = false;

void vj_db_init(void) {
    if (g_initialized) return;
    g_initialized = true;
    
    // Register built-in drivers
    ::vj_db_sqlite_register();
}

void vj_db_cleanup(void) {
    g_driver_count = 0;
    g_initialized = false;
}

void vj_db_register_driver(VjDbDriver* driver) {
    if (!driver || g_driver_count >= VJ_DB_MAX_DRIVERS) return;
    g_drivers[g_driver_count++] = driver;
}

VjDbDriver* vj_db_get_driver(VjDbType type) {
    vj_db_init();
    for (int i = 0; i < g_driver_count; i++) {
        if (g_drivers[i] && g_drivers[i]->type == type) {
            return g_drivers[i];
        }
    }
    return nullptr;
}


static inline VjDbDriver* conn_driver(VjDbConnection* conn) {
    return conn ? conn->driver : nullptr;
}

static inline VjDbDriver* stmt_driver(VjDbStatement* stmt) {
    return (stmt && stmt->conn) ? stmt->conn->driver : nullptr;
}

static inline VjDbDriver* result_driver(VjDbResult* result) {
    return (result && result->stmt) ? stmt_driver(result->stmt) : nullptr;
}

// ============================================================================
// Connection String Parsing
// ============================================================================

VjDbConnectionInfo* vj_db_parse_connection_string(const char* connection_string) {
    if (!connection_string) return nullptr;
    
    VjDbConnectionInfo* info = static_cast<VjDbConnectionInfo*>(vj_heap_calloc(1, sizeof(VjDbConnectionInfo)));
    if (!info) return nullptr;
    
    info->type = VJ_DB_UNKNOWN;
    
    // Parse prefix (sqlite:, postgres:, mysql:)
    if (strncmp(connection_string, "sqlite:", 7) == 0) {
        info->type = VJ_DB_SQLITE;
        info->database = vj_heap_strdup(connection_string + 7);
    } else if (strncmp(connection_string, "postgres://", 11) == 0 ||
               strncmp(connection_string, "postgresql://", 13) == 0) {
        info->type = VJ_DB_POSTGRES;
        const char* start = strstr(connection_string, "://") + 3;
        info->options = vj_heap_strdup(start);
    } else if (strncmp(connection_string, "mysql://", 8) == 0) {
        info->type = VJ_DB_MYSQL;
        info->options = vj_heap_strdup(connection_string + 8);
    }
    
    return info;
}

void vj_db_connection_info_free(VjDbConnectionInfo* info) {
    if (!info) return;
    vj_heap_free(info->host);
    vj_heap_free(info->database);
    vj_heap_free(info->username);
    vj_heap_free(info->password);
    vj_heap_free(info->options);
    vj_heap_free(info);
}

// ============================================================================
// Connection Management
// 
// Note: The driver allocates and manages its own connection structure.
// vj_db_connect returns the driver's struct cast as VjDbConnection*.
// All operations are delegated directly to the driver.
// ============================================================================

VjDbConnection* vj_db_connect(const char* connection_string) {
    vj_db_init();
    
    VjDbConnectionInfo* info = vj_db_parse_connection_string(connection_string);
    if (!info) return nullptr;

    VjDbDriver const* driver = vj_db_get_driver(info->type);
    if (!driver || !driver->connect) {
        vj_db_connection_info_free(info);
        return nullptr;
    }
    
    // Driver allocates and returns its own connection structure
    VjDbConnection* conn = driver->connect(info);
    vj_db_connection_info_free(info);
    
    return conn;
}

bool vj_db_connection_string_is_private_memory(const char* connection_string) {
    if (!connection_string || !connection_string[0]) {
        return false;
    }
    if (strcmp(connection_string, ":memory:") == 0) {
        return true;
    }
    // VJ canonical form and optional query suffix without shared cache.
    if (strncmp(connection_string, "sqlite::memory:", 15) == 0) {
        return strstr(connection_string, "cache=shared") == nullptr;
    }
    return false;
}

void vj_db_close(VjDbConnection* conn) {
    if (!conn) return;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->close) {
        driver->close(conn);
    }
}

bool vj_db_ping(VjDbConnection* conn) {
    if (!conn) return false;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->ping) {
        return driver->ping(conn);
    }
    return false;
}

const char* vj_db_error(VjDbConnection* conn) {
    if (!conn) return "nullptr connection";

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->error) {
        return driver->error(conn);
    }
    return "Unknown error";
}

int vj_db_error_code(VjDbConnection* conn) {
    if (!conn) return -1;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->error_code) {
        return driver->error_code(conn);
    }
    return -1;
}

int64_t vj_db_last_insert_id(VjDbConnection* conn) {
    if (!conn) return 0;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->last_insert_id) {
        return driver->last_insert_id(conn);
    }
    return 0;
}

// ============================================================================
// Prepared Statements
// ============================================================================

VjDbStatement* vj_db_prepare(VjDbConnection* conn, const char* sql) {
    if (!conn || !sql) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->prepare) {
        return driver->prepare(conn, sql);
    }
    return nullptr;
}

void vj_db_statement_free(VjDbStatement* stmt) {
    if (!stmt) return;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->stmt_free) {
        driver->stmt_free(stmt);
    }
}

void vj_db_clear_bindings(VjDbStatement* stmt) {
    if (!stmt) return;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->clear_bindings) {
        driver->clear_bindings(stmt);
    }
}

void vj_db_reset(VjDbStatement* stmt) {
    if (!stmt) return;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->reset) {
        driver->reset(stmt);
    }
}

// ============================================================================
// Parameter Binding
// ============================================================================

bool vj_db_bind_null(VjDbStatement* stmt, int index) {
    if (!stmt) return false;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->bind_null) {
        return driver->bind_null(stmt, index);
    }
    return false;
}

bool vj_db_bind_int(VjDbStatement* stmt, int index, int64_t value) {
    if (!stmt) return false;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->bind_int) {
        return driver->bind_int(stmt, index, value);
    }
    return false;
}

bool vj_db_bind_double(VjDbStatement* stmt, int index, double value) {
    if (!stmt) return false;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->bind_double) {
        return driver->bind_double(stmt, index, value);
    }
    return false;
}

bool vj_db_bind_string(VjDbStatement* stmt, int index, const char* value) {
    return vj_db_bind_string_n(stmt, index, value, value ? strlen(value) : 0);
}

bool vj_db_bind_string_n(VjDbStatement* stmt, int index, const char* value, size_t length) {
    if (!stmt) return false;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->bind_string) {
        return driver->bind_string(stmt, index, value, length);
    }
    return false;
}

bool vj_db_bind_blob(VjDbStatement* stmt, int index, const void* data, size_t length) {
    if (!stmt) return false;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->bind_blob) {
        return driver->bind_blob(stmt, index, data, length);
    }
    return false;
}

bool vj_db_bind_bool(VjDbStatement* stmt, int index, bool value) {
    return vj_db_bind_int(stmt, index, value ? 1 : 0);
}

// ============================================================================
// Query Execution
// ============================================================================

int64_t vj_db_execute_stmt(VjDbStatement* stmt) {
    if (!stmt) return -1;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->execute) {
        return driver->execute(stmt);
    }
    return -1;
}

VjDbResult* vj_db_query_stmt(VjDbStatement* stmt) {
    if (!stmt) return nullptr;

    VjDbDriver const* driver = stmt_driver(stmt);
    if (driver && driver->query) {
        return driver->query(stmt);
    }
    return nullptr;
}

int64_t vj_db_execute(VjDbConnection* conn, const char* sql) {
    VjDbStatement* stmt = vj_db_prepare(conn, sql);
    if (!stmt) return -1;

    int64_t const result = vj_db_execute_stmt(stmt);
    vj_db_statement_free(stmt);
    return result;
}

VjDbResult* vj_db_query(VjDbConnection* conn, const char* sql) {
    VjDbStatement* stmt = vj_db_prepare(conn, sql);
    if (!stmt) return nullptr;
    
    VjDbResult* result = vj_db_query_stmt(stmt);
    // Note: Statement ownership handled by caller
    return result;
}

// ============================================================================
// Result Set Navigation
// ============================================================================

void vj_db_result_free(VjDbResult* result) {
    if (!result) return;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->result_free) {
        driver->result_free(result);
    }
}

bool vj_db_next(VjDbResult* result) {
    if (!result) return false;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->next) {
        return driver->next(result);
    }
    return false;
}

int vj_db_column_count(VjDbResult* result) {
    if (!result) return 0;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->column_count) {
        return driver->column_count(result);
    }
    return 0;
}

const char* vj_db_column_name(VjDbResult* result, int index) {
    if (!result) return nullptr;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->column_name) {
        return driver->column_name(result, index);
    }
    return nullptr;
}

VjDbValueType vj_db_column_type(VjDbResult* result, int index) {
    if (!result) return VJ_DB_TYPE_NULL;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->column_type) {
        return driver->column_type(result, index);
    }
    return VJ_DB_TYPE_NULL;
}

// ============================================================================
// Value Retrieval
// ============================================================================

bool vj_db_is_null(VjDbResult* result, int column) {
    if (!result) return true;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->is_null) {
        return driver->is_null(result, column);
    }
    return true;
}

int64_t vj_db_get_int(VjDbResult* result, int column) {
    if (!result) return 0;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_int) {
        return driver->get_int(result, column);
    }
    return 0;
}

double vj_db_get_double(VjDbResult* result, int column) {
    if (!result) return 0.0;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_double) {
        return driver->get_double(result, column);
    }
    return 0.0;
}

char* vj_db_get_string(VjDbResult* result, int column) {
    if (!result) return nullptr;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_string) {
        return driver->get_string(result, column, nullptr);
    }
    return nullptr;
}

char* vj_db_get_string_n(VjDbResult* result, int column, size_t* out_length) {
    if (!result) return nullptr;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_string) {
        return driver->get_string(result, column, out_length);
    }
    return nullptr;
}

const char* vj_db_get_string_view(VjDbResult* result, int column, size_t* out_length) {
    if (out_length) *out_length = 0;
    if (!result) return nullptr;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_string_view) {
        return driver->get_string_view(result, column, out_length);
    }
    return nullptr;
}

void* vj_db_get_blob(VjDbResult* result, int column, size_t* out_length) {
    if (!result) return nullptr;

    VjDbDriver const* driver = result_driver(result);
    if (driver && driver->get_blob) {
        return driver->get_blob(result, column, out_length);
    }
    return nullptr;
}

bool vj_db_get_bool(VjDbResult* result, int column) {
    return vj_db_get_int(result, column) != 0;
}

// ============================================================================
// Transactions
// ============================================================================

bool vj_db_begin(VjDbConnection* conn) {
    if (!conn) return false;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->begin) {
        return driver->begin(conn);
    }
    return false;
}

bool vj_db_commit(VjDbConnection* conn) {
    if (!conn) return false;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->commit) {
        return driver->commit(conn);
    }
    return false;
}

bool vj_db_rollback(VjDbConnection* conn) {
    if (!conn) return false;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->rollback) {
        return driver->rollback(conn);
    }
    return false;
}

bool vj_db_in_transaction_impl(VjDbConnection* conn) {
    if (!conn || !conn->driver) return false;

    // SQLite keeps this state on its concrete connection.  Unknown drivers
    // must remain conservative so a pooled connection cannot carry an
    // uncommitted transaction across a logical release.
    if (conn->driver->type != VJ_DB_SQLITE) return true;
    auto const* sqlite_conn = reinterpret_cast<const VjDbSqliteConnection*>(conn);
    return sqlite_conn->in_transaction;
}

bool vj_db_savepoint(VjDbConnection* conn, const char* name) {
    if (!conn || !name) return false;
    
    char sql[128];
    snprintf(sql, sizeof(sql), "SAVEPOINT %s", name);
    return vj_db_execute(conn, sql) != 0;
}

bool vj_db_release_savepoint(VjDbConnection* conn, const char* name) {
    if (!conn || !name) return false;
    
    char sql[128];
    snprintf(sql, sizeof(sql), "RELEASE SAVEPOINT %s", name);
    return vj_db_execute(conn, sql) != 0;
}

bool vj_db_rollback_to_savepoint(VjDbConnection* conn, const char* name) {
    if (!conn || !name) return false;
    
    char sql[128];
    snprintf(sql, sizeof(sql), "ROLLBACK TO SAVEPOINT %s", name);
    return vj_db_execute(conn, sql) != 0;
}

// ============================================================================
// Schema Information
// ============================================================================

VjDbTableInfo* vj_db_get_tables(VjDbConnection* conn, int* count) {
    if (!conn || !count) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->get_tables) {
        return driver->get_tables(conn, count);
    }
    return nullptr;
}

VjDbColumnInfo* vj_db_get_columns(VjDbConnection* conn, const char* table, int* count) {
    if (!conn || !table || !count) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->get_columns) {
        return driver->get_columns(conn, table, count);
    }
    return nullptr;
}

bool vj_db_table_exists(VjDbConnection* conn, const char* table) {
    if (!conn || !table) return false;
    
    int count = 0;
    VjDbTableInfo* tables = vj_db_get_tables(conn, &count);
    if (!tables) return false;
    
    bool found = false;
    for (int i = 0; i < count; i++) {
        if (tables[i].name && strcmp(tables[i].name, table) == 0) {
            found = true;
        }
        vj_heap_free(tables[i].name);
        vj_heap_free(tables[i].type);
    }
    vj_heap_free(tables);
    
    return found;
}

// ============================================================================
// Utility Functions
// ============================================================================

char* vj_db_escape_string(VjDbConnection* conn, const char* str) {
    if (!conn || !str) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->escape_string) {
        return driver->escape_string(conn, str);
    }
    return vj_heap_strdup(str);
}

char* vj_db_quote_identifier(VjDbConnection* conn, const char* identifier) {
    if (!conn || !identifier) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->quote_identifier) {
        return driver->quote_identifier(conn, identifier);
    }
    return vj_heap_strdup(identifier);
}

const char* vj_db_driver_version(VjDbConnection* conn) {
    if (!conn) return nullptr;

    VjDbDriver const* driver = conn_driver(conn);
    if (driver && driver->version) {
        return driver->version(conn);
    }
    return "unknown";
}

const char* vj_db_version(VjDbConnection* conn) {
    return vj_db_driver_version(conn);
}

// ============================================================================
// Named Column Access
// ============================================================================

static int find_column_by_name(VjDbResult* result, const char* name) {
    if (!result || !name) return -1;

    int const count = vj_db_column_count(result);
    for (int i = 0; i < count; i++) {
        const char* col_name = vj_db_column_name(result, i);
        if (col_name && strcmp(col_name, name) == 0) {
            return i;
        }
    }
    return -1;
}

int64_t vj_db_get_int_by_name(VjDbResult* result, const char* column) {
    int const idx = find_column_by_name(result, column);
    return idx >= 0 ? vj_db_get_int(result, idx) : 0;
}

double vj_db_get_double_by_name(VjDbResult* result, const char* column) {
    int const idx = find_column_by_name(result, column);
    return idx >= 0 ? vj_db_get_double(result, idx) : 0.0;
}

char* vj_db_get_string_by_name(VjDbResult* result, const char* column) {
    int const idx = find_column_by_name(result, column);
    return idx >= 0 ? vj_db_get_string(result, idx) : nullptr;
}

void* vj_db_get_blob_by_name(VjDbResult* result, const char* column, size_t* length) {
    int const idx = find_column_by_name(result, column);
    return idx >= 0 ? vj_db_get_blob(result, idx, length) : nullptr;
}

bool vj_db_is_null_by_name(VjDbResult* result, const char* column) {
    int const idx = find_column_by_name(result, column);
    return idx >= 0 ? vj_db_is_null(result, idx) : true;
}

// ============================================================================
// Value Helpers
// ============================================================================

VjDbValue vj_db_value_null(void) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_NULL;
    return val;
}

VjDbValue vj_db_value_int(int64_t value) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_INT;
    val.int_val = value;
    return val;
}

VjDbValue vj_db_value_float(double value) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_FLOAT;
    val.float_val = value;
    return val;
}

VjDbValue vj_db_value_string(const char* value) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_STRING;
    val.string_val.data = value ? vj_heap_strdup(value) : nullptr;
    val.string_val.length = value ? strlen(value) : 0;
    return val;
}

VjDbValue vj_db_value_blob(const void* data, size_t length) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_BLOB;
    if (data && length > 0) {
        val.blob_val.data = static_cast<uint8_t*>(vj_heap_alloc(length));
        if (val.blob_val.data) {
            memcpy(val.blob_val.data, data, length);
            val.blob_val.length = length;
        }
    }
    return val;
}

VjDbValue vj_db_value_bool(bool value) {
    VjDbValue val = {};
    val.type = VJ_DB_TYPE_BOOL;
    val.bool_val = value;
    return val;
}

} // namespace vj::stdlib

#undef vj_db_init
#undef vj_db_cleanup
#undef vj_db_register_driver
#undef vj_db_get_driver
#undef vj_db_parse_connection_string
#undef vj_db_connection_info_free
#undef vj_db_connect
#undef vj_db_connection_string_is_private_memory
#undef vj_db_close
#undef vj_db_ping
#undef vj_db_error
#undef vj_db_error_code
#undef vj_db_last_insert_id
#undef vj_db_prepare
#undef vj_db_statement_free
#undef vj_db_clear_bindings
#undef vj_db_reset
#undef vj_db_bind_null
#undef vj_db_bind_int
#undef vj_db_bind_double
#undef vj_db_bind_string
#undef vj_db_bind_string_n
#undef vj_db_bind_blob
#undef vj_db_bind_bool
#undef vj_db_execute_stmt
#undef vj_db_query_stmt
#undef vj_db_execute
#undef vj_db_query
#undef vj_db_result_free
#undef vj_db_next
#undef vj_db_column_count
#undef vj_db_column_name
#undef vj_db_column_type
#undef vj_db_is_null
#undef vj_db_get_int
#undef vj_db_get_double
#undef vj_db_get_string
#undef vj_db_get_string_n
#undef vj_db_get_blob
#undef vj_db_get_bool
#undef vj_db_begin
#undef vj_db_commit
#undef vj_db_rollback
#undef vj_db_savepoint
#undef vj_db_release_savepoint
#undef vj_db_rollback_to_savepoint
#undef vj_db_get_tables
#undef vj_db_get_columns
#undef vj_db_table_exists
#undef vj_db_escape_string
#undef vj_db_quote_identifier
#undef vj_db_driver_version
#undef vj_db_version
#undef vj_db_get_int_by_name
#undef vj_db_get_double_by_name
#undef vj_db_get_string_by_name
#undef vj_db_get_blob_by_name
#undef vj_db_is_null_by_name
#undef vj_db_value_null
#undef vj_db_value_int
#undef vj_db_value_float
#undef vj_db_value_string
#undef vj_db_value_blob
#undef vj_db_value_bool
