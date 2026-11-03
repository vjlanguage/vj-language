/**
 * @file vj_native_db.cpp
 * @brief Handle-based database builtins for LLVM native executables.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/db.hpp"
#include "vj/exceptions.hpp"
#include "vj/runtime/vj_native_bytes_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_task_runtime_impl.hpp"
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "stdlib/task_libuv.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/native_resource_token.hpp"

// Native database operations use the VJ-owned executor.  They must not share
// libuv's process-wide worker pool with unrelated filesystem and runtime work.
#define vj_task_uv_start_work vj_task_uv_start_db_work

#include <cstdlib>
#include <bit>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <new>
#include <mutex>
#include <string>
#include <vector>

namespace vj::runtime {

// forward declarations from vj_native_db_impl.hpp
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
int64_t native_db_query_url_params_i64_pair_async_impl(
    const VjNativeString* url, const VjNativeString* sql,
    int64_t first, int64_t second);
int64_t native_db_query_params_impl(int64_t conn_id, const VjNativeString* sql, int64_t params_bits);
int64_t native_db_query_params_i64_single_impl(int64_t conn_id, const VjNativeString* sql,
                                                int64_t value);
int64_t native_db_query_params_i64_pair_impl(int64_t conn_id, const VjNativeString* sql,
                                             int64_t first, int64_t second);
int64_t native_db_next_impl(int64_t result_id);
int64_t native_db_next_checked_impl(int64_t result_id);
int64_t native_db_result_free_impl(int64_t result_id);
int64_t native_db_col_count_impl(int64_t result_id);
VjNativeString* native_db_col_name_impl(int64_t result_id, int64_t col);
VjNativeString* native_db_get_str_impl(int64_t result_id, int64_t col);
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
int64_t native_db_prepare_impl(int64_t conn_id, const VjNativeString* sql);
int64_t native_db_stmt_exec_impl(int64_t stmt_id);
int64_t native_db_stmt_exec_params_impl(int64_t stmt_id, int64_t params_bits);
int64_t native_db_stmt_query_impl(int64_t stmt_id);
int64_t native_db_stmt_query_params_impl(int64_t stmt_id, int64_t params_bits);
int64_t native_db_stmt_free_impl(int64_t stmt_id);
int64_t native_db_is_statement_impl(int64_t stmt_id);


// Public functions use the C ABI; retain explicit internal linkage for the
// native database handle tables and conversion helpers.
// NOLINTBEGIN(misc-use-anonymous-namespace)

static bool g_native_db_atexit_registered = false;
static void native_db_atexit_cleanup(void) {
    native_db_cleanup_impl();
}

#define VJ_DB_MAX_CONNS 32
#define VJ_DB_MAX_RESULTS 64
#define VJ_DB_MAX_POOLS 8

// A URL-backed pool must be able to service every live logical connection.
// Async database operations temporarily transfer a lease to a worker and
// restore a replacement lease for the owner; sizing the pool below the
// logical-handle table therefore turns valid concurrency into pool exhaustion.
// Keep one authoritative bound instead of a smaller hidden product limit.
#define VJ_DB_DEFAULT_MAX_CONNECTIONS VJ_DB_MAX_CONNS

// Local NaN-box helpers (cannot include vj/value.hpp alongside native runtime decls).
#define VJ_DB_QNAN ((uint64_t)0x7FF8000000000000ULL)
#define VJ_DB_QNAN_TAG_MASK ((uint64_t)0xFFF8000000000000ULL)
#define VJ_DB_TAG_MASK ((uint64_t)0x0007000000000000ULL)
#define VJ_DB_TAG_SHIFT 48
#define VJ_DB_PAYLOAD_MASK ((uint64_t)0x0000FFFFFFFFFFFFULL)
#define VJ_DB_TAG_NULL 0
#define VJ_DB_TAG_BOOL 1
#define VJ_DB_TAG_INT 2
#define VJ_DB_TAG_STRING 4
#define VJ_DB_TAG_ARRAY 5

static bool vj_db_bits_is_tagged(uint64_t bits) {
    return (bits & VJ_DB_QNAN_TAG_MASK) == VJ_DB_QNAN;
}

static uint64_t vj_db_bits_tag(uint64_t bits) {
    return (bits & VJ_DB_TAG_MASK) >> VJ_DB_TAG_SHIFT;
}

static int64_t native_db_null_bits();

static bool vj_db_bits_is_null(uint64_t bits) {
    return bits == (VJ_DB_QNAN | ((uint64_t)VJ_DB_TAG_NULL << VJ_DB_TAG_SHIFT));
}

static bool vj_db_bits_is_bool(uint64_t bits) {
    return vj_db_bits_is_tagged(bits) && vj_db_bits_tag(bits) == VJ_DB_TAG_BOOL;
}

static bool vj_db_bits_is_int(uint64_t bits) {
    return vj_db_bits_is_tagged(bits) && vj_db_bits_tag(bits) == VJ_DB_TAG_INT;
}

static bool vj_db_bits_is_string(uint64_t bits) {
    return vj_db_bits_is_tagged(bits) && vj_db_bits_tag(bits) == VJ_DB_TAG_STRING;
}


static bool vj_db_bits_is_double(uint64_t bits) {
    return !vj_db_bits_is_tagged(bits);
}

#define VJ_DB_MAX_PUBLIC_POOLS 16
#define VJ_DB_MAX_STMTS 64

struct NativeDbPoolSlot {
    char* url;
    VjDbPool* pool;
};

struct NativeDbPublicPoolSlot {
    VjDbPool* pool;
    int acquired_count;
};

struct NativeDbStmtSlot {
    VjDbStatement* stmt;
    int conn_id;
    bool transferred;
};

struct NativeDbDetachedValue {
    VjDbValueType type = VJ_DB_TYPE_NULL;
    int64_t int_value = 0;
    double double_value = 0.0;
    bool bool_value = false;
    std::string string_value;
    std::vector<uint8_t> blob_value;
};

struct NativeDbDetachedResult {
    std::vector<std::string> column_names;
    std::vector<std::vector<NativeDbDetachedValue>> rows;
    size_t current_row = 0;
    bool before_first = true;
};

static constexpr size_t kNativeDbDetachedMaxRows = 100000;
static constexpr size_t kNativeDbDetachedMaxBytes = 64U * 1024U * 1024U;

static VjDbConnection* g_db_conns[VJ_DB_MAX_CONNS];
static VjDbPool* g_db_conn_pools[VJ_DB_MAX_CONNS];
static int64_t g_db_conn_tokens[VJ_DB_MAX_CONNS];
static uint64_t g_db_next_conn_token_sequence = 1;
static VjDbResult* g_db_results[VJ_DB_MAX_RESULTS];
static NativeDbDetachedResult* g_db_detached_results[VJ_DB_MAX_RESULTS];
static VjDbStatement* g_db_result_stmts[VJ_DB_MAX_RESULTS];
static VjDbPool* g_db_result_pools[VJ_DB_MAX_RESULTS];
static VjDbConnection* g_db_result_conns[VJ_DB_MAX_RESULTS];
static NativeDbPoolSlot g_db_pools[VJ_DB_MAX_POOLS];
static NativeDbPublicPoolSlot g_db_public_pools[VJ_DB_MAX_PUBLIC_POOLS];
static NativeDbStmtSlot g_db_stmts[VJ_DB_MAX_STMTS];
static int g_db_stmt_result_map[VJ_DB_MAX_RESULTS];
static bool g_db_initialized = false;
static std::mutex g_native_db_table_lock;

struct NativeDbProfileState {
    std::atomic<uint64_t> connect_ns{0};
    std::atomic<uint64_t> close_ns{0};
    std::atomic<uint64_t> exec_ns{0};
    std::atomic<uint64_t> query_ns{0};
    std::atomic<uint64_t> next_ns{0};
    std::atomic<uint64_t> get_str_ns{0};
    std::atomic<uint64_t> get_int_ns{0};
    std::atomic<uint64_t> connect_count{0};
    std::atomic<uint64_t> close_count{0};
    std::atomic<uint64_t> exec_count{0};
    std::atomic<uint64_t> query_count{0};
    std::atomic<uint64_t> query_params_string_single_count{0};
    std::atomic<uint64_t> query_params_i64_single_count{0};
    std::atomic<uint64_t> query_params_i64_pair_count{0};
    std::atomic<uint64_t> next_count{0};
    std::atomic<uint64_t> get_str_count{0};
    std::atomic<uint64_t> get_int_count{0};
};

static NativeDbProfileState g_native_db_profile;

static bool native_db_profile_enabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("VJ_DB_PROFILE");
        return value != nullptr && value[0] != '\0' && std::strcmp(value, "0") != 0;
    }();
    return enabled;
}

static bool native_db_async_trace_enabled() {
    const char* const value = std::getenv("VJ_DB_TRACE");
    return value != nullptr && value[0] != '\0' && std::strcmp(value, "0") != 0;
}

static uint64_t native_db_profile_now() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

static void native_db_profile_report() {
    if (!native_db_profile_enabled()) return;
    auto report = [](const char* name, const std::atomic<uint64_t>& count,
                     const std::atomic<uint64_t>& elapsed_ns) {
        const uint64_t calls = count.load(std::memory_order_relaxed);
        const uint64_t nanos = elapsed_ns.load(std::memory_order_relaxed);
        const double total_ms = static_cast<double>(nanos) / 1000000.0;
        const double average_ms = calls == 0 ? 0.0 : total_ms / static_cast<double>(calls);
        std::fprintf(stderr, "[VJ_DB_PROFILE] %s count=%llu total_ms=%.3f avg_ms=%.6f\n",
                     name, static_cast<unsigned long long>(calls), total_ms, average_ms);
    };
    report("connect", g_native_db_profile.connect_count, g_native_db_profile.connect_ns);
    report("close", g_native_db_profile.close_count, g_native_db_profile.close_ns);
    report("exec", g_native_db_profile.exec_count, g_native_db_profile.exec_ns);
    report("query", g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (native_db_profile_enabled()) {
        std::fprintf(stderr, "[VJ_DB_PROFILE] query_params_string_single count=%llu\n",
                     static_cast<unsigned long long>(
                         g_native_db_profile.query_params_string_single_count.load(
                             std::memory_order_relaxed)));
        std::fprintf(stderr, "[VJ_DB_PROFILE] query_params_i64_single count=%llu\n",
                     static_cast<unsigned long long>(
                         g_native_db_profile.query_params_i64_single_count.load(
                             std::memory_order_relaxed)));
        std::fprintf(stderr, "[VJ_DB_PROFILE] query_params_i64_pair count=%llu\n",
                     static_cast<unsigned long long>(
                         g_native_db_profile.query_params_i64_pair_count.load(
                             std::memory_order_relaxed)));
    }
    report("next", g_native_db_profile.next_count, g_native_db_profile.next_ns);
    report("get_str", g_native_db_profile.get_str_count, g_native_db_profile.get_str_ns);
    report("get_int", g_native_db_profile.get_int_count, g_native_db_profile.get_int_ns);
}

static void native_db_profile_record(std::atomic<uint64_t>& count,
                                     std::atomic<uint64_t>& elapsed_ns,
                                     uint64_t started_ns) {
    count.fetch_add(1, std::memory_order_relaxed);
    elapsed_ns.fetch_add(native_db_profile_now() - started_ns, std::memory_order_relaxed);
}

class NativeDbProfileScope final {
   public:
    NativeDbProfileScope(std::atomic<uint64_t>& count, std::atomic<uint64_t>& elapsed_ns)
        : count_(count), elapsed_ns_(elapsed_ns), enabled_(native_db_profile_enabled()),
          started_ns_(enabled_ ? native_db_profile_now() : 0) {}
    ~NativeDbProfileScope() {
        if (enabled_) native_db_profile_record(count_, elapsed_ns_, started_ns_);
    }

    NativeDbProfileScope(const NativeDbProfileScope&) = delete;
    NativeDbProfileScope& operator=(const NativeDbProfileScope&) = delete;

   private:
    std::atomic<uint64_t>& count_;
    std::atomic<uint64_t>& elapsed_ns_;
    bool enabled_;
    uint64_t started_ns_;
};

static void native_db_init_tables(void) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (g_db_initialized) return;
    memset(reinterpret_cast<void*>(g_db_conns), 0, sizeof(g_db_conns));
    memset(reinterpret_cast<void*>(g_db_conn_pools), 0, sizeof(g_db_conn_pools));
    memset(reinterpret_cast<void*>(g_db_conn_tokens), 0, sizeof(g_db_conn_tokens));
    memset(reinterpret_cast<void*>(g_db_results), 0, sizeof(g_db_results));
    memset(reinterpret_cast<void*>(g_db_detached_results), 0,
           sizeof(g_db_detached_results));
    memset(reinterpret_cast<void*>(g_db_result_stmts), 0, sizeof(g_db_result_stmts));
    memset(reinterpret_cast<void*>(g_db_result_pools), 0, sizeof(g_db_result_pools));
    memset(reinterpret_cast<void*>(g_db_result_conns), 0, sizeof(g_db_result_conns));
    memset(g_db_pools, 0, sizeof(g_db_pools));
    memset(g_db_public_pools, 0, sizeof(g_db_public_pools));
    memset(g_db_stmts, 0, sizeof(g_db_stmts));
    for (int i = 0; i < VJ_DB_MAX_RESULTS; ++i) g_db_stmt_result_map[i] = -1;
    vj_db_init();
    if (!g_native_db_atexit_registered) {
        std::atexit(native_db_atexit_cleanup);
        g_native_db_atexit_registered = true;
    }
    g_db_initialized = true;
}

static VjDbPool* native_db_pool_for_url(const char* url) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    for (int i = 0; i < VJ_DB_MAX_POOLS; i++) {
        if (g_db_pools[i].url && strcmp(g_db_pools[i].url, url) == 0) {
            return g_db_pools[i].pool;
        }
    }

    for (int i = 0; i < VJ_DB_MAX_POOLS; i++) {
        if (!g_db_pools[i].url) {
            VjDbPool* pool = vj_db_pool_create(url, 1, VJ_DB_DEFAULT_MAX_CONNECTIONS);
            if (!pool) {
                return nullptr;
            }
            g_db_pools[i].url = vj_heap_strdup(url);
            if (!g_db_pools[i].url) {
                vj_db_pool_destroy(pool);
                return nullptr;
            }
            g_db_pools[i].pool = pool;
            return pool;
        }
    }
    return nullptr;
}

static int native_db_alloc_conn(VjDbConnection* conn) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    for (int i = 0; i < VJ_DB_MAX_CONNS; i++) {
        if (!g_db_conns[i]) {
            g_db_conns[i] = conn;
            uint64_t sequence = g_db_next_conn_token_sequence++ &
                                VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
            if (sequence == 0) sequence = g_db_next_conn_token_sequence++ &
                                            VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
            g_db_conn_tokens[i] = vj_native_resource_make_token(
                VjNativeResourceDomain::Database, 1, sequence);
            return i;
        }
    }
    return -1;
}

static void native_db_assign_conn_token(int slot) {
    if (slot < 0 || slot >= VJ_DB_MAX_CONNS) return;
    uint64_t sequence = g_db_next_conn_token_sequence++ &
                        VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
    if (sequence == 0) sequence = g_db_next_conn_token_sequence++ &
                                    VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
    g_db_conn_tokens[slot] = vj_native_resource_make_token(
        VjNativeResourceDomain::Database, 1, sequence);
}

static int native_db_conn_slot(int64_t token) {
    if (!vj_native_resource_token_matches(token, VjNativeResourceDomain::Database, 1)) {
        return -1;
    }
    for (int i = 0; i < VJ_DB_MAX_CONNS; ++i) {
        if (g_db_conn_tokens[i] == token && g_db_conns[i]) return i;
    }
    return -1;
}

static int64_t native_db_conn_token(int slot) {
    return slot >= 0 && slot < VJ_DB_MAX_CONNS ? g_db_conn_tokens[slot] : 0;
}

static int native_db_alloc_result(VjDbResult* result, VjDbStatement* stmt) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    for (int i = 0; i < VJ_DB_MAX_RESULTS; i++) {
        if (!g_db_results[i] && !g_db_detached_results[i]) {
            g_db_results[i] = result;
            g_db_result_stmts[i] = stmt;
            return i;
        }
    }
    return -1;
}

static int native_db_alloc_detached_result(NativeDbDetachedResult* result) {
    if (!result) return -1;
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    for (int i = 0; i < VJ_DB_MAX_RESULTS; i++) {
        if (!g_db_results[i] && !g_db_detached_results[i]) {
            g_db_detached_results[i] = result;
            if (native_db_async_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_NATIVE_ASYNC] db.result.publish id=%d detached=%p\n",
                             i, static_cast<void*>(result));
            }
            return i;
        }
    }
    return -1;
}

static void native_db_release_statement(VjDbPool* pool, VjDbStatement* stmt);

static bool native_db_materialize_result(
    VjDbPool* pool, VjDbConnection*& connection, VjDbStatement*& statement,
    VjDbResult*& result, NativeDbDetachedResult*& output) {
    if (!result || !statement || !connection) return false;
    auto* detached = new (std::nothrow) NativeDbDetachedResult();
    if (!detached) return false;
    auto fail = [&]() {
        delete detached;
        vj_db_result_free(result);
        result = nullptr;
        native_db_release_statement(pool, statement);
        statement = nullptr;
        vj_db_pool_release(pool, connection);
        connection = nullptr;
        return false;
    };
    int const column_count = vj_db_column_count(result);
    if (column_count < 0) {
        return fail();
    }
    detached->column_names.reserve(static_cast<size_t>(column_count));
    for (int col = 0; col < column_count; ++col) {
        const char* const name = vj_db_column_name(result, col);
        detached->column_names.emplace_back(name ? name : "");
    }
    size_t materialized_bytes = 0;
    while (vj_db_next(result)) {
        if (detached->rows.size() >= kNativeDbDetachedMaxRows) {
            return fail();
        }
        std::vector<NativeDbDetachedValue> row;
        row.reserve(static_cast<size_t>(column_count));
        for (int col = 0; col < column_count; ++col) {
            NativeDbDetachedValue value;
            if (vj_db_is_null(result, col)) {
                row.push_back(std::move(value));
                continue;
            }
            value.type = vj_db_column_type(result, col);
            switch (value.type) {
                case VJ_DB_TYPE_INT:
                    value.int_value = vj_db_get_int(result, col);
                    break;
                case VJ_DB_TYPE_FLOAT:
                    value.double_value = vj_db_get_double(result, col);
                    break;
                case VJ_DB_TYPE_BOOL:
                    value.bool_value = vj_db_get_bool(result, col);
                    break;
                case VJ_DB_TYPE_BLOB: {
                    size_t length = 0;
                    void* const blob = vj_db_get_blob(result, col, &length);
                    if (!blob && length != 0) {
                        return fail();
                    }
                    if (length > 0) {
                        value.blob_value.assign(static_cast<uint8_t*>(blob),
                                                static_cast<uint8_t*>(blob) + length);
                    }
                    materialized_bytes += length;
                    vj_heap_free(blob);
                    break;
                }
                case VJ_DB_TYPE_STRING:
                default: {
                    size_t length = 0;
                    char* const text = vj_db_get_string_n(result, col, &length);
                    if (!text && length != 0) {
                        return fail();
                    }
                    value.type = VJ_DB_TYPE_STRING;
                    value.string_value.assign(text ? text : "", length);
                    materialized_bytes += length;
                    vj_heap_free(text);
                    break;
                }
            }
            row.push_back(std::move(value));
        }
        materialized_bytes += row.size() * sizeof(NativeDbDetachedValue);
        if (materialized_bytes > kNativeDbDetachedMaxBytes) {
            return fail();
        }
        detached->rows.push_back(std::move(row));
    }
    if (vj_db_error_code(connection) != 0) {
        return fail();
    }
    vj_db_result_free(result);
    result = nullptr;
    native_db_release_statement(pool, statement);
    statement = nullptr;
    vj_db_pool_release(pool, connection);
    connection = nullptr;
    output = detached;
    return true;
}

static const char* native_db_cstr(const VjNativeString* s) {
    return s ? vj_native_string_data(s) : "";
}

static void native_db_release_statement(VjDbPool* pool, VjDbStatement* stmt) {
    if (pool) {
        vj_db_pool_release_cached_statement(pool, stmt);
    } else {
        vj_db_statement_free(stmt);
    }
}

static void native_db_bind_value_param(VjDbStatement* stmt, int idx, int64_t value_bits) {
    uint64_t const bits = (uint64_t)value_bits;
    if (vj_db_bits_is_null(bits)) {
        vj_db_bind_null(stmt, idx);
        return;
    }
    if (vj_db_bits_is_string(bits)) {
        VjNativeString const* s = vj_unbox_string_value(value_bits);
        vj_db_bind_string(stmt, idx, vj_native_string_data(s));
        return;
    }
    if (vj_db_bits_is_int(bits)) {
        vj_db_bind_int(stmt, idx, vj_unbox_int_value(value_bits));
        return;
    }
    if (vj_db_bits_is_double(bits)) {
        vj_db_bind_double(stmt, idx, vj_unbox_float_value(value_bits));
        return;
    }
    if (vj_db_bits_is_bool(bits)) {
        vj_db_bind_bool(stmt, idx, vj_unbox_bool_value(value_bits));
        return;
    }
    // Legacy DynArray may store a bare VjNativeString* pointer.
    if (value_bits != 0) {
        const VjNativeString* native_str = std::bit_cast<const VjNativeString*>(
            static_cast<uintptr_t>(value_bits));
        const char* data = vj_native_string_data(native_str);
        if (data) {
            vj_db_bind_string(stmt, idx, data);
            return;
        }
    }
    vj_db_bind_null(stmt, idx);
}

static bool native_db_bind_array_params(VjDbStatement* stmt, int64_t params_bits) {
    if (!params_bits) {
        return false;
    }
    // Accept ARRAY-tagged VjArray and INT-tagged legacy DynArray handles.
    // Rejecting "tagged && !ARRAY" was wrong: DynArrays cross `any` as
    // INT-tagged (same contract as vj_rt_value_is_type / IR_TYPE_IS).
    if (!vj_rt_value_is_type(params_bits, (int64_t)VJ_THROWN_VALUE_ARRAY)) {
        return false;
    }
    int64_t const len = vj_array_len(params_bits);
    if (len < 0) {
        return false;
    }
    for (int64_t i = 0; i < len; i++) {
        native_db_bind_value_param(stmt, (int)(i + 1), vj_array_get_at(params_bits, i));
    }
    return true;
}

static int64_t native_db_error_object(const char* code, const char* url,
                                      const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "url", "message", "nativeCode"};
    const char* const values[] = {"db", code, "connect", url, message};
    for (size_t i = 0; i < 5; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = vj_string_from_bytes(values[i], static_cast<int64_t>(strlen(values[i])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_INT << VJ_DB_TAG_SHIFT));
    return object;
}

static int64_t native_db_raise_connect_error(const char* code, const char* url,
                                             const char* message) {
    int64_t const object = native_db_error_object(code, url, message);
    VjNativeString* error_message =
        vj_string_from_bytes(message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return -1;
    }
    vj_native_throw_db_error(object, error_message);
    return -1;
}

static int64_t native_db_exec_error_object(const char* code, const char* sql,
                                           int native_code, const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "sql", "message", "nativeCode"};
    const char* const values[] = {"db", code, "exec", sql, message};
    for (size_t i = 0; i < 5; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = vj_string_from_bytes(values[i], static_cast<int64_t>(strlen(values[i])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, static_cast<int64_t>(VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_INT << VJ_DB_TAG_SHIFT) |
        ((uint64_t)native_code & VJ_DB_PAYLOAD_MASK)));
    return object;
}

static int64_t native_db_raise_exec_error(const char* code, const char* sql,
                                          int native_code, const char* message) {
    int64_t const object = native_db_exec_error_object(code, sql, native_code, message);
    VjNativeString* error_message =
        vj_string_from_bytes(message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return -1;
    }
    vj_native_throw_db_error(object, error_message);
    return -1;
}

static int64_t native_db_query_error_object(const char* code, const char* sql,
                                            int native_code, const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "sql", "message", "nativeCode"};
    const char* const values[] = {"db", code, "query", sql, message};
    for (size_t i = 0; i < 5; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = vj_string_from_bytes(values[i], static_cast<int64_t>(strlen(values[i])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, static_cast<int64_t>(VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_INT << VJ_DB_TAG_SHIFT) |
        ((uint64_t)native_code & VJ_DB_PAYLOAD_MASK)));
    return object;
}

static int64_t native_db_raise_query_error(const char* code, const char* sql,
                                           int native_code, const char* message) {
    int64_t const object = native_db_query_error_object(code, sql, native_code, message);
    VjNativeString* error_message =
        vj_string_from_bytes(message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return -1;
    }
    vj_native_throw_db_error(object, error_message);
    return -1;
}

static int64_t native_db_query_params_error_object(const char* code, const char* sql,
                                                   int native_code, const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "sql", "message", "nativeCode"};
    const char* const values[] = {"db", code, "queryParams", sql, message};
    for (size_t i = 0; i < 5; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = vj_string_from_bytes(values[i], static_cast<int64_t>(strlen(values[i])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, static_cast<int64_t>(VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_INT << VJ_DB_TAG_SHIFT) |
        ((uint64_t)native_code & VJ_DB_PAYLOAD_MASK)));
    return object;
}

static int64_t native_db_raise_query_params_error(const char* code, const char* sql,
                                                  int native_code, const char* message) {
    int64_t const object = native_db_query_params_error_object(code, sql, native_code, message);
    VjNativeString* error_message =
        vj_string_from_bytes(message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return -1;
    }
    vj_native_throw_db_error(object, error_message);
    return -1;
}

static int64_t native_db_exec_params_error_object(const char* code, const char* sql,
                                                  int native_code, const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "sql", "message", "nativeCode"};
    const char* const values[] = {"db", code, "execParams", sql, message};
    for (size_t i = 0; i < 5; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = vj_string_from_bytes(values[i], static_cast<int64_t>(strlen(values[i])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, static_cast<int64_t>(VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_INT << VJ_DB_TAG_SHIFT) |
        ((uint64_t)native_code & VJ_DB_PAYLOAD_MASK)));
    return object;
}

static int64_t native_db_raise_exec_params_error(const char* code, const char* sql,
                                                 int native_code, const char* message) {
    int64_t const object = native_db_exec_params_error_object(code, sql, native_code, message);
    VjNativeString* error_message =
        vj_string_from_bytes(message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return -1;
    }
    vj_native_throw_db_error(object, error_message);
    return -1;
}

static int64_t native_db_connect_handle(const char* url_chars) {
    if (!url_chars || !url_chars[0]) return -1;

    // Private in-memory DBs must not enter the URL pool: reuse would leak
    // schema/state across logical connect/close cycles.
    if (vj_db_connection_string_is_private_memory(url_chars)) {
        VjDbConnection* conn = vj_db_connect(url_chars);
        if (!conn) {
            return -1;
        }
        int const id = native_db_alloc_conn(conn);
        if (id < 0) {
            vj_db_close(conn);
            return -1;
        }
        g_db_conn_pools[id] = nullptr;
        return native_db_conn_token(id);
    }

    VjDbPool* pool = native_db_pool_for_url(url_chars);
    if (!pool) {
        return -1;
    }

    VjDbConnection* conn = vj_db_pool_acquire(pool);
    if (!conn) {
        return -1;
    }

    int const id = native_db_alloc_conn(conn);
    if (id < 0) {
        vj_db_pool_release(pool, conn);
        return -1;
    }
    g_db_conn_pools[id] = pool;
    return native_db_conn_token(id);
}

// Async database work transfers the logical connection lease to the worker
// operation. Keeping the lease in the request fiber while the worker acquires
// another connection can exhaust the shared pool: every worker waits for a
// lease that its suspended owner cannot release until the worker completes.
// The VJ connection handle is therefore swapped to a fresh logical lease
// before submission; the worker owns the transferred lease while the caller
// keeps a valid handle for cancellation, subsequent operations, and close.
static VjDbPool* native_db_transfer_async_pool_lease(int64_t conn_id) {
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id]) {
        return nullptr;
    }
    VjDbPool* const pool = g_db_conn_pools[conn_id];
    VjDbConnection* const connection = g_db_conns[conn_id];
    g_db_conns[conn_id] = nullptr;
    g_db_conn_tokens[conn_id] = 0;
    g_db_conn_pools[conn_id] = nullptr;
    vj_db_pool_release(pool, connection);
    VjDbConnection* const replacement = vj_db_pool_acquire(pool);
    if (!replacement) return nullptr;
    g_db_conns[conn_id] = replacement;
    g_db_conn_pools[conn_id] = pool;
    return pool;
}

int64_t native_db_connect_impl(const VjNativeString* url) {
    NativeDbProfileScope profile(g_native_db_profile.connect_count, g_native_db_profile.connect_ns);
    native_db_init_tables();
    if (!url) return -1;
    return native_db_connect_handle(native_db_cstr(url));
}

int64_t native_db_connect_checked_impl(const VjNativeString* url) {
    native_db_init_tables();
    if (!url) {
        return native_db_raise_connect_error(
            "invalidConnectionString", "", "database connection URL must be a non-empty string");
    }
    const char* const url_chars = native_db_cstr(url);
    if (!url_chars[0] || strlen(url_chars) != static_cast<size_t>(url->length)) {
        return native_db_raise_connect_error(
            "invalidConnectionString", url_chars, "database connection URL is invalid");
    }
    int64_t const id = native_db_connect_handle(url_chars);
    if (id >= 0) return id;
    const char* const code = strncmp(url_chars, "sqlite:", 7) == 0
        ? "connectFailed" : "unsupportedDriver";
    const char* const message = strncmp(url_chars, "sqlite:", 7) == 0
        ? "database connection failed" : "database driver is not available";
    return native_db_raise_connect_error(code, url_chars, message);
}

int64_t native_db_close_impl(int64_t conn_id) {
    NativeDbProfileScope profile(g_native_db_profile.close_count, g_native_db_profile.close_ns);
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return 0;
    }
    if (g_db_conn_pools[conn_id]) {
        vj_db_pool_release(g_db_conn_pools[conn_id], g_db_conns[conn_id]);
        g_db_conn_pools[conn_id] = nullptr;
    } else {
        vj_db_close(g_db_conns[conn_id]);
    }
    g_db_conns[conn_id] = nullptr;
    g_db_conn_tokens[conn_id] = 0;
    return 1;
}

VjNativeString* native_db_error_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return vj_string_from_bytes("invalid connection", 18);
    }
    const char* msg = vj_db_error(g_db_conns[conn_id]);
    if (!msg) {
        msg = "";
    }
    return vj_string_from_bytes(msg, (int64_t)strlen(msg));
}

VjNativeString* native_db_version_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return vj_string_from_bytes("", 0);
    }
    const char* ver = vj_db_version(g_db_conns[conn_id]);
    if (!ver) {
        ver = "";
    }
    return vj_string_from_bytes(ver, (int64_t)strlen(ver));
}

int64_t native_db_exec_impl(int64_t conn_id, const VjNativeString* sql) {
    NativeDbProfileScope profile(g_native_db_profile.exec_count, g_native_db_profile.exec_ns);
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }
    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) return -1;
    int64_t const rows = vj_db_execute_stmt(stmt);
    native_db_release_statement(g_db_conn_pools[conn_id], stmt);
    return rows;
}

int64_t native_db_exec_checked_impl(int64_t conn_id, const VjNativeString* sql) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return native_db_raise_exec_error("invalidConnection", sql ? native_db_cstr(sql) : "", 0,
                                          "database connection handle is invalid");
    }
    if (!sql || strlen(native_db_cstr(sql)) != static_cast<size_t>(sql->length)) {
        return native_db_raise_exec_error("invalidArgument", sql ? native_db_cstr(sql) : "", 0,
                                          "database SQL string is invalid");
    }
    const char* const sql_chars = native_db_cstr(sql);
    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], sql_chars);
    if (!stmt) {
        return native_db_raise_exec_error("executionFailed", sql_chars,
                                          vj_db_error_code(g_db_conns[conn_id]),
                                          "database statement preparation failed");
    }
    int64_t const rows = vj_db_execute_stmt(stmt);
    int const error_code = rows < 0 ? vj_db_error_code(g_db_conns[conn_id]) : 0;
    native_db_release_statement(g_db_conn_pools[conn_id], stmt);
    if (rows < 0) {
        return native_db_raise_exec_error("executionFailed", sql_chars, error_code,
                                          "database statement execution failed");
    }
    return rows;
}

int64_t native_db_exec_params_checked_impl(int64_t conn_id, const VjNativeString* sql,
                                           int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return native_db_raise_exec_params_error("invalidConnection", sql ? native_db_cstr(sql) : "", 0,
                                                 "database connection handle is invalid");
    }
    if (!sql || strlen(native_db_cstr(sql)) != static_cast<size_t>(sql->length)) {
        return native_db_raise_exec_params_error("invalidArgument", sql ? native_db_cstr(sql) : "", 0,
                                                 "database SQL string is invalid");
    }
    if (!params_bits || !vj_rt_value_is_type(params_bits, (int64_t)VJ_THROWN_VALUE_ARRAY) ||
        vj_array_len(params_bits) < 0) {
        return native_db_raise_exec_params_error("invalidArgument", native_db_cstr(sql), 0,
                                                 "database parameter array is invalid");
    }
    const char* const sql_chars = native_db_cstr(sql);
    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], sql_chars);
    if (!stmt) {
        return native_db_raise_exec_params_error("executionFailed", sql_chars,
                                                 vj_db_error_code(g_db_conns[conn_id]),
                                                 "database parameterized statement preparation failed");
    }
    if (!native_db_bind_array_params(stmt, params_bits)) {
        const int error_code = vj_db_error_code(g_db_conns[conn_id]);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_exec_params_error("parameterBindingFailed", sql_chars, error_code,
                                                 "database parameter binding failed");
    }
    int64_t const rows = vj_db_execute_stmt(stmt);
    int const error_code = rows < 0 ? vj_db_error_code(g_db_conns[conn_id]) : 0;
    native_db_release_statement(g_db_conn_pools[conn_id], stmt);
    if (rows < 0) {
        return native_db_raise_exec_params_error("executionFailed", sql_chars, error_code,
                                                 "database parameterized statement execution failed");
    }
    return rows;
}

int64_t native_db_query_checked_impl(int64_t conn_id, const VjNativeString* sql) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return native_db_raise_query_error("invalidConnection", sql ? native_db_cstr(sql) : "", 0,
                                           "database connection handle is invalid");
    }
    if (!sql || strlen(native_db_cstr(sql)) != static_cast<size_t>(sql->length)) {
        return native_db_raise_query_error("invalidArgument", sql ? native_db_cstr(sql) : "", 0,
                                           "database SQL string is invalid");
    }
    const char* const sql_chars = native_db_cstr(sql);
    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], sql_chars);
    if (!stmt) {
        return native_db_raise_query_error("queryFailed", sql_chars,
                                           vj_db_error_code(g_db_conns[conn_id]),
                                           "database query preparation failed");
    }
    VjDbResult* result = vj_db_query_stmt(stmt);
    int const error_code = result ? 0 : vj_db_error_code(g_db_conns[conn_id]);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_query_error("queryFailed", sql_chars, error_code,
                                           "database query execution failed");
    }
    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_query_error("resultAllocationFailed", sql_chars, 0,
                                           "database result allocation failed");
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

int64_t native_db_query_params_checked_impl(int64_t conn_id, const VjNativeString* sql,
                                            int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return native_db_raise_query_params_error("invalidConnection", sql ? native_db_cstr(sql) : "", 0,
                                                  "database connection handle is invalid");
    }
    if (!sql || strlen(native_db_cstr(sql)) != static_cast<size_t>(sql->length)) {
        return native_db_raise_query_params_error("invalidArgument", sql ? native_db_cstr(sql) : "", 0,
                                                  "database SQL string is invalid");
    }
    if (!params_bits || !vj_rt_value_is_type(params_bits, (int64_t)VJ_THROWN_VALUE_ARRAY) ||
        vj_array_len(params_bits) < 0) {
        return native_db_raise_query_params_error("invalidArgument", native_db_cstr(sql), 0,
                                                  "database parameter array is invalid");
    }
    const char* const sql_chars = native_db_cstr(sql);
    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], sql_chars);
    if (!stmt) {
        return native_db_raise_query_params_error("queryFailed", sql_chars,
                                                  vj_db_error_code(g_db_conns[conn_id]),
                                                  "database parameterized query preparation failed");
    }
    if (!native_db_bind_array_params(stmt, params_bits)) {
        const int error_code = vj_db_error_code(g_db_conns[conn_id]);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_query_params_error("parameterBindingFailed", sql_chars, error_code,
                                                  "database parameter binding failed");
    }
    VjDbResult* result = vj_db_query_stmt(stmt);
    const int error_code = result ? 0 : vj_db_error_code(g_db_conns[conn_id]);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_query_params_error("queryFailed", sql_chars, error_code,
                                                  "database parameterized query execution failed");
    }
    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return native_db_raise_query_params_error("resultAllocationFailed", sql_chars, 0,
                                                  "database result allocation failed");
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

int64_t native_db_query_impl(int64_t conn_id, const VjNativeString* sql) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(stmt);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

struct NativeDbAsyncQueryContext {
    int64_t conn_id = -1;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* statement = nullptr;
    VjDbResult* result = nullptr;
    NativeDbDetachedResult* detached = nullptr;
    std::string sql;
    bool published = false;
};


struct NativeDbAsyncI64PairQueryContext {
    int64_t conn_id = -1;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* statement = nullptr;
    VjDbResult* result = nullptr;
    NativeDbDetachedResult* detached = nullptr;
    int64_t first = 0;
    int64_t second = 0;
    std::string sql;
    bool published = false;
    std::chrono::steady_clock::time_point submitted_at{};
    std::chrono::steady_clock::time_point worker_started_at{};
    std::chrono::steady_clock::time_point acquired_at{};
    std::chrono::steady_clock::time_point worker_finished_at{};
};

struct NativeDbAsyncExecContext {
    int64_t conn_id = -1;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* statement = nullptr;
    int64_t rows = -1;
    std::string sql;
    bool published = false;
};

struct NativeDbOwnedParam {
    enum Kind { Null, Int, Double, Bool, String } kind = Null;
    int64_t int_value = 0;
    double double_value = 0.0;
    bool bool_value = false;
    std::string string_value;
};

struct NativeDbAsyncParamsQueryContext {
    int64_t conn_id = -1;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* statement = nullptr;
    VjDbResult* result = nullptr;
    NativeDbDetachedResult* detached = nullptr;
    std::vector<NativeDbOwnedParam> params;
    std::string sql;
    bool published = false;
};

struct NativeDbAsyncParamsExecContext {
    int64_t conn_id = -1;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* statement = nullptr;
    int64_t rows = -1;
    std::vector<NativeDbOwnedParam> params;
    std::string sql;
    bool published = false;
};

static void native_db_restore_async_connection(VjDbPool* pool, int64_t conn_id,
                                                bool published) {
    if (!pool || published || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        g_db_conns[conn_id] || g_db_conn_pools[conn_id]) {
        return;
    }
    VjDbConnection* const connection = vj_db_pool_acquire(pool);
    if (!connection) return;
    g_db_conns[conn_id] = connection;
    native_db_assign_conn_token(static_cast<int>(conn_id));
    g_db_conn_pools[conn_id] = pool;
}

static void native_db_async_query_work(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncQueryContext*>(user_data);
    if (!context || !context->pool) return;
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.query.work.begin ctx=%p pool=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->pool),
                     stats.active_connections, stats.idle_connections,
                     static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }

    context->connection = vj_db_pool_acquire(context->pool);
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.query.work.acquired ctx=%p conn=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->connection),
                     stats.active_connections, stats.idle_connections,
                     static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }
    if (!context->connection) return;

    context->statement = vj_db_pool_prepare_cached(
        context->pool, context->connection, context->sql.c_str());
    if (!context->statement) {
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }

    context->result = vj_db_query_stmt(context->statement);
    if (!context->result) {
        native_db_release_statement(context->pool, context->statement);
        context->statement = nullptr;
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
    } else if (!native_db_materialize_result(
                   context->pool, context->connection, context->statement,
                   context->result, context->detached)) {
        context->result = nullptr;
        context->statement = nullptr;
        context->connection = nullptr;
    }
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.query.work.end ctx=%p result=%p detached=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->result),
                     static_cast<void*>(context->detached), stats.active_connections,
                     stats.idle_connections, static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }
}

static bool native_db_async_query_after(void* user_data, int status,
                                        uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeDbAsyncQueryContext*>(user_data);
    if (native_db_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.query.after ctx=%p status=%d result=%p detached=%p conn=%p\n",
                     static_cast<void*>(context), status,
                     context ? static_cast<void*>(context->result) : nullptr,
                     context ? static_cast<void*>(context->detached) : nullptr,
                     context ? static_cast<void*>(context->connection) : nullptr);
    }
    if (status == 0 && context && context->detached && out_value_bits) {
        int const result_id = native_db_alloc_detached_result(context->detached);
        if (result_id < 0) return false;
        context->detached = nullptr;
        context->published = true;
        *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
        if (native_db_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] db.query.after.publish id=%d bits=0x%016llx\n",
                         result_id, static_cast<unsigned long long>(*out_value_bits));
        }
        return true;
    }
    if (status != 0 || !context || !context->result || !context->statement ||
        !context->connection || !out_value_bits) {
        return false;
    }

    int const result_id = native_db_alloc_result(context->result, context->statement);
    if (result_id < 0) return false;

    // The result owns both the prepared statement and the physical pool
    // connection until resultFree. Publication happens only on the owner
    // loop, so the handle table never becomes visible half-initialized.
    g_db_result_pools[result_id] = context->pool;
    g_db_result_conns[result_id] = context->connection;
    context->published = true;
    context->result = nullptr;
    context->statement = nullptr;
    context->connection = nullptr;
    *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
    return true;
}

static void native_db_async_query_destroy(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncQueryContext*>(user_data);
    if (!context) return;
    delete context->detached;
    if (context->result) vj_db_result_free(context->result);
    if (context->statement) {
        native_db_release_statement(context->pool, context->statement);
    }
    if (context->connection) {
        vj_db_pool_release(context->pool, context->connection);
    }
    native_db_restore_async_connection(context->pool, context->conn_id, context->published);
    delete context;
}

static void native_db_async_i64_pair_query_work(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncI64PairQueryContext*>(user_data);
    if (!context || !context->pool) return;
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.work.begin ctx=%p pool=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->pool),
                     stats.active_connections, stats.idle_connections,
                     static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }
    if (::vj::runtime::runtime_diagnostic_config().http_profile_set) {
        context->worker_started_at = std::chrono::steady_clock::now();
    }
    context->connection = vj_db_pool_acquire(context->pool);
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.work.acquired ctx=%p conn=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->connection),
                     stats.active_connections, stats.idle_connections,
                     static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }
    if (::vj::runtime::runtime_diagnostic_config().http_profile_set) {
        context->acquired_at = std::chrono::steady_clock::now();
    }
    if (!context->connection) return;
    context->statement = vj_db_pool_prepare_cached(
        context->pool, context->connection, context->sql.c_str());
    if (!context->statement) {
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }
    bool const first_bound = vj_db_bind_int(context->statement, 1, context->first);
    bool const second_bound = first_bound &&
        vj_db_bind_int(context->statement, 2, context->second);
    if (!second_bound) {
        native_db_release_statement(context->pool, context->statement);
        context->statement = nullptr;
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }
    context->result = vj_db_query_stmt(context->statement);
    if (::vj::runtime::runtime_diagnostic_config().http_profile_set) {
        context->worker_finished_at = std::chrono::steady_clock::now();
        double const queue_ms = context->submitted_at != std::chrono::steady_clock::time_point{} &&
            context->worker_started_at != std::chrono::steady_clock::time_point{}
            ? std::chrono::duration<double, std::milli>(
                  context->worker_started_at - context->submitted_at).count() : 0.0;
        double const acquire_ms = context->worker_started_at != std::chrono::steady_clock::time_point{} &&
            context->acquired_at != std::chrono::steady_clock::time_point{}
            ? std::chrono::duration<double, std::milli>(
                  context->acquired_at - context->worker_started_at).count() : 0.0;
        double const worker_ms = context->acquired_at != std::chrono::steady_clock::time_point{}
            ? std::chrono::duration<double, std::milli>(
                  context->worker_finished_at - context->acquired_at).count() : 0.0;
        std::fprintf(stderr,
                     "[VJ_HTTP_PROFILE] native_db_i64_pair queue_ms=%.3f acquire_ms=%.3f worker_ms=%.3f\n",
                     queue_ms, acquire_ms, worker_ms);
    }
    if (!context->result) {
        native_db_release_statement(context->pool, context->statement);
        context->statement = nullptr;
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
    } else if (!native_db_materialize_result(
                   context->pool, context->connection, context->statement,
                   context->result, context->detached)) {
        context->result = nullptr;
        context->statement = nullptr;
        context->connection = nullptr;
    }
    if (native_db_async_trace_enabled()) {
        VjDbPoolStats const stats = vj_db_pool_stats(context->pool);
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.work.end ctx=%p result=%p detached=%p active=%d idle=%d acquired=%lld released=%lld\n",
                     static_cast<void*>(context), static_cast<void*>(context->result),
                     static_cast<void*>(context->detached), stats.active_connections,
                     stats.idle_connections, static_cast<long long>(stats.total_acquired),
                     static_cast<long long>(stats.total_released));
    }
}

static bool native_db_async_i64_pair_query_after(void* user_data, int status,
                                                 uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeDbAsyncI64PairQueryContext*>(user_data);
    if (native_db_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.after ctx=%p status=%d result=%p detached=%p\n",
                     static_cast<void*>(context), status,
                     context ? static_cast<void*>(context->result) : nullptr,
                     context ? static_cast<void*>(context->detached) : nullptr);
    }
    if (::vj::runtime::runtime_diagnostic_config().http_profile_set && context &&
        context->worker_finished_at != std::chrono::steady_clock::time_point{}) {
        double const owner_after_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - context->worker_finished_at).count();
        std::fprintf(stderr,
                     "[VJ_HTTP_PROFILE] native_db_i64_pair owner_after_ms=%.3f\n",
                     owner_after_ms);
    }
    if (status == 0 && context && context->detached && out_value_bits) {
        int const result_id = native_db_alloc_detached_result(context->detached);
        if (result_id < 0) return false;
        context->detached = nullptr;
        context->published = true;
        *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
        return true;
    }
    if (status != 0 || !context || !context->result || !context->statement ||
        !context->connection || !out_value_bits) return false;
    int const result_id = native_db_alloc_result(context->result, context->statement);
    if (result_id < 0) return false;
    g_db_result_pools[result_id] = context->pool;
    g_db_result_conns[result_id] = context->connection;
    context->published = true;
    context->result = nullptr;
    context->statement = nullptr;
    context->connection = nullptr;
    *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
    return true;
}

static void native_db_async_i64_pair_query_destroy(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncI64PairQueryContext*>(user_data);
    if (!context) return;
    delete context->detached;
    if (context->result) vj_db_result_free(context->result);
    if (context->statement) native_db_release_statement(context->pool, context->statement);
    if (context->connection) vj_db_pool_release(context->pool, context->connection);
    native_db_restore_async_connection(context->pool, context->conn_id, context->published);
    delete context;
}

static bool native_snapshot_db_params(int64_t params_bits,
                                      std::vector<NativeDbOwnedParam>& out) {
    if (!params_bits || !vj_rt_value_is_type(params_bits, (int64_t)VJ_THROWN_VALUE_ARRAY)) {
        return false;
    }
    int64_t const length = vj_array_len(params_bits);
    if (length < 0) return false;
    out.reserve(static_cast<size_t>(length));
    for (int64_t i = 0; i < length; ++i) {
        uint64_t const bits = static_cast<uint64_t>(vj_array_get_at(params_bits, i));
        NativeDbOwnedParam param;
        if (vj_db_bits_is_null(bits)) {
            param.kind = NativeDbOwnedParam::Null;
        } else if (vj_db_bits_is_string(bits)) {
            param.kind = NativeDbOwnedParam::String;
            VjNativeString const* const value = vj_unbox_string_value(static_cast<int64_t>(bits));
            const char* const data = vj_native_string_data(value);
            if (!value || !data || value->length < 0) return false;
            param.string_value.assign(data, static_cast<size_t>(value->length));
        } else if (vj_db_bits_is_int(bits)) {
            param.kind = NativeDbOwnedParam::Int;
            param.int_value = vj_unbox_int_value(static_cast<int64_t>(bits));
        } else if (vj_db_bits_is_double(bits)) {
            param.kind = NativeDbOwnedParam::Double;
            param.double_value = vj_unbox_float_value(static_cast<int64_t>(bits));
        } else if (vj_db_bits_is_bool(bits)) {
            param.kind = NativeDbOwnedParam::Bool;
            param.bool_value = vj_unbox_bool_value(static_cast<int64_t>(bits));
        } else {
            return false;
        }
        out.push_back(std::move(param));
    }
    return true;
}

static bool native_bind_owned_db_param(VjDbStatement* statement, int index,
                                       NativeDbOwnedParam const& param) {
    switch (param.kind) {
        case NativeDbOwnedParam::Null: return vj_db_bind_null(statement, index);
        case NativeDbOwnedParam::Int: return vj_db_bind_int(statement, index, param.int_value);
        case NativeDbOwnedParam::Double: return vj_db_bind_double(statement, index, param.double_value);
        case NativeDbOwnedParam::Bool: return vj_db_bind_bool(statement, index, param.bool_value);
        case NativeDbOwnedParam::String:
            return vj_db_bind_string_n(statement, index, param.string_value.data(),
                                       param.string_value.size());
    }
    return false;
}

static void native_db_async_params_query_work(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncParamsQueryContext*>(user_data);
    if (!context || !context->pool) return;
    context->connection = vj_db_pool_acquire(context->pool);
    if (!context->connection) return;
    context->statement = vj_db_pool_prepare_cached(
        context->pool, context->connection, context->sql.c_str());
    if (!context->statement) {
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }
    for (size_t i = 0; i < context->params.size(); ++i) {
        if (!native_bind_owned_db_param(context->statement, static_cast<int>(i + 1), context->params[i])) {
            native_db_release_statement(context->pool, context->statement);
            context->statement = nullptr;
            vj_db_pool_release(context->pool, context->connection);
            context->connection = nullptr;
            return;
        }
    }
    context->result = vj_db_query_stmt(context->statement);
    if (!context->result) {
        native_db_release_statement(context->pool, context->statement);
        context->statement = nullptr;
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
    } else if (!native_db_materialize_result(
                   context->pool, context->connection, context->statement,
                   context->result, context->detached)) {
        context->result = nullptr;
        context->statement = nullptr;
        context->connection = nullptr;
    }
}

static bool native_db_async_params_query_after(void* user_data, int status,
                                               uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeDbAsyncParamsQueryContext*>(user_data);
    if (status == 0 && context && context->detached && out_value_bits) {
        int const result_id = native_db_alloc_detached_result(context->detached);
        if (result_id < 0) return false;
        context->detached = nullptr;
        context->published = true;
        *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
        return true;
    }
    if (status != 0 || !context || !context->result || !context->statement ||
        !context->connection || !out_value_bits) return false;
    int const result_id = native_db_alloc_result(context->result, context->statement);
    if (result_id < 0) return false;
    g_db_result_pools[result_id] = context->pool;
    g_db_result_conns[result_id] = context->connection;
    context->published = true;
    context->result = nullptr;
    context->statement = nullptr;
    context->connection = nullptr;
    *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(result_id));
    return true;
}

static void native_db_async_params_query_destroy(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncParamsQueryContext*>(user_data);
    if (!context) return;
    delete context->detached;
    if (context->result) vj_db_result_free(context->result);
    if (context->statement) native_db_release_statement(context->pool, context->statement);
    if (context->connection) vj_db_pool_release(context->pool, context->connection);
    native_db_restore_async_connection(context->pool, context->conn_id, context->published);
    delete context;
}

static void native_db_async_exec_work(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncExecContext*>(user_data);
    if (!context || !context->pool) return;
    context->connection = vj_db_pool_acquire(context->pool);
    if (!context->connection) return;
    context->statement = vj_db_pool_prepare_cached(
        context->pool, context->connection, context->sql.c_str());
    if (!context->statement) {
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }
    context->rows = vj_db_execute_stmt(context->statement);
}

static bool native_db_async_exec_after(void* user_data, int status,
                                       uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeDbAsyncExecContext*>(user_data);
    if (status != 0 || !context || !context->statement ||
        !context->connection || context->rows < 0 || !out_value_bits) return false;
    native_db_release_statement(context->pool, context->statement);
    vj_db_pool_release(context->pool, context->connection);
    context->statement = nullptr;
    context->connection = nullptr;
    context->published = true;
    *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(context->rows));
    return true;
}

static void native_db_async_exec_destroy(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncExecContext*>(user_data);
    if (!context) return;
    if (context->statement) native_db_release_statement(context->pool, context->statement);
    if (context->connection) vj_db_pool_release(context->pool, context->connection);
    native_db_restore_async_connection(context->pool, context->conn_id, context->published);
    delete context;
}

static void native_db_async_params_exec_work(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncParamsExecContext*>(user_data);
    if (!context || !context->pool) return;
    context->connection = vj_db_pool_acquire(context->pool);
    if (!context->connection) return;
    context->statement = vj_db_pool_prepare_cached(
        context->pool, context->connection, context->sql.c_str());
    if (!context->statement) {
        vj_db_pool_release(context->pool, context->connection);
        context->connection = nullptr;
        return;
    }
    for (size_t i = 0; i < context->params.size(); ++i) {
        if (!native_bind_owned_db_param(context->statement, static_cast<int>(i + 1), context->params[i])) {
            native_db_release_statement(context->pool, context->statement);
            context->statement = nullptr;
            vj_db_pool_release(context->pool, context->connection);
            context->connection = nullptr;
            return;
        }
    }
    context->rows = vj_db_execute_stmt(context->statement);
}

static bool native_db_async_params_exec_after(void* user_data, int status,
                                              uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeDbAsyncParamsExecContext*>(user_data);
    if (status != 0 || !context || !context->statement ||
        !context->connection || context->rows < 0 || !out_value_bits) return false;
    native_db_release_statement(context->pool, context->statement);
    vj_db_pool_release(context->pool, context->connection);
    context->statement = nullptr;
    context->connection = nullptr;
    context->published = true;
    *out_value_bits = static_cast<uint64_t>(native_task_box_int_impl(context->rows));
    return true;
}

static void native_db_async_params_exec_destroy(void* user_data) {
    auto* const context = static_cast<NativeDbAsyncParamsExecContext*>(user_data);
    if (!context) return;
    if (context->statement) native_db_release_statement(context->pool, context->statement);
    if (context->connection) vj_db_pool_release(context->pool, context->connection);
    native_db_restore_async_connection(context->pool, context->conn_id, context->published);
    delete context;
}

int64_t native_db_query_async_impl(int64_t conn_id, const VjNativeString* sql) {
    conn_id = native_db_conn_slot(conn_id);
    if (!vj_task_uv_available() || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id] || !sql ||
        sql->length < 0 || !vj_native_string_data(sql)) {
        return 0;
    }
    if (strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length)) {
        return 0;
    }

    auto* const context = new (std::nothrow) NativeDbAsyncQueryContext();
    if (!context) return 0;
    context->conn_id = conn_id;
    context->pool = native_db_transfer_async_pool_lease(conn_id);
    if (!context->pool) {
        delete context;
        return 0;
    }
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));

    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) {
        delete context;
        return 0;
    }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_query_work,
                               native_db_async_query_after,
                               native_db_async_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }

    VjNativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_query_url_async_impl(const VjNativeString* url,
                                       const VjNativeString* sql) {
    if (!vj_task_uv_available() || !url || !sql || url->length < 1 || sql->length < 0 ||
        !vj_native_string_data(url) || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(url)) != static_cast<size_t>(url->length) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length) ||
        vj_db_connection_string_is_private_memory(vj_native_string_data(url))) {
        return 0;
    }
    VjDbPool* const pool = native_db_pool_for_url(vj_native_string_data(url));
    if (!pool) return 0;
    auto* const context = new (std::nothrow) NativeDbAsyncQueryContext();
    if (!context) return 0;
    context->pool = pool;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) { vj_promise_destroy(promise); delete context; return 0; }
    if (!vj_task_uv_start_work(promise, native_db_async_query_work,
                               native_db_async_query_after,
                               native_db_async_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    VjNativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_query_url_params_async_impl(const VjNativeString* url,
                                              const VjNativeString* sql,
                                              int64_t params_bits) {
    if (!vj_task_uv_available() || !url || !sql || url->length < 1 || sql->length < 0 ||
        !vj_native_string_data(url) || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(url)) != static_cast<size_t>(url->length) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length) ||
        vj_db_connection_string_is_private_memory(vj_native_string_data(url))) {
        return 0;
    }
    VjDbPool* const pool = native_db_pool_for_url(vj_native_string_data(url));
    if (!pool) return 0;
    auto* const context = new (std::nothrow) NativeDbAsyncParamsQueryContext();
    if (!context || !native_snapshot_db_params(params_bits, context->params)) {
        delete context;
        return 0;
    }
    context->pool = pool;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) { vj_promise_destroy(promise); delete context; return 0; }
    if (!vj_task_uv_start_work(promise, native_db_async_params_query_work,
                               native_db_async_params_query_after,
                               native_db_async_params_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_query_url_params_i64_pair_async_impl(
    const VjNativeString* url, const VjNativeString* sql,
    int64_t first, int64_t second) {
    if (!vj_task_uv_available() || !url || !sql || url->length < 1 || sql->length < 0 ||
        !vj_native_string_data(url) || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(url)) != static_cast<size_t>(url->length) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length) ||
        vj_db_connection_string_is_private_memory(vj_native_string_data(url))) {
        return 0;
    }
    VjDbPool* const pool = native_db_pool_for_url(vj_native_string_data(url));
    if (!pool) return 0;
    auto* const context = new (std::nothrow) NativeDbAsyncI64PairQueryContext();
    if (!context) return 0;
    context->pool = pool;
    context->first = first;
    context->second = second;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    if (::vj::runtime::runtime_diagnostic_config().http_profile_set) {
        context->submitted_at = std::chrono::steady_clock::now();
    }
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) { vj_promise_destroy(promise); delete context; return 0; }
    if (!vj_task_uv_start_work(promise, native_db_async_i64_pair_query_work,
                               native_db_async_i64_pair_query_after,
                               native_db_async_i64_pair_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    VjNativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_query_params_i64_pair_async_impl(int64_t conn_id, const VjNativeString* sql,
                                                    int64_t first, int64_t second) {
    conn_id = native_db_conn_slot(conn_id);
    if (!vj_task_uv_available() || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id] || !sql ||
        sql->length < 0 || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length)) {
        return 0;
    }
    auto* const context = new (std::nothrow) NativeDbAsyncI64PairQueryContext();
    if (!context) return 0;
    context->conn_id = conn_id;
    context->pool = native_db_transfer_async_pool_lease(conn_id);
    if (!context->pool) {
        delete context;
        return 0;
    }
    context->first = first;
    context->second = second;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) {
        delete context;
        return 0;
    }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_i64_pair_query_work,
                               native_db_async_i64_pair_query_after,
                               native_db_async_i64_pair_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    VjNativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_query_params_async_impl(int64_t conn_id, const VjNativeString* sql,
                                           int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    if (!vj_task_uv_available() || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id] || !sql ||
        sql->length < 0 || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length)) {
        return 0;
    }
    auto* const context = new (std::nothrow) NativeDbAsyncParamsQueryContext();
    if (!context || !native_snapshot_db_params(params_bits, context->params)) {
        delete context;
        return 0;
    }
    context->conn_id = conn_id;
    context->pool = native_db_transfer_async_pool_lease(conn_id);
    if (!context->pool) {
        delete context;
        return 0;
    }
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_params_query_work,
                               native_db_async_params_query_after,
                               native_db_async_params_query_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    VjNativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_exec_async_impl(int64_t conn_id, const VjNativeString* sql) {
    conn_id = native_db_conn_slot(conn_id);
    if (!vj_task_uv_available() || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id] || !sql ||
        sql->length < 0 || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length)) {
        return 0;
    }
    auto* const context = new (std::nothrow) NativeDbAsyncExecContext();
    if (!context) return 0;
    context->conn_id = conn_id;
    context->pool = native_db_transfer_async_pool_lease(conn_id);
    if (!context->pool) {
        delete context;
        return 0;
    }
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_exec_work,
                               native_db_async_exec_after,
                               native_db_async_exec_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_exec_url_async_impl(const VjNativeString* url,
                                      const VjNativeString* sql) {
    if (!vj_task_uv_available() || !url || !sql || url->length < 1 || sql->length < 0 ||
        !vj_native_string_data(url) || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(url)) != static_cast<size_t>(url->length) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length) ||
        vj_db_connection_string_is_private_memory(vj_native_string_data(url))) {
        return 0;
    }
    VjDbPool* const pool = native_db_pool_for_url(vj_native_string_data(url));
    if (!pool) return 0;
    auto* const context = new (std::nothrow) NativeDbAsyncExecContext();
    if (!context) return 0;
    context->pool = pool;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_exec_work,
                               native_db_async_exec_after,
                               native_db_async_exec_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_exec_params_async_impl(int64_t conn_id, const VjNativeString* sql,
                                          int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    if (!vj_task_uv_available() || conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS ||
        !g_db_conns[conn_id] || !g_db_conn_pools[conn_id] || !sql ||
        sql->length < 0 || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length)) {
        return 0;
    }
    auto* const context = new (std::nothrow) NativeDbAsyncParamsExecContext();
    if (!context || !native_snapshot_db_params(params_bits, context->params)) {
        delete context;
        return 0;
    }
    context->conn_id = conn_id;
    context->pool = native_db_transfer_async_pool_lease(conn_id);
    if (!context->pool) {
        delete context;
        return 0;
    }
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_params_exec_work,
                               native_db_async_params_exec_after,
                               native_db_async_params_exec_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_exec_url_params_async_impl(const VjNativeString* url,
                                             const VjNativeString* sql,
                                             int64_t params_bits) {
    if (!vj_task_uv_available() || !url || !sql || url->length < 1 || sql->length < 0 ||
        !vj_native_string_data(url) || !vj_native_string_data(sql) ||
        std::strlen(vj_native_string_data(url)) != static_cast<size_t>(url->length) ||
        std::strlen(vj_native_string_data(sql)) != static_cast<size_t>(sql->length) ||
        vj_db_connection_string_is_private_memory(vj_native_string_data(url))) {
        return 0;
    }
    VjDbPool* const pool = native_db_pool_for_url(vj_native_string_data(url));
    if (!pool) return 0;
    auto* const context = new (std::nothrow) NativeDbAsyncParamsExecContext();
    if (!context || !native_snapshot_db_params(params_bits, context->params)) {
        delete context;
        return 0;
    }
    context->pool = pool;
    context->sql.assign(vj_native_string_data(sql), static_cast<size_t>(sql->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_db_async_params_exec_work,
                               native_db_async_params_exec_after,
                               native_db_async_params_exec_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t native_db_exec_params_impl(int64_t conn_id, const VjNativeString* sql,
                                 int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.exec_count, g_native_db_profile.exec_ns);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }
    if (!native_db_bind_array_params(stmt, params_bits)) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    int64_t const rows = vj_db_execute_stmt(stmt);
    native_db_release_statement(g_db_conn_pools[conn_id], stmt);
    return rows;
}

int64_t native_db_query_params_impl(int64_t conn_id, const VjNativeString* sql,
                                  int64_t params_bits) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }
    if (!native_db_bind_array_params(stmt, params_bits)) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(stmt);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

int64_t native_db_query_params_string_single_impl(int64_t conn_id, const VjNativeString* sql,
                                                   const VjNativeString* value) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (native_db_profile_enabled()) {
        g_native_db_profile.query_params_string_single_count.fetch_add(
            1, std::memory_order_relaxed);
    }
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql ||
        (value && value->length < 0)) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }
    if (!vj_db_bind_string_n(stmt, 1, vj_native_string_data(value),
                             static_cast<size_t>(vj_native_string_length(value)))) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(stmt);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

int64_t native_db_query_params_i64_single_impl(int64_t conn_id, const VjNativeString* sql,
                                                int64_t value) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (native_db_profile_enabled()) {
        g_native_db_profile.query_params_i64_single_count.fetch_add(1, std::memory_order_relaxed);
    }
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }
    if (!vj_db_bind_int(stmt, 1, value)) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(stmt);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

int64_t native_db_query_params_i64_pair_impl(int64_t conn_id, const VjNativeString* sql,
                                              int64_t first, int64_t second) {
    conn_id = native_db_conn_slot(conn_id);
    NativeDbProfileScope profile(g_native_db_profile.query_count, g_native_db_profile.query_ns);
    if (native_db_profile_enabled()) {
        g_native_db_profile.query_params_i64_pair_count.fetch_add(1, std::memory_order_relaxed);
    }
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_pool_prepare_cached(g_db_conn_pools[conn_id],
                                                    g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) {
        return -1;
    }
    if (!vj_db_bind_int(stmt, 1, first) || !vj_db_bind_int(stmt, 2, second)) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(stmt);
    if (!result) {
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, stmt);
    if (rid < 0) {
        vj_db_result_free(result);
        native_db_release_statement(g_db_conn_pools[conn_id], stmt);
        return -1;
    }
    g_db_result_pools[rid] = g_db_conn_pools[conn_id];
    return rid;
}

static NativeDbDetachedValue* native_db_detached_current_value(
    NativeDbDetachedResult* result, int64_t col) {
    if (!result || result->before_first || result->current_row >= result->rows.size() ||
        col < 0 || static_cast<size_t>(col) >= result->rows[result->current_row].size()) {
        return nullptr;
    }
    return &result->rows[result->current_row][static_cast<size_t>(col)];
}

static int64_t native_db_detached_value_as_int(const NativeDbDetachedValue* value) {
    if (!value) return 0;
    if (value->type == VJ_DB_TYPE_INT) return value->int_value;
    if (value->type == VJ_DB_TYPE_BOOL) return value->bool_value ? 1 : 0;
    return 0;
}

static VjNativeString* native_db_detached_value_as_string(
    const NativeDbDetachedValue* value) {
    if (!value || value->type == VJ_DB_TYPE_NULL) return vj_string_from_bytes("", 0);
    if (value->type == VJ_DB_TYPE_STRING) {
        return vj_string_from_bytes(value->string_value.data(),
                                    static_cast<int64_t>(value->string_value.size()));
    }
    if (value->type == VJ_DB_TYPE_INT) {
        char buffer[32];
        int const length = std::snprintf(buffer, sizeof(buffer), "%lld",
                                         static_cast<long long>(value->int_value));
        return vj_string_from_bytes(buffer, length > 0 ? length : 0);
    }
    if (value->type == VJ_DB_TYPE_BOOL) {
        const char* const text = value->bool_value ? "true" : "false";
        return vj_string_from_bytes(text, value->bool_value ? 4 : 5);
    }
    return vj_string_from_bytes("", 0);
}

int64_t native_db_next_impl(int64_t result_id) {
    NativeDbProfileScope profile(g_native_db_profile.next_count, g_native_db_profile.next_ns);
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedResult* const result = g_db_detached_results[result_id];
        if (result->before_first) {
            result->before_first = false;
            result->current_row = 0;
            const int64_t next = result->rows.empty() ? 0 : 1;
            if (std::getenv("VJ_DB_DEBUG")) {
                std::fprintf(stderr, "[vj-db] next detached result=%lld value=%lld\n",
                             static_cast<long long>(result_id), static_cast<long long>(next));
            }
            return next;
        }
        if (result->current_row + 1 < result->rows.size()) {
            ++result->current_row;
            if (std::getenv("VJ_DB_DEBUG")) {
                std::fprintf(stderr, "[vj-db] next detached result=%lld value=1\n",
                             static_cast<long long>(result_id));
            }
            return 1;
        }
        if (std::getenv("VJ_DB_DEBUG")) {
            std::fprintf(stderr, "[vj-db] next detached result=%lld value=0\n",
                         static_cast<long long>(result_id));
        }
        return 0;
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        if (std::getenv("VJ_DB_DEBUG")) {
            std::fprintf(stderr, "[vj-db] next missing result=%lld\n",
                         static_cast<long long>(result_id));
        }
        return 0;
    }
    return vj_db_next(g_db_results[result_id]) ? 1 : 0;
}

VjDbResult* native_db_result_pointer_impl(int64_t result_id) {
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS) return nullptr;
    return g_db_results[result_id];
}

int64_t native_db_next_checked_impl(int64_t result_id) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedResult* const result = g_db_detached_results[result_id];
        if (result->before_first) {
            result->before_first = false;
            result->current_row = 0;
            return native_box_bool_value_impl(!result->rows.empty());
        }
        if (result->current_row + 1 < result->rows.size()) {
            ++result->current_row;
            return native_box_bool_value_impl(true);
        }
        return native_box_bool_value_impl(false);
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return native_db_null_bits();
    }
    return native_box_bool_value_impl(vj_db_next(g_db_results[result_id]));
}

int64_t native_db_col_count_impl(int64_t result_id) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        return static_cast<int64_t>(g_db_detached_results[result_id]->column_names.size());
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return 0;
    }
    return vj_db_column_count(g_db_results[result_id]);
}

VjNativeString* native_db_col_name_impl(int64_t result_id, int64_t col) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        auto* const result = g_db_detached_results[result_id];
        if (col >= 0 && static_cast<size_t>(col) < result->column_names.size()) {
            return vj_string_from_bytes(result->column_names[static_cast<size_t>(col)].data(),
                                        static_cast<int64_t>(result->column_names[static_cast<size_t>(col)].size()));
        }
        return vj_string_from_bytes("", 0);
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return vj_string_from_bytes("", 0);
    }
    const char* name = vj_db_column_name(g_db_results[result_id], (int)col);
    if (!name) {
        name = "";
    }
    return vj_string_from_bytes(name, (int64_t)strlen(name));
}

VjNativeString* native_db_get_str_impl(int64_t result_id, int64_t col) {
    NativeDbProfileScope profile(g_native_db_profile.get_str_count, g_native_db_profile.get_str_ns);
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        return native_db_detached_value_as_string(
            native_db_detached_current_value(g_db_detached_results[result_id], col));
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return vj_string_from_bytes("", 0);
    }
    size_t length = 0;
    const char* view = vj_db_get_string_view(g_db_results[result_id], (int)col, &length);
    if (view) return vj_string_from_bytes(view, static_cast<int64_t>(length));

    char* owned = vj_db_get_string_n(g_db_results[result_id], (int)col, &length);
    if (!owned) return vj_string_from_bytes("", 0);
    VjNativeString* out = vj_string_from_bytes(owned, static_cast<int64_t>(length));
    vj_heap_free(owned);
    return out;
}

const char* native_db_get_string_view_impl(int64_t result_id, int64_t col,
                                            size_t* out_length) {
    if (out_length) *out_length = 0;
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS &&
        g_db_detached_results[result_id]) {
        NativeDbDetachedValue* const value = native_db_detached_current_value(
            g_db_detached_results[result_id], col);
        if (!value || value->type != VJ_DB_TYPE_STRING) return nullptr;
        if (out_length) *out_length = value->string_value.size();
        return value->string_value.data();
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return nullptr;
    }
    return vj_db_get_string_view(g_db_results[result_id], static_cast<int>(col), out_length);
}

static int64_t native_db_null_bits() {
    return static_cast<int64_t>(VJ_DB_QNAN |
        ((uint64_t)VJ_DB_TAG_NULL << VJ_DB_TAG_SHIFT));
}

int64_t native_db_get_str_checked_impl(int64_t result_id, int64_t col) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedValue* const value = native_db_detached_current_value(
            g_db_detached_results[result_id], col);
        if (!value || value->type == VJ_DB_TYPE_NULL) return native_db_null_bits();
        VjNativeString* const text = native_db_detached_value_as_string(value);
        if (!text) return native_db_null_bits();
        int64_t const boxed = vj_box_string_value(text);
        vj_heap_free(text);
        return boxed;
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        return native_db_null_bits();
    }
    size_t length = 0;
    const char* view = vj_db_get_string_view(g_db_results[result_id], (int)col, &length);
    char* owned = nullptr;
    if (!view) {
        owned = vj_db_get_string_n(g_db_results[result_id], (int)col, &length);
        if (!owned) return native_db_null_bits();
        view = owned;
    }
    VjNativeString* out = vj_string_from_bytes(view, static_cast<int64_t>(length));
    vj_heap_free(owned);
    if (!out) {
        return native_db_null_bits();
    }
    int64_t const boxed = vj_box_string_value(out);
    vj_heap_free(out);
    return boxed;
}

int64_t native_db_get_int_impl(int64_t result_id, int64_t col) {
    NativeDbProfileScope profile(g_native_db_profile.get_int_count, g_native_db_profile.get_int_ns);
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        const int64_t value = native_db_detached_value_as_int(
            native_db_detached_current_value(g_db_detached_results[result_id], col));
        if (std::getenv("VJ_DB_DEBUG")) {
            std::fprintf(stderr, "[vj-db] get_int detached result=%lld col=%lld value=%lld\n",
                         static_cast<long long>(result_id), static_cast<long long>(col),
                         static_cast<long long>(value));
        }
        return value;
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id]) {
        if (std::getenv("VJ_DB_DEBUG")) {
            std::fprintf(stderr, "[vj-db] get_int missing result=%lld col=%lld\n",
                         static_cast<long long>(result_id), static_cast<long long>(col));
        }
        return 0;
    }
    const int64_t value = vj_db_get_int(g_db_results[result_id], (int)col);
    if (std::getenv("VJ_DB_DEBUG")) {
        std::fprintf(stderr, "[vj-db] get_int live result=%lld col=%lld value=%lld\n",
                     static_cast<long long>(result_id), static_cast<long long>(col),
                     static_cast<long long>(value));
    }
    return value;
}

int64_t native_db_get_int_checked_impl(int64_t result_id, int64_t col) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedValue* const value = native_db_detached_current_value(
            g_db_detached_results[result_id], col);
        if (!value || value->type == VJ_DB_TYPE_NULL) return native_db_null_bits();
        return native_box_int_value_impl(native_db_detached_value_as_int(value));
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id] ||
        vj_db_is_null(g_db_results[result_id], (int)col)) {
        return native_db_null_bits();
    }
    return native_box_int_value_impl(vj_db_get_int(g_db_results[result_id], (int)col));
}

int64_t native_db_get_double_checked_impl(int64_t result_id, int64_t col) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedValue* const value = native_db_detached_current_value(
            g_db_detached_results[result_id], col);
        if (!value || value->type == VJ_DB_TYPE_NULL) return native_db_null_bits();
        return native_box_float_value_impl(value->type == VJ_DB_TYPE_FLOAT ? value->double_value : 0.0);
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id] ||
        vj_db_is_null(g_db_results[result_id], (int)col)) {
        return native_db_null_bits();
    }
    return native_box_float_value_impl(vj_db_get_double(g_db_results[result_id], (int)col));
}

int64_t native_db_get_bool_checked_impl(int64_t result_id, int64_t col) {
    std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
    if (result_id >= 0 && result_id < VJ_DB_MAX_RESULTS && g_db_detached_results[result_id]) {
        NativeDbDetachedValue* const value = native_db_detached_current_value(
            g_db_detached_results[result_id], col);
        if (!value || value->type == VJ_DB_TYPE_NULL) return native_db_null_bits();
        return native_box_bool_value_impl(value->type == VJ_DB_TYPE_BOOL && value->bool_value);
    }
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id] ||
        vj_db_is_null(g_db_results[result_id], (int)col)) {
        return native_db_null_bits();
    }
    return native_box_bool_value_impl(vj_db_get_bool(g_db_results[result_id], (int)col));
}

int64_t native_db_get_blob_checked_impl(int64_t result_id, int64_t col) {
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS || !g_db_results[result_id] ||
        vj_db_is_null(g_db_results[result_id], (int)col)) {
        return native_db_null_bits();
    }
    size_t length = 0;
    void* blob = vj_db_get_blob(g_db_results[result_id], (int)col, &length);
    if (!blob && length != 0) {
        return native_db_null_bits();
    }
    int64_t const handle = bytes_from_raw_impl(static_cast<const uint8_t*>(blob), length);
    vj_heap_free(blob);
    return handle;
}

int64_t native_db_result_free_impl(int64_t result_id) {
    if (result_id < 0 || result_id >= VJ_DB_MAX_RESULTS) {
        return 0;
    }
    NativeDbDetachedResult* detached = nullptr;
    VjDbResult* result = nullptr;
    VjDbStatement* statement = nullptr;
    VjDbPool* pool = nullptr;
    VjDbConnection* connection = nullptr;
    VjDbStatement* transferred_statement = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_db_table_lock);
        detached = g_db_detached_results[result_id];
        result = g_db_results[result_id];
        if (!detached && !result) return 0;
        statement = g_db_result_stmts[result_id];
        pool = g_db_result_pools[result_id];
        connection = g_db_result_conns[result_id];
        int const sid = g_db_stmt_result_map[result_id];
        if (sid >= 0 && sid < VJ_DB_MAX_STMTS && g_db_stmts[sid].stmt &&
            g_db_stmts[sid].transferred) {
            transferred_statement = g_db_stmts[sid].stmt;
            g_db_stmts[sid] = {};
        }
        g_db_detached_results[result_id] = nullptr;
        g_db_results[result_id] = nullptr;
        g_db_result_stmts[result_id] = nullptr;
        g_db_result_pools[result_id] = nullptr;
        g_db_result_conns[result_id] = nullptr;
        g_db_stmt_result_map[result_id] = -1;
    }
    if (native_db_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] db.result.free id=%lld detached=%p live=%p\n",
                     static_cast<long long>(result_id), static_cast<void*>(detached),
                     static_cast<void*>(result));
    }
    delete detached;
    if (result) vj_db_result_free(result);
    if (statement) native_db_release_statement(pool, statement);
    if (connection) vj_db_pool_release(pool, connection);
    if (transferred_statement) vj_db_statement_free(transferred_statement);
    return 1;
}

int64_t native_db_last_insert_id_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return -1;
    }
    return vj_db_last_insert_id(g_db_conns[conn_id]);
}

int64_t native_db_begin_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return 0;
    }
    return vj_db_begin(g_db_conns[conn_id]) ? 1 : 0;
}

int64_t native_db_commit_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return 0;
    }
    return vj_db_commit(g_db_conns[conn_id]) ? 1 : 0;
}

int64_t native_db_rollback_impl(int64_t conn_id) {
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id]) {
        return 0;
    }
    return vj_db_rollback(g_db_conns[conn_id]) ? 1 : 0;
}

// ============================================================================
// Public Pool
// ============================================================================

int64_t native_db_pool_create_impl(const VjNativeString* url, int64_t min_conn, int64_t max_conn) {
    native_db_init_tables();
    if (!url) return -1;

    VjDbPool* pool = vj_db_pool_create(native_db_cstr(url), (int)min_conn, (int)max_conn);
    if (!pool) return -1;

    for (int i = 0; i < VJ_DB_MAX_PUBLIC_POOLS; i++) {
        if (!g_db_public_pools[i].pool) {
            g_db_public_pools[i].pool = pool;
            g_db_public_pools[i].acquired_count = 0;
            return i;
        }
    }
    vj_db_pool_destroy(pool);
    return -1;
}

int64_t native_db_pool_acquire_impl(int64_t pool_id) {
    if (pool_id < 0 || pool_id >= VJ_DB_MAX_PUBLIC_POOLS || !g_db_public_pools[pool_id].pool) {
        return -1;
    }

    VjDbConnection* conn = vj_db_pool_acquire(g_db_public_pools[pool_id].pool);
    if (!conn) return -1;

    int const cid = native_db_alloc_conn(conn);
    if (cid < 0) {
        vj_db_pool_release(g_db_public_pools[pool_id].pool, conn);
        return -1;
    }
    g_db_conn_pools[cid] = g_db_public_pools[pool_id].pool;
    g_db_public_pools[pool_id].acquired_count++;
    return native_db_conn_token(cid);
}

int64_t native_db_pool_release_impl(int64_t pool_id, int64_t conn_id) {
    if (pool_id < 0 || pool_id >= VJ_DB_MAX_PUBLIC_POOLS || !g_db_public_pools[pool_id].pool) {
        return 0;
    }
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || !g_db_conns[conn_id]) {
        return 0;
    }
    if (g_db_conn_pools[conn_id] != g_db_public_pools[pool_id].pool) {
        return 0;
    }

    vj_db_pool_release(g_db_public_pools[pool_id].pool, g_db_conns[conn_id]);
    g_db_conns[conn_id] = nullptr;
    g_db_conn_tokens[conn_id] = 0;
    g_db_conn_pools[conn_id] = nullptr;
    if (g_db_public_pools[pool_id].acquired_count > 0) {
        g_db_public_pools[pool_id].acquired_count--;
    }
    return 1;
}

int64_t native_db_pool_destroy_impl(int64_t pool_id) {
    if (pool_id < 0 || pool_id >= VJ_DB_MAX_PUBLIC_POOLS || !g_db_public_pools[pool_id].pool) {
        return 0;
    }
    if (g_db_public_pools[pool_id].acquired_count > 0) {
        return 0;
    }

    vj_db_pool_destroy(g_db_public_pools[pool_id].pool);
    g_db_public_pools[pool_id].pool = nullptr;
    g_db_public_pools[pool_id].acquired_count = 0;
    return 1;
}

int64_t native_db_is_pool_impl(int64_t handle) {
    if (handle < 0 || handle >= VJ_DB_MAX_PUBLIC_POOLS) {
        return 0;
    }
    return g_db_public_pools[handle].pool != nullptr ? 1 : 0;
}

int64_t native_db_is_connection_impl(int64_t handle) {
    return native_db_conn_slot(handle) >= 0 ? 1 : 0;
}

int64_t native_db_is_result_impl(int64_t handle) {
    return handle >= 0 && handle < VJ_DB_MAX_RESULTS && g_db_results[handle] != nullptr ? 1 : 0;
}

// ============================================================================
// Public Statements
// ============================================================================

int64_t native_db_prepare_impl(int64_t conn_id, const VjNativeString* sql) {
    native_db_init_tables();
    conn_id = native_db_conn_slot(conn_id);
    if (conn_id < 0 || conn_id >= VJ_DB_MAX_CONNS || !g_db_conns[conn_id] || !sql) {
        return -1;
    }

    VjDbStatement* stmt = vj_db_prepare(g_db_conns[conn_id], native_db_cstr(sql));
    if (!stmt) return -1;

    for (int i = 0; i < VJ_DB_MAX_STMTS; i++) {
        if (!g_db_stmts[i].stmt) {
            g_db_stmts[i].stmt = stmt;
            g_db_stmts[i].conn_id = (int)conn_id;
            g_db_stmts[i].transferred = false;
            return i;
        }
    }
    vj_db_statement_free(stmt);
    return -1;
}

int64_t native_db_stmt_exec_impl(int64_t stmt_id) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS || !g_db_stmts[stmt_id].stmt ||
        g_db_stmts[stmt_id].transferred) {
        return -1;
    }
    int64_t const rows = vj_db_execute_stmt(g_db_stmts[stmt_id].stmt);
    vj_db_reset(g_db_stmts[stmt_id].stmt);
    vj_db_clear_bindings(g_db_stmts[stmt_id].stmt);
    return rows;
}

int64_t native_db_stmt_exec_params_impl(int64_t stmt_id, int64_t params_bits) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS || !g_db_stmts[stmt_id].stmt ||
        g_db_stmts[stmt_id].transferred) {
        return -1;
    }
    if (!native_db_bind_array_params(g_db_stmts[stmt_id].stmt, params_bits)) {
        vj_db_reset(g_db_stmts[stmt_id].stmt);
        vj_db_clear_bindings(g_db_stmts[stmt_id].stmt);
        return -1;
    }
    int64_t const rows = vj_db_execute_stmt(g_db_stmts[stmt_id].stmt);
    vj_db_reset(g_db_stmts[stmt_id].stmt);
    vj_db_clear_bindings(g_db_stmts[stmt_id].stmt);
    return rows;
}

int64_t native_db_stmt_query_impl(int64_t stmt_id) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS || !g_db_stmts[stmt_id].stmt ||
        g_db_stmts[stmt_id].transferred) {
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(g_db_stmts[stmt_id].stmt);
    if (!result) return -1;

    int const rid = native_db_alloc_result(result, nullptr);
    if (rid < 0) {
        vj_db_result_free(result);
        return -1;
    }
    g_db_result_pools[rid] = nullptr;
    g_db_stmts[stmt_id].transferred = true;
    g_db_stmt_result_map[rid] = (int)stmt_id;
    return rid;
}

int64_t native_db_stmt_query_params_impl(int64_t stmt_id, int64_t params_bits) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS || !g_db_stmts[stmt_id].stmt ||
        g_db_stmts[stmt_id].transferred) {
        return -1;
    }
    if (!native_db_bind_array_params(g_db_stmts[stmt_id].stmt, params_bits)) {
        vj_db_reset(g_db_stmts[stmt_id].stmt);
        vj_db_clear_bindings(g_db_stmts[stmt_id].stmt);
        return -1;
    }

    VjDbResult* result = vj_db_query_stmt(g_db_stmts[stmt_id].stmt);
    if (!result) {
        vj_db_reset(g_db_stmts[stmt_id].stmt);
        vj_db_clear_bindings(g_db_stmts[stmt_id].stmt);
        return -1;
    }

    int const rid = native_db_alloc_result(result, nullptr);
    if (rid < 0) {
        vj_db_result_free(result);
        return -1;
    }
    g_db_result_pools[rid] = nullptr;
    g_db_stmts[stmt_id].transferred = true;
    g_db_stmt_result_map[rid] = (int)stmt_id;
    return rid;
}

int64_t native_db_stmt_free_impl(int64_t stmt_id) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS || !g_db_stmts[stmt_id].stmt) {
        return 0;
    }
    if (g_db_stmts[stmt_id].transferred) {
        return 0;
    }

    vj_db_statement_free(g_db_stmts[stmt_id].stmt);
    g_db_stmts[stmt_id] = {};
    return 1;
}

int64_t native_db_is_statement_impl(int64_t stmt_id) {
    if (stmt_id < 0 || stmt_id >= VJ_DB_MAX_STMTS) {
        return 0;
    }
    return (g_db_stmts[stmt_id].stmt && !g_db_stmts[stmt_id].transferred) ? 1 : 0;
}

// ============================================================================
// Handle Count / Cleanup
// ============================================================================

size_t native_db_active_handle_count_impl(void) {
    size_t count = 0;
    for (int i = 0; i < VJ_DB_MAX_CONNS; ++i) {
        if (g_db_conns[i]) ++count;
    }
    for (int i = 0; i < VJ_DB_MAX_RESULTS; ++i) {
        if (g_db_results[i]) ++count;
    }
    return count;
}

void native_db_cleanup_impl(void) {
    if (!g_db_initialized) {
        return;
    }

    native_db_profile_report();

    for (int i = 0; i < VJ_DB_MAX_STMTS; ++i) {
        if (g_db_stmts[i].stmt && !g_db_stmts[i].transferred) {
            vj_db_statement_free(g_db_stmts[i].stmt);
        }
        g_db_stmts[i] = {};
    }

    for (int i = 0; i < VJ_DB_MAX_RESULTS; ++i) {
        VjDbPool* const pool = g_db_result_pools[i];
        if (g_db_results[i]) {
            vj_db_result_free(g_db_results[i]);
            g_db_results[i] = nullptr;
        }
        if (g_db_result_stmts[i]) {
            native_db_release_statement(g_db_result_pools[i], g_db_result_stmts[i]);
            g_db_result_stmts[i] = nullptr;
        }
        g_db_result_pools[i] = nullptr;
        if (g_db_result_conns[i]) {
            vj_db_pool_release(pool, g_db_result_conns[i]);
            g_db_result_conns[i] = nullptr;
        }
        g_db_stmt_result_map[i] = -1;
    }

    for (int i = 0; i < VJ_DB_MAX_CONNS; ++i) {
        if (g_db_conns[i]) {
            if (g_db_conn_pools[i]) {
                vj_db_pool_release(g_db_conn_pools[i], g_db_conns[i]);
            } else {
                vj_db_close(g_db_conns[i]);
            }
            g_db_conns[i] = nullptr;
            g_db_conn_tokens[i] = 0;
            g_db_conn_pools[i] = nullptr;
        }
    }

    for (int i = 0; i < VJ_DB_MAX_POOLS; ++i) {
        if (g_db_pools[i].pool) {
            vj_db_pool_destroy(g_db_pools[i].pool);
            g_db_pools[i].pool = nullptr;
        }
        vj_heap_free(g_db_pools[i].url);
        g_db_pools[i].url = nullptr;
    }

    for (int i = 0; i < VJ_DB_MAX_PUBLIC_POOLS; ++i) {
        if (g_db_public_pools[i].pool) {
            vj_db_pool_destroy(g_db_public_pools[i].pool);
            g_db_public_pools[i].pool = nullptr;
        }
        g_db_public_pools[i].acquired_count = 0;
    }

    g_db_initialized = false;
}

// NOLINTEND(misc-use-anonymous-namespace)

} // namespace vj::runtime
