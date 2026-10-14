#pragma once

#include "vj/db.hpp"

namespace vj::stdlib {

VjDbPool* vj_db_pool_create_impl(const char* connection_string, int min_conn, int max_conn);
void vj_db_pool_destroy_impl(VjDbPool* pool);
VjDbConnection* vj_db_pool_acquire_impl(VjDbPool* pool);
VjDbConnection* vj_db_pool_try_acquire_impl(VjDbPool* pool);
void vj_db_pool_release_impl(VjDbPool* pool, VjDbConnection* conn);
VjDbStatement* vj_db_pool_prepare_cached_impl(VjDbPool* pool, VjDbConnection* conn, const char* sql);
void vj_db_pool_release_cached_statement_impl(VjDbPool* pool, VjDbStatement* stmt);
int vj_db_pool_size_impl(VjDbPool* pool);
int vj_db_pool_active_impl(VjDbPool* pool);
int vj_db_pool_available_impl(VjDbPool* pool);
VjDbPoolStats vj_db_pool_stats_impl(VjDbPool* pool);
void vj_db_pool_shrink_impl(VjDbPool* pool);
bool vj_db_pool_validate_impl(VjDbPool* pool);
void vj_db_pool_set_timeout_impl(VjDbPool* pool, int timeout_ms);
void vj_db_pool_set_idle_timeout_impl(VjDbPool* pool, int timeout_ms);

} // namespace vj::stdlib
