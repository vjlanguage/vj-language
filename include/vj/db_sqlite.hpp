/**
 * @file db_sqlite.h
 * @brief SQLite database driver for VJ Language
 * 
 * Implements the VjDbDriver interface for SQLite databases.
 * SQLite is bundled with VJ and requires no external dependencies.
 * 
 * Features:
 * - Full prepared statement support
 * - Transaction with savepoints
 * - WAL mode for better concurrency
 * - Custom function registration
 * 
 * @example Connection strings:
 * - "sqlite:./mydb.db"           - File database
 * - "sqlite::memory:"            - In-memory database
 * - "sqlite:./db.db?mode=ro"     - Read-only
 * - "sqlite:./db.db?cache=shared" - Shared cache
 */

#ifndef VJ_DB_SQLITE_HPP
#define VJ_DB_SQLITE_HPP

#include "vj/db.hpp"
#include <stdbool.h>

// ============================================================================
// SQLite-specific Types
// ============================================================================

/**
 * @brief SQLite connection handle
 */
struct VjDbSqliteConnection {
    VjDbDriver* driver;        // must be first — matches VjDbConnection header
    void* sqlite_handle;       // sqlite3*
    char* database_path;
    char error_message[512];
    int error_code;
    bool in_transaction;
    int busy_timeout_ms;
    char* version_string;
};

/**
 * @brief SQLite prepared statement
 */
struct VjDbSqliteStatement {
    VjDbConnection* conn;      // must be first — matches VjDbStatement header
    void* sqlite_stmt;         // sqlite3_stmt*
    char* sql;
    int param_count;
};

/**
 * @brief SQLite result set
 */
struct VjDbSqliteResult {
    VjDbStatement* stmt;       // must be first — matches VjDbResult header
    int column_count;
    char** column_names;
    bool has_row;
    bool finished;
};

// ============================================================================
// SQLite Driver Registration
// ============================================================================

/**
 * @brief Get the SQLite driver
 * @return SQLite driver implementation
 */
VjDbDriver* vj_db_sqlite_driver(void);

/**
 * @brief Register the SQLite driver with the database module
 */
void vj_db_sqlite_register(void);

// ============================================================================
// SQLite-specific Functions
// ============================================================================

/**
 * @brief Enable/disable foreign key constraints
 * 
 * @param conn Connection handle
 * @param enabled true to enable foreign keys
 * @return true on success
 */
bool vj_db_sqlite_set_foreign_keys(VjDbConnection* conn, bool enabled);

/**
 * @brief Set the journal mode
 * 
 * @param conn Connection handle
 * @param mode "DELETE", "WAL", "MEMORY", "OFF", etc.
 * @return true on success
 */
bool vj_db_sqlite_set_journal_mode(VjDbConnection* conn, const char* mode);

/**
 * @brief Set the synchronous mode
 * 
 * @param conn Connection handle
 * @param mode "OFF", "NORMAL", "FULL", "EXTRA"
 * @return true on success
 */
bool vj_db_sqlite_set_synchronous(VjDbConnection* conn, const char* mode);

/**
 * @brief Set the busy timeout
 * 
 * @param conn Connection handle
 * @param timeout_ms Timeout in milliseconds
 * @return true on success
 */
bool vj_db_sqlite_set_busy_timeout(VjDbConnection* conn, int timeout_ms);

/**
 * @brief Get the number of rows changed by last operation
 * @param conn Connection handle
 * @return Number of changed rows
 */
int64_t vj_db_sqlite_changes(VjDbConnection* conn);

/**
 * @brief Get total changes since connection opened
 * @param conn Connection handle
 * @return Total changed rows
 */
int64_t vj_db_sqlite_total_changes(VjDbConnection* conn);

/**
 * @brief Interrupt a long-running query
 * @param conn Connection handle
 */
void vj_db_sqlite_interrupt(VjDbConnection* conn);

/**
 * @brief Vacuum the database (compact and defragment)
 * @param conn Connection handle
 * @return true on success
 */
bool vj_db_sqlite_vacuum(VjDbConnection* conn);

/**
 * @brief Create a backup to another file
 * 
 * @param conn Source connection
 * @param dest_path Destination file path
 * @return true on success
 */
bool vj_db_sqlite_backup(VjDbConnection* conn, const char* dest_path);

// ============================================================================
// Custom SQL Functions
// ============================================================================

/**
 * @brief Custom function callback type
 * 
 * @param argc Number of arguments
 * @param argv Array of borrowed argument values, valid only for the callback
 * @param result Output: function result; SQLite copies string/blob data before return
 */
using VjDbSqliteFuncCallback = void(int argc, VjDbValue* argv, VjDbValue* result);

/**
 * @brief Register a custom scalar function
 * 
 * @param conn Connection handle
 * @param name Function name in SQL
 * @param argc Number of arguments (-1 for variadic)
 * @param callback Function implementation
 * @return true on success
 */
bool vj_db_sqlite_create_function(
    VjDbConnection* conn,
    const char* name,
    int argc,
    VjDbSqliteFuncCallback* callback
);

// ============================================================================
// Aggregate Functions
// ============================================================================

/**
 * @brief Aggregate step callback
 */
using VjDbSqliteAggregateStep = void(void* context, int argc, VjDbValue* argv);

/**
 * @brief Aggregate final callback
 */
using VjDbSqliteAggregateFinal = void(void* context, VjDbValue* result);

/**
 * @brief Register a custom aggregate function
 * 
 * @param conn Connection handle
 * @param name Function name in SQL
 * @param argc Number of arguments (-1 for variadic)
 * @param context_size Size of the aggregate context
 * @param step Step function called for each row; SQLite zero-initializes and
 *        owns the context for one aggregate invocation
 * @param final Final function to produce result; context may be NULL when no
 *        rows reached the step callback
 * @return true on success
 */
bool vj_db_sqlite_create_aggregate(
    VjDbConnection* conn,
    const char* name,
    int argc,
    size_t context_size,
    VjDbSqliteAggregateStep* step,
    VjDbSqliteAggregateFinal* final
);

// ============================================================================
// Low-level Access
// ============================================================================

/**
 * @brief Get the underlying sqlite3 handle
 * 
 * Warning: Use with caution. Direct SQLite calls may interfere
 * with the VJ database layer.
 * 
 * @param conn Connection handle
 * @return sqlite3* handle
 */
void* vj_db_sqlite_get_handle(VjDbConnection* conn);

/**
 * @brief Get the underlying sqlite3_stmt handle
 * 
 * @param stmt Statement handle
 * @return sqlite3_stmt* handle
 */
void* vj_db_sqlite_stmt_get_handle(VjDbStatement* stmt);

// ============================================================================
// SQLite Compile Options
// ============================================================================

/**
 * @brief Check if a compile option is enabled
 * @param option Option name (e.g., "ENABLE_FTS5")
 * @return true if enabled
 */
bool vj_db_sqlite_has_option(const char* option);

/**
 * @brief Get SQLite version
 * @return Version string (e.g., "3.42.0")
 */
const char* vj_db_sqlite_version(void);

/**
 * @brief Get SQLite version number
 * @return Version number (e.g., 3042000)
 */
int vj_db_sqlite_version_number(void);


#endif /* VJ_DB_SQLITE_H */
