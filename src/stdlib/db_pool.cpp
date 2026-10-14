/**
 * @file db_pool.cpp
 * @brief Connection Pool Implementation for VJ Database
 * 
 * Provides thread-safe connection pooling for database connections.
 * Uses VjMutex and VjCondition for synchronization.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/db_pool_stdlib_impl.hpp"
#include "vj/db.hpp"

#include <cstdlib>
#include <cstdint>
#include <chrono>

#include <cstring>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <condition_variable>
#include <new>
#include <time.h>

// The database pool is a native C++ subsystem. Keep its lock independent
// from the VJ concurrency ABI, which has platform-specific implementations.
using VjDbPoolMutex = std::mutex;

// A connection that was released moments ago was already usable when the
// previous owner finished.  Re-running a database round trip on every
// checkout only repeats that proof for burst traffic.  Older idle
// connections still receive an eager health check before reuse.
static constexpr time_t VJ_DB_POOL_REVALIDATE_IDLE_SEC = 1;

static VjDbPoolMutex* vj_mutex_create() {
    return new (std::nothrow) VjDbPoolMutex();
}

static void vj_mutex_destroy(VjDbPoolMutex* mutex) {
    delete mutex;
}

static void vj_mutex_lock(VjDbPoolMutex* mutex) {
    if (mutex) mutex->lock();
}

static bool vj_mutex_try_lock(VjDbPoolMutex* mutex) {
    return (mutex != nullptr) && mutex->try_lock();
}

static void vj_mutex_unlock(VjDbPoolMutex* mutex) {
    if (mutex) mutex->unlock();
}


// ============================================================================
// Pool Entry Structure
// ============================================================================

struct VjDbPoolEntry {
    VjDbConnection* conn;
    bool in_use;
    time_t last_used;
    time_t created;
    int use_count;
};

static constexpr int VJ_DB_STATEMENT_CACHE_SIZE = 64;

struct VjDbPoolStatementEntry {
    VjDbConnection* conn;
    VjDbStatement* stmt;
    char* sql;
    time_t last_used;
    bool in_use;
};

// ============================================================================
// Pool Structure
// ============================================================================

struct VjDbPool {
    char* connection_string;
    int min_connections;
    int max_connections;
    int current_count;
    int active_count;
    int waiting_count;
    int timeout_ms;
    int idle_timeout_ms;
    
    VjDbPoolEntry* entries;
    VjDbPoolStatementEntry* statement_entries;
    VjDbPoolMutex* mutex;
    std::condition_variable* condition;
    
    bool closed;
    char error_message[256];
    
    // Statistics
    int64_t total_acquired;
    int64_t total_released;
    int64_t total_timeouts;
    int64_t total_created;
    int64_t total_destroyed;
};

static void discard_cached_statements_for_connection(VjDbPool* pool,
                                                     VjDbConnection* conn) {
    if (!pool || !conn) return;
    for (int i = 0; i < VJ_DB_STATEMENT_CACHE_SIZE; i++) {
        VjDbPoolStatementEntry& entry = pool->statement_entries[i];
        if (entry.conn == conn) {
            if (entry.stmt) vj_db_statement_free(entry.stmt);
            vj_heap_free(entry.sql);
            entry = {};
        }
    }
}

// ============================================================================
// Pool Creation
// ============================================================================

#define vj_db_pool_create vj_db_pool_create_impl
#define vj_db_pool_destroy vj_db_pool_destroy_impl
#define vj_db_pool_acquire vj_db_pool_acquire_impl
#define vj_db_pool_try_acquire vj_db_pool_try_acquire_impl
#define vj_db_pool_release vj_db_pool_release_impl
#define vj_db_pool_prepare_cached vj_db_pool_prepare_cached_impl
#define vj_db_pool_release_cached_statement vj_db_pool_release_cached_statement_impl
#define vj_db_pool_size vj_db_pool_size_impl
#define vj_db_pool_active vj_db_pool_active_impl
#define vj_db_pool_available vj_db_pool_available_impl
#define vj_db_pool_stats vj_db_pool_stats_impl
#define vj_db_pool_shrink vj_db_pool_shrink_impl
#define vj_db_pool_validate vj_db_pool_validate_impl
#define vj_db_pool_set_timeout vj_db_pool_set_timeout_impl
#define vj_db_pool_set_idle_timeout vj_db_pool_set_idle_timeout_impl

namespace vj::stdlib {

VjDbPool* vj_db_pool_create(const char* connection_string, int min_conn, int max_conn) {
    if (!connection_string || min_conn < 0 || max_conn < 1 || min_conn > max_conn) {
        return nullptr;
    }
    
    VjDbPool* pool = static_cast<VjDbPool*>(vj_heap_calloc(1, sizeof(VjDbPool)));
    if (!pool) return nullptr;
    
    pool->connection_string = vj_heap_strdup(connection_string);
    pool->min_connections = min_conn;
    pool->max_connections = max_conn;
    pool->timeout_ms = 30000;      // 30 second default acquire timeout
    pool->idle_timeout_ms = 300000; // 5 minute idle timeout
    pool->closed = false;
    
    pool->entries = static_cast<decltype(pool->entries)>(vj_heap_calloc(max_conn, sizeof(VjDbPoolEntry)));
    if (!pool->entries) {
        vj_heap_free(pool->connection_string);
        vj_heap_free(pool);
        return nullptr;
    }

    pool->statement_entries = static_cast<decltype(pool->statement_entries)>(
        vj_heap_calloc(VJ_DB_STATEMENT_CACHE_SIZE, sizeof(VjDbPoolStatementEntry)));
    if (!pool->statement_entries) {
        vj_heap_free(pool->entries);
        vj_heap_free(pool->connection_string);
        vj_heap_free(pool);
        return nullptr;
    }
    
    pool->mutex = vj_mutex_create();
    if (!pool->mutex) {
        vj_heap_free(pool->statement_entries);
        vj_heap_free(pool->entries);
        vj_heap_free(pool->connection_string);
        vj_heap_free(pool);
        return nullptr;
    }
    pool->condition = new (std::nothrow) std::condition_variable();
    if (!pool->condition) {
        vj_mutex_destroy(pool->mutex);
        vj_heap_free(pool->statement_entries);
        vj_heap_free(pool->entries);
        vj_heap_free(pool->connection_string);
        vj_heap_free(pool);
        return nullptr;
    }
    
    // Pre-create minimum connections
    for (int i = 0; i < min_conn; i++) {
        VjDbConnection* conn = vj_db_connect(connection_string);
        if (conn && vj_db_ping(conn)) {
            pool->entries[i].conn = conn;
            pool->entries[i].in_use = false;
            pool->entries[i].created = time(nullptr);
            pool->entries[i].last_used = time(nullptr);
            pool->entries[i].use_count = 0;
            pool->current_count++;
            pool->total_created++;
        } else {
            // Failed to create minimum connections
            if (conn) vj_db_close(conn);
            snprintf(pool->error_message, sizeof(pool->error_message),
                     "Failed to create minimum connections");
            // Continue with fewer connections
        }
    }
    
    return pool;
}

// ============================================================================
// Pool Destruction
// ============================================================================

void vj_db_pool_destroy(VjDbPool* pool) {
    if (!pool) return;
    
    vj_mutex_lock(pool->mutex);
    pool->closed = true;

    for (int i = 0; i < VJ_DB_STATEMENT_CACHE_SIZE; i++) {
        if (pool->statement_entries[i].stmt) {
            vj_db_statement_free(pool->statement_entries[i].stmt);
            vj_heap_free(pool->statement_entries[i].sql);
            pool->statement_entries[i] = {};
        }
    }
    
    // Close all connections
    for (int i = 0; i < pool->max_connections; i++) {
        if (pool->entries[i].conn) {
            vj_db_close(pool->entries[i].conn);
            pool->entries[i].conn = nullptr;
            pool->total_destroyed++;
        }
    }
    
    vj_mutex_unlock(pool->mutex);
    vj_mutex_destroy(pool->mutex);
    delete pool->condition;
    
    vj_heap_free(pool->statement_entries);
    vj_heap_free(pool->entries);
    vj_heap_free(pool->connection_string);
    vj_heap_free(pool);
}

// ============================================================================
// Connection Acquisition
// ============================================================================

VjDbConnection* vj_db_pool_acquire(VjDbPool* pool) {
    if (!pool) return nullptr;

    std::unique_lock<VjDbPoolMutex> lock(*pool->mutex);
    
    if (pool->closed) {
        return nullptr;
    }

    auto const deadline = std::chrono::steady_clock::now() +
        std::chrono::milliseconds(pool->timeout_ms);

    while (true) {
        // First, try to find an available connection
        for (int i = 0; i < pool->max_connections; i++) {
            if (pool->entries[i].conn && !pool->entries[i].in_use) {
                // Found an available connection
                time_t const now = time(nullptr);
                bool const revalidate =
                    now - pool->entries[i].last_used >= VJ_DB_POOL_REVALIDATE_IDLE_SEC;
                pool->entries[i].in_use = true;
                pool->entries[i].last_used = now;
                pool->entries[i].use_count++;
                pool->active_count++;
                pool->total_acquired++;
                
                VjDbConnection* conn = pool->entries[i].conn;
                lock.unlock();
                
                // Verify connections that have been idle long enough to cross
                // a likely server/network failure boundary.  Creation and
                // explicit pool validation remain eagerly checked.
                if (revalidate && !vj_db_ping(conn)) {
                    // Connection is dead, release and try again
                    vj_db_pool_release(pool, conn);
                    lock.lock();
                    continue;
                }
                
                return conn;
            }
        }
        
        // No available connection, try to create a new one
        if (pool->current_count < pool->max_connections) {
            // Find empty slot
            for (int i = 0; i < pool->max_connections; i++) {
                if (!pool->entries[i].conn) {
                    VjDbConnection* conn = vj_db_connect(pool->connection_string);
                    if (conn && vj_db_ping(conn)) {
                        pool->entries[i].conn = conn;
                        pool->entries[i].in_use = true;
                        pool->entries[i].created = time(nullptr);
                        pool->entries[i].last_used = time(nullptr);
                        pool->entries[i].use_count = 1;
                        pool->current_count++;
                        pool->active_count++;
                        pool->total_created++;
                        pool->total_acquired++;
                        
                        lock.unlock();
                        return conn;
                    }
                    if (conn) vj_db_close(conn);
                    snprintf(pool->error_message, sizeof(pool->error_message),
                             "Failed to create database connection");
                    lock.unlock();
                    return nullptr;
                }
            }
        }
        
        // Check timeout
        if (std::chrono::steady_clock::now() >= deadline) {
            pool->total_timeouts++;
            snprintf(pool->error_message, sizeof(pool->error_message),
                     "Timeout waiting for connection (active: %d, max: %d)",
                     pool->active_count, pool->max_connections);
            return nullptr;
        }

        // A released connection wakes waiters immediately.  The old fixed
        // 10ms sleep converted short database work into request-scale tail
        // latency and made the pool look serialized under burst traffic.
        pool->waiting_count++;
        pool->condition->wait_until(lock, deadline);
        pool->waiting_count--;
        if (pool->closed) return nullptr;
    }
}

VjDbConnection* vj_db_pool_try_acquire(VjDbPool* pool) {
    if (!pool) return nullptr;
    
    if (!vj_mutex_try_lock(pool->mutex)) {
        return nullptr;
    }
    
    if (pool->closed) {
        vj_mutex_unlock(pool->mutex);
        return nullptr;
    }
    
    // Try to find an available connection (no waiting)
    for (int i = 0; i < pool->max_connections; i++) {
        if (pool->entries[i].conn && !pool->entries[i].in_use) {
            pool->entries[i].in_use = true;
            pool->entries[i].last_used = time(nullptr);
            pool->entries[i].use_count++;
            pool->active_count++;
            pool->total_acquired++;
            
            VjDbConnection* conn = pool->entries[i].conn;
            vj_mutex_unlock(pool->mutex);
            return conn;
        }
    }
    
    // Try to create new if under max
    if (pool->current_count < pool->max_connections) {
        for (int i = 0; i < pool->max_connections; i++) {
            if (!pool->entries[i].conn) {
                VjDbConnection* conn = vj_db_connect(pool->connection_string);
                if (conn && vj_db_ping(conn)) {
                    pool->entries[i].conn = conn;
                    pool->entries[i].in_use = true;
                    pool->entries[i].created = time(nullptr);
                    pool->entries[i].last_used = time(nullptr);
                    pool->entries[i].use_count = 1;
                    pool->current_count++;
                    pool->active_count++;
                    pool->total_created++;
                    pool->total_acquired++;
                    
                    vj_mutex_unlock(pool->mutex);
                    return conn;
                }
                if (conn) vj_db_close(conn);
                break;
            }
        }
    }
    
    vj_mutex_unlock(pool->mutex);
    return nullptr;
}

// ============================================================================
// Connection Release
// ============================================================================

void vj_db_pool_release(VjDbPool* pool, VjDbConnection* conn) {
    if (!pool || !conn) return;

    // A logical close must not carry an unfinished transaction into the next
    // request that acquires this physical connection. Read-only requests are
    // the common case, so avoid issuing a SQLite ROLLBACK when no transaction
    // exists.
    if (vj_db_in_transaction(conn)) {
        vj_db_rollback(conn);
    }
    
    vj_mutex_lock(pool->mutex);
    
    for (int i = 0; i < pool->max_connections; i++) {
        if (pool->entries[i].conn == conn) {
            pool->entries[i].in_use = false;
            pool->entries[i].last_used = time(nullptr);
            pool->active_count--;
            pool->total_released++;
            pool->condition->notify_one();
            break;
        }
    }
    
    vj_mutex_unlock(pool->mutex);
}

VjDbStatement* vj_db_pool_prepare_cached(VjDbPool* pool, VjDbConnection* conn,
                                         const char* sql) {
    if (!conn || !sql || !sql[0]) return nullptr;
    // Unpooled connections (private :memory:) prepare directly.
    if (!pool) return vj_db_prepare(conn, sql);

    vj_mutex_lock(pool->mutex);

    int free_index = -1;
    int oldest_index = -1;
    time_t oldest_time = 0;
    for (int i = 0; i < VJ_DB_STATEMENT_CACHE_SIZE; i++) {
        VjDbPoolStatementEntry& entry = pool->statement_entries[i];
        if (!entry.stmt) {
            if (free_index < 0) free_index = i;
            continue;
        }
        if (entry.conn == conn && !entry.in_use && strcmp(entry.sql, sql) == 0) {
            entry.in_use = true;
            entry.last_used = time(nullptr);
            VjDbStatement* stmt = entry.stmt;
            vj_db_reset(stmt);
            vj_db_clear_bindings(stmt);
            vj_mutex_unlock(pool->mutex);
            return stmt;
        }
        if (!entry.in_use && (oldest_index < 0 || entry.last_used < oldest_time)) {
            oldest_index = i;
            oldest_time = entry.last_used;
        }
    }

    int const index = free_index >= 0 ? free_index : oldest_index;
    if (index < 0) {
        vj_mutex_unlock(pool->mutex);
        return vj_db_prepare(conn, sql);
    }

    VjDbPoolStatementEntry& entry = pool->statement_entries[index];
    if (entry.stmt) {
        vj_db_statement_free(entry.stmt);
        vj_heap_free(entry.sql);
        entry = {};
    }
    VjDbStatement* stmt = vj_db_prepare(conn, sql);
    if (!stmt) {
        vj_mutex_unlock(pool->mutex);
        return nullptr;
    }
    entry.conn = conn;
    entry.stmt = stmt;
    entry.sql = vj_heap_strdup(sql);
    entry.last_used = time(nullptr);
    entry.in_use = true;
    if (!entry.sql) {
        vj_db_statement_free(stmt);
        entry = {};
        vj_mutex_unlock(pool->mutex);
        return nullptr;
    }
    vj_mutex_unlock(pool->mutex);
    return stmt;
}

void vj_db_pool_release_cached_statement(VjDbPool* pool, VjDbStatement* stmt) {
    if (!pool || !stmt) return;

    vj_mutex_lock(pool->mutex);
    for (int i = 0; i < VJ_DB_STATEMENT_CACHE_SIZE; i++) {
        VjDbPoolStatementEntry& entry = pool->statement_entries[i];
        if (entry.stmt == stmt) {
            vj_db_reset(stmt);
            vj_db_clear_bindings(stmt);
            entry.in_use = false;
            entry.last_used = time(nullptr);
            vj_mutex_unlock(pool->mutex);
            return;
        }
    }
    vj_mutex_unlock(pool->mutex);
    vj_db_statement_free(stmt);
}

// ============================================================================
// Pool Statistics
// ============================================================================

int vj_db_pool_size(VjDbPool* pool) {
    if (!pool) return 0;
    
    vj_mutex_lock(pool->mutex);
    int const size = pool->current_count;
    vj_mutex_unlock(pool->mutex);
    
    return size;
}

int vj_db_pool_active(VjDbPool* pool) {
    if (!pool) return 0;
    
    vj_mutex_lock(pool->mutex);
    int const active = pool->active_count;
    vj_mutex_unlock(pool->mutex);
    
    return active;
}

int vj_db_pool_available(VjDbPool* pool) {
    if (!pool) return 0;
    
    vj_mutex_lock(pool->mutex);
    int const available = pool->current_count - pool->active_count;
    vj_mutex_unlock(pool->mutex);
    
    return available;
}

VjDbPoolStats vj_db_pool_stats(VjDbPool* pool) {
    VjDbPoolStats stats = {};
    
    if (!pool) return stats;
    
    vj_mutex_lock(pool->mutex);
    
    stats.total_connections = pool->current_count;
    stats.active_connections = pool->active_count;
    stats.idle_connections = pool->current_count - pool->active_count;
    stats.waiting_requests = pool->waiting_count;
    stats.total_acquired = pool->total_acquired;
    stats.total_released = pool->total_released;
    
    vj_mutex_unlock(pool->mutex);
    
    return stats;
}

// ============================================================================
// Pool Maintenance
// ============================================================================

void vj_db_pool_shrink(VjDbPool* pool) {
    if (!pool) return;
    
    vj_mutex_lock(pool->mutex);

    time_t const now = time(nullptr);
    int const idle_timeout_sec = pool->idle_timeout_ms / 1000;

    // Close idle connections above minimum
    for (int i = pool->min_connections; i < pool->max_connections; i++) {
        if (pool->entries[i].conn && !pool->entries[i].in_use) {
            if (now - pool->entries[i].last_used > idle_timeout_sec) {
                discard_cached_statements_for_connection(pool, pool->entries[i].conn);
                vj_db_close(pool->entries[i].conn);
                pool->entries[i].conn = nullptr;
                pool->current_count--;
                pool->total_destroyed++;
            }
        }
    }
    
    vj_mutex_unlock(pool->mutex);
}

bool vj_db_pool_validate(VjDbPool* pool) {
    if (!pool) return false;
    
    vj_mutex_lock(pool->mutex);
    
    bool all_valid = true;
    
    for (int i = 0; i < pool->max_connections; i++) {
        if (pool->entries[i].conn && !pool->entries[i].in_use) {
            if (!vj_db_ping(pool->entries[i].conn)) {
                // Replace invalid connection
                discard_cached_statements_for_connection(pool, pool->entries[i].conn);
                vj_db_close(pool->entries[i].conn);
                pool->total_destroyed++;
                
                VjDbConnection* new_conn = vj_db_connect(pool->connection_string);
                if (new_conn && vj_db_ping(new_conn)) {
                    pool->entries[i].conn = new_conn;
                    pool->entries[i].created = time(nullptr);
                    pool->entries[i].last_used = time(nullptr);
                    pool->entries[i].use_count = 0;
                    pool->total_created++;
                } else {
                    pool->entries[i].conn = nullptr;
                    pool->current_count--;
                    all_valid = false;
                    if (new_conn) vj_db_close(new_conn);
                }
            }
        }
    }
    
    vj_mutex_unlock(pool->mutex);
    return all_valid;
}

// ============================================================================
// Pool Configuration
// ============================================================================

void vj_db_pool_set_timeout(VjDbPool* pool, int timeout_ms) {
    if (!pool || timeout_ms < 0) return;
    
    vj_mutex_lock(pool->mutex);
    pool->timeout_ms = timeout_ms;
    vj_mutex_unlock(pool->mutex);
}

void vj_db_pool_set_idle_timeout(VjDbPool* pool, int timeout_ms) {
    if (!pool || timeout_ms < 0) return;
    
    vj_mutex_lock(pool->mutex);
    pool->idle_timeout_ms = timeout_ms;
    vj_mutex_unlock(pool->mutex);
}

} // namespace vj::stdlib

#undef vj_db_pool_create
#undef vj_db_pool_destroy
#undef vj_db_pool_acquire
#undef vj_db_pool_try_acquire
#undef vj_db_pool_release
#undef vj_db_pool_prepare_cached
#undef vj_db_pool_release_cached_statement
#undef vj_db_pool_size
#undef vj_db_pool_active
#undef vj_db_pool_available
#undef vj_db_pool_stats
#undef vj_db_pool_shrink
#undef vj_db_pool_validate
#undef vj_db_pool_set_timeout
#undef vj_db_pool_set_idle_timeout
