#include "vj/db_sqlite_stdlib_impl.hpp"

#define VJ_DB_SQLITE_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_DB_SQLITE_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_DB_SQLITE_FACADE(VjDbDriver*, vj_db_sqlite_driver, (void), ())
VJ_DB_SQLITE_VOID_FACADE(vj_db_sqlite_register, (void), ())
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_set_foreign_keys, (VjDbConnection* conn, bool enabled), (conn, enabled))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_set_journal_mode, (VjDbConnection* conn, const char* mode), (conn, mode))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_set_synchronous, (VjDbConnection* conn, const char* mode), (conn, mode))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_set_busy_timeout, (VjDbConnection* conn, int timeout_ms), (conn, timeout_ms))
VJ_DB_SQLITE_FACADE(int64_t, vj_db_sqlite_changes, (VjDbConnection* conn), (conn))
VJ_DB_SQLITE_FACADE(int64_t, vj_db_sqlite_total_changes, (VjDbConnection* conn), (conn))
VJ_DB_SQLITE_VOID_FACADE(vj_db_sqlite_interrupt, (VjDbConnection* conn), (conn))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_vacuum, (VjDbConnection* conn), (conn))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_backup, (VjDbConnection* conn, const char* dest_path), (conn, dest_path))
VJ_DB_SQLITE_FACADE(const char*, vj_db_sqlite_version, (void), ())
VJ_DB_SQLITE_FACADE(int, vj_db_sqlite_version_number, (void), ())
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_create_function, (VjDbConnection* conn, const char* name, int argc, VjDbSqliteFuncCallback* callback), (conn, name, argc, callback))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_create_aggregate, (VjDbConnection* conn, const char* name, int argc, size_t context_size, VjDbSqliteAggregateStep* step, VjDbSqliteAggregateFinal* final), (conn, name, argc, context_size, step, final))
VJ_DB_SQLITE_FACADE(void*, vj_db_sqlite_get_handle, (VjDbConnection* conn), (conn))
VJ_DB_SQLITE_FACADE(void*, vj_db_sqlite_stmt_get_handle, (VjDbStatement* stmt), (stmt))
VJ_DB_SQLITE_FACADE(bool, vj_db_sqlite_has_option, (const char* option), (option))

#undef VJ_DB_SQLITE_FACADE
#undef VJ_DB_SQLITE_VOID_FACADE
