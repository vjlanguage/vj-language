#pragma once
#include <stddef.h>
#include <stdint.h>

struct VjNativeString;
struct VjDbResult;

namespace vj::runtime {

int64_t native_db_connect_impl(const VjNativeString* url);
int64_t native_db_connect_checked_impl(const VjNativeString* url);
int64_t native_db_exec_checked_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_exec_params_checked_impl(int64_t conn_id, const VjNativeString* sql,
                                           int64_t params_bits);
int64_t native_db_query_checked_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_query_params_checked_impl(int64_t conn_id, const VjNativeString* sql,
                                            int64_t params_bits);
int64_t native_db_close_impl(int64_t conn_id);
VjNativeString* native_db_error_impl(int64_t conn_id);
VjNativeString* native_db_version_impl(int64_t conn_id);
int64_t native_db_exec_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_exec_params_impl(int64_t conn_id, const VjNativeString* sql, int64_t params_bits);
int64_t native_db_last_insert_id_impl(int64_t conn_id);
int64_t native_db_query_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_query_async_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_query_url_async_impl(const VjNativeString* url,
                                       const VjNativeString* sql);
int64_t native_db_query_url_params_async_impl(const VjNativeString* url,
                                              const VjNativeString* sql,
                                              int64_t params_bits);
int64_t native_db_query_url_params_i64_pair_async_impl(
    const VjNativeString* url, const VjNativeString* sql,
    int64_t first, int64_t second);
int64_t native_db_query_params_async_impl(int64_t conn_id, const VjNativeString* sql,
                                           int64_t params_bits);
int64_t native_db_query_params_i64_pair_async_impl(int64_t conn_id, const VjNativeString* sql,
                                                    int64_t first, int64_t second);
int64_t native_db_exec_async_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_exec_url_async_impl(const VjNativeString* url,
                                      const VjNativeString* sql);
int64_t native_db_exec_params_async_impl(int64_t conn_id, const VjNativeString* sql,
                                          int64_t params_bits);
int64_t native_db_exec_url_params_async_impl(const VjNativeString* url,
                                             const VjNativeString* sql,
                                             int64_t params_bits);
int64_t native_db_query_params_impl(int64_t conn_id, const VjNativeString* sql, int64_t params_bits);
int64_t native_db_query_params_string_single_impl(int64_t conn_id, const VjNativeString* sql,
                                                   const VjNativeString* value);
int64_t native_db_query_params_i64_single_impl(int64_t conn_id, const VjNativeString* sql,
                                                int64_t value);
int64_t native_db_query_params_i64_pair_impl(int64_t conn_id, const VjNativeString* sql,
                                              int64_t first, int64_t second);
int64_t native_db_next_impl(int64_t result_id);
VjDbResult* native_db_result_pointer_impl(int64_t result_id);
int64_t native_db_next_checked_impl(int64_t result_id);
int64_t native_db_result_free_impl(int64_t result_id);
int64_t native_db_col_count_impl(int64_t result_id);
VjNativeString* native_db_col_name_impl(int64_t result_id, int64_t col);
VjNativeString* native_db_get_str_impl(int64_t result_id, int64_t col);
const char* native_db_get_string_view_impl(int64_t result_id, int64_t col,
                                           size_t* out_length);
int64_t native_db_get_str_checked_impl(int64_t result_id, int64_t col);
int64_t native_db_get_int_impl(int64_t result_id, int64_t col);
int64_t native_db_get_int_checked_impl(int64_t result_id, int64_t col);
int64_t native_db_get_double_checked_impl(int64_t result_id, int64_t col);
int64_t native_db_get_bool_checked_impl(int64_t result_id, int64_t col);
int64_t native_db_get_blob_checked_impl(int64_t result_id, int64_t col);
int64_t native_db_begin_impl(int64_t conn_id);
int64_t native_db_commit_impl(int64_t conn_id);
int64_t native_db_rollback_impl(int64_t conn_id);
size_t native_db_active_handle_count_impl(void);
void native_db_cleanup_impl(void);
int64_t native_db_pool_create_impl(const VjNativeString* url, int64_t min_conn, int64_t max_conn);
int64_t native_db_pool_acquire_impl(int64_t pool_id);
int64_t native_db_pool_release_impl(int64_t pool_id, int64_t conn_id);
int64_t native_db_pool_destroy_impl(int64_t pool_id);
int64_t native_db_is_pool_impl(int64_t handle);
int64_t native_db_is_connection_impl(int64_t handle);
int64_t native_db_is_result_impl(int64_t handle);
int64_t native_db_prepare_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_stmt_exec_impl(int64_t stmt_id);
int64_t native_db_stmt_exec_params_impl(int64_t stmt_id, int64_t params_bits);
int64_t native_db_stmt_query_impl(int64_t stmt_id);
int64_t native_db_stmt_query_params_impl(int64_t stmt_id, int64_t params_bits);
int64_t native_db_stmt_free_impl(int64_t stmt_id);
int64_t native_db_is_statement_impl(int64_t stmt_id);

}  // namespace vj::runtime
