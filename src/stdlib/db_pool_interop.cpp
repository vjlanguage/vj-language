#include "vj/db_pool_stdlib_impl.hpp"

#define VJ_DB_POOL_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_DB_POOL_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_DB_POOL_FACADE(VjDbPool*, vj_db_pool_create, (const char* connection_string, int min_conn, int max_conn), (connection_string, min_conn, max_conn))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_destroy, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(VjDbConnection*, vj_db_pool_acquire, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(VjDbConnection*, vj_db_pool_try_acquire, (VjDbPool* pool), (pool))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_release, (VjDbPool* pool, VjDbConnection* conn), (pool, conn))
VJ_DB_POOL_FACADE(VjDbStatement*, vj_db_pool_prepare_cached, (VjDbPool* pool, VjDbConnection* conn, const char* sql), (pool, conn, sql))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_release_cached_statement, (VjDbPool* pool, VjDbStatement* stmt), (pool, stmt))
VJ_DB_POOL_FACADE(int, vj_db_pool_size, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(int, vj_db_pool_active, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(int, vj_db_pool_available, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(VjDbPoolStats, vj_db_pool_stats, (VjDbPool* pool), (pool))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_shrink, (VjDbPool* pool), (pool))
VJ_DB_POOL_FACADE(bool, vj_db_pool_validate, (VjDbPool* pool), (pool))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_set_timeout, (VjDbPool* pool, int timeout_ms), (pool, timeout_ms))
VJ_DB_POOL_VOID_FACADE(vj_db_pool_set_idle_timeout, (VjDbPool* pool, int timeout_ms), (pool, timeout_ms))

#undef VJ_DB_POOL_FACADE
#undef VJ_DB_POOL_VOID_FACADE
