/**
 * @file db.h
 * @brief Database abstraction layer for VJ Language
 *
 * In-tree L3 reference backend: SQLite only (`vj_db_init` registers SQLite).
 * PostgreSQL/MySQL URL prefixes are reserved for ecosystem / L4 drivers that
 * register through the `VjDbDriver` SPI; they are not language TODOs and are
 * not shipped inside `src/stdlib`. See
 * `docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md`.
 *
 * Core capabilities:
 * - Driver SPI registration (`VjDbDriver`, `vj_db_register_driver`)
 * - Prepared statements with parameter binding
 * - Result set iteration
 * - Transaction management
 * - Connection pooling
 *
 * @example
 * ```vj
 * import * as db from "std.db"
 *
 * let conn = db.connect("sqlite:./mydb.db")
 * let result = db.query(conn, "SELECT * FROM users WHERE id = ?", [1])
 * while db.next(result) {
 *     println(db.getStr(result, 0))
 * }
 * db.resultFree(result)
 * db.close(conn)
 * ```
 */

#ifndef VJ_DB_HPP
#define VJ_DB_HPP

// The anonymous union is part of the stable C ABI variant representation.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnested-anon-types"
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Forward declarations
struct VjDbDriver;
struct VjDbPool;

/**
 * @brief Connection header — every driver connection struct MUST start with
 *        this field so the core ABI can dispatch without a registry lookup.
 *
 * Driver implementations embed this as their first member and set it in
 * their connect callback.
 */
struct VjDbConnection {
    VjDbDriver* driver;
};

/**
 * @brief Statement header — every driver statement struct MUST start with
 *        these fields so the core ABI can reach the owning connection.
 */
struct VjDbStatement {
    VjDbConnection* conn;
};

/**
 * @brief Result header — every driver result struct MUST start with this
 *        field so the core ABI can reach the owning statement/connection.
 */
struct VjDbResult {
    VjDbStatement* stmt;
};

// ============================================================================
// Database Types
// ============================================================================

/**
 * @brief Supported database types
 */
enum VjDbType {
    VJ_DB_SQLITE,
    VJ_DB_POSTGRES,
    VJ_DB_MYSQL,
    VJ_DB_UNKNOWN
};

/**
 * @brief Column data types
 */
enum VjDbValueType {
    VJ_DB_TYPE_NULL,
    VJ_DB_TYPE_INT,
    VJ_DB_TYPE_FLOAT,
    VJ_DB_TYPE_STRING,
    VJ_DB_TYPE_BLOB,
    VJ_DB_TYPE_BOOL
};

/**
 * @brief Database string payload
 */
struct VjDbStringValue {
    char* data;
    size_t length;
};

/**
 * @brief Database blob payload
 */
struct VjDbBlobValue {
    uint8_t* data;
    size_t length;
};

/**
 * @brief Database value (variant type)
 */
struct VjDbValue {
    VjDbValueType type;
    union {
        int64_t int_val;
        double float_val;
        VjDbStringValue string_val;
        VjDbBlobValue blob_val;
        bool bool_val;
    };
};

/**
 * @brief Transaction isolation levels
 */
enum VjDbIsolation {
    VJ_DB_ISOLATION_DEFAULT,
    VJ_DB_ISOLATION_READ_UNCOMMITTED,
    VJ_DB_ISOLATION_READ_COMMITTED,
    VJ_DB_ISOLATION_REPEATABLE_READ,
    VJ_DB_ISOLATION_SERIALIZABLE
};

// ============================================================================
// Connection Management
// ============================================================================

/**
 * @brief Connect to a database using a connection string
 *
 * In-tree supported format:
 * - SQLite: "sqlite:/path/to/db.db" or "sqlite::memory:"
 *
 * Reserved URL prefixes for ecosystem SPI drivers (fail closed unless a
 * matching driver is registered out-of-tree):
 * - PostgreSQL: "postgres://..." / "postgresql://..."
 * - MySQL: "mysql://..."
 *
 * @param connection_string Database connection string
 * @return Connection handle, or NULL on failure
 */
VjDbConnection* vj_db_connect(const char* connection_string);

/**
 * @brief True when the URL names a private ephemeral SQLite memory DB.
 *
 * Private `:memory:` / `sqlite::memory:` connections must not be pooled:
 * pooling would reuse a dirty schema across logical connect/close cycles.
 * Shared-cache memory URLs (`cache=shared`) return false.
 */
bool vj_db_connection_string_is_private_memory(const char* connection_string);

/**
 * @brief Close a database connection
 * @param conn Connection to close
 */
void vj_db_close(VjDbConnection* conn);

/**
 * @brief Check if connection is valid and open
 * @param conn Connection to check
 * @return true if connected
 */
bool vj_db_is_connected(VjDbConnection* conn);

/**
 * @brief Get the last error message
 * @param conn Connection handle
 * @return Error message string (do not free)
 */
const char* vj_db_error(VjDbConnection* conn);

/**
 * @brief Get the last error code
 * @param conn Connection handle
 * @return Database-specific error code
 */
int vj_db_error_code(VjDbConnection* conn);

/**
 * @brief Get the database type
 * @param conn Connection handle
 * @return Database type enum
 */
VjDbType vj_db_get_type(VjDbConnection* conn);

/**
 * @brief Ping the database to check connection
 * @param conn Connection handle
 * @return true if connection is alive
 */
bool vj_db_ping(VjDbConnection* conn);

// ============================================================================
// Prepared Statements
// ============================================================================

/**
 * @brief Prepare a SQL statement
 * 
 * Use ? for positional parameters or $1, $2 for numbered parameters.
 * 
 * @param conn Connection handle
 * @param sql SQL statement with parameter placeholders
 * @return Prepared statement, or NULL on error
 */
VjDbStatement* vj_db_prepare(VjDbConnection* conn, const char* sql);

/**
 * @brief Free a prepared statement
 * @param stmt Statement to free
 */
void vj_db_statement_free(VjDbStatement* stmt);

/**
 * @brief Clear all bound parameters
 * @param stmt Statement handle
 */
void vj_db_clear_bindings(VjDbStatement* stmt);

/**
 * @brief Reset statement for re-execution
 * @param stmt Statement handle
 */
void vj_db_reset(VjDbStatement* stmt);

// Parameter binding (1-indexed)

/**
 * @brief Bind NULL to a parameter
 */
bool vj_db_bind_null(VjDbStatement* stmt, int index);

/**
 * @brief Bind an integer parameter
 */
bool vj_db_bind_int(VjDbStatement* stmt, int index, int64_t value);

/**
 * @brief Bind a double parameter
 */
bool vj_db_bind_double(VjDbStatement* stmt, int index, double value);

/**
 * @brief Bind a string parameter
 */
bool vj_db_bind_string(VjDbStatement* stmt, int index, const char* value);

/**
 * @brief Bind a string with length (allows embedded NULs)
 */
bool vj_db_bind_string_n(VjDbStatement* stmt, int index, const char* value, size_t length);

/**
 * @brief Bind a blob (binary data)
 */
bool vj_db_bind_blob(VjDbStatement* stmt, int index, const void* data, size_t length);

/**
 * @brief Bind a boolean parameter
 */
bool vj_db_bind_bool(VjDbStatement* stmt, int index, bool value);

// ============================================================================
// Query Execution
// ============================================================================

/**
 * @brief Execute a prepared statement (for INSERT/UPDATE/DELETE)
 * 
 * @param stmt Prepared statement
 * @return Number of affected rows, or -1 on error
 */
int64_t vj_db_execute_stmt(VjDbStatement* stmt);

/**
 * @brief Execute a query and return results
 * 
 * @param stmt Prepared statement
 * @return Result set, or NULL on error
 */
VjDbResult* vj_db_query_stmt(VjDbStatement* stmt);

/**
 * @brief Quick execute (prepare + execute in one call)
 * 
 * @param conn Connection handle
 * @param sql SQL statement
 * @return Number of affected rows, or -1 on error
 */
int64_t vj_db_execute(VjDbConnection* conn, const char* sql);

/**
 * @brief Quick query (prepare + query in one call)
 * 
 * @param conn Connection handle
 * @param sql SQL query
 * @return Result set, or NULL on error
 */
VjDbResult* vj_db_query(VjDbConnection* conn, const char* sql);

/**
 * @brief Get the last inserted row ID
 * @param conn Connection handle
 * @return Last insert ID
 */
int64_t vj_db_last_insert_id(VjDbConnection* conn);

// ============================================================================
// Result Set Handling
// ============================================================================

/**
 * @brief Free a result set
 * @param result Result set to free
 */
void vj_db_result_free(VjDbResult* result);

/**
 * @brief Move to the next row
 * @param result Result set
 * @return true if a row is available, false if no more rows
 */
bool vj_db_next(VjDbResult* result);

/**
 * @brief Get the number of columns
 * @param result Result set
 * @return Column count
 */
int vj_db_column_count(VjDbResult* result);

/**
 * @brief Get column name by index (0-indexed)
 * @param result Result set
 * @param index Column index
 * @return Column name (do not free)
 */
const char* vj_db_column_name(VjDbResult* result, int index);

/**
 * @brief Get column index by name
 * @param result Result set
 * @param name Column name
 * @return Column index, or -1 if not found
 */
int vj_db_column_index(VjDbResult* result, const char* name);

/**
 * @brief Get column type by index
 * @param result Result set
 * @param index Column index
 * @return Column type
 */
VjDbValueType vj_db_column_type(VjDbResult* result, int index);

// Value getters (0-indexed columns)

/**
 * @brief Check if column value is NULL
 */
bool vj_db_is_null(VjDbResult* result, int column);

/**
 * @brief Get integer value
 */
int64_t vj_db_get_int(VjDbResult* result, int column);

/**
 * @brief Get double value
 */
double vj_db_get_double(VjDbResult* result, int column);

/**
 * @brief Get string value (caller must free)
 */
char* vj_db_get_string(VjDbResult* result, int column);

/**
 * @brief Get string value with length
 */
char* vj_db_get_string_n(VjDbResult* result, int column, size_t* out_length);

/**
 * @brief Get a borrowed string view with length.
 *
 * The returned bytes are owned by the active driver result and remain valid
 * only until the result advances, its statement is reset, or the result is
 * freed. A null return means either SQL NULL or that the driver has no
 * borrowed-view implementation; callers that require an owned value must use
 * vj_db_get_string_n instead.
 */
const char* vj_db_get_string_view(VjDbResult* result, int column, size_t* out_length);

/**
 * @brief Get blob value (caller must free)
 */
void* vj_db_get_blob(VjDbResult* result, int column, size_t* out_length);

/**
 * @brief Get boolean value
 */
bool vj_db_get_bool(VjDbResult* result, int column);

/**
 * @brief Get value as VjDbValue (generic getter)
 */
VjDbValue vj_db_get_value(VjDbResult* result, int column);

/**
 * @brief Free a VjDbValue
 */
void vj_db_value_free(VjDbValue* value);

// Named column getters (convenience)

int64_t vj_db_get_int_by_name(VjDbResult* result, const char* column);
double vj_db_get_double_by_name(VjDbResult* result, const char* column);
char* vj_db_get_string_by_name(VjDbResult* result, const char* column);
bool vj_db_get_bool_by_name(VjDbResult* result, const char* column);

// ============================================================================
// Transactions
// ============================================================================

/**
 * @brief Begin a transaction
 * @param conn Connection handle
 * @return true on success
 */
bool vj_db_begin(VjDbConnection* conn);

/**
 * @brief Begin a transaction with isolation level
 * @param conn Connection handle
 * @param level Isolation level
 * @return true on success
 */
bool vj_db_begin_with_isolation(VjDbConnection* conn, VjDbIsolation level);

/**
 * @brief Commit the current transaction
 * @param conn Connection handle
 * @return true on success
 */
bool vj_db_commit(VjDbConnection* conn);

/**
 * @brief Rollback the current transaction
 * @param conn Connection handle
 * @return true on success
 */
bool vj_db_rollback(VjDbConnection* conn);

/**
 * @brief Check if in a transaction
 * @param conn Connection handle
 * @return true if in transaction
 */
bool vj_db_in_transaction(VjDbConnection* conn);

/**
 * @brief Create a savepoint
 * @param conn Connection handle
 * @param name Savepoint name
 * @return true on success
 */
bool vj_db_savepoint(VjDbConnection* conn, const char* name);

/**
 * @brief Release a savepoint
 * @param conn Connection handle
 * @param name Savepoint name
 * @return true on success
 */
bool vj_db_release_savepoint(VjDbConnection* conn, const char* name);

/**
 * @brief Rollback to a savepoint
 * @param conn Connection handle
 * @param name Savepoint name
 * @return true on success
 */
bool vj_db_rollback_to_savepoint(VjDbConnection* conn, const char* name);

// ============================================================================
// Connection Pooling
// ============================================================================

/**
 * @brief Create a connection pool
 * 
 * @param connection_string Database connection string
 * @param min_connections Minimum connections to maintain
 * @param max_connections Maximum connections allowed
 * @return Pool handle, or NULL on error
 */
VjDbPool* vj_db_pool_create(const char* connection_string, int min_connections, int max_connections);

/**
 * @brief Destroy a connection pool
 * @param pool Pool to destroy
 */
void vj_db_pool_destroy(VjDbPool* pool);

/**
 * @brief Acquire a connection from the pool
 * 
 * Blocks until a connection is available or timeout.
 * 
 * @param pool Pool handle
 * @return Connection, or NULL on error/timeout
 */
VjDbConnection* vj_db_pool_acquire(VjDbPool* pool);

/**
 * @brief Acquire with timeout
 * 
 * @param pool Pool handle
 * @param timeout_ms Timeout in milliseconds
 * @return Connection, or NULL on error/timeout
 */
VjDbConnection* vj_db_pool_acquire_timeout(VjDbPool* pool, int timeout_ms);

/**
 * @brief Release a connection back to the pool
 * @param pool Pool handle
 * @param conn Connection to release
 */
void vj_db_pool_release(VjDbPool* pool, VjDbConnection* conn);

/**
 * @brief Acquire a reusable prepared statement for a pooled connection.
 *
 * The statement is exclusively owned by the caller until it is released.
 * Query statements must remain acquired until their result is freed.
 */
VjDbStatement* vj_db_pool_prepare_cached(VjDbPool* pool, VjDbConnection* conn,
                                         const char* sql);

/**
 * @brief Return a cached statement after execution or result destruction.
 */
void vj_db_pool_release_cached_statement(VjDbPool* pool, VjDbStatement* stmt);

/**
 * @brief Get pool statistics
 */
struct VjDbPoolStats {
    int total_connections;
    int active_connections;
    int idle_connections;
    int waiting_requests;
    int64_t total_acquired;
    int64_t total_released;
};

VjDbPoolStats vj_db_pool_stats(VjDbPool* pool);

// ============================================================================
// Schema Information
// ============================================================================

/**
 * @brief Table info structure
 */
struct VjDbTableInfo {
    char* name;
    char* type;        // "table", "view", etc.
};

/**
 * @brief Column info structure
 */
struct VjDbColumnInfo {
    char* name;
    char* type;
    bool nullable;
    bool primary_key;
    char* default_value;
};

/**
 * @brief Get list of tables
 * 
 * @param conn Connection handle
 * @param out_count Output: number of tables
 * @return Array of table info (caller must free with vj_db_free_table_info)
 */
VjDbTableInfo* vj_db_get_tables(VjDbConnection* conn, int* out_count);

/**
 * @brief Free table info array
 */
void vj_db_free_table_info(VjDbTableInfo* tables, int count);

/**
 * @brief Get columns for a table
 * 
 * @param conn Connection handle
 * @param table_name Table name
 * @param out_count Output: number of columns
 * @return Array of column info (caller must free with vj_db_free_column_info)
 */
VjDbColumnInfo* vj_db_get_columns(VjDbConnection* conn, const char* table_name, int* out_count);

/**
 * @brief Free column info array
 */
void vj_db_free_column_info(VjDbColumnInfo* columns, int count);

/**
 * @brief Check if a table exists
 */
bool vj_db_table_exists(VjDbConnection* conn, const char* table_name);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Escape a string for safe SQL inclusion
 * 
 * Note: Use prepared statements instead when possible.
 * 
 * @param conn Connection handle
 * @param str String to escape
 * @return Escaped string (caller must free)
 */
char* vj_db_escape_string(VjDbConnection* conn, const char* str);

/**
 * @brief Quote an identifier (table/column name)
 * @param conn Connection handle
 * @param identifier Identifier to quote
 * @return Quoted identifier (caller must free)
 */
char* vj_db_quote_identifier(VjDbConnection* conn, const char* identifier);

/**
 * @brief Get database version string
 * @param conn Connection handle
 * @return Version string (do not free)
 */
const char* vj_db_version(VjDbConnection* conn);

/**
 * @brief Parse a connection string
 */
struct VjDbConnectionInfo {
    VjDbType type;
    char* host;
    int port;
    char* database;
    char* username;
    char* password;
    char* options;  // Additional options string
};

VjDbConnectionInfo* vj_db_parse_connection_string(const char* connection_string);
void vj_db_connection_info_free(VjDbConnectionInfo* info);

// ============================================================================
// Driver Registration (for internal use)
// ============================================================================

/**
 * @brief Database driver interface
 */
struct VjDbDriver {
    const char* name;
    VjDbType type;
    
    // Connection
    VjDbConnection* (*connect)(const VjDbConnectionInfo* info);
    void (*close)(VjDbConnection* conn);
    bool (*ping)(VjDbConnection* conn);
    const char* (*error)(VjDbConnection* conn);
    int (*error_code)(VjDbConnection* conn);
    
    // Statements
    VjDbStatement* (*prepare)(VjDbConnection* conn, const char* sql);
    void (*stmt_free)(VjDbStatement* stmt);
    void (*clear_bindings)(VjDbStatement* stmt);
    void (*reset)(VjDbStatement* stmt);
    
    // Binding
    bool (*bind_null)(VjDbStatement* stmt, int index);
    bool (*bind_int)(VjDbStatement* stmt, int index, int64_t value);
    bool (*bind_double)(VjDbStatement* stmt, int index, double value);
    bool (*bind_string)(VjDbStatement* stmt, int index, const char* value, size_t length);
    bool (*bind_blob)(VjDbStatement* stmt, int index, const void* data, size_t length);
    
    // Execution
    int64_t (*execute)(VjDbStatement* stmt);
    VjDbResult* (*query)(VjDbStatement* stmt);
    int64_t (*last_insert_id)(VjDbConnection* conn);
    
    // Results
    void (*result_free)(VjDbResult* result);
    bool (*next)(VjDbResult* result);
    int (*column_count)(VjDbResult* result);
    const char* (*column_name)(VjDbResult* result, int index);
    VjDbValueType (*column_type)(VjDbResult* result, int index);
    bool (*is_null)(VjDbResult* result, int column);
    int64_t (*get_int)(VjDbResult* result, int column);
    double (*get_double)(VjDbResult* result, int column);
    char* (*get_string)(VjDbResult* result, int column, size_t* length);
    const char* (*get_string_view)(VjDbResult* result, int column, size_t* length);
    void* (*get_blob)(VjDbResult* result, int column, size_t* length);
    
    // Transactions
    bool (*begin)(VjDbConnection* conn);
    bool (*commit)(VjDbConnection* conn);
    bool (*rollback)(VjDbConnection* conn);
    
    // Schema
    VjDbTableInfo* (*get_tables)(VjDbConnection* conn, int* count);
    VjDbColumnInfo* (*get_columns)(VjDbConnection* conn, const char* table, int* count);
    
    // Utility
    char* (*escape_string)(VjDbConnection* conn, const char* str);
    char* (*quote_identifier)(VjDbConnection* conn, const char* id);
    const char* (*version)(VjDbConnection* conn);
};

/**
 * @brief Register a database driver
 */
void vj_db_register_driver(VjDbDriver* driver);

/**
 * @brief Get a driver by type
 */
VjDbDriver* vj_db_get_driver(VjDbType type);

/**
 * @brief Initialize database module (registers built-in drivers)
 */
void vj_db_init(void);

/**
 * @brief Cleanup database module
 */
void vj_db_cleanup(void);

#if defined(__clang__)
#pragma clang diagnostic pop
#endif


#endif /* VJ_DB_H */
