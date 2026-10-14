/** @file vj_native_db_interop.cpp */
#include "vj/runtime/vj_native_db_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_native_db_connect(const VjNativeString* url) {
    return vj::runtime::native_db_connect_impl(url);
}

int64_t vj_native_db_connect_checked(const VjNativeString* url) {
    return vj::runtime::native_db_connect_checked_impl(url);
}

int64_t vj_native_db_exec_checked(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_exec_checked_impl(conn_id, sql);
}

int64_t vj_native_db_exec_params_checked(int64_t conn_id, const VjNativeString* sql,
                                         int64_t params_bits) {
    return vj::runtime::native_db_exec_params_checked_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_query_checked(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_query_checked_impl(conn_id, sql);
}

int64_t vj_native_db_query_params_checked(int64_t conn_id, const VjNativeString* sql,
                                          int64_t params_bits) {
    return vj::runtime::native_db_query_params_checked_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_close(int64_t conn_id) {
    return vj::runtime::native_db_close_impl(conn_id);
}

VjNativeString* vj_native_db_error(int64_t conn_id) {
    return vj::runtime::native_db_error_impl(conn_id);
}

VjNativeString* vj_native_db_version(int64_t conn_id) {
    return vj::runtime::native_db_version_impl(conn_id);
}

int64_t vj_native_db_exec(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_exec_impl(conn_id, sql);
}

int64_t vj_native_db_exec_params(int64_t conn_id, const VjNativeString* sql, int64_t params_bits) {
    return vj::runtime::native_db_exec_params_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_last_insert_id(int64_t conn_id) {
    return vj::runtime::native_db_last_insert_id_impl(conn_id);
}

int64_t vj_native_db_query(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_query_impl(conn_id, sql);
}

int64_t vj_native_db_query_async(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_query_async_impl(conn_id, sql);
}

int64_t vj_native_db_query_url_async(const VjNativeString* url,
                                     const VjNativeString* sql) {
    return vj::runtime::native_db_query_url_async_impl(url, sql);
}

int64_t vj_native_db_query_url_params_async(const VjNativeString* url,
                                            const VjNativeString* sql,
                                            int64_t params_bits) {
    return vj::runtime::native_db_query_url_params_async_impl(url, sql, params_bits);
}

int64_t vj_native_db_query_url_params_i64_pair_async(
    const VjNativeString* url, const VjNativeString* sql,
    int64_t first, int64_t second) {
    return vj::runtime::native_db_query_url_params_i64_pair_async_impl(
        url, sql, first, second);
}

int64_t vj_native_db_query_params_async(int64_t conn_id, const VjNativeString* sql,
                                         int64_t params_bits) {
    return vj::runtime::native_db_query_params_async_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_query_params_i64_pair_async(int64_t conn_id, const VjNativeString* sql,
                                                  int64_t first, int64_t second) {
    return vj::runtime::native_db_query_params_i64_pair_async_impl(conn_id, sql, first, second);
}

int64_t vj_native_db_exec_async(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_exec_async_impl(conn_id, sql);
}

int64_t vj_native_db_exec_url_async(const VjNativeString* url,
                                    const VjNativeString* sql) {
    return vj::runtime::native_db_exec_url_async_impl(url, sql);
}

int64_t vj_native_db_exec_url_params_async(const VjNativeString* url,
                                           const VjNativeString* sql,
                                           int64_t params_bits) {
    return vj::runtime::native_db_exec_url_params_async_impl(url, sql, params_bits);
}

int64_t vj_native_db_exec_params_async(int64_t conn_id, const VjNativeString* sql,
                                       int64_t params_bits) {
    return vj::runtime::native_db_exec_params_async_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_query_params(int64_t conn_id, const VjNativeString* sql, int64_t params_bits) {
    return vj::runtime::native_db_query_params_impl(conn_id, sql, params_bits);
}

int64_t vj_native_db_query_params_string_single(int64_t conn_id, const VjNativeString* sql,
                                                 const VjNativeString* value) {
    return vj::runtime::native_db_query_params_string_single_impl(conn_id, sql, value);
}

int64_t vj_native_db_query_params_i64_single(int64_t conn_id, const VjNativeString* sql,
                                             int64_t value) {
    return vj::runtime::native_db_query_params_i64_single_impl(conn_id, sql, value);
}

int64_t vj_native_db_query_params_i64_pair(int64_t conn_id, const VjNativeString* sql,
                                           int64_t first, int64_t second) {
    return vj::runtime::native_db_query_params_i64_pair_impl(conn_id, sql, first, second);
}

int64_t vj_native_db_next(int64_t result_id) {
    return vj::runtime::native_db_next_impl(result_id);
}

int64_t vj_native_db_next_checked(int64_t result_id) {
    return vj::runtime::native_db_next_checked_impl(result_id);
}

int64_t vj_native_db_result_free(int64_t result_id) {
    return vj::runtime::native_db_result_free_impl(result_id);
}

int64_t vj_native_db_col_count(int64_t result_id) {
    return vj::runtime::native_db_col_count_impl(result_id);
}

VjNativeString* vj_native_db_col_name(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_col_name_impl(result_id, col);
}

VjNativeString* vj_native_db_get_str(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_str_impl(result_id, col);
}

int64_t vj_native_db_get_str_checked(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_str_checked_impl(result_id, col);
}

int64_t vj_native_db_get_int(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_int_impl(result_id, col);
}

int64_t vj_native_db_get_int_checked(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_int_checked_impl(result_id, col);
}

int64_t vj_native_db_get_double_checked(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_double_checked_impl(result_id, col);
}

int64_t vj_native_db_get_bool_checked(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_bool_checked_impl(result_id, col);
}

int64_t vj_native_db_get_blob_checked(int64_t result_id, int64_t col) {
    return vj::runtime::native_db_get_blob_checked_impl(result_id, col);
}

int64_t vj_native_db_begin(int64_t conn_id) {
    return vj::runtime::native_db_begin_impl(conn_id);
}

int64_t vj_native_db_commit(int64_t conn_id) {
    return vj::runtime::native_db_commit_impl(conn_id);
}

int64_t vj_native_db_rollback(int64_t conn_id) {
    return vj::runtime::native_db_rollback_impl(conn_id);
}

size_t vj_native_db_active_handle_count(void) {
    return vj::runtime::native_db_active_handle_count_impl();
}

void vj_native_db_cleanup(void) {
    vj::runtime::native_db_cleanup_impl();
}

int64_t vj_native_db_pool_create(const VjNativeString* url, int64_t min_conn, int64_t max_conn) {
    return vj::runtime::native_db_pool_create_impl(url, min_conn, max_conn);
}

int64_t vj_native_db_pool_acquire(int64_t pool_id) {
    return vj::runtime::native_db_pool_acquire_impl(pool_id);
}

int64_t vj_native_db_pool_release(int64_t pool_id, int64_t conn_id) {
    return vj::runtime::native_db_pool_release_impl(pool_id, conn_id);
}

int64_t vj_native_db_pool_destroy(int64_t pool_id) {
    return vj::runtime::native_db_pool_destroy_impl(pool_id);
}

int64_t vj_native_db_is_pool(int64_t handle) {
    return vj::runtime::native_db_is_pool_impl(handle);
}

int64_t vj_native_db_prepare(int64_t conn_id, const VjNativeString* sql) {
    return vj::runtime::native_db_prepare_impl(conn_id, sql);
}

int64_t vj_native_db_stmt_exec(int64_t stmt_id) {
    return vj::runtime::native_db_stmt_exec_impl(stmt_id);
}

int64_t vj_native_db_stmt_exec_params(int64_t stmt_id, int64_t params_bits) {
    return vj::runtime::native_db_stmt_exec_params_impl(stmt_id, params_bits);
}

int64_t vj_native_db_stmt_query(int64_t stmt_id) {
    return vj::runtime::native_db_stmt_query_impl(stmt_id);
}

int64_t vj_native_db_stmt_query_params(int64_t stmt_id, int64_t params_bits) {
    return vj::runtime::native_db_stmt_query_params_impl(stmt_id, params_bits);
}

int64_t vj_native_db_stmt_free(int64_t stmt_id) {
    return vj::runtime::native_db_stmt_free_impl(stmt_id);
}

int64_t vj_native_db_is_statement(int64_t stmt_id) {
    return vj::runtime::native_db_is_statement_impl(stmt_id);
}
}
