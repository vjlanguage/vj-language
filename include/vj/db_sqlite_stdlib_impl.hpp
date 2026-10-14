#pragma once

#include "vj/db_sqlite.hpp"

namespace vj::stdlib {

VjDbDriver* vj_db_sqlite_driver_impl(void);
void vj_db_sqlite_register_impl(void);
bool vj_db_sqlite_set_foreign_keys_impl(VjDbConnection* conn, bool enabled);
bool vj_db_sqlite_set_journal_mode_impl(VjDbConnection* conn, const char* mode);
bool vj_db_sqlite_set_synchronous_impl(VjDbConnection* conn, const char* mode);
bool vj_db_sqlite_set_busy_timeout_impl(VjDbConnection* conn, int timeout_ms);
int64_t vj_db_sqlite_changes_impl(VjDbConnection* conn);
int64_t vj_db_sqlite_total_changes_impl(VjDbConnection* conn);
void vj_db_sqlite_interrupt_impl(VjDbConnection* conn);
bool vj_db_sqlite_vacuum_impl(VjDbConnection* conn);
bool vj_db_sqlite_backup_impl(VjDbConnection* conn, const char* dest_path);
const char* vj_db_sqlite_version_impl(void);
int vj_db_sqlite_version_number_impl(void);
bool vj_db_sqlite_create_function_impl(VjDbConnection* conn, const char* name, int argc, VjDbSqliteFuncCallback* callback);
bool vj_db_sqlite_create_aggregate_impl(VjDbConnection* conn, const char* name, int argc, size_t context_size, VjDbSqliteAggregateStep* step, VjDbSqliteAggregateFinal* final);
void* vj_db_sqlite_get_handle_impl(VjDbConnection* conn);
void* vj_db_sqlite_stmt_get_handle_impl(VjDbStatement* stmt);
bool vj_db_sqlite_has_option_impl(const char* option);

} // namespace vj::stdlib
