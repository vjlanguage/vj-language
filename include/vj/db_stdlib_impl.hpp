#pragma once

#include "vj/db.hpp"

namespace vj::stdlib {

void vj_db_init_impl(void);
void vj_db_cleanup_impl(void);
void vj_db_register_driver_impl(VjDbDriver* driver);
VjDbDriver* vj_db_get_driver_impl(VjDbType type);
VjDbConnectionInfo* vj_db_parse_connection_string_impl(const char* connection_string);
void vj_db_connection_info_free_impl(VjDbConnectionInfo* info);
VjDbConnection* vj_db_connect_impl(const char* connection_string);
bool vj_db_connection_string_is_private_memory_impl(const char* connection_string);
void vj_db_close_impl(VjDbConnection* conn);
bool vj_db_ping_impl(VjDbConnection* conn);
const char* vj_db_error_impl(VjDbConnection* conn);
int vj_db_error_code_impl(VjDbConnection* conn);
int64_t vj_db_last_insert_id_impl(VjDbConnection* conn);
VjDbStatement* vj_db_prepare_impl(VjDbConnection* conn, const char* sql);
void vj_db_statement_free_impl(VjDbStatement* stmt);
void vj_db_clear_bindings_impl(VjDbStatement* stmt);
void vj_db_reset_impl(VjDbStatement* stmt);
bool vj_db_bind_null_impl(VjDbStatement* stmt, int index);
bool vj_db_bind_int_impl(VjDbStatement* stmt, int index, int64_t value);
bool vj_db_bind_double_impl(VjDbStatement* stmt, int index, double value);
bool vj_db_bind_string_impl(VjDbStatement* stmt, int index, const char* value);
bool vj_db_bind_string_n_impl(VjDbStatement* stmt, int index, const char* value, size_t length);
bool vj_db_bind_blob_impl(VjDbStatement* stmt, int index, const void* data, size_t length);
bool vj_db_bind_bool_impl(VjDbStatement* stmt, int index, bool value);
int64_t vj_db_execute_stmt_impl(VjDbStatement* stmt);
VjDbResult* vj_db_query_stmt_impl(VjDbStatement* stmt);
int64_t vj_db_execute_impl(VjDbConnection* conn, const char* sql);
VjDbResult* vj_db_query_impl(VjDbConnection* conn, const char* sql);
void vj_db_result_free_impl(VjDbResult* result);
bool vj_db_next_impl(VjDbResult* result);
int vj_db_column_count_impl(VjDbResult* result);
const char* vj_db_column_name_impl(VjDbResult* result, int index);
VjDbValueType vj_db_column_type_impl(VjDbResult* result, int index);
bool vj_db_is_null_impl(VjDbResult* result, int column);
int64_t vj_db_get_int_impl(VjDbResult* result, int column);
double vj_db_get_double_impl(VjDbResult* result, int column);
char* vj_db_get_string_impl(VjDbResult* result, int column);
char* vj_db_get_string_n_impl(VjDbResult* result, int column, size_t* out_length);
const char* vj_db_get_string_view_impl(VjDbResult* result, int column, size_t* out_length);
void* vj_db_get_blob_impl(VjDbResult* result, int column, size_t* out_length);
bool vj_db_get_bool_impl(VjDbResult* result, int column);
bool vj_db_begin_impl(VjDbConnection* conn);
bool vj_db_commit_impl(VjDbConnection* conn);
bool vj_db_rollback_impl(VjDbConnection* conn);
bool vj_db_in_transaction_impl(VjDbConnection* conn);
bool vj_db_savepoint_impl(VjDbConnection* conn, const char* name);
bool vj_db_release_savepoint_impl(VjDbConnection* conn, const char* name);
bool vj_db_rollback_to_savepoint_impl(VjDbConnection* conn, const char* name);
VjDbTableInfo* vj_db_get_tables_impl(VjDbConnection* conn, int* count);
VjDbColumnInfo* vj_db_get_columns_impl(VjDbConnection* conn, const char* table, int* count);
bool vj_db_table_exists_impl(VjDbConnection* conn, const char* table);
char* vj_db_escape_string_impl(VjDbConnection* conn, const char* str);
char* vj_db_quote_identifier_impl(VjDbConnection* conn, const char* identifier);
const char* vj_db_driver_version_impl(VjDbConnection* conn);
const char* vj_db_version_impl(VjDbConnection* conn);
int64_t vj_db_get_int_by_name_impl(VjDbResult* result, const char* column);
double vj_db_get_double_by_name_impl(VjDbResult* result, const char* column);
char* vj_db_get_string_by_name_impl(VjDbResult* result, const char* column);
void* vj_db_get_blob_by_name_impl(VjDbResult* result, const char* column, size_t* length);
bool vj_db_is_null_by_name_impl(VjDbResult* result, const char* column);
VjDbValue vj_db_value_null_impl(void);
VjDbValue vj_db_value_int_impl(int64_t value);
VjDbValue vj_db_value_float_impl(double value);
VjDbValue vj_db_value_string_impl(const char* value);
VjDbValue vj_db_value_blob_impl(const void* data, size_t length);
VjDbValue vj_db_value_bool_impl(bool value);

} // namespace vj::stdlib
