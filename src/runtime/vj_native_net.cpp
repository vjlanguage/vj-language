/** @file vj_native_net.cpp */

#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/route_artifact.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/runtime/vj_native_string_core_impl.hpp"
#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/runtime/vj_native_box_impl.hpp"
#include "vj/json_stdlib_impl.hpp"
#include "vj/runtime/vj_native_runtime_array_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_ops_impl.hpp"
#include "vj/runtime/vj_native_runtime_roots_runtime_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_object_impl.hpp"
#include "vj/runtime/vj_native_closure_runtime_impl.hpp"
#include "vj/runtime/vj_native_dispatch_impl.hpp"
#include "vj/vm_call_value_impl.hpp"
#define VJ_NATIVE_NET_OPTIONAL_VM_ENTRY 1
#include "vj/vm_stdlib_net_impl.hpp"
#undef VJ_NATIVE_NET_OPTIONAL_VM_ENTRY
#include "vj/runtime/vj_native_task_runtime_impl.hpp"
#include "vj/task_libuv_impl.hpp"
#include "vj/event_loop.hpp"
#include "vj/runtime/event_loop_impl.hpp"
#include "vj/runtime/vj_http_execution_frame.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"
#include "vj/js_promise.hpp"
#include "vj/runtime_shutdown.hpp"
#include "vj/introspection.hpp"
#include "vj/runtime/types_impl.hpp"
#include "../utils/vj_alloc.hpp"
#include "vj/json.hpp"

#include <cctype>
#include <charconv>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <array>
#include <mutex>
#include <memory>
#include <string>
#include <unordered_set>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <thread>
#include <atomic>
#include <sys/stat.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/thread_info.h>
#elif defined(__linux__)
#include <time.h>
#endif

#ifndef _WIN32
#include <poll.h>
#endif

#ifdef VJ_HAS_LIBUV
#include "../vm/net_backend.hpp"
#include <zlib.h>
#endif

#include "vendor/yyjson/src/yyjson.h"

namespace vj::runtime {
void native_register_linked_introspection_metadata_impl(void);

namespace {
std::atomic<const NativeNetHostBackend*> g_native_net_host_backend{nullptr};
}

void native_net_set_host_backend_impl(const NativeNetHostBackend* backend) {
    g_native_net_host_backend.store(backend, std::memory_order_release);
}

const NativeNetHostBackend* native_net_host_backend_impl() {
    return g_native_net_host_backend.load(std::memory_order_acquire);
}
}

extern "C" bool vj_net_http_response_task_acquire(
    vj::runtime::VjHttpResponseSink* sink);
extern "C" void vj_net_http_response_task_release(
    vj::runtime::VjHttpResponseSink* sink);

namespace {

static const vj::runtime::NativeNetHostBackend* native_net_host_backend() {
    return vj::runtime::native_net_host_backend_impl();
}

static bool native_net_set_request_callback(int server_id,
                                            VjNativeNetRequestCallback callback,
                                            void* opaque) {
    if (const auto* host = native_net_host_backend(); host && host->set_request_callback) {
        return host->set_request_callback(server_id, callback, opaque);
    }
    return vj_backend_server_set_request_callback(server_id, callback, opaque);
}

static int native_net_server_poll(int server_id, int timeout_ms,
                                  VjPendingRequest* request) {
    if (const auto* host = native_net_host_backend(); host && host->server_poll) {
        return host->server_poll(server_id, timeout_ms, request);
    }
    return vj_backend_server_poll(server_id, timeout_ms, request);
}

static void native_net_release_pending_request(VjPendingRequest* request) {
    if (const auto* host = native_net_host_backend(); host &&
        host->pending_request_release) {
        host->pending_request_release(request);
        return;
    }
    vj_backend_pending_request_release(request);
}

static bool native_net_reply_bytes_host(int server_id, uint64_t connection_id,
                                        int status, const char* headers,
                                        const char* body, size_t body_len,
                                        const char* content_type) {
    if (const auto* host = native_net_host_backend(); host && host->reply_bytes) {
        return host->reply_bytes(server_id, connection_id, status, headers, body,
                                 body_len, content_type);
    }
    return vj_backend_server_reply_bytes(server_id, connection_id, status, headers,
                                          body, body_len, content_type);
}

static bool native_net_reply_owned_raw_host(int server_id, uint64_t connection_id,
                                            int status, const char* headers,
                                            size_t headers_size, std::string&& body) {
    if (const auto* host = native_net_host_backend(); host && host->reply_owned_raw) {
        return host->reply_owned_raw(server_id, connection_id, status, headers,
                                     headers_size, std::move(body));
    }
    return vj_backend_server_reply_owned_raw(server_id, connection_id, status, headers,
                                             headers_size, std::move(body));
}

static bool native_net_stop_host(int server_id) {
    if (const auto* host = native_net_host_backend(); host && host->server_stop) {
        return host->server_stop(server_id);
    }
    return vj_backend_server_stop(server_id);
}

static uint32_t native_net_type_id_by_name(const char* name, const char* module_name) {
    if (const auto* host = native_net_host_backend(); host && host->type_id_by_name) {
        return host->type_id_by_name(name, module_name);
    }
    return vj_introspection_type_id_by_name_authorized(name, module_name);
}

static uint64_t native_net_type_metadata_generation() {
    if (const auto* host = native_net_host_backend(); host && host->type_metadata_generation) {
        return host->type_metadata_generation();
    }
    return vj::runtime::type_metadata_generation_impl();
}

static int64_t native_net_object_field(int64_t object_bits, int64_t field_index) {
    if (const auto* host = native_net_host_backend(); host && host->object_get_field) {
        int64_t value_bits = 0;
        if (host->object_get_field(object_bits, field_index, &value_bits)) {
            return value_bits;
        }
    }
    return vj::runtime::native_rt_object_get_field_impl(object_bits, field_index);
}

static int64_t native_net_array_length(int64_t array_bits) {
    if (const auto* host = native_net_host_backend(); host && host->array_length) {
        int64_t length = -1;
        if (host->array_length(array_bits, &length)) return length;
    }
    return vj::runtime::native_array_len_impl(array_bits);
}

static int64_t native_net_array_get_at(int64_t array_bits, int64_t index) {
    if (const auto* host = native_net_host_backend(); host && host->array_get_at) {
        int64_t value_bits = 0;
        if (host->array_get_at(array_bits, index, &value_bits)) return value_bits;
    }
    return vj::runtime::native_array_get_at_impl(array_bits, index);
}

static void native_net_register_linked_metadata() {
    if (const auto* host = native_net_host_backend(); host &&
        host->register_linked_introspection_metadata) {
        host->register_linked_introspection_metadata();
    }
    vj::runtime::native_register_linked_introspection_metadata_impl();
}

static bool async_trace_enabled() {
    return ::vj::runtime::runtime_diagnostic_config().native_async_trace_enabled;
}

struct NativeMetadataWatchStamp {
    bool valid = false;
    std::uintmax_t size = 0;
    std::time_t modified_seconds = 0;
    long modified_nanoseconds = 0;
};

static NativeMetadataWatchStamp native_metadata_watch_stamp(const struct stat& status) {
    NativeMetadataWatchStamp stamp{};
    stamp.valid = true;
    stamp.size = static_cast<std::uintmax_t>(status.st_size);
    stamp.modified_seconds = status.st_mtime;
#if defined(__APPLE__)
    stamp.modified_nanoseconds = status.st_mtimespec.tv_nsec;
#elif defined(__linux__) || defined(__FreeBSD__)
    stamp.modified_nanoseconds = status.st_mtim.tv_nsec;
#endif
    return stamp;
}

static bool native_metadata_watch_stamp_equal(const NativeMetadataWatchStamp& left,
                                              const NativeMetadataWatchStamp& right) {
    return left.valid && right.valid && left.size == right.size &&
           left.modified_seconds == right.modified_seconds &&
           left.modified_nanoseconds == right.modified_nanoseconds;
}

static bool native_metadata_watch_publish_if_changed() {
    const char* const path = std::getenv("VJ_NATIVE_METADATA_WATCH_FILE");
    if (!path || path[0] == '\0') return true;

    static std::string watched_path;
    static NativeMetadataWatchStamp last_stamp;
    if (watched_path != path) {
        watched_path = path;
        last_stamp = {};
    }

    struct stat status{};
    if (stat(path, &status) != 0 || !S_ISREG(status.st_mode)) return true;
    NativeMetadataWatchStamp const current_stamp = native_metadata_watch_stamp(status);
    if (native_metadata_watch_stamp_equal(last_stamp, current_stamp)) return true;

    FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    long const end = std::ftell(file);
    if (end <= 0 || static_cast<std::uintmax_t>(end) > BC_MAX_BYTECODE_FILE_SIZE ||
        std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<size_t>(end));
    bool const read_ok = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
    std::fclose(file);
    if (!read_ok || !vj_metadata_register_artifact(bytes.data(), bytes.size())) return false;

    last_stamp = current_stamp;
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr,
                     "[VJ_METADATA_WATCH] published path=%s bytes=%zu generation=%llu\n",
                     path, bytes.size(),
                     static_cast<unsigned long long>(
                         native_net_type_metadata_generation()));
    }
    return true;
}

}  // namespace

static int native_hex_value(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

#define VJ_NATIVE_ERRMSG_MAX 256
#define VJ_NATIVE_ERROR_CODE_MAX 128
#define VJ_NATIVE_ERROR_DETAILS_MAX 512

struct NativeResponseSentEntry {
    bool in_use;
    int64_t server_id;
    int64_t conn_id;
    vj::runtime::VjHttpResponseState state = vj::runtime::VjHttpResponseState::ready;
    int64_t status;
    char* headers;
    char* body;
    size_t header_len;
    size_t body_len;
};

struct NativeMiddlewareErrorRecord {
    bool in_use;
    int64_t server_id;
    int64_t conn_id;
    int64_t status;
    char message[VJ_NATIVE_ERRMSG_MAX];
    char code[VJ_NATIVE_ERROR_CODE_MAX];
    int64_t details_bits;
    bool has_typed;
};

struct NativeRateLimitRecord {
    int64_t window_start_ms;
    int64_t count;
    int64_t window_ms;
};

static constexpr unsigned char native_ascii_fold(unsigned char value) {
    return value >= 'A' && value <= 'Z' ? static_cast<unsigned char>(value + ('a' - 'A'))
                                        : value;
}

struct NativeRateLimitKeyHash {
    size_t operator()(std::string const& key) const noexcept {
        size_t hash = 1469598103934665603ULL;
        for (unsigned char const value : key) {
            hash ^= native_ascii_fold(value);
            hash *= 1099511628211ULL;
        }
        return hash;
    }
};

struct NativeRateLimitKeyEqual {
    bool operator()(std::string const& left, std::string const& right) const noexcept {
        if (left.size() != right.size()) return false;
        for (size_t index = 0; index < left.size(); ++index) {
            if (native_ascii_fold(static_cast<unsigned char>(left[index])) !=
                native_ascii_fold(static_cast<unsigned char>(right[index]))) {
                return false;
            }
        }
        return true;
    }
};

// HTTP lifecycle state is worker-owned. The default state preserves the
// existing VM/compatibility path until it is given an explicit worker context.
// No request data is shared between worker contexts through these containers.
struct NativeHttpWorkerState {
    std::vector<NativeResponseSentEntry> response_sent;
    std::vector<NativeMiddlewareErrorRecord> middleware_errors;
};

static thread_local NativeHttpWorkerState* g_native_active_http_worker_state = nullptr;

static NativeHttpWorkerState& native_default_http_worker_state() noexcept {
    static NativeHttpWorkerState state;
    return state;
}

static NativeHttpWorkerState& native_http_worker_state() noexcept {
    return g_native_active_http_worker_state
        ? *g_native_active_http_worker_state
        : native_default_http_worker_state();
}

using NativeRateLimitRecords =
    std::unordered_map<std::string, NativeRateLimitRecord, NativeRateLimitKeyHash,
                       NativeRateLimitKeyEqual>;

static NativeRateLimitRecords& native_rate_limits() {
    static NativeRateLimitRecords records;
    return records;
}
static char g_native_net_last_error[VJ_NATIVE_ERRMSG_MAX];
static bool g_native_keepalive_enabled = false;
static int64_t g_native_keepalive_timeout_ms = 30000;
using vj::runtime::g_vj_http_response_sink;
static thread_local vj::runtime::VjHttpRequestFrame* g_native_direct_request_frame = nullptr;
static thread_local vj::runtime::VjHttpResponseSink* g_native_direct_response_sink = nullptr;
static bool native_case_insensitive_equals(const char* a, size_t a_len,
                                           const char* b, size_t b_len);

// A generated managed-middleware bridge keeps the ordinary VJ function ABI
// (Request, Response, next) while supplying owner-local frame tokens for the
// two aggregate arguments. These tokens are private to this thread and are
// not VJ values. Response tokens remain owner-live while an async task retains
// their sink; request tokens remain scoped to the synchronous bridge.
struct NativeHttpManagedFrameToken {
    enum class Kind : uint8_t { request, response };
    int64_t handle = 0;
    Kind kind = Kind::request;
    vj::runtime::VjHttpRequestFrame* frame = nullptr;
    vj::runtime::VjHttpResponseSink* sink = nullptr;
    int64_t status = 200;
    bool apply_api_transport_headers = false;
    bool release_deferred = false;
    std::string headers;
};

static thread_local std::vector<NativeHttpManagedFrameToken>
    g_native_http_managed_frame_tokens;

// The generated frame bridge creates exactly one request token and one
// response token for the normal synchronous call. Keep those two tokens in
// fixed TLS slots so the hot path does not allocate, move, or erase vector
// elements for every request. Nested bridges remain supported by the existing
// vector spill path below.
static thread_local NativeHttpManagedFrameToken
    g_native_http_managed_request_token_slot;
static thread_local NativeHttpManagedFrameToken
    g_native_http_managed_response_token_slot;

// Direct synchronous handler arguments use aligned pointer capabilities rather
// than entries in the managed-token table. The low bits are unavailable for
// the frame/sink allocations and make the capability kind unambiguous while
// keeping the existing VJ aggregate ABI (an i64 handle) for the generated
// function body. These handles are borrowed and must never cross an await.
namespace vj::runtime {

static void* native_http_direct_pointer(int64_t handle, uintptr_t tag) {
    uintptr_t raw = static_cast<uintptr_t>(handle);
    // The VM transports a borrowed frame as an integer-tagged any value. A
    // native aggregate call may still pass the already-unboxed raw handle.
    // Normalize both representations before checking the capability kind.
    constexpr uintptr_t kQnan = UINT64_C(0x7FF8000000000000);
    constexpr uintptr_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
    constexpr uintptr_t kTagMask = UINT64_C(0x0007000000000000);
    constexpr unsigned kTagShift = 48;
    constexpr uintptr_t kPayloadMask = UINT64_C(0x0000FFFFFFFFFFFF);
    constexpr uintptr_t kIntTag = UINT64_C(2) << kTagShift;
    if ((raw & kQnanTagMask) == kQnan) {
        if ((raw & (kQnanTagMask | kTagMask)) != (kQnan | kIntTag)) return nullptr;
        raw &= kPayloadMask;
    }
    if ((raw & VJ_HTTP_DIRECT_TAG_MASK) != tag) return nullptr;
    void* const pointer = reinterpret_cast<void*>(raw & ~VJ_HTTP_DIRECT_TAG_MASK);
    if (tag == VJ_HTTP_DIRECT_REQUEST_TAG &&
        pointer != g_native_direct_request_frame) {
        return nullptr;
    }
    if (tag == VJ_HTTP_DIRECT_RESPONSE_TAG &&
        pointer != g_native_direct_response_sink &&
        pointer != g_vj_http_response_sink) {
        return nullptr;
    }
    return pointer;
}

} // namespace vj::runtime

static NativeHttpManagedFrameToken* native_http_managed_frame_token(int64_t handle) {
    if (g_native_http_managed_request_token_slot.handle == handle) {
        return &g_native_http_managed_request_token_slot;
    }
    if (g_native_http_managed_response_token_slot.handle == handle) {
        return &g_native_http_managed_response_token_slot;
    }
    for (auto& token : g_native_http_managed_frame_tokens) {
        if (token.handle == handle) return &token;
    }
    return nullptr;
}

namespace vj::runtime {

static size_t native_integrated_active_lifetime_count();
static size_t native_integrated_finalize_stopped_lifetimes(int64_t server_id);

static int64_t native_http_request_frame_load(void* opaque, int64_t field_index);
static int64_t native_http_request_frame_length(void* opaque, int64_t field_index);
VjNativeString* native_net_http_frame_header_impl(
    const VjHttpRequestFrame* frame, const VjNativeString* name);

int64_t native_rt_http_managed_request_token_frame(int64_t handle) {
    auto* token = native_http_managed_frame_token(handle);
    return token && token->kind == NativeHttpManagedFrameToken::Kind::request
        ? reinterpret_cast<int64_t>(token->frame) : 0;
}

int64_t native_rt_http_managed_response_token_frame(int64_t handle) {
    auto* token = native_http_managed_frame_token(handle);
    return token && token->kind == NativeHttpManagedFrameToken::Kind::response
        ? reinterpret_cast<int64_t>(token->frame) : 0;
}

extern "C" vj::runtime::VjHttpRequestFrame* vj_net_http_direct_request_frame(
    int64_t handle) {
    return static_cast<vj::runtime::VjHttpRequestFrame*>(
        vj::runtime::native_http_direct_pointer(
            handle, vj::runtime::VJ_HTTP_DIRECT_REQUEST_TAG));
}

extern "C" vj::runtime::VjHttpResponseSink* vj_net_http_direct_response_sink(
    int64_t handle) {
    return static_cast<vj::runtime::VjHttpResponseSink*>(
        vj::runtime::native_http_direct_pointer(
            handle, vj::runtime::VJ_HTTP_DIRECT_RESPONSE_TAG));
}

extern "C" void vj_net_http_direct_capability_scope_enter(
    vj::runtime::VjHttpRequestFrame* frame,
    vj::runtime::VjHttpResponseSink* sink) {
    g_native_direct_request_frame = frame;
    g_native_direct_response_sink = sink;
}

extern "C" void vj_net_http_direct_capability_scope_leave(void) {
    g_native_direct_request_frame = nullptr;
    g_native_direct_response_sink = nullptr;
}

extern "C" bool vj_net_http_direct_response_capability_active(int64_t handle) {
    vj::runtime::VjHttpResponseSink* const sink =
        vj_net_http_direct_response_sink(handle);
    return sink != nullptr && sink == g_vj_http_response_sink;
}

static int64_t native_http_managed_next_token_handle() {
    static thread_local int64_t next = 0x100000000000LL;
    return next++;
}

int64_t native_rt_http_managed_request_token_create(
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink) {
    if (!frame || !sink) return 0;
    NativeHttpManagedFrameToken token{};
    token.handle = native_http_managed_next_token_handle();
    token.kind = NativeHttpManagedFrameToken::Kind::request;
    token.frame = frame;
    token.sink = sink;
    if (g_native_http_managed_request_token_slot.handle == 0) {
        g_native_http_managed_request_token_slot = std::move(token);
        return g_native_http_managed_request_token_slot.handle;
    }
    g_native_http_managed_frame_tokens.push_back(std::move(token));
    return g_native_http_managed_frame_tokens.back().handle;
}

int64_t native_rt_http_managed_response_token_create(
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink) {
    if (!frame || !sink) return 0;
    NativeHttpManagedFrameToken token{};
    token.handle = native_http_managed_next_token_handle();
    token.kind = NativeHttpManagedFrameToken::Kind::response;
    token.frame = frame;
    token.sink = sink;
    if (g_native_http_managed_response_token_slot.handle == 0) {
        g_native_http_managed_response_token_slot = std::move(token);
        return g_native_http_managed_response_token_slot.handle;
    }
    g_native_http_managed_frame_tokens.push_back(std::move(token));
    return g_native_http_managed_frame_tokens.back().handle;
}

static void native_rt_http_managed_token_collect(
    NativeHttpManagedFrameToken* token, VjHttpResponseSink* sink) {
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response ||
        !token->release_deferred || token->sink != sink ||
        (sink && sink->async_references() != 0)) {
        return;
    }
    *token = {};
}

void native_rt_http_managed_tokens_collect(VjHttpResponseSink* sink) {
    if (!sink) return;
    native_rt_http_managed_token_collect(&g_native_http_managed_response_token_slot, sink);
    for (auto it = g_native_http_managed_frame_tokens.begin();
         it != g_native_http_managed_frame_tokens.end();) {
        if (it->kind == NativeHttpManagedFrameToken::Kind::response &&
            it->release_deferred && it->sink == sink && sink->async_references() == 0) {
            it = g_native_http_managed_frame_tokens.erase(it);
        } else {
            ++it;
        }
    }
}

void native_rt_http_managed_tokens_release(int64_t request_handle,
                                           int64_t response_handle) {
    auto erase = [](int64_t handle) {
        if (g_native_http_managed_request_token_slot.handle == handle) {
            g_native_http_managed_request_token_slot = {};
            return;
        }
        if (g_native_http_managed_response_token_slot.handle == handle) {
            if (g_native_http_managed_response_token_slot.sink &&
                g_native_http_managed_response_token_slot.sink->async_references() != 0) {
                g_native_http_managed_response_token_slot.release_deferred = true;
                return;
            }
            g_native_http_managed_response_token_slot = {};
            return;
        }
        auto found = std::find_if(g_native_http_managed_frame_tokens.begin(),
                                  g_native_http_managed_frame_tokens.end(),
                                  [handle](const NativeHttpManagedFrameToken& token) {
                                      return token.handle == handle;
                                  });
        if (found != g_native_http_managed_frame_tokens.end()) {
            if (found->kind == NativeHttpManagedFrameToken::Kind::response && found->sink &&
                found->sink->async_references() != 0) {
                found->release_deferred = true;
                return;
            }
            g_native_http_managed_frame_tokens.erase(found);
        }
    };
    erase(request_handle);
    erase(response_handle);
}

} // namespace vj::runtime

namespace vj::runtime {

static std::string native_http_decode_component(const char* data, size_t length);
static VjHttpResponseSink* native_integrated_response_sink(int64_t response_bits);

extern "C" int64_t vj_net_http_integrated_response_set_api_headers(int64_t response_bits) {
    VjHttpResponseSink* const sink = native_integrated_response_sink(response_bits);
    return sink && sink->set_api_transport_headers() ? response_bits : 0;
}

bool native_rt_http_response_frame_send_json_impl(int64_t h, int64_t data_bits) {
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        NativeJsonBuffer body;
        if (!native_builtin_json_stringify_value_owned_impl(data_bits, &body)) return false;
        std::string headers = "Content-Type: application/json\r\n";
        VjHttpBorrowedSlice const extra_headers = direct_sink->headers();
        if (extra_headers.data && extra_headers.size != 0) {
            headers.append(extra_headers.data, extra_headers.size);
        }
        VjHttpResponseCommit commit{};
        commit.status = direct_sink->status();
        commit.headers = {headers.data(), headers.size()};
        commit.body = {body.data(), body.size()};
        commit.apply_api_transport_headers = direct_sink->apply_api_transport_headers();
        return direct_sink->commit(commit);
    }
    if (native_rt_http_managed_response_token_frame(h) != 0) {
        return native_rt_http_managed_response_send_json(h, data_bits);
    }
    int64_t const field_count = native_rt_object_field_count_impl(h);
    if (field_count != static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return false;
    }

    int64_t const server_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::server), 0);
    int64_t const connection_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::connection), 0);
    int64_t const status_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::status), 0);
    int64_t const headers_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::headers), 0);
    int64_t const request_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::request), 0);
    int64_t const server_id = native_unbox_int_value_impl(server_bits);
    int64_t const connection_id = native_unbox_int_value_impl(connection_bits);
    int64_t const status = native_unbox_int_value_impl(status_bits);
    if (server_id < 0 || connection_id < 0 || !headers_bits || !request_bits ||
        vj_net_response_sent(server_id, connection_id)) {
        return false;
    }

    std::string headers = "Content-Type: application/json\r\n";
    int64_t const keys = native_builtin_json_object_keys_value_impl(headers_bits);
    if (!keys) return false;
    int64_t const key_count = native_builtin_json_array_length_value_impl(keys);
    for (int64_t index = 0; index < key_count; ++index) {
        VjNativeString* const key = native_builtin_json_array_get_string_impl(keys, index);
        if (!key) continue;
        VjNativeString* const header_value =
            native_builtin_json_object_get_string_impl(headers_bits, key);
        headers.append(key->chars, static_cast<size_t>(key->length));
        headers.append(": ");
        if (header_value) {
            headers.append(header_value->chars, static_cast<size_t>(header_value->length));
            vj_heap_free(header_value);
        }
        headers.append("\r\n");
        vj_heap_free(key);
    }

    VjNativeString* const header_string =
        native_make_string_impl(headers.data(), headers.size());
    VjNativeString* const body = native_builtin_json_stringify_value_impl(data_bits);
    if (!header_string || !body || body->length <= 0) {
        vj_heap_free(header_string);
        vj_heap_free(body);
        return false;
    }

    // An integrated listener may expose the legacy public Response aggregate
    // to an async handler.  That aggregate still carries the connection-owned
    // sink in its lazy sidecar.  Commit through the sink so the exactly-once
    // response state and async lifetime owner observe the terminal operation;
    // replying directly through the server API would leave the sink in
    // `ready`, leak the frame lifetime, and eventually exhaust the pool.
    if (VjHttpResponseSink* const owner_sink = native_integrated_response_sink(h)) {
        VjHttpResponseCommit commit{};
        commit.status = static_cast<int32_t>(status);
        commit.headers = {header_string->chars, static_cast<size_t>(header_string->length)};
        commit.body = {body->chars, static_cast<size_t>(body->length)};
        commit.apply_api_transport_headers = owner_sink->apply_api_transport_headers();
        bool const committed = owner_sink->commit(commit);
        vj_heap_free(header_string);
        vj_heap_free(body);
        return committed;
    }

    int64_t const method_bits = native_rt_http_request_frame_get_field_impl(
        request_bits, static_cast<int64_t>(VjHttpRequestField::method), 0);
    VjNativeString* const method = native_unbox_string_value_impl(method_bits);
    bool const is_head = method && method->length == 4 &&
        std::tolower(static_cast<unsigned char>(method->chars[0])) == 'h' &&
        std::tolower(static_cast<unsigned char>(method->chars[1])) == 'e' &&
        std::tolower(static_cast<unsigned char>(method->chars[2])) == 'a' &&
        std::tolower(static_cast<unsigned char>(method->chars[3])) == 'd';
    bool const committed = is_head
        ? vj_net_server_reply_head(server_id, connection_id, status, header_string, body)
        : vj_net_server_reply(server_id, connection_id, status, header_string, body);
    vj_heap_free(header_string);
    vj_heap_free(body);
    return committed;
}

bool native_rt_http_response_frame_send_json_with_api_headers_impl(
    int64_t h, int64_t data_bits) {
    // Keep the source-level API-header terminal in one native owner. The
    // native terminal is synchronous, so it owns the two aggregate arguments
    // for the duration of JSON conversion and response commit. This makes the
    // caller's generated argument scope unnecessary without weakening the
    // non-request execution path's GC roots.
    int64_t const arguments[] = {h, data_bits};
    vj_native_argument_scope_begin(arguments, 2);
    int64_t const result = native_net_response_frame_reply_json_with_api_headers_impl(
        h, data_bits);
    vj_native_argument_scope_end(arguments, 2);
    return result == 1;
}

struct NativeJsonResponseCommitContext {
    VjHttpResponseSink* sink = nullptr;
    int32_t status = 200;
    VjHttpBorrowedSlice content_type{};
    VjHttpBorrowedSlice headers{};
    bool apply_api_transport_headers = false;
};

static bool native_json_response_commit_owned_callback(void* opaque, std::string&& body) {
    auto* const context = static_cast<NativeJsonResponseCommitContext*>(opaque);
    if (!context || !context->sink) return false;
    return context->sink->commit_owned(
        context->status, context->content_type, context->headers,
        context->apply_api_transport_headers, std::move(body));
}

static bool native_rt_http_response_frame_send_json_fields_to_sink_impl(
    VjHttpResponseSink* sink, const NativeJsonResponseField* fields, int64_t field_count) {
    if (!sink || field_count < 0) return false;
    static constexpr char json_content_type[] = "Content-Type: application/json\r\n";
    NativeJsonResponseCommitContext context{
        sink, sink->status(), {json_content_type, sizeof(json_content_type) - 1},
        sink->headers(), sink->apply_api_transport_headers()};
    return native_json_stream_response_fields_owned_callback_impl(
        fields, static_cast<size_t>(field_count), native_json_response_commit_owned_callback,
        &context);
}

bool native_rt_http_response_frame_send_json_fields_impl(
    int64_t h, const NativeJsonResponseField* fields, int64_t field_count) {
    if (field_count < 0) return false;
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        return native_rt_http_response_frame_send_json_fields_to_sink_impl(
            direct_sink, fields, field_count);
    }
    if (NativeHttpManagedFrameToken* const token = native_http_managed_frame_token(h)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink) {
            return false;
        }
        VjHttpResponseSink* const owner_sink = g_vj_http_response_sink
            ? g_vj_http_response_sink : token->sink;
        if (owner_sink == token->sink) {
            static constexpr char json_content_type[] = "Content-Type: application/json\r\n";
            NativeJsonResponseCommitContext context{
                token->sink, static_cast<int32_t>(token->status),
                {json_content_type, sizeof(json_content_type) - 1},
                {token->headers.data(), token->headers.size()},
                token->apply_api_transport_headers};
            return native_json_stream_response_fields_owned_callback_impl(
                fields, static_cast<size_t>(field_count),
                native_json_response_commit_owned_callback, &context);
        }
        owner_sink->set_api_transport_headers();
        return native_rt_http_response_frame_send_json_fields_to_sink_impl(
            owner_sink, fields, field_count);
    }

    int64_t const legacy_field_count = native_rt_object_field_count_impl(h);
    if (legacy_field_count != static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return false;
    }
    int64_t const server_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::server), 0);
    int64_t const connection_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::connection), 0);
    int64_t const status_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::status), 0);
    int64_t const headers_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::headers), 0);
    int64_t const request_bits = native_rt_http_response_frame_get_field_impl(
        h, static_cast<int64_t>(VjHttpResponseField::request), 0);
    int64_t const server_id = native_unbox_int_value_impl(server_bits);
    int64_t const connection_id = native_unbox_int_value_impl(connection_bits);
    int64_t const status = native_unbox_int_value_impl(status_bits);
    if (server_id < 0 || connection_id < 0 || !headers_bits || !request_bits ||
        vj_net_response_sent(server_id, connection_id)) {
        return false;
    }

    std::string headers = "Content-Type: application/json\r\n";
    int64_t const keys = native_builtin_json_object_keys_value_impl(headers_bits);
    if (!keys) return false;
    int64_t const key_count = native_builtin_json_array_length_value_impl(keys);
    for (int64_t index = 0; index < key_count; ++index) {
        VjNativeString* const key = native_builtin_json_array_get_string_impl(keys, index);
        if (!key) continue;
        VjNativeString* const header_value =
            native_builtin_json_object_get_string_impl(headers_bits, key);
        headers.append(key->chars, static_cast<size_t>(key->length));
        headers.append(": ");
        if (header_value) {
            headers.append(header_value->chars, static_cast<size_t>(header_value->length));
            vj_heap_free(header_value);
        }
        headers.append("\r\n");
        vj_heap_free(key);
    }

    NativeJsonBuffer body;
    if (!native_json_stream_response_fields_impl(
            fields, static_cast<size_t>(field_count), &body)) {
        return false;
    }
    VjNativeString* const header_string =
        native_make_string_impl(headers.data(), headers.size());
    VjNativeString* const body_string =
        native_make_string_impl(body.data(), body.size());
    if (!header_string || !body_string || body_string->length <= 0) {
        vj_heap_free(header_string);
        vj_heap_free(body_string);
        return false;
    }

    int64_t const method_bits = native_rt_http_request_frame_get_field_impl(
        request_bits, static_cast<int64_t>(VjHttpRequestField::method), 0);
    VjNativeString* const method = native_unbox_string_value_impl(method_bits);
    bool const is_head = method && method->length == 4 &&
        std::tolower(static_cast<unsigned char>(method->chars[0])) == 'h' &&
        std::tolower(static_cast<unsigned char>(method->chars[1])) == 'e' &&
        std::tolower(static_cast<unsigned char>(method->chars[2])) == 'a' &&
        std::tolower(static_cast<unsigned char>(method->chars[3])) == 'd';
    bool const committed = is_head
        ? vj_net_server_reply_head(server_id, connection_id, status, header_string, body_string)
        : vj_net_server_reply(server_id, connection_id, status, header_string, body_string);
    vj_heap_free(header_string);
    vj_heap_free(body_string);
    return committed;
}

bool native_rt_http_response_frame_send_json_fields_with_status_impl(
    int64_t h, int64_t status, const NativeJsonResponseField* fields, int64_t field_count) {
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        if (!direct_sink->set_status(status)) return false;
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    // A Response aggregate created by the integrated listener retains the
    // owner sink in its lazy sidecar. Async continuations must use that
    // capability after the callback TLS scope has ended; cloning the public
    // aggregate here would lose the connection-owned writer.
    if (VjHttpResponseSink* const owner_sink = native_integrated_response_sink(h)) {
        if (!owner_sink->set_api_transport_headers()) return false;
        return native_rt_http_response_frame_send_json_fields_to_sink_impl(
            owner_sink, fields, field_count);
    }
    if (NativeHttpManagedFrameToken* const token = native_http_managed_frame_token(h)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink ||
            status < 100 || status > 999) {
            return false;
        }
        token->status = status;
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    int64_t const status_response = native_rt_http_response_frame_clone_with_status_impl(h, status);
    if (!status_response) return false;
    native_track_returned_value_impl(status_response);
    bool const committed = native_rt_http_response_frame_send_json_fields_impl(
        status_response, fields, field_count);
    native_runtime_release_returned_value_impl(status_response);
    return committed;
}

bool native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
    int64_t h, const NativeJsonResponseField* fields, int64_t field_count) {
    // Apply the transport policy before serializing, matching the source
    // semantics of withApiTransportHeaders(res) followed by sendJson(...).
    // Direct and managed frame paths keep Response borrowed; only the legacy
    // aggregate path needs the existing clone fallback.
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        if (!direct_sink->set_api_transport_headers()) return false;
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }
    if (NativeHttpManagedFrameToken* const token = native_http_managed_frame_token(h)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink) {
            return false;
        }
        token->apply_api_transport_headers = true;
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    int64_t const clone = native_rt_http_response_frame_clone_with_api_headers_impl(h);
    if (!clone) return false;
    native_track_returned_value_impl(clone);
    bool const committed = native_rt_http_response_frame_send_json_fields_impl(
        clone, fields, field_count);
    native_runtime_release_returned_value_impl(clone);
    return committed;
}

bool native_rt_http_response_frame_send_json_fields_with_api_headers_and_status_impl(
    int64_t h, int64_t status, const NativeJsonResponseField* fields, int64_t field_count) {
    // This is the fused form of setStatus(res, status), followed by
    // withApiTransportHeaders(res), followed by sendJson(fields). Direct
    // frame handlers update the borrowed sink exactly once and never create a
    // Response aggregate. Managed frame tokens keep the same semantics while
    // the legacy aggregate path retains an explicit clone fallback.
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        if (!direct_sink->set_status(status) || !direct_sink->set_api_transport_headers()) {
            return false;
        }
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }
    if (NativeHttpManagedFrameToken* const token = native_http_managed_frame_token(h)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink ||
            status < 100 || status > 999) {
            return false;
        }
        token->status = status;
        token->apply_api_transport_headers = true;
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    int64_t const status_response = native_rt_http_response_frame_clone_with_status_impl(h, status);
    if (!status_response) return false;
    native_track_returned_value_impl(status_response);
    bool const committed = native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
        status_response, fields, field_count);
    native_runtime_release_returned_value_impl(status_response);
    return committed;
}

static bool native_http_response_header_valid(const NativeHttpResponseHeader& header) {
    if (!header.name || header.name->length <= 0 || !header.value ||
        header.value->length < 0) {
        return false;
    }
    return std::memchr(header.name->chars, '\r', static_cast<size_t>(header.name->length)) == nullptr &&
        std::memchr(header.name->chars, '\n', static_cast<size_t>(header.name->length)) == nullptr &&
        std::memchr(header.value->chars, '\r', static_cast<size_t>(header.value->length)) == nullptr &&
        std::memchr(header.value->chars, '\n', static_cast<size_t>(header.value->length)) == nullptr;
}

static bool native_http_response_headers_valid(const NativeHttpResponseHeader* headers,
                                               int64_t header_count) {
    if (header_count < 0 || (header_count != 0 && !headers)) return false;
    for (int64_t index = 0; index < header_count; ++index) {
        if (!native_http_response_header_valid(headers[index])) return false;
    }
    return true;
}

static bool native_rt_http_response_frame_send_json_fields_with_headers_core(
    int64_t h, bool has_status, int64_t status, const NativeHttpResponseHeader* headers,
    int64_t header_count, const NativeJsonResponseField* fields, int64_t field_count) {
    if (!native_http_response_headers_valid(headers, header_count)) return false;
    if (has_status && (status < 100 || status > 999)) return false;

    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(h)) {
        if (has_status && !direct_sink->set_status(status)) return false;
        for (int64_t index = 0; index < header_count; ++index) {
            NativeHttpResponseHeader const& header = headers[index];
            if (!direct_sink->set_header(
                    header.name->chars, static_cast<size_t>(header.name->length),
                    header.value->chars, static_cast<size_t>(header.value->length))) {
                return false;
            }
        }
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    if (NativeHttpManagedFrameToken* const token = native_http_managed_frame_token(h)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink) {
            return false;
        }
        if (has_status) token->status = status;
        for (int64_t index = 0; index < header_count; ++index) {
            NativeHttpResponseHeader const& header = headers[index];
            if (!native_rt_http_managed_response_set_header(h, header.name, header.value)) {
                return false;
            }
        }
        return native_rt_http_response_frame_send_json_fields_impl(h, fields, field_count);
    }

    // Preserve the aggregate ABI for callers that have not entered a direct
    // frame bridge. Only this fallback owns intermediate Response clones; the
    // direct and managed frame paths above apply all metadata to the borrowed
    // owner-local response state.
    int64_t response = h;
    bool owns_response = false;
    if (has_status) {
        response = native_rt_http_response_frame_clone_with_status_impl(response, status);
        if (!response) return false;
        native_track_returned_value_impl(response);
        owns_response = true;
    }
    for (int64_t index = 0; index < header_count; ++index) {
        NativeHttpResponseHeader const& header = headers[index];
        int64_t const clone = native_rt_http_response_frame_clone_with_header_impl(
            response, header.name, header.value);
        if (!clone) {
            if (owns_response) native_runtime_release_returned_value_impl(response);
            return false;
        }
        native_track_returned_value_impl(clone);
        if (owns_response) native_runtime_release_returned_value_impl(response);
        response = clone;
        owns_response = true;
    }
    bool const committed = native_rt_http_response_frame_send_json_fields_impl(
        response, fields, field_count);
    if (owns_response) native_runtime_release_returned_value_impl(response);
    return committed;
}

bool native_rt_http_response_frame_send_json_fields_with_headers_impl(
    int64_t h, const NativeHttpResponseHeader* headers, int64_t header_count,
    const NativeJsonResponseField* fields, int64_t field_count) {
    return native_rt_http_response_frame_send_json_fields_with_headers_core(
        h, false, 0, headers, header_count, fields, field_count);
}

bool native_rt_http_response_frame_send_json_fields_with_headers_and_status_impl(
    int64_t h, int64_t status, const NativeHttpResponseHeader* headers, int64_t header_count,
    const NativeJsonResponseField* fields, int64_t field_count) {
    return native_rt_http_response_frame_send_json_fields_with_headers_core(
        h, true, status, headers, header_count, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json(int64_t handle, int64_t data_bits) {
    return vj::runtime::native_rt_http_response_frame_send_json_impl(handle, data_bits);
}

extern "C" bool vj_rt_http_response_frame_send_json_with_api_headers(
    int64_t handle, int64_t data_bits) {
    return vj::runtime::native_rt_http_response_frame_send_json_with_api_headers_impl(
        handle, data_bits);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields(
    int64_t handle, const vj::runtime::NativeJsonResponseField* fields,
    int64_t field_count) {
    return vj::runtime::native_rt_http_response_frame_send_json_fields_impl(
        handle, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields_with_status(
    int64_t handle, int64_t status,
    const vj::runtime::NativeJsonResponseField* fields, int64_t field_count) {
    return vj::runtime::native_rt_http_response_frame_send_json_fields_with_status_impl(
        handle, status, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields_with_api_headers(
    int64_t handle, const vj::runtime::NativeJsonResponseField* fields,
    int64_t field_count) {
    return vj::runtime::native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
        handle, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields_with_api_headers_and_status(
    int64_t handle, int64_t status,
    const vj::runtime::NativeJsonResponseField* fields, int64_t field_count) {
    return vj::runtime::
        native_rt_http_response_frame_send_json_fields_with_api_headers_and_status_impl(
            handle, status, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields_with_headers(
    int64_t handle, const vj::runtime::NativeHttpResponseHeader* headers,
    int64_t header_count, const vj::runtime::NativeJsonResponseField* fields,
    int64_t field_count) {
    return vj::runtime::native_rt_http_response_frame_send_json_fields_with_headers_impl(
        handle, headers, header_count, fields, field_count);
}

extern "C" bool vj_rt_http_response_frame_send_json_fields_with_headers_and_status(
    int64_t handle, int64_t status,
    const vj::runtime::NativeHttpResponseHeader* headers, int64_t header_count,
    const vj::runtime::NativeJsonResponseField* fields, int64_t field_count) {
    return vj::runtime::native_rt_http_response_frame_send_json_fields_with_headers_and_status_impl(
        handle, status, headers, header_count, fields, field_count);
}

VjNativeString* native_net_http_frame_method_impl(
    const VjHttpRequestFrame* frame) {
    if (!frame) return native_make_string_impl("", 0);
    return native_make_string_impl(frame->method.data, frame->method.size);
}

VjNativeString* native_net_http_frame_path_impl(
    const VjHttpRequestFrame* frame) {
    if (!frame) return native_make_string_impl("", 0);
    if (frame->uri.data && frame->uri.size > 0) {
        std::string_view const uri(frame->uri.data, frame->uri.size);
        size_t const query = uri.find('?');
        if (query == std::string_view::npos && uri.front() == '/') {
            return native_make_string_impl(uri.data(), uri.size());
        }
    }
    std::string path(frame->uri.data ? frame->uri.data : "", frame->uri.size);
    size_t const query = path.find('?');
    if (query != std::string::npos) path.resize(query);
    if (path.empty()) path = "/";
    if (path.front() != '/') path.insert(path.begin(), '/');
    return native_make_string_impl(path.data(), path.size());
}

static VjHttpBorrowedSlice native_net_http_frame_header_slice_impl(
    const VjHttpRequestFrame* frame, const char* name, size_t name_len) {
    if (!frame || !name || name_len == 0) return {};
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (native_case_insensitive_equals(header.name.data, header.name.size,
                                           name, name_len)) {
            return header.value;
        }
    }
    return {};
}

VjNativeString* native_net_http_frame_header_impl(
    const VjHttpRequestFrame* frame, const VjNativeString* name) {
    if (!frame || !name || name->length == 0) return native_make_string_impl("", 0);
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (native_case_insensitive_equals(header.name.data, header.name.size,
                                           name->chars, static_cast<size_t>(name->length))) {
            return native_make_string_impl(header.value.data, header.value.size);
        }
    }
    return native_make_string_impl("", 0);
}

static VjNativeString* native_http_frame_request_id_impl(
    const VjHttpRequestFrame* frame) {
    if (!frame) return native_make_string_impl("", 0);

    VjHttpBorrowedSlice value = native_net_http_frame_header_slice_impl(
        frame, "x-request-id", 12);
    if (value.size != 0) return native_make_string_impl(value.data, value.size);

    value = native_net_http_frame_header_slice_impl(
        frame, "x-correlation-id", 16);
    if (value.size != 0) return native_make_string_impl(value.data, value.size);

    std::string fallback = "req-" + std::to_string(frame->connection_id) + "-" +
                           std::to_string(frame->server_id);
    return native_make_string_impl(fallback.data(), fallback.size());
}

bool native_net_http_frame_header_has_trimmed_text_impl(
    const VjHttpRequestFrame* frame, const VjNativeString* name) {
    if (!frame || !name || name->length < 0) return false;
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (!native_case_insensitive_equals(header.name.data, header.name.size,
                                            name->chars, static_cast<size_t>(name->length))) {
            continue;
        }
        if (header.value.size == 0 || !header.value.data) return false;
        size_t start = 0;
        size_t end = header.value.size;
        while (start < end && std::isspace(
                   static_cast<unsigned char>(header.value.data[start]))) {
            ++start;
        }
        while (end > start && std::isspace(
                   static_cast<unsigned char>(header.value.data[end - 1]))) {
            --end;
        }
        return start < end;
    }
    return false;
}

bool native_net_http_frame_header_equals_impl(
    const VjHttpRequestFrame* frame, const char* name, int64_t name_len,
    const char* expected, int64_t expected_len) {
    if (!frame || !name || name_len < 0 || !expected || expected_len < 0) return false;
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (native_case_insensitive_equals(header.name.data, header.name.size,
                                           name, static_cast<size_t>(name_len)) &&
            header.value.size == static_cast<size_t>(expected_len) &&
            (expected_len == 0 || std::memcmp(header.value.data, expected,
                                              static_cast<size_t>(expected_len)) == 0)) {
            return true;
        }
    }
    return false;
}

VjNativeString* native_net_http_frame_body_impl(
    const VjHttpRequestFrame* frame) {
    if (!frame) return native_make_string_impl("", 0);
    return native_make_string_impl(frame->body.data, frame->body.size);
}

int64_t native_net_http_frame_body_length_impl(const VjHttpRequestFrame* frame) {
    return frame ? static_cast<int64_t>(frame->body.size) : 0;
}

bool native_net_http_response_text_impl(
    VjHttpResponseSink* sink, int64_t status,
    const VjNativeString* headers, const VjNativeString* body) {
    if (!sink || status < 100 || status > 999) return false;
    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers ? headers->chars : nullptr,
                      headers ? static_cast<size_t>(headers->length) : 0};
    commit.body = {body ? body->chars : nullptr,
                   body ? static_cast<size_t>(body->length) : 0};
    return sink->commit(commit);
}

static bool native_slice_contains_ci(const char* data, size_t data_len,
                                     const char* needle) {
    if (!data || !needle) return false;
    size_t const needle_len = std::strlen(needle);
    if (needle_len == 0 || needle_len > data_len) return false;
    for (size_t start = 0; start + needle_len <= data_len; ++start) {
        bool match = true;
        for (size_t index = 0; index < needle_len; ++index) {
            if (std::tolower(static_cast<unsigned char>(data[start + index])) !=
                std::tolower(static_cast<unsigned char>(needle[index]))) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

static bool native_body_looks_like_json(const VjHttpBorrowedSlice& body) {
    size_t index = 0;
    while (index < body.size && std::isspace(static_cast<unsigned char>(body.data[index]))) {
        ++index;
    }
    if (index == body.size) return false;
    char const first = body.data[index];
    return first == '{' || first == '[' || first == '"' || first == 't' || first == 'f' ||
           first == 'n' || first == '-' || (first >= '0' && first <= '9');
}

static bool native_frame_body_value_is_json(const VjHttpRequestFrame* frame) {
    if (!frame || frame->body.size == 0) return false;
    VjHttpBorrowedSlice content_type{};
    static constexpr char kContentType[] = "content-type";
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (native_case_insensitive_equals(header.name.data, header.name.size,
                                           kContentType, sizeof(kContentType) - 1)) {
            content_type = header.value;
            break;
        }
    }
    if (native_slice_contains_ci(content_type.data, content_type.size, "multipart/form-data") ||
        native_slice_contains_ci(content_type.data, content_type.size,
                                "application/x-www-form-urlencoded") ||
        native_slice_contains_ci(content_type.data, content_type.size, "text/plain") ||
        native_slice_contains_ci(content_type.data, content_type.size,
                                "application/octet-stream")) {
        return false;
    }
    return native_slice_contains_ci(content_type.data, content_type.size, "json") ||
           native_body_looks_like_json(frame->body);
}

static void native_append_json_string(std::string& output, const char* data, size_t size) {
    static constexpr char hex[] = "0123456789abcdef";
    output.push_back('"');
    for (size_t index = 0; index < size; ++index) {
        const unsigned char value = static_cast<unsigned char>(data[index]);
        switch (value) {
            case '"': output.append("\\\""); break;
            case '\\': output.append("\\\\"); break;
            case '\b': output.append("\\b"); break;
            case '\f': output.append("\\f"); break;
            case '\n': output.append("\\n"); break;
            case '\r': output.append("\\r"); break;
            case '\t': output.append("\\t"); break;
            default:
                if (value < 0x20) {
                    output.append("\\u00");
                    output.push_back(hex[value >> 4]);
                    output.push_back(hex[value & 0x0f]);
                } else {
                    output.push_back(static_cast<char>(value));
                }
                break;
        }
    }
    output.push_back('"');
}

bool native_net_http_response_static_impl(
    VjHttpResponseSink* sink, int64_t status,
    const char* headers, size_t headers_len, const char* body, size_t body_len) {
    if (!sink || status < 100 || status > 999) return false;
    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = {body, body_len};
    return sink->commit(commit);
}

bool native_net_http_response_frame_path_text_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len) {
    if (!sink || !frame || status < 100 || status > 999 || !frame->uri.data ||
        frame->uri.size == 0 || frame->uri.data[0] != '/') {
        return false;
    }
    size_t path_len = 0;
    while (path_len < frame->uri.size && frame->uri.data[path_len] != '?') ++path_len;
    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = {frame->uri.data, path_len};
    return sink->commit(commit);
}

bool native_net_http_response_frame_header_text_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const char* name, size_t name_len) {
    if (!sink || !frame || status < 100 || status > 999 || !name || name_len == 0) {
        return false;
    }
    VjHttpBorrowedSlice value{};
    for (size_t index = 0; index < frame->header_count; ++index) {
        const VjHttpBorrowedHeader& header = frame->headers[index];
        if (native_case_insensitive_equals(header.name.data, header.name.size, name, name_len)) {
            value = header.value;
            break;
        }
    }
    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = value;
    return sink->commit(commit);
}

bool native_net_http_response_frame_body_json_string_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const char* body_key, size_t body_key_len,
    const char* prefix, size_t prefix_len, const char* suffix, size_t suffix_len) {
    if (!sink || !frame || status < 100 || status > 999 || !body_key || body_key_len == 0 ||
        !prefix || !suffix) {
        return false;
    }

    const char* value = "";
    size_t value_len = 0;
    yyjson_doc* input = native_frame_body_value_is_json(frame)
        ? yyjson_read(frame->body.data ? frame->body.data : "", frame->body.size, 0)
        : nullptr;
    if (input) {
        yyjson_val* const root = yyjson_doc_get_root(input);
        yyjson_val* const field = root && yyjson_is_obj(root)
            ? yyjson_obj_getn(root, body_key, body_key_len) : nullptr;
        if (field && yyjson_is_str(field)) {
            value = yyjson_get_str(field);
            value_len = yyjson_get_len(field);
        }
    }

    if (input) yyjson_doc_free(input);

    std::string body;
    body.reserve(prefix_len + value_len + suffix_len + 2);
    body.append(prefix, prefix_len);
    native_append_json_string(body, value ? value : "", value_len);
    body.append(suffix, suffix_len);

    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = {body.data(), body.size()};
    return sink->commit(commit);
}

bool native_net_http_response_frame_tail_param_json_string_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const char* prefix, size_t prefix_len,
    const char* suffix, size_t suffix_len) {
    if (!sink || !frame || status < 100 || status > 999 || !prefix || !suffix ||
        !frame->uri.data) {
        return false;
    }
    size_t uri_len = 0;
    while (uri_len < frame->uri.size && frame->uri.data[uri_len] != '?') ++uri_len;
    size_t const slash = std::string_view(frame->uri.data, uri_len).rfind('/');
    if (slash == std::string_view::npos || slash + 1 >= uri_len) return false;
    const char* const value = frame->uri.data + slash + 1;
    size_t const value_len = uri_len - slash - 1;

    std::string body;
    body.reserve(prefix_len + value_len + suffix_len + 2);
    body.append(prefix, prefix_len);
    native_append_json_string(body, value, value_len);
    body.append(suffix, suffix_len);

    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = {body.data(), body.size()};
    return sink->commit(commit);
}

static bool native_net_http_response_frame_json_plan_with_policy_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const VjHttpJsonFieldPlan* fields,
    size_t field_count, bool apply_api_transport_headers) {
    static constexpr size_t max_field_count = 256;
    if (!sink || !frame || status < 100 || status > 999 || !fields ||
        field_count == 0 || field_count > max_field_count) {
        return false;
    }

    yyjson_doc* input = nullptr;
    bool input_attempted = false;
    bool valid = true;
    std::string body;
    std::string query_value;
    std::string typed_body_value;
    body.reserve(field_count * 16);
    body.push_back('{');
    for (size_t index = 0; index < field_count && valid; ++index) {
        const VjHttpJsonFieldPlan& field = fields[index];
        if (!field.output_key || field.output_key_size == 0 ||
            field.output_key_size > SIZE_MAX || field.source_key_size > SIZE_MAX) {
            valid = false;
            break;
        }
        if (field.source == VjHttpJsonValueSource::literal &&
            !field.source_key && field.source_key_size != 0) {
            valid = false;
            break;
        }

        VjHttpBorrowedSlice value{};
        switch (field.source) {
            case VjHttpJsonValueSource::literal:
                value = {field.source_key, static_cast<size_t>(field.source_key_size)};
                break;
            case VjHttpJsonValueSource::body_string: {
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                if (!input_attempted) {
                    input_attempted = true;
                    input = native_frame_body_value_is_json(frame)
                        ? yyjson_read(frame->body.data ? frame->body.data : "",
                                      frame->body.size, 0)
                        : nullptr;
                }
                yyjson_val* const root = input ? yyjson_doc_get_root(input) : nullptr;
                yyjson_val* const body_field = root && yyjson_is_obj(root)
                    ? yyjson_obj_getn(root, field.source_key,
                                      static_cast<size_t>(field.source_key_size))
                    : nullptr;
                if (body_field && yyjson_is_str(body_field)) {
                    value = {yyjson_get_str(body_field), yyjson_get_len(body_field)};
                }
                break;
            }
            case VjHttpJsonValueSource::body_integer:
            case VjHttpJsonValueSource::body_boolean: {
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                if (!input_attempted) {
                    input_attempted = true;
                    input = native_frame_body_value_is_json(frame)
                        ? yyjson_read(frame->body.data ? frame->body.data : "",
                                      frame->body.size, 0)
                        : nullptr;
                }
                yyjson_val* const root = input ? yyjson_doc_get_root(input) : nullptr;
                yyjson_val* const body_field = root && yyjson_is_obj(root)
                    ? yyjson_obj_getn(root, field.source_key,
                                      static_cast<size_t>(field.source_key_size))
                    : nullptr;
                typed_body_value.clear();
                if (field.source == VjHttpJsonValueSource::body_integer) {
                    if (body_field && yyjson_is_num(body_field)) {
                        double const number = yyjson_get_num(body_field);
                        double integral = 0.0;
                        if (std::modf(number, &integral) == 0.0 &&
                            integral >= -(double)(INT64_C(1) << 47) &&
                            integral < (double)(INT64_C(1) << 47)) {
                            typed_body_value = std::to_string(static_cast<int64_t>(integral));
                        }
                    }
                    if (typed_body_value.empty()) typed_body_value = "0";
                } else {
                    typed_body_value = body_field && yyjson_is_bool(body_field) &&
                            yyjson_get_bool(body_field) ? "true" : "false";
                }
                value = {typed_body_value.data(), typed_body_value.size()};
                break;
            }
            case VjHttpJsonValueSource::tail_parameter: {
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                for (size_t param_index = 0; param_index < frame->route_param_count;
                     ++param_index) {
                    const VjHttpBorrowedRouteParam& param = frame->route_params[param_index];
                    if (param.name.size == field.source_key_size && param.name.data &&
                        std::memcmp(param.name.data, field.source_key, param.name.size) == 0) {
                        value = param.value;
                        break;
                    }
                }
                break;
            }
            case VjHttpJsonValueSource::path: {
                if (!frame->uri.data) break;
                size_t path_len = 0;
                while (path_len < frame->uri.size && frame->uri.data[path_len] != '?') ++path_len;
                value = {frame->uri.data, path_len};
                break;
            }
            case VjHttpJsonValueSource::header:
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                for (size_t header_index = 0; header_index < frame->header_count;
                     ++header_index) {
                    const VjHttpBorrowedHeader& header = frame->headers[header_index];
                    if (native_case_insensitive_equals(
                            header.name.data, header.name.size, field.source_key,
                            static_cast<size_t>(field.source_key_size))) {
                        value = header.value;
                        break;
                    }
                }
                break;
            case VjHttpJsonValueSource::query_parameter: {
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                query_value.clear();
                std::string_view query(frame->query.data ? frame->query.data : "",
                                       frame->query.size);
                if (query.empty()) {
                    std::string_view const uri(frame->uri.data ? frame->uri.data : "",
                                               frame->uri.size);
                    size_t const question = uri.find('?');
                    if (question != std::string_view::npos) {
                        query = uri.substr(question + 1);
                    }
                }
                size_t offset = 0;
                while (offset <= query.size()) {
                    size_t const amp = query.find('&', offset);
                    size_t const end = amp == std::string_view::npos ? query.size() : amp;
                    if (end > offset) {
                        size_t const equal = query.find('=', offset);
                        bool const has_equal = equal != std::string_view::npos && equal < end;
                        size_t const name_end = has_equal ? equal : end;
                        std::string const name = native_http_decode_component(
                            query.data() + offset, name_end - offset);
                        if (name == std::string_view(field.source_key,
                                                     static_cast<size_t>(field.source_key_size))) {
                            size_t const value_start = has_equal ? equal + 1 : end;
                            query_value = native_http_decode_component(
                                query.data() + value_start, end - value_start);
                        }
                    }
                    if (amp == std::string_view::npos) break;
                    offset = amp + 1;
                }
                value = {query_value.data(), query_value.size()};
                break;
            }
            case VjHttpJsonValueSource::request_id: {
                std::string request_id;
                for (size_t header_index = 0; header_index < frame->header_count;
                     ++header_index) {
                    const VjHttpBorrowedHeader& header = frame->headers[header_index];
                    if (native_case_insensitive_equals(header.name.data, header.name.size,
                                                        "x-request-id", 12) &&
                        header.value.size != 0) {
                        value = header.value;
                        break;
                    }
                }
                if (value.data == nullptr || value.size == 0) {
                    for (size_t header_index = 0; header_index < frame->header_count;
                         ++header_index) {
                        const VjHttpBorrowedHeader& header = frame->headers[header_index];
                        if (native_case_insensitive_equals(header.name.data, header.name.size,
                                                            "x-correlation-id", 16) &&
                            header.value.size != 0) {
                            value = header.value;
                            break;
                        }
                    }
                }
                if (value.data == nullptr || value.size == 0) {
                    request_id = "req-" + std::to_string(frame->connection_id) + "-" +
                        std::to_string(frame->server_id);
                    value = {request_id.data(), request_id.size()};
                }
                break;
            }
            case VjHttpJsonValueSource::body:
                value = frame->body;
                break;
            case VjHttpJsonValueSource::cookie: {
                if (!field.source_key || field.source_key_size == 0) {
                    valid = false;
                    break;
                }
                std::string cookie_value;
                for (size_t header_index = 0; header_index < frame->header_count;
                     ++header_index) {
                    const VjHttpBorrowedHeader& header = frame->headers[header_index];
                    if (!native_case_insensitive_equals(header.name.data, header.name.size,
                                                        "cookie", 6)) {
                        continue;
                    }
                    std::string_view remaining(header.value.data ? header.value.data : "",
                                               header.value.size);
                    while (!remaining.empty()) {
                        size_t const separator = remaining.find(';');
                        std::string_view segment = separator == std::string_view::npos
                            ? remaining : remaining.substr(0, separator);
                        size_t start = 0;
                        while (start < segment.size() &&
                               std::isspace(static_cast<unsigned char>(segment[start]))) ++start;
                        size_t end = segment.size();
                        while (end > start &&
                               std::isspace(static_cast<unsigned char>(segment[end - 1]))) --end;
                        segment = segment.substr(start, end - start);
                        size_t const equal = segment.find('=');
                        if (equal != std::string_view::npos && equal > 0) {
                            std::string_view name = segment.substr(0, equal);
                            size_t name_start = 0;
                            while (name_start < name.size() &&
                                   std::isspace(static_cast<unsigned char>(name[name_start]))) ++name_start;
                            size_t name_end = name.size();
                            while (name_end > name_start &&
                                   std::isspace(static_cast<unsigned char>(name[name_end - 1]))) --name_end;
                            name = name.substr(name_start, name_end - name_start);
                            if (name == std::string_view(field.source_key,
                                                         static_cast<size_t>(field.source_key_size))) {
                                std::string_view raw = segment.substr(equal + 1);
                                while (!raw.empty() &&
                                       std::isspace(static_cast<unsigned char>(raw.front()))) raw.remove_prefix(1);
                                while (!raw.empty() &&
                                       std::isspace(static_cast<unsigned char>(raw.back()))) raw.remove_suffix(1);
                                cookie_value = native_http_decode_component(raw.data(), raw.size());
                            }
                        }
                        if (separator == std::string_view::npos) break;
                        remaining.remove_prefix(separator + 1);
                    }
                }
                value = {cookie_value.data(), cookie_value.size()};
                break;
            }
            case VjHttpJsonValueSource::method:
                value = frame->method;
                break;
            case VjHttpJsonValueSource::integer_literal:
            case VjHttpJsonValueSource::boolean_literal:
                break;
            default:
                valid = false;
                break;
        }
        if (!valid) break;

        const char* const value_data = value.data ? value.data : "";
        if (index != 0) body.push_back(',');
        native_append_json_string(body, field.output_key,
                                  static_cast<size_t>(field.output_key_size));
        body.push_back(':');
        if (field.source == VjHttpJsonValueSource::integer_literal ||
            field.source == VjHttpJsonValueSource::boolean_literal) {
            if (!field.source_key || field.source_key_size == 0) {
                valid = false;
                break;
            }
            body.append(field.source_key, static_cast<size_t>(field.source_key_size));
        } else if (field.source == VjHttpJsonValueSource::body_integer ||
                   field.source == VjHttpJsonValueSource::body_boolean) {
            body.append(value_data, value.size);
        } else {
            native_append_json_string(body, value_data, value.size);
        }
    }

    if (input) yyjson_doc_free(input);
    if (!valid) {
        return false;
    }
    body.push_back('}');

    VjHttpResponseCommit commit{};
    commit.status = static_cast<int32_t>(status);
    commit.headers = {headers, headers_len};
    commit.body = {body.data(), body.size()};
    commit.apply_api_transport_headers = apply_api_transport_headers;
    bool const committed = sink->commit(commit);
    return committed;
}

bool native_net_http_response_frame_json_plan_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const VjHttpJsonFieldPlan* fields,
    size_t field_count) {
    return native_net_http_response_frame_json_plan_with_policy_impl(
        sink, frame, status, headers, headers_len, fields, field_count, false);
}

bool native_net_http_response_frame_json_plan_with_api_headers_impl(
    VjHttpResponseSink* sink, const VjHttpRequestFrame* frame, int64_t status,
    const char* headers, size_t headers_len, const VjHttpJsonFieldPlan* fields,
    size_t field_count) {
    return native_net_http_response_frame_json_plan_with_policy_impl(
        sink, frame, status, headers, headers_len, fields, field_count, true);
}

namespace {
std::mutex& native_http_auto_handler_lock() {
    static std::mutex lock;
    return lock;
}

std::unordered_map<uintptr_t, NativeHttpAutoHandler>& native_http_auto_handlers() {
    static std::unordered_map<uintptr_t, NativeHttpAutoHandler> handlers;
    return handlers;
}

std::unordered_set<uintptr_t>& native_http_closure_frame_handlers() {
    static std::unordered_set<uintptr_t> handlers;
    return handlers;
}

std::atomic<uint64_t>& native_http_auto_handler_generation() {
    static std::atomic<uint64_t> generation{1};
    return generation;
}

std::unordered_map<uintptr_t, NativeHttpMiddlewareHandler>& native_http_middleware_handlers() {
    static std::unordered_map<uintptr_t, NativeHttpMiddlewareHandler> handlers;
    return handlers;
}
}

void native_net_register_http_auto_handler_impl(void* ordinary_handler, void* frame_handler,
                                                int64_t kind, const char* tail_param_name,
                                                size_t tail_param_name_len) {
    if (!ordinary_handler || !frame_handler) return;
    native_net_register_linked_metadata();
    uint32_t const request_shape_id = native_net_type_id_by_name(
        "Request", "std.httpTypes");
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    NativeHttpAutoHandler value{};
    value.ordinary_handler = ordinary_handler;
    value.frame_handler = frame_handler;
    value.request_shape_id = request_shape_id;
    if (kind == static_cast<int64_t>(NativeHttpAutoHandlerKind::tail_param_json_string)) {
        value.kind = NativeHttpAutoHandlerKind::tail_param_json_string;
    } else {
        value.kind = NativeHttpAutoHandlerKind::generic;
    }
    if (value.kind == NativeHttpAutoHandlerKind::tail_param_json_string && tail_param_name &&
        tail_param_name_len != 0) {
        value.tail_param_name.assign(tail_param_name, tail_param_name_len);
    }
    uintptr_t const key = reinterpret_cast<uintptr_t>(ordinary_handler);
    native_http_auto_handlers()[key] = value;
    native_http_auto_handler_generation().fetch_add(1, std::memory_order_release);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] auto-handler register key=%p frame=%p kind=%lld shape=%u\n",
                     ordinary_handler, frame_handler, static_cast<long long>(kind),
                     request_shape_id);
    }
}

void native_net_register_http_closure_frame_handler_impl(void* closure_target) {
    if (!closure_target) return;
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    native_http_closure_frame_handlers().insert(reinterpret_cast<uintptr_t>(closure_target));
    native_http_auto_handler_generation().fetch_add(1, std::memory_order_release);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] closure-frame register target=%p\n",
                     closure_target);
    }
}

void* native_net_find_http_closure_frame_handler_target_impl(int64_t handler_bits) {
    constexpr uint64_t kQnan = UINT64_C(0x7FF8000000000000);
    constexpr uint64_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
    constexpr uint64_t kTagMask = UINT64_C(0x0007000000000000);
    constexpr uint64_t kClosureTag = UINT64_C(0x0007000000000000);
    constexpr uint64_t kPayloadMask = UINT64_C(0x0000FFFFFFFFFFFF);
    uint64_t const raw = static_cast<uint64_t>(handler_bits);
    if ((raw & (kQnanTagMask | kTagMask)) != (kQnan | kClosureTag)) return nullptr;
    void* const closure = reinterpret_cast<void*>(static_cast<uintptr_t>(raw & kPayloadMask));
    void* target = nullptr;
    const int64_t* captures = nullptr;
    int64_t capture_count = 0;
    if (!native_closure_env_capture_info_impl(closure, &target, &captures, &capture_count) ||
        !target) {
        return nullptr;
    }
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    bool const found = native_http_closure_frame_handlers().find(
        reinterpret_cast<uintptr_t>(target)) != native_http_closure_frame_handlers().end();
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr,
                     "[VJ_ROUTE_PLAN] closure-frame lookup raw=0x%llx target=%p found=%d captures=%lld\n",
                     static_cast<unsigned long long>(raw), target, found ? 1 : 0,
                     static_cast<long long>(capture_count));
    }
    return found ? target : nullptr;
}

NativeHttpAutoHandler native_net_find_http_auto_handler_impl(int64_t handler_bits) {
    constexpr uint64_t kQnan = UINT64_C(0x7FF8000000000000);
    constexpr uint64_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
    constexpr uint64_t kTagMask = UINT64_C(0x0007000000000000);
    constexpr uint64_t kFunctionTag = UINT64_C(0x0006000000000000);
    constexpr uint64_t kPayloadMask = UINT64_C(0x0000FFFFFFFFFFFF);
    uint64_t const raw = static_cast<uint64_t>(handler_bits);
    if ((raw & (kQnanTagMask | kTagMask)) != (kQnan | kFunctionTag)) return {};
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    uintptr_t const key = static_cast<uintptr_t>(raw & kPayloadMask);
    auto const found = native_http_auto_handlers().find(key);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr,
                     "[VJ_ROUTE_PLAN] auto-handler lookup raw=0x%llx key=%p found=%d\n",
                     static_cast<unsigned long long>(raw), reinterpret_cast<void*>(key),
                     found != native_http_auto_handlers().end() ? 1 : 0);
    }
    return found == native_http_auto_handlers().end() ? NativeHttpAutoHandler{} : found->second;
}

uint64_t native_net_http_auto_handler_generation_impl() {
    return native_http_auto_handler_generation().load(std::memory_order_acquire);
}

bool native_net_http_route_plan_generation_stale_impl(
    bool generation_tracked, uint64_t auto_handler_generation,
    uint64_t type_metadata_generation) {
    if (!generation_tracked) return false;
    return auto_handler_generation != native_net_http_auto_handler_generation_impl() ||
           type_metadata_generation != native_net_type_metadata_generation();
}

void native_net_register_http_middleware_handler_impl(
    void* ordinary_handler, void* frame_handler, int64_t decision,
    int64_t error_status, const char* error_message, size_t error_message_len) {
    if (!ordinary_handler || !frame_handler) return;
    if (decision < static_cast<int64_t>(VjHttpMiddlewareDecision::continue_request) ||
        decision > static_cast<int64_t>(VjHttpMiddlewareDecision::pending)) {
        return;
    }
    native_net_register_linked_metadata();
    uint32_t const request_shape_id = native_net_type_id_by_name(
        "Request", "std.httpTypes");
    NativeHttpMiddlewareHandler value{};
    value.frame_handler = frame_handler;
    value.request_shape_id = request_shape_id;
    value.static_decision = static_cast<VjHttpMiddlewareDecision>(decision);
    value.error_status = error_status;
    if (error_message && error_message_len != 0) {
        value.error_message.assign(error_message, error_message_len);
    }
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    native_http_middleware_handlers()[reinterpret_cast<uintptr_t>(ordinary_handler)] =
        std::move(value);
    // Route plans capture this generation for every compiler-owned HTTP
    // sidecar. Middleware registration is mutable too; advance the same
    // invalidation clock so an already-built plan cannot retain stale
    // middleware metadata or error-dispatch ownership.
    native_http_auto_handler_generation().fetch_add(1, std::memory_order_release);
}

void native_net_register_http_error_handler_impl(
    void* ordinary_handler, void* error_frame_handler) {
    if (!ordinary_handler || !error_frame_handler) return;
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    NativeHttpMiddlewareHandler& value =
        native_http_middleware_handlers()[reinterpret_cast<uintptr_t>(ordinary_handler)];
    value.error_frame_handler = error_frame_handler;
    // Error-frame ownership is part of the sidecar observed by the listener
    // loop. A late registration must force the immutable route plan to be
    // rebuilt before it dispatches another request.
    native_http_auto_handler_generation().fetch_add(1, std::memory_order_release);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] error-handler register ordinary=%p frame=%p\n",
                     ordinary_handler, error_frame_handler);
    }
}

NativeHttpMiddlewareHandler native_net_find_http_middleware_handler_impl(
    int64_t handler_bits) {
    constexpr uint64_t kQnan = UINT64_C(0x7FF8000000000000);
    constexpr uint64_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
    constexpr uint64_t kTagMask = UINT64_C(0x0007000000000000);
    constexpr uint64_t kFunctionTag = UINT64_C(0x0006000000000000);
    constexpr uint64_t kPayloadMask = UINT64_C(0x0000FFFFFFFFFFFF);
    uint64_t const raw = static_cast<uint64_t>(handler_bits);
    if ((raw & (kQnanTagMask | kTagMask)) != (kQnan | kFunctionTag)) return {};
    std::lock_guard<std::mutex> const guard(native_http_auto_handler_lock());
    auto const found = native_http_middleware_handlers().find(
        static_cast<uintptr_t>(raw & kPayloadMask));
    return found == native_http_middleware_handlers().end()
        ? NativeHttpMiddlewareHandler{} : found->second;
}

}  // namespace vj::runtime

// Opt-in end-to-end HTTP timing.  This is deliberately disabled by default:
// it is a diagnostic boundary, not a production metrics path, and must not
// perturb the normal benchmark or test lanes.
struct NativeHttpProfileSample {
    uint64_t key = 0;
    std::chrono::steady_clock::time_point poll_start;
    std::chrono::steady_clock::time_point request_dequeued;
    std::chrono::steady_clock::time_point callback_start;
    uint64_t owner_cpu_ns = 0;
    bool owner_cpu_measured = false;
    uint64_t owner_dispatch_cpu_ns = 0;
    bool owner_dispatch_cpu_measured = false;
    uint64_t owner_checkpoint_cpu_ns = 0;
    bool owner_checkpoint_cpu_measured = false;
    uint64_t owner_materialization_cpu_ns = 0;
    bool owner_materialization_cpu_measured = false;
    bool callback_path = false;
    bool active = false;
};

static constexpr uint64_t kNativeHttpProfileSampleMask = 63;
static constexpr size_t kNativeHttpProfileSampleCapacity = 256;
static constexpr size_t kNativeHttpProfileCpuScopeCapacity = 32;
static constexpr size_t kNativeHttpProfileNoSample = SIZE_MAX;
// Fixed microsecond buckets keep percentile diagnostics bounded and avoid
// per-request allocation or file I/O. The final bucket captures longer spans.
static constexpr size_t kNativeHttpProfileLatencyBucketCount = 4097;

static bool native_http_profile_thread_cpu_time_ns(uint64_t* out_ns) noexcept {
    if (!out_ns) return false;
#if defined(__APPLE__)
    struct CurrentMachThreadPort final {
        mach_port_t value = mach_thread_self();
        ~CurrentMachThreadPort() {
            if (value != MACH_PORT_NULL) {
                (void)mach_port_deallocate(mach_task_self(), value);
            }
        }
    };
    static thread_local CurrentMachThreadPort const current_thread;
    if (current_thread.value == MACH_PORT_NULL) return false;
    thread_basic_info_data_t info{};
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(current_thread.value, THREAD_BASIC_INFO,
                    reinterpret_cast<thread_info_t>(&info), &count) != KERN_SUCCESS) {
        return false;
    }
    uint64_t const user_ns =
        static_cast<uint64_t>(info.user_time.seconds) * UINT64_C(1000000000) +
        static_cast<uint64_t>(info.user_time.microseconds) * UINT64_C(1000);
    uint64_t const system_ns =
        static_cast<uint64_t>(info.system_time.seconds) * UINT64_C(1000000000) +
        static_cast<uint64_t>(info.system_time.microseconds) * UINT64_C(1000);
    *out_ns = user_ns + system_ns;
    return true;
#elif defined(__linux__)
    timespec value{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &value) != 0) return false;
    *out_ns = static_cast<uint64_t>(value.tv_sec) * UINT64_C(1000000000) +
              static_cast<uint64_t>(value.tv_nsec);
    return true;
#else
    return false;
#endif
}

static void native_http_profile_report();
static std::atomic<bool> g_native_http_profile_reported{false};

static bool native_http_profile_enabled() {
    const auto& diagnostics = ::vj::runtime::runtime_diagnostic_config();
    return diagnostics.http_profile_enabled || diagnostics.http_stage_profile_enabled;
}

static uint64_t native_http_profile_key(int64_t server_id, int64_t conn_id) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(server_id)) << 32) |
           static_cast<uint32_t>(conn_id);
}

struct NativeHttpProfileStats {
    // Counters are relaxed atomics so opt-in attribution never serializes
    // otherwise independent owner or worker threads.
    std::atomic<uint64_t> count{0};
    std::atomic<uint64_t> transport_boxed_cache_hits{0};
    std::atomic<uint64_t> transport_boxed_cache_misses{0};
    std::atomic<uint64_t> request_path_boxed_cache_hits{0};
    std::atomic<uint64_t> request_path_boxed_cache_misses{0};
    std::atomic<uint64_t> request_query_boxed_cache_hits{0};
    std::atomic<uint64_t> request_query_boxed_cache_misses{0};
    std::atomic<uint64_t> request_method_boxed_cache_hits{0};
    std::atomic<uint64_t> request_method_boxed_cache_misses{0};
    std::atomic<uint64_t> request_route_path_boxed_cache_hits{0};
    std::atomic<uint64_t> request_route_path_boxed_cache_misses{0};
    std::atomic<uint64_t> request_original_url_boxed_cache_hits{0};
    std::atomic<uint64_t> request_original_url_boxed_cache_misses{0};
    std::atomic<uint64_t> request_base_url_boxed_cache_hits{0};
    std::atomic<uint64_t> request_base_url_boxed_cache_misses{0};
    std::atomic<uint64_t> route_plan_hits{0};
    std::atomic<uint64_t> route_plan_refreshes{0};
    std::atomic<uint64_t> route_feedback_samples{0};
    std::atomic<uint64_t> route_feedback_promotions{0};
    std::atomic<uint64_t> borrowed_frame_entries{0};
    std::atomic<uint64_t> managed_aggregate_entries{0};
    std::atomic<uint64_t> dynamic_boundary_entries{0};
    std::atomic<uint64_t> managed_value_materializations{0};
    std::atomic<uint64_t> managed_middleware_calls{0};
    std::atomic<uint64_t> managed_handler_calls{0};
    std::atomic<uint64_t> deopt_reconstructions{0};
    std::atomic<uint64_t> owner_transport_polls{0};
    std::atomic<uint64_t> owner_checkpoint_runs{0};
    std::atomic<uint64_t> owner_uv_pumps{0};
    std::atomic<double> owner_transport_poll_sum_ms{0.0};
    std::atomic<double> owner_checkpoint_sum_ms{0.0};
    std::atomic<double> owner_uv_pump_sum_ms{0.0};
    std::atomic<double> owner_poll_wait_sum_ms{0.0};
    std::atomic<double> dequeue_to_commit_sum_ms{0.0};
    std::atomic<uint64_t> callback_count{0};
    std::atomic<double> callback_to_commit_sum_ms{0.0};
    std::atomic<double> transport_submit_sum_ms{0.0};
    std::atomic<uint64_t> poll_count{0};
    std::atomic<double> poll_start_to_submit_sum_ms{0.0};
    std::atomic<double> dequeue_to_commit_max_ms{0.0};
    std::atomic<double> callback_to_commit_max_ms{0.0};
    std::atomic<double> poll_start_to_submit_max_ms{0.0};
    std::array<std::atomic<uint64_t>, kNativeHttpProfileLatencyBucketCount>
        request_span_latency_us{};
    std::atomic<uint64_t> owner_cpu_sample_count{0};
    std::atomic<uint64_t> owner_cpu_total_ns{0};
    std::atomic<uint64_t> owner_cpu_clock_failures{0};
    std::atomic<uint64_t> owner_cpu_scope_errors{0};
    std::atomic<uint64_t> owner_dispatch_cpu_sample_count{0};
    std::atomic<uint64_t> owner_dispatch_cpu_total_ns{0};
    std::atomic<uint64_t> owner_checkpoint_cpu_sample_count{0};
    std::atomic<uint64_t> owner_checkpoint_cpu_total_ns{0};
    std::atomic<uint64_t> owner_materialization_cpu_sample_count{0};
    std::atomic<uint64_t> owner_materialization_cpu_total_ns{0};
    std::atomic<size_t> returned_roots_last{0};
    std::atomic<size_t> returned_roots_max{0};
    std::atomic<size_t> boxed_objects_last{0};
    std::atomic<size_t> boxed_objects_max{0};
    std::atomic<size_t> stored_roots_last{0};
    std::atomic<size_t> stored_roots_max{0};
    std::atomic<size_t> scope_end_calls_last{0};
    std::atomic<size_t> scope_released_roots_last{0};
    std::atomic<size_t> scope_destroyed_boxed_last{0};
    std::atomic<size_t> scope_destroyed_arrays_last{0};
    std::atomic<size_t> scope_destroyed_objects_last{0};
    std::atomic<size_t> scope_promoted_boxed_last{0};
    std::atomic<size_t> scope_escaped_arrays_last{0};
    std::atomic<size_t> scope_escaped_objects_last{0};
    std::atomic<size_t> scope_recycled_arrays_last{0};
    std::atomic<size_t> scope_recycled_objects_last{0};
    std::atomic<size_t> scope_reused_arrays_last{0};
    std::atomic<size_t> scope_reused_objects_last{0};
    std::atomic<size_t> scope_direct_array_consumptions_last{0};
};

struct NativeHttpProfileSnapshot {
    uint64_t count = 0;
    uint64_t transport_boxed_cache_hits = 0;
    uint64_t transport_boxed_cache_misses = 0;
    uint64_t request_path_boxed_cache_hits = 0;
    uint64_t request_path_boxed_cache_misses = 0;
    uint64_t request_query_boxed_cache_hits = 0;
    uint64_t request_query_boxed_cache_misses = 0;
    uint64_t request_method_boxed_cache_hits = 0;
    uint64_t request_method_boxed_cache_misses = 0;
    uint64_t request_route_path_boxed_cache_hits = 0;
    uint64_t request_route_path_boxed_cache_misses = 0;
    uint64_t request_original_url_boxed_cache_hits = 0;
    uint64_t request_original_url_boxed_cache_misses = 0;
    uint64_t request_base_url_boxed_cache_hits = 0;
    uint64_t request_base_url_boxed_cache_misses = 0;
    uint64_t route_plan_hits = 0;
    uint64_t route_plan_refreshes = 0;
    uint64_t route_feedback_samples = 0;
    uint64_t route_feedback_promotions = 0;
    uint64_t borrowed_frame_entries = 0;
    uint64_t managed_aggregate_entries = 0;
    uint64_t dynamic_boundary_entries = 0;
    uint64_t managed_value_materializations = 0;
    uint64_t managed_middleware_calls = 0;
    uint64_t managed_handler_calls = 0;
    uint64_t deopt_reconstructions = 0;
    uint64_t owner_transport_polls = 0;
    uint64_t owner_checkpoint_runs = 0;
        uint64_t owner_uv_pumps = 0;
    double owner_transport_poll_sum_ms = 0.0;
    double owner_checkpoint_sum_ms = 0.0;
    double owner_uv_pump_sum_ms = 0.0;
    double owner_poll_wait_sum_ms = 0.0;
    double dequeue_to_commit_sum_ms = 0.0;
    uint64_t callback_count = 0;
    double callback_to_commit_sum_ms = 0.0;
    double transport_submit_sum_ms = 0.0;
    uint64_t poll_count = 0;
    double poll_start_to_submit_sum_ms = 0.0;
    double dequeue_to_commit_max_ms = 0.0;
    double callback_to_commit_max_ms = 0.0;
    double poll_start_to_submit_max_ms = 0.0;
    uint64_t owner_cpu_sample_count = 0;
    uint64_t owner_cpu_total_ns = 0;
    uint64_t owner_cpu_clock_failures = 0;
    uint64_t owner_cpu_scope_errors = 0;
    uint64_t owner_dispatch_cpu_sample_count = 0;
    uint64_t owner_dispatch_cpu_total_ns = 0;
    uint64_t owner_checkpoint_cpu_sample_count = 0;
    uint64_t owner_checkpoint_cpu_total_ns = 0;
    uint64_t owner_materialization_cpu_sample_count = 0;
    uint64_t owner_materialization_cpu_total_ns = 0;
    size_t returned_roots_last = 0;
    size_t returned_roots_max = 0;
    size_t boxed_objects_last = 0;
    size_t boxed_objects_max = 0;
    size_t stored_roots_last = 0;
    size_t stored_roots_max = 0;
    size_t scope_end_calls_last = 0;
    size_t scope_released_roots_last = 0;
    size_t scope_destroyed_boxed_last = 0;
    size_t scope_destroyed_arrays_last = 0;
    size_t scope_destroyed_objects_last = 0;
    size_t scope_promoted_boxed_last = 0;
    size_t scope_escaped_arrays_last = 0;
    size_t scope_escaped_objects_last = 0;
    size_t scope_recycled_arrays_last = 0;
    size_t scope_recycled_objects_last = 0;
    size_t scope_reused_arrays_last = 0;
    size_t scope_reused_objects_last = 0;
    size_t scope_direct_array_consumptions_last = 0;
};


struct NativeHttpProfileState {
    std::atomic<uint64_t> requests_seen{0};
    std::atomic<uint64_t> sample_drops{0};
    NativeHttpProfileStats stats;
};

// Requests and their response commits stay on one listener/VM owner. Keep
// sampled slots on that owner; completed samples merge through relaxed atomic
// counters without taking a process-wide event lock.
struct NativeHttpProfileOwnerSamples {
    struct CpuScope {
        uint64_t key = 0;
        uint64_t start_cpu_ns = 0;
        size_t sample_index = kNativeHttpProfileNoSample;
        uint32_t nesting = 0;
    };
    struct CpuStageScope {
        uint64_t key = 0;
        uint64_t start_cpu_ns = 0;
        size_t sample_index = kNativeHttpProfileNoSample;
        uint32_t stage = 0;
        bool active = false;
    };
    std::array<NativeHttpProfileSample, kNativeHttpProfileSampleCapacity> samples{};
    std::array<CpuScope, kNativeHttpProfileCpuScopeCapacity> cpu_scopes{};
    size_t cpu_scope_depth = 0;
    CpuStageScope cpu_stage_scope{};
    uint64_t next_request_sequence = 0;
};

static NativeHttpProfileOwnerSamples& native_http_profile_owner_samples() {
    static thread_local NativeHttpProfileOwnerSamples samples;
    return samples;
}

// Keep disabled diagnostics out of process startup. The function-local state
// is constructed only after VJ_HTTP_PROFILE has been enabled and the first
// profile event arrives, matching Node's opt-in diagnostics model.
static NativeHttpProfileState& native_http_profile_state() {
    static NativeHttpProfileState state;
    static const bool report_registered = [] {
        // The benchmark harness may terminate the VJ process through the
        // runtime shutdown path before the backend stop callback reaches the
        // profile reporter. Registering the same report at process exit keeps
        // diagnostics available for both graceful and signal-driven stops.
        std::atexit(native_http_profile_report);
        return true;
    }();
    (void)report_registered;
    return state;
}

enum class NativeHttpProfileBoundary : uint8_t {
    managed_value_materialization,
    managed_middleware_call,
    managed_handler_call,
    deopt_reconstruction,
    borrowed_frame_entry,
    managed_aggregate_entry,
    dynamic_boundary_entry,
};

static void native_http_profile_boundary(NativeHttpProfileBoundary boundary) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    switch (boundary) {
        case NativeHttpProfileBoundary::managed_value_materialization:
            state.stats.managed_value_materializations.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::managed_middleware_call:
            state.stats.managed_middleware_calls.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::managed_handler_call:
            state.stats.managed_handler_calls.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::deopt_reconstruction:
            state.stats.deopt_reconstructions.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::borrowed_frame_entry:
            state.stats.borrowed_frame_entries.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::managed_aggregate_entry:
            state.stats.managed_aggregate_entries.fetch_add(1, std::memory_order_relaxed);
            break;
        case NativeHttpProfileBoundary::dynamic_boundary_entry:
            state.stats.dynamic_boundary_entries.fetch_add(1, std::memory_order_relaxed);
            break;
    }
}

enum class NativeHttpProfileOwnerPhase : uint8_t {
    transport_poll,
    owner_checkpoint,
    uv_pump,
};

static void native_http_profile_owner_phase(
    NativeHttpProfileOwnerPhase phase, double elapsed_ms) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    switch (phase) {
        case NativeHttpProfileOwnerPhase::transport_poll:
            state.stats.owner_transport_polls.fetch_add(1, std::memory_order_relaxed);
            state.stats.owner_transport_poll_sum_ms.fetch_add(elapsed_ms, std::memory_order_relaxed);
            break;
        case NativeHttpProfileOwnerPhase::owner_checkpoint:
            state.stats.owner_checkpoint_runs.fetch_add(1, std::memory_order_relaxed);
            state.stats.owner_checkpoint_sum_ms.fetch_add(elapsed_ms, std::memory_order_relaxed);
            break;
        case NativeHttpProfileOwnerPhase::uv_pump:
            state.stats.owner_uv_pumps.fetch_add(1, std::memory_order_relaxed);
            state.stats.owner_uv_pump_sum_ms.fetch_add(elapsed_ms, std::memory_order_relaxed);
            break;
    }
}

static void native_http_profile_route_plan_hit() {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    state.stats.route_plan_hits.fetch_add(1, std::memory_order_relaxed);
}

static void native_http_profile_route_plan_refresh() {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    state.stats.route_plan_refreshes.fetch_add(1, std::memory_order_relaxed);
}

static void native_http_profile_route_feedback(bool promoted) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    state.stats.route_feedback_samples.fetch_add(1, std::memory_order_relaxed);
    if (promoted) state.stats.route_feedback_promotions.fetch_add(1, std::memory_order_relaxed);
}

static void native_http_profile_transport_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.transport_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.transport_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_path_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_path_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_path_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_query_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_query_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_query_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_method_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_method_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_method_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_route_path_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_route_path_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_route_path_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_original_url_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_original_url_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_original_url_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static void native_http_profile_request_base_url_boxed_cache(bool hit) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    if (hit) {
        state.stats.request_base_url_boxed_cache_hits.fetch_add(1, std::memory_order_relaxed);
    } else {
        state.stats.request_base_url_boxed_cache_misses.fetch_add(1, std::memory_order_relaxed);
    }
}

static size_t native_http_profile_latency_bucket(double elapsed_ms) noexcept {
    if (!(elapsed_ms > 0.0) || !std::isfinite(elapsed_ms)) return 0;
    double const micros = elapsed_ms * 1000.0;
    if (micros >= static_cast<double>(kNativeHttpProfileLatencyBucketCount - 1)) {
        return kNativeHttpProfileLatencyBucketCount - 1;
    }
    return static_cast<size_t>(micros);
}

static void native_http_profile_record_request_span(double elapsed_ms) noexcept {
    NativeHttpProfileState& state = native_http_profile_state();
    state.stats.request_span_latency_us[
        native_http_profile_latency_bucket(elapsed_ms)].fetch_add(
            1, std::memory_order_relaxed);
}

static double native_http_profile_latency_percentile(
    const std::array<std::atomic<uint64_t>, kNativeHttpProfileLatencyBucketCount>& histogram,
    uint64_t sample_count, double percentile) noexcept {
    if (sample_count == 0) return 0.0;
    uint64_t const rank = std::max<uint64_t>(
        1, static_cast<uint64_t>(std::ceil(static_cast<double>(sample_count) * percentile)));
    uint64_t cumulative = 0;
    for (size_t bucket = 0; bucket < histogram.size(); ++bucket) {
        cumulative += histogram[bucket].load(std::memory_order_relaxed);
        if (cumulative >= rank) return static_cast<double>(bucket) / 1000.0;
    }
    return static_cast<double>(histogram.size() - 1) / 1000.0;
}

static void native_http_profile_request_dequeued(int64_t server_id, int64_t conn_id,
                                            std::chrono::steady_clock::time_point poll_start) {
    vj_native_feedback_mark_hot();
    if (!native_http_profile_enabled()) {
        return;
    }
    NativeHttpProfileState& state = native_http_profile_state();
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    uint64_t const sequence = ++owner_samples.next_request_sequence;
    state.requests_seen.fetch_add(1, std::memory_order_relaxed);
    if ((sequence & kNativeHttpProfileSampleMask) != 0) return;

    auto const free_slot = std::find_if(
        owner_samples.samples.begin(), owner_samples.samples.end(),
        [](const NativeHttpProfileSample& sample) { return !sample.active; });
    if (free_slot == owner_samples.samples.end()) {
        state.sample_drops.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    *free_slot = NativeHttpProfileSample{};
    free_slot->key = native_http_profile_key(server_id, conn_id);
    free_slot->poll_start = poll_start;
    free_slot->request_dequeued = std::chrono::steady_clock::now();
    free_slot->active = true;
}

static size_t native_http_profile_sample_index(
    NativeHttpProfileOwnerSamples& owner_samples, uint64_t key) {
    for (size_t index = 0; index < owner_samples.samples.size(); ++index) {
        const NativeHttpProfileSample& sample = owner_samples.samples[index];
        if (sample.active && sample.key == key) return index;
    }
    return kNativeHttpProfileNoSample;
}

static void native_http_profile_flush_cpu_scope(
    NativeHttpProfileOwnerSamples& owner_samples,
    NativeHttpProfileOwnerSamples::CpuScope& scope, uint64_t now_ns) {
    if (scope.sample_index >= owner_samples.samples.size() ||
        now_ns < scope.start_cpu_ns) {
        return;
    }
    NativeHttpProfileSample& sample = owner_samples.samples[scope.sample_index];
    if (!sample.active || sample.key != scope.key) return;
    sample.owner_cpu_ns += now_ns - scope.start_cpu_ns;
    sample.owner_cpu_measured = true;
}

static void native_http_profile_flush_cpu_stage(
    NativeHttpProfileOwnerSamples& owner_samples,
    NativeHttpProfileOwnerSamples::CpuStageScope& scope, uint64_t now_ns) {
    if (!scope.active || scope.sample_index >= owner_samples.samples.size() ||
        now_ns < scope.start_cpu_ns) {
        scope.active = false;
        return;
    }
    NativeHttpProfileSample& sample = owner_samples.samples[scope.sample_index];
    if (!sample.active || sample.key != scope.key) {
        scope.active = false;
        return;
    }
    uint64_t const elapsed_ns = now_ns - scope.start_cpu_ns;
    if (scope.stage == 1) {
        sample.owner_dispatch_cpu_ns += elapsed_ns;
        sample.owner_dispatch_cpu_measured = true;
    } else if (scope.stage == 2) {
        sample.owner_checkpoint_cpu_ns += elapsed_ns;
        sample.owner_checkpoint_cpu_measured = true;
    } else if (scope.stage == 3) {
        sample.owner_materialization_cpu_ns += elapsed_ns;
        sample.owner_materialization_cpu_measured = true;
    }
    scope.active = false;
}

static void native_http_profile_owner_cpu_stage_begin(
    int64_t server_id, int64_t conn_id, uint32_t stage) {
    if (!native_http_profile_enabled() ||
        (stage != 1 && stage != 2 && stage != 3)) {
        return;
    }
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    auto& scope = owner_samples.cpu_stage_scope;
    if (scope.active) {
        native_http_profile_state().stats.owner_cpu_scope_errors.fetch_add(
            1, std::memory_order_relaxed);
        return;
    }
    uint64_t const key = native_http_profile_key(server_id, conn_id);
    size_t const sample_index = native_http_profile_sample_index(owner_samples, key);
    if (sample_index == kNativeHttpProfileNoSample) return;
    uint64_t now_ns = 0;
    if (!native_http_profile_thread_cpu_time_ns(&now_ns)) {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
        return;
    }
    scope = {key, now_ns, sample_index, stage, true};
}

static void native_http_profile_owner_cpu_stage_end(uint32_t stage) {
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    auto& scope = owner_samples.cpu_stage_scope;
    if (!scope.active) return;
    if (scope.stage != stage) {
        native_http_profile_state().stats.owner_cpu_scope_errors.fetch_add(
            1, std::memory_order_relaxed);
        scope.active = false;
        return;
    }
    uint64_t now_ns = 0;
    if (!native_http_profile_thread_cpu_time_ns(&now_ns)) {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
        scope.active = false;
        return;
    }
    native_http_profile_flush_cpu_stage(owner_samples, scope, now_ns);
}

static void native_http_profile_flush_active_cpu_stage(uint64_t key) {
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    auto& scope = owner_samples.cpu_stage_scope;
    if (!scope.active || scope.key != key) return;
    uint64_t now_ns = 0;
    if (!native_http_profile_thread_cpu_time_ns(&now_ns)) {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
        scope.active = false;
        return;
    }
    native_http_profile_flush_cpu_stage(owner_samples, scope, now_ns);
}

static void native_http_profile_owner_cpu_scope_begin(
    int64_t server_id, int64_t conn_id) {
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    uint64_t const key = native_http_profile_key(server_id, conn_id);
    size_t const sample_index = native_http_profile_sample_index(owner_samples, key);
    bool const has_parent = owner_samples.cpu_scope_depth != 0;
    if (!has_parent && sample_index == kNativeHttpProfileNoSample) return;
    if (has_parent && owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U].key == key) {
        auto& current = owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U];
        if (current.nesting != UINT32_MAX) {
            ++current.nesting;
        } else {
            native_http_profile_state().stats.owner_cpu_scope_errors.fetch_add(
                1, std::memory_order_relaxed);
        }
        return;
    }

    uint64_t now_ns = 0;
    if (!native_http_profile_thread_cpu_time_ns(&now_ns)) {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
        if (has_parent) {
            owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U].sample_index =
                kNativeHttpProfileNoSample;
        }
        return;
    }
    if (has_parent) {
        auto& parent = owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U];
        native_http_profile_flush_cpu_scope(owner_samples, parent, now_ns);
        parent.start_cpu_ns = now_ns;
    }
    if (owner_samples.cpu_scope_depth == owner_samples.cpu_scopes.size()) {
        native_http_profile_state().stats.owner_cpu_scope_errors.fetch_add(
            1, std::memory_order_relaxed);
        if (has_parent) {
            owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U].sample_index =
                kNativeHttpProfileNoSample;
        }
        return;
    }
    owner_samples.cpu_scopes[owner_samples.cpu_scope_depth++] =
        {key, now_ns, sample_index, 1};
}

static void native_http_profile_owner_cpu_scope_end(
    int64_t server_id, int64_t conn_id) {
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    if (owner_samples.cpu_scope_depth == 0) return;
    uint64_t const key = native_http_profile_key(server_id, conn_id);
    auto& current = owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U];
    if (current.key != key) {
        native_http_profile_state().stats.owner_cpu_scope_errors.fetch_add(
            1, std::memory_order_relaxed);
        return;
    }
    if (current.nesting > 1) {
        --current.nesting;
        return;
    }
    uint64_t now_ns = 0;
    bool const clock_ok = native_http_profile_thread_cpu_time_ns(&now_ns);
    if (clock_ok) {
        native_http_profile_flush_cpu_scope(owner_samples, current, now_ns);
    } else {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
    }
    --owner_samples.cpu_scope_depth;
    if (clock_ok && owner_samples.cpu_scope_depth != 0) {
        owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U].start_cpu_ns = now_ns;
    } else if (!clock_ok && owner_samples.cpu_scope_depth != 0) {
        owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U].sample_index =
            kNativeHttpProfileNoSample;
    }
}

static void native_http_profile_flush_active_cpu_scope(uint64_t key) {
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    if (owner_samples.cpu_scope_depth == 0) return;
    auto& current = owner_samples.cpu_scopes[owner_samples.cpu_scope_depth - 1U];
    if (current.key != key ||
        current.sample_index == kNativeHttpProfileNoSample) {
        return;
    }
    uint64_t now_ns = 0;
    if (!native_http_profile_thread_cpu_time_ns(&now_ns)) {
        native_http_profile_state().stats.owner_cpu_clock_failures.fetch_add(
            1, std::memory_order_relaxed);
        current.sample_index = kNativeHttpProfileNoSample;
        return;
    }
    native_http_profile_flush_cpu_scope(owner_samples, current, now_ns);
    current.start_cpu_ns = now_ns;
    current.sample_index = kNativeHttpProfileNoSample;
}

static void native_http_profile_callback_entry(int64_t server_id, int64_t conn_id) {
    vj_native_feedback_mark_hot();
    if (!native_http_profile_enabled()) return;
    NativeHttpProfileState& state = native_http_profile_state();
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    uint64_t const sequence = ++owner_samples.next_request_sequence;
    state.requests_seen.fetch_add(1, std::memory_order_relaxed);
    if ((sequence & kNativeHttpProfileSampleMask) != 0) return;

    auto const free_slot = std::find_if(
        owner_samples.samples.begin(), owner_samples.samples.end(),
        [](const NativeHttpProfileSample& sample) { return !sample.active; });
    if (free_slot == owner_samples.samples.end()) {
        state.sample_drops.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    auto const callback_start = std::chrono::steady_clock::now();
    *free_slot = NativeHttpProfileSample{};
    free_slot->key = native_http_profile_key(server_id, conn_id);
    free_slot->callback_start = callback_start;
    free_slot->callback_path = true;
    free_slot->active = true;
}

static void native_http_profile_reply(int64_t server_id, int64_t conn_id,
                                      std::chrono::steady_clock::time_point reply_start) {
    if (!native_http_profile_enabled()) {
        return;
    }
    NativeHttpProfileSample sample{};
    NativeHttpProfileOwnerSamples& owner_samples =
        native_http_profile_owner_samples();
    uint64_t const key = native_http_profile_key(server_id, conn_id);
    native_http_profile_flush_active_cpu_stage(key);
    native_http_profile_flush_active_cpu_scope(key);
    auto const found = std::find_if(
        owner_samples.samples.begin(), owner_samples.samples.end(),
        [key](const NativeHttpProfileSample& candidate) {
            return candidate.active && candidate.key == key;
        });
    if (found == owner_samples.samples.end()) return;
    sample = *found;
    found->active = false;
    const auto ms = [](auto duration) {
        return std::chrono::duration<double, std::milli>(duration).count();
    };
    auto const completed = std::chrono::steady_clock::now();
    double const owner_poll_wait_ms = sample.callback_path
        ? 0.0 : ms(sample.request_dequeued - sample.poll_start);
    double const dequeue_to_commit_ms = sample.callback_path
        ? 0.0 : ms(reply_start - sample.request_dequeued);
    double const callback_to_commit_ms = sample.callback_path
        ? ms(reply_start - sample.callback_start) : 0.0;
    double const transport_submit_ms = ms(completed - reply_start);
    double const poll_start_to_submit_ms = sample.callback_path
        ? 0.0 : ms(completed - sample.poll_start);
    double const request_span_ms = sample.callback_path
        ? callback_to_commit_ms : poll_start_to_submit_ms;
    NativeHttpProfileState& state = native_http_profile_state();
    NativeHttpProfileStats& stats = state.stats;
    stats.count.fetch_add(1, std::memory_order_relaxed);
    native_http_profile_record_request_span(request_span_ms);
    if (sample.owner_cpu_measured) {
        stats.owner_cpu_sample_count.fetch_add(1, std::memory_order_relaxed);
        stats.owner_cpu_total_ns.fetch_add(sample.owner_cpu_ns, std::memory_order_relaxed);
    }
    if (sample.owner_dispatch_cpu_measured) {
        stats.owner_dispatch_cpu_sample_count.fetch_add(1, std::memory_order_relaxed);
        stats.owner_dispatch_cpu_total_ns.fetch_add(
            sample.owner_dispatch_cpu_ns, std::memory_order_relaxed);
    }
    if (sample.owner_checkpoint_cpu_measured) {
        stats.owner_checkpoint_cpu_sample_count.fetch_add(1, std::memory_order_relaxed);
        stats.owner_checkpoint_cpu_total_ns.fetch_add(
            sample.owner_checkpoint_cpu_ns, std::memory_order_relaxed);
    }
    if (sample.owner_materialization_cpu_measured) {
        stats.owner_materialization_cpu_sample_count.fetch_add(
            1, std::memory_order_relaxed);
        stats.owner_materialization_cpu_total_ns.fetch_add(
            sample.owner_materialization_cpu_ns, std::memory_order_relaxed);
    }
    if (sample.callback_path) {
        stats.callback_count.fetch_add(1, std::memory_order_relaxed);
        stats.callback_to_commit_sum_ms.fetch_add(
            callback_to_commit_ms, std::memory_order_relaxed);
    } else {
        stats.poll_count.fetch_add(1, std::memory_order_relaxed);
        stats.owner_poll_wait_sum_ms.fetch_add(owner_poll_wait_ms, std::memory_order_relaxed);
        stats.dequeue_to_commit_sum_ms.fetch_add(dequeue_to_commit_ms, std::memory_order_relaxed);
        stats.poll_start_to_submit_sum_ms.fetch_add(
            poll_start_to_submit_ms, std::memory_order_relaxed);
    }
    stats.transport_submit_sum_ms.fetch_add(transport_submit_ms, std::memory_order_relaxed);
    const auto update_max = [](std::atomic<double>& target, double value) {
        double current = target.load(std::memory_order_relaxed);
        while (current < value && !target.compare_exchange_weak(
                   current, value, std::memory_order_relaxed,
                   std::memory_order_relaxed)) {}
    };
    if (sample.callback_path) {
        update_max(stats.callback_to_commit_max_ms, callback_to_commit_ms);
    } else {
        update_max(stats.dequeue_to_commit_max_ms, dequeue_to_commit_ms);
        update_max(stats.poll_start_to_submit_max_ms, poll_start_to_submit_ms);
    }
    const auto update_size_max = [](std::atomic<size_t>& target, size_t value) {
        size_t current = target.load(std::memory_order_relaxed);
        while (current < value && !target.compare_exchange_weak(
                   current, value, std::memory_order_relaxed,
                   std::memory_order_relaxed)) {}
    };
    const size_t returned_roots = vj_native_runtime_live_returned_roots();
    const size_t boxed_objects = vj_native_runtime_live_boxed_objects();
    const size_t stored_roots = vj_native_runtime_live_stored_roots();
    stats.returned_roots_last.store(returned_roots, std::memory_order_relaxed);
    stats.boxed_objects_last.store(boxed_objects, std::memory_order_relaxed);
    stats.stored_roots_last.store(stored_roots, std::memory_order_relaxed);
    update_size_max(stats.returned_roots_max, returned_roots);
    update_size_max(stats.boxed_objects_max, boxed_objects);
    update_size_max(stats.stored_roots_max, stored_roots);
    stats.scope_end_calls_last.store(vj_native_runtime_request_scope_end_calls(), std::memory_order_relaxed);
    stats.scope_released_roots_last.store(vj_native_runtime_request_scope_released_roots(), std::memory_order_relaxed);
    stats.scope_destroyed_boxed_last.store(vj_native_runtime_request_scope_destroyed_boxed(), std::memory_order_relaxed);
    stats.scope_destroyed_arrays_last.store(vj_native_runtime_request_scope_destroyed_arrays(), std::memory_order_relaxed);
    stats.scope_destroyed_objects_last.store(vj_native_runtime_request_scope_destroyed_objects(), std::memory_order_relaxed);
    stats.scope_promoted_boxed_last.store(vj_native_runtime_request_scope_promoted_boxed(), std::memory_order_relaxed);
    stats.scope_escaped_arrays_last.store(vj_native_runtime_request_scope_escaped_arrays(), std::memory_order_relaxed);
    stats.scope_escaped_objects_last.store(vj_native_runtime_request_scope_escaped_objects(), std::memory_order_relaxed);
    stats.scope_recycled_arrays_last.store(vj_native_runtime_request_scope_recycled_arrays(), std::memory_order_relaxed);
    stats.scope_recycled_objects_last.store(vj_native_runtime_request_scope_recycled_objects(), std::memory_order_relaxed);
    stats.scope_reused_arrays_last.store(vj_native_runtime_request_scope_reused_arrays(), std::memory_order_relaxed);
    stats.scope_reused_objects_last.store(vj_native_runtime_request_scope_reused_objects(), std::memory_order_relaxed);
    stats.scope_direct_array_consumptions_last.store(
        vj_native_runtime_request_scope_direct_array_consumptions(), std::memory_order_relaxed);
}

extern "C" void vj_net_http_profile_event(
    uint32_t event, int64_t server_id, int64_t conn_id,
    uint64_t steady_clock_ns) noexcept {
    using Clock = std::chrono::steady_clock;
    auto const timestamp = Clock::time_point(std::chrono::duration_cast<Clock::duration>(
        std::chrono::nanoseconds(steady_clock_ns)));
    switch (event) {
        case 1:
            native_http_profile_request_dequeued(server_id, conn_id, timestamp);
            break;
        case 2:
            native_http_profile_reply(server_id, conn_id, timestamp);
            break;
        case 3:
            native_http_profile_owner_cpu_scope_begin(server_id, conn_id);
            break;
        case 4:
            native_http_profile_owner_cpu_scope_end(server_id, conn_id);
            break;
        case 5:
            native_http_profile_owner_cpu_stage_begin(server_id, conn_id, 1);
            break;
        case 6:
            native_http_profile_owner_cpu_stage_end(1);
            break;
        case 7:
            native_http_profile_owner_cpu_stage_begin(server_id, conn_id, 2);
            break;
        case 8:
            native_http_profile_owner_cpu_stage_end(2);
            break;
        case 9:
            native_http_profile_owner_cpu_stage_begin(server_id, conn_id, 3);
            break;
        case 10:
            native_http_profile_owner_cpu_stage_end(3);
            break;
        default:
            break;
    }
}

class NativeHttpProfileOwnerCpuScope final {
public:
    NativeHttpProfileOwnerCpuScope(int64_t server_id, int64_t conn_id) noexcept
        : server_id_(server_id), conn_id_(conn_id), active_(native_http_profile_enabled()) {
        if (active_) native_http_profile_owner_cpu_scope_begin(server_id_, conn_id_);
    }

    NativeHttpProfileOwnerCpuScope(const NativeHttpProfileOwnerCpuScope&) = delete;
    NativeHttpProfileOwnerCpuScope& operator=(const NativeHttpProfileOwnerCpuScope&) = delete;

    ~NativeHttpProfileOwnerCpuScope() {
        if (active_) native_http_profile_owner_cpu_scope_end(server_id_, conn_id_);
    }

private:
    int64_t server_id_ = 0;
    int64_t conn_id_ = 0;
    bool active_ = false;
};

static void native_http_profile_report() {
    if (!native_http_profile_enabled()) {
        return;
    }
    if (g_native_http_profile_reported.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    NativeHttpProfileState& state = native_http_profile_state();
    NativeHttpProfileStats& atomic_stats = state.stats;
    NativeHttpProfileSnapshot stats;
    const auto read = [](const std::atomic<uint64_t>& value) {
        return value.load(std::memory_order_relaxed);
    };
    const auto read_double = [](const std::atomic<double>& value) {
        return value.load(std::memory_order_relaxed);
    };
    const auto read_size = [](const std::atomic<size_t>& value) {
        return value.load(std::memory_order_relaxed);
    };
    stats.count = read(atomic_stats.count);
    stats.transport_boxed_cache_hits = read(atomic_stats.transport_boxed_cache_hits);
    stats.transport_boxed_cache_misses = read(atomic_stats.transport_boxed_cache_misses);
    stats.request_path_boxed_cache_hits = read(atomic_stats.request_path_boxed_cache_hits);
    stats.request_path_boxed_cache_misses = read(atomic_stats.request_path_boxed_cache_misses);
    stats.request_query_boxed_cache_hits = read(atomic_stats.request_query_boxed_cache_hits);
    stats.request_query_boxed_cache_misses = read(atomic_stats.request_query_boxed_cache_misses);
    stats.request_method_boxed_cache_hits = read(atomic_stats.request_method_boxed_cache_hits);
    stats.request_method_boxed_cache_misses = read(atomic_stats.request_method_boxed_cache_misses);
    stats.request_route_path_boxed_cache_hits = read(atomic_stats.request_route_path_boxed_cache_hits);
    stats.request_route_path_boxed_cache_misses = read(atomic_stats.request_route_path_boxed_cache_misses);
    stats.request_original_url_boxed_cache_hits = read(atomic_stats.request_original_url_boxed_cache_hits);
    stats.request_original_url_boxed_cache_misses = read(atomic_stats.request_original_url_boxed_cache_misses);
    stats.request_base_url_boxed_cache_hits = read(atomic_stats.request_base_url_boxed_cache_hits);
    stats.request_base_url_boxed_cache_misses = read(atomic_stats.request_base_url_boxed_cache_misses);
    stats.route_plan_hits = read(atomic_stats.route_plan_hits);
    stats.route_plan_refreshes = read(atomic_stats.route_plan_refreshes);
    stats.route_feedback_samples = read(atomic_stats.route_feedback_samples);
    stats.route_feedback_promotions = read(atomic_stats.route_feedback_promotions);
    stats.borrowed_frame_entries = read(atomic_stats.borrowed_frame_entries);
    stats.managed_aggregate_entries = read(atomic_stats.managed_aggregate_entries);
    stats.dynamic_boundary_entries = read(atomic_stats.dynamic_boundary_entries);
    stats.managed_value_materializations = read(atomic_stats.managed_value_materializations);
    stats.managed_middleware_calls = read(atomic_stats.managed_middleware_calls);
    stats.managed_handler_calls = read(atomic_stats.managed_handler_calls);
    stats.deopt_reconstructions = read(atomic_stats.deopt_reconstructions);
    stats.owner_transport_polls = read(atomic_stats.owner_transport_polls);
    stats.owner_checkpoint_runs = read(atomic_stats.owner_checkpoint_runs);
    stats.owner_uv_pumps = read(atomic_stats.owner_uv_pumps);
    stats.owner_transport_poll_sum_ms = read_double(atomic_stats.owner_transport_poll_sum_ms);
    stats.owner_checkpoint_sum_ms = read_double(atomic_stats.owner_checkpoint_sum_ms);
    stats.owner_uv_pump_sum_ms = read_double(atomic_stats.owner_uv_pump_sum_ms);
    stats.owner_poll_wait_sum_ms = read_double(atomic_stats.owner_poll_wait_sum_ms);
    stats.dequeue_to_commit_sum_ms = read_double(atomic_stats.dequeue_to_commit_sum_ms);
    stats.callback_count = read(atomic_stats.callback_count);
    stats.callback_to_commit_sum_ms = read_double(atomic_stats.callback_to_commit_sum_ms);
    stats.transport_submit_sum_ms = read_double(atomic_stats.transport_submit_sum_ms);
    stats.poll_count = read(atomic_stats.poll_count);
    stats.poll_start_to_submit_sum_ms = read_double(atomic_stats.poll_start_to_submit_sum_ms);
    stats.dequeue_to_commit_max_ms = read_double(atomic_stats.dequeue_to_commit_max_ms);
    stats.callback_to_commit_max_ms = read_double(atomic_stats.callback_to_commit_max_ms);
    stats.poll_start_to_submit_max_ms = read_double(atomic_stats.poll_start_to_submit_max_ms);
    stats.owner_cpu_sample_count = read(atomic_stats.owner_cpu_sample_count);
    stats.owner_cpu_total_ns = read(atomic_stats.owner_cpu_total_ns);
    stats.owner_cpu_clock_failures = read(atomic_stats.owner_cpu_clock_failures);
    stats.owner_cpu_scope_errors = read(atomic_stats.owner_cpu_scope_errors);
    stats.owner_dispatch_cpu_sample_count =
        read(atomic_stats.owner_dispatch_cpu_sample_count);
    stats.owner_dispatch_cpu_total_ns =
        read(atomic_stats.owner_dispatch_cpu_total_ns);
    stats.owner_checkpoint_cpu_sample_count =
        read(atomic_stats.owner_checkpoint_cpu_sample_count);
    stats.owner_checkpoint_cpu_total_ns =
        read(atomic_stats.owner_checkpoint_cpu_total_ns);
    stats.owner_materialization_cpu_sample_count =
        read(atomic_stats.owner_materialization_cpu_sample_count);
    stats.owner_materialization_cpu_total_ns =
        read(atomic_stats.owner_materialization_cpu_total_ns);
    stats.returned_roots_last = read_size(atomic_stats.returned_roots_last);
    stats.returned_roots_max = read_size(atomic_stats.returned_roots_max);
    stats.boxed_objects_last = read_size(atomic_stats.boxed_objects_last);
    stats.boxed_objects_max = read_size(atomic_stats.boxed_objects_max);
    stats.stored_roots_last = read_size(atomic_stats.stored_roots_last);
    stats.stored_roots_max = read_size(atomic_stats.stored_roots_max);
    stats.scope_end_calls_last = read_size(atomic_stats.scope_end_calls_last);
    stats.scope_released_roots_last = read_size(atomic_stats.scope_released_roots_last);
    stats.scope_destroyed_boxed_last = read_size(atomic_stats.scope_destroyed_boxed_last);
    stats.scope_destroyed_arrays_last = read_size(atomic_stats.scope_destroyed_arrays_last);
    stats.scope_destroyed_objects_last = read_size(atomic_stats.scope_destroyed_objects_last);
    stats.scope_promoted_boxed_last = read_size(atomic_stats.scope_promoted_boxed_last);
    stats.scope_escaped_arrays_last = read_size(atomic_stats.scope_escaped_arrays_last);
    stats.scope_escaped_objects_last = read_size(atomic_stats.scope_escaped_objects_last);
    stats.scope_recycled_arrays_last = read_size(atomic_stats.scope_recycled_arrays_last);
    stats.scope_recycled_objects_last = read_size(atomic_stats.scope_recycled_objects_last);
    stats.scope_reused_arrays_last = read_size(atomic_stats.scope_reused_arrays_last);
    stats.scope_reused_objects_last = read_size(atomic_stats.scope_reused_objects_last);
    stats.scope_direct_array_consumptions_last = read_size(atomic_stats.scope_direct_array_consumptions_last);
    // Do not silently discard an opt-in shutdown report when no request-span
    // sample was observed. A zero-sample record is bounded and is essential
    // for distinguishing a missing transport event from a missing flush.
    // Route-plan admission is observable before the legacy per-sample timing
    // record is published. Keep the report useful for that path as well, and
    // avoid dividing by zero when a process only exercised route admission.
    double const count = static_cast<double>(std::max<uint64_t>(stats.count, 1));
    uint64_t request_span_sample_count = 0;
    for (const auto& bucket : atomic_stats.request_span_latency_us) {
        request_span_sample_count += read(bucket);
    }
    double const request_span_p50_ms = native_http_profile_latency_percentile(
        atomic_stats.request_span_latency_us, request_span_sample_count, 0.50);
    double const request_span_p95_ms = native_http_profile_latency_percentile(
        atomic_stats.request_span_latency_us, request_span_sample_count, 0.95);
    double const request_span_p99_ms = native_http_profile_latency_percentile(
        atomic_stats.request_span_latency_us, request_span_sample_count, 0.99);
    std::fprintf(stderr,
                 "[VJ_HTTP_PROFILE] count=%llu requests_seen=%llu sample_rate=1/64 sample_drops=%llu route_plan_hits=%llu route_plan_refreshes=%llu "
                 "route_feedback_samples=%llu route_feedback_promotions=%llu "
                 "transport_boxed_cache_hits=%llu transport_boxed_cache_misses=%llu "
                 "request_path_boxed_cache_hits=%llu request_path_boxed_cache_misses=%llu "
                 "request_query_boxed_cache_hits=%llu request_query_boxed_cache_misses=%llu "
                 "request_method_boxed_cache_hits=%llu request_method_boxed_cache_misses=%llu "
                 "request_route_path_boxed_cache_hits=%llu request_route_path_boxed_cache_misses=%llu "
                 "request_original_url_boxed_cache_hits=%llu request_original_url_boxed_cache_misses=%llu "
                 "request_base_url_boxed_cache_hits=%llu request_base_url_boxed_cache_misses=%llu "
                 "borrowed_frame_entries=%llu "
                 "managed_aggregate_entries=%llu dynamic_boundary_entries=%llu "
                 "managed_materializations=%llu "
                 "managed_middleware_calls=%llu managed_handler_calls=%llu deopt_reconstructions=%llu "
                 "owner_transport_polls=%llu owner_checkpoint_runs=%llu owner_uv_pumps=%llu "
                 "owner_transport_poll_avg_ms=%.3f owner_checkpoint_avg_ms=%.3f owner_uv_pump_avg_ms=%.3f "
                 "poll_count=%llu owner_poll_wait_avg_ms=%.3f dequeue_to_commit_avg_ms=%.3f "
                 "callback_count=%llu callback_to_commit_avg_ms=%.3f callback_to_commit_max_ms=%.3f "
                 "transport_submit_avg_ms=%.3f poll_start_to_submit_avg_ms=%.3f dequeue_to_commit_max_ms=%.3f poll_start_to_submit_max_ms=%.3f "
                 "request_span_sample_count=%llu request_span_p50_ms=%.3f request_span_p95_ms=%.3f request_span_p99_ms=%.3f "
                 "owner_cpu_sample_count=%llu owner_cpu_avg_ms=%.3f owner_cpu_clock_failures=%llu owner_cpu_scope_errors=%llu "
                 "owner_dispatch_cpu_sample_count=%llu owner_dispatch_cpu_avg_ms=%.3f "
                 "owner_checkpoint_cpu_sample_count=%llu owner_checkpoint_cpu_avg_ms=%.3f "
                 "owner_materialization_cpu_sample_count=%llu owner_materialization_cpu_avg_ms=%.3f "
                 "returned_roots_last=%zu returned_roots_max=%zu boxed_last=%zu boxed_max=%zu "
                 "stored_last=%zu stored_max=%zu scope_ends=%zu scope_released=%zu "
                 "scope_destroyed_boxed=%zu scope_destroyed_arrays=%zu "
                 "scope_destroyed_objects=%zu scope_promoted_boxed=%zu "
                 "scope_escaped_arrays=%zu scope_escaped_objects=%zu "
                 "scope_recycled_arrays=%zu scope_recycled_objects=%zu "
                 "scope_reused_arrays=%zu scope_reused_objects=%zu "
                 "scope_direct_array_consumptions=%zu\n",
                 static_cast<unsigned long long>(stats.count),
                 static_cast<unsigned long long>(
                     state.requests_seen.load(std::memory_order_relaxed)),
                 static_cast<unsigned long long>(
                     state.sample_drops.load(std::memory_order_relaxed)),
                 static_cast<unsigned long long>(stats.route_plan_hits),
                 static_cast<unsigned long long>(stats.route_plan_refreshes),
                 static_cast<unsigned long long>(stats.route_feedback_samples),
                 static_cast<unsigned long long>(stats.route_feedback_promotions),
                 static_cast<unsigned long long>(stats.transport_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.transport_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_path_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_path_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_query_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_query_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_method_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_method_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_route_path_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_route_path_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_original_url_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_original_url_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.request_base_url_boxed_cache_hits),
                 static_cast<unsigned long long>(stats.request_base_url_boxed_cache_misses),
                 static_cast<unsigned long long>(stats.borrowed_frame_entries),
                 static_cast<unsigned long long>(stats.managed_aggregate_entries),
                 static_cast<unsigned long long>(stats.dynamic_boundary_entries),
                 static_cast<unsigned long long>(stats.managed_value_materializations),
                 static_cast<unsigned long long>(stats.managed_middleware_calls),
                 static_cast<unsigned long long>(stats.managed_handler_calls),
                 static_cast<unsigned long long>(stats.deopt_reconstructions),
                 static_cast<unsigned long long>(stats.owner_transport_polls),
                 static_cast<unsigned long long>(stats.owner_checkpoint_runs),
                 static_cast<unsigned long long>(stats.owner_uv_pumps),
                 stats.owner_transport_polls == 0 ? 0.0 :
                     stats.owner_transport_poll_sum_ms / static_cast<double>(stats.owner_transport_polls),
                 stats.owner_checkpoint_runs == 0 ? 0.0 :
                     stats.owner_checkpoint_sum_ms / static_cast<double>(stats.owner_checkpoint_runs),
                 stats.owner_uv_pumps == 0 ? 0.0 :
                 stats.owner_uv_pump_sum_ms / static_cast<double>(stats.owner_uv_pumps),
                 static_cast<unsigned long long>(stats.poll_count),
                 stats.owner_poll_wait_sum_ms /
                     static_cast<double>(std::max<uint64_t>(stats.poll_count, 1)),
                 stats.dequeue_to_commit_sum_ms /
                     static_cast<double>(std::max<uint64_t>(stats.poll_count, 1)),
                 static_cast<unsigned long long>(stats.callback_count),
                 stats.callback_to_commit_sum_ms /
                     static_cast<double>(std::max<uint64_t>(stats.callback_count, 1)),
                 stats.callback_to_commit_max_ms,
                 stats.transport_submit_sum_ms / count,
                 stats.poll_start_to_submit_sum_ms /
                     static_cast<double>(std::max<uint64_t>(stats.poll_count, 1)),
                 stats.dequeue_to_commit_max_ms, stats.poll_start_to_submit_max_ms,
                 static_cast<unsigned long long>(request_span_sample_count),
                 request_span_p50_ms, request_span_p95_ms, request_span_p99_ms,
                 static_cast<unsigned long long>(stats.owner_cpu_sample_count),
                 stats.owner_cpu_sample_count == 0 ? 0.0 :
                     static_cast<double>(stats.owner_cpu_total_ns) /
                         static_cast<double>(stats.owner_cpu_sample_count) / 1.0e6,
                 static_cast<unsigned long long>(stats.owner_cpu_clock_failures),
                 static_cast<unsigned long long>(stats.owner_cpu_scope_errors),
                 static_cast<unsigned long long>(
                     stats.owner_dispatch_cpu_sample_count),
                 stats.owner_dispatch_cpu_sample_count == 0 ? 0.0 :
                     static_cast<double>(stats.owner_dispatch_cpu_total_ns) /
                         static_cast<double>(stats.owner_dispatch_cpu_sample_count) /
                         1.0e6,
                 static_cast<unsigned long long>(
                     stats.owner_checkpoint_cpu_sample_count),
                 stats.owner_checkpoint_cpu_sample_count == 0 ? 0.0 :
                     static_cast<double>(stats.owner_checkpoint_cpu_total_ns) /
                         static_cast<double>(stats.owner_checkpoint_cpu_sample_count) /
                         1.0e6,
                 static_cast<unsigned long long>(
                     stats.owner_materialization_cpu_sample_count),
                 stats.owner_materialization_cpu_sample_count == 0 ? 0.0 :
                     static_cast<double>(stats.owner_materialization_cpu_total_ns) /
                         static_cast<double>(
                             stats.owner_materialization_cpu_sample_count) /
                         1.0e6,
                 stats.returned_roots_last, stats.returned_roots_max,
                 stats.boxed_objects_last, stats.boxed_objects_max,
                 stats.stored_roots_last, stats.stored_roots_max,
                 stats.scope_end_calls_last, stats.scope_released_roots_last,
                 stats.scope_destroyed_boxed_last, stats.scope_destroyed_arrays_last,
                 stats.scope_destroyed_objects_last, stats.scope_promoted_boxed_last,
                 stats.scope_escaped_arrays_last, stats.scope_escaped_objects_last,
                 stats.scope_recycled_arrays_last, stats.scope_recycled_objects_last,
                 stats.scope_reused_arrays_last, stats.scope_reused_objects_last,
                 stats.scope_direct_array_consumptions_last);
}

static void native_copy_string_bytes(char* dest, size_t dest_size, const char* src, size_t src_len) {
    if (!dest || dest_size == 0) {
        return;
    }
    size_t copy_len = src ? src_len : 0;
    if (copy_len >= dest_size) {
        copy_len = dest_size - 1;
    }
    if (copy_len > 0 && src) {
        memcpy(dest, src, copy_len);
    }
    dest[copy_len] = '\0';
}

static int64_t native_now_ms(void) {
    return (int64_t)time(nullptr) * 1000;
}

static void native_set_net_last_error(const char* message) {
    native_copy_string_bytes(g_native_net_last_error, sizeof(g_native_net_last_error),
                             message ? message : "", message ? strlen(message) : 0);
}

static bool native_case_insensitive_equals(const char* a, size_t a_len,
                                           const char* b, size_t b_len) {
    if (!a || !b || a_len != b_len) {
        return false;
    }
    for (size_t i = 0; i < a_len; ++i) {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
            return false;
        }
    }
    return true;
}

static int native_find_response_sent_slot(int64_t server_id, int64_t conn_id, bool create_if_missing) {
    int free_slot = -1;
    auto& response_sent = native_http_worker_state().response_sent;
    for (size_t i = 0; i < response_sent.size(); ++i) {
        if (response_sent[i].in_use) {
            if (response_sent[i].server_id == server_id &&
                response_sent[i].conn_id == conn_id) {
                return (int)i;
            }
        } else if (free_slot < 0) {
            free_slot = (int)i;
        }
    }
    if (create_if_missing) {
        if (free_slot >= 0) {
            response_sent[free_slot].in_use = true;
            response_sent[free_slot].server_id = server_id;
            response_sent[free_slot].conn_id = conn_id;
            response_sent[free_slot].state = vj::runtime::VjHttpResponseState::ready;
            response_sent[free_slot].status = 0;
            response_sent[free_slot].headers = nullptr;
            response_sent[free_slot].body = nullptr;
            response_sent[free_slot].header_len = 0;
            response_sent[free_slot].body_len = 0;
            return free_slot;
        }

        NativeResponseSentEntry entry = {};
        entry.in_use = true;
        entry.server_id = server_id;
        entry.conn_id = conn_id;
        response_sent.push_back(entry);
        return (int)(response_sent.size() - 1);
    }
    return -1;
}

static char* native_duplicate_slice(const VjNativeString* value) {
    if (!value || value->length <= 0) {
        return nullptr;
    }
    size_t const len = (size_t)value->length;
    char* out = (char*)vj_heap_alloc(len + 1);
    if (!out) {
        return nullptr;
    }
    memcpy(out, value->chars, len);
    out[len] = '\0';
    return out;
}

static char* native_duplicate_slice_allow_empty(const VjNativeString* value) {
    if (!value || value->length < 0) {
        return nullptr;
    }
    size_t const len = (size_t)value->length;
    char* out = (char*)vj_heap_alloc(len + 1);
    if (!out) {
        return nullptr;
    }
    if (len > 0) {
        memcpy(out, value->chars, len);
    }
    out[len] = '\0';
    return out;
}

static void native_set_response_payload(int64_t server_id, int64_t conn_id, int64_t status,
                                       const VjNativeString* headers,
                                       const VjNativeString* body) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, true);
    if (slot < 0) {
        return;
    }
    NativeResponseSentEntry* record = &native_http_worker_state().response_sent[slot];
    vj_heap_free(record->headers);
    vj_heap_free(record->body);
    record->header_len = headers && headers->length > 0 ? (size_t)headers->length : 0;
    record->body_len = body && body->length > 0 ? (size_t)body->length : 0;
    record->headers = native_duplicate_slice(headers);
    record->body = native_duplicate_slice(body);
    record->status = status;
}

static bool native_begin_response_commit(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, true);
    if (slot < 0) {
        native_set_net_last_error("native response state allocation failed");
        return false;
    }
    NativeResponseSentEntry* record = &native_http_worker_state().response_sent[slot];
    if (record->state != vj::runtime::VjHttpResponseState::ready) {
        native_set_net_last_error("native response state is not ready for commit");
        return false;
    }
    record->state = vj::runtime::VjHttpResponseState::committing;
    return true;
}

static void native_finish_response_commit(int64_t server_id, int64_t conn_id,
                                          bool committed) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    if (slot < 0) {
        return;
    }
    native_http_worker_state().response_sent[slot].state =
        committed ? vj::runtime::VjHttpResponseState::committed
                  : vj::runtime::VjHttpResponseState::failed;
}

static bool native_parse_content_length_value(const char* value_text, size_t value_len,
                                            size_t& out_len) {
    if (!value_text || value_len == 0) {
        return false;
    }
    for (size_t i = 0; i < value_len; ++i) {
        if (!isdigit((unsigned char)value_text[i])) {
            return false;
        }
    }

    unsigned long long parsed = 0;
    for (size_t i = 0; i < value_len; ++i) {
        unsigned int const digit = (unsigned int)(value_text[i] - '0');
        if (parsed > (ULLONG_MAX - digit) / 10) {
            return false;
        }
        parsed = (parsed * 10ULL) + digit;
    }

    if (parsed > SIZE_MAX) {
        return false;
    }

    out_len = (size_t)parsed;
    return true;
}

static bool native_get_content_length(const VjNativeString* headers, bool& has_declared_len,
                                     size_t& declared_len) {
    has_declared_len = false;
    declared_len = 0;

    if (!headers || headers->length <= 0) {
        return false;
    }

    const char* ptr = headers->chars;
    size_t remaining = (size_t)headers->length;
    while (remaining > 0) {
        const char* line_end = (const char*)memchr(ptr, '\n', remaining);
        size_t line_len = line_end ? (size_t)(line_end - ptr) : remaining;

        if (line_len > 0 && ptr[line_len - 1] == '\r') {
            --line_len;
        }

        size_t name_start = 0;
        while (name_start < line_len && isspace((unsigned char)ptr[name_start])) {
            ++name_start;
        }

        size_t name_end = line_len;
        while (name_end > name_start && isspace((unsigned char)ptr[name_end - 1])) {
            --name_end;
        }

        if (name_end <= name_start) {
            if (!line_end) {
                break;
            }
            remaining -= (size_t)(line_end - ptr) + 1;
            ptr = line_end + 1;
            continue;
        }

        size_t colon = name_start;
        while (colon < line_len && ptr[colon] != ':') {
            ++colon;
        }
        if (colon < line_len) {
            size_t value_start = colon + 1;
            while (value_start < line_len && isspace((unsigned char)ptr[value_start])) {
                ++value_start;
            }

            size_t value_end = line_len;
            while (value_end > value_start && isspace((unsigned char)ptr[value_end - 1])) {
                --value_end;
            }

            if (native_case_insensitive_equals(ptr + name_start, colon - name_start,
                                              "Content-Length", strlen("Content-Length")) &&
                value_end >= value_start) {
                has_declared_len = true;
                return native_parse_content_length_value(ptr + value_start,
                                                       value_end - value_start,
                                                       declared_len);
            }
        }

        if (!line_end) {
            break;
        }
        remaining -= (size_t)(line_end - ptr) + 1;
        ptr = line_end + 1;
    }

    return false;
}

static int native_find_middleware_error_slot(int64_t server_id, int64_t conn_id,
                                             bool create_if_missing) {
    int free_slot = -1;
    auto& middleware_errors = native_http_worker_state().middleware_errors;
    for (size_t i = 0; i < middleware_errors.size(); ++i) {
        if (middleware_errors[i].in_use) {
            if (middleware_errors[i].server_id == server_id &&
                middleware_errors[i].conn_id == conn_id) {
                return (int)i;
            }
        } else if (free_slot < 0) {
            free_slot = (int)i;
        }
    }
    if (create_if_missing) {
        if (free_slot >= 0) {
            memset(&middleware_errors[free_slot], 0, sizeof(middleware_errors[free_slot]));
            middleware_errors[free_slot].in_use = true;
            middleware_errors[free_slot].server_id = server_id;
            middleware_errors[free_slot].conn_id = conn_id;
            return free_slot;
        }

        NativeMiddlewareErrorRecord entry = {};
        entry.in_use = true;
        entry.server_id = server_id;
        entry.conn_id = conn_id;
        middleware_errors.push_back(entry);
        return (int)(middleware_errors.size() - 1);
    }
    return -1;
}

static NativeRateLimitRecord* native_find_rate_limit_record(const VjNativeString* ip,
                                                             bool create_if_missing) {
    if (!ip || ip->length <= 0) return nullptr;
    std::string const key(ip->chars, static_cast<size_t>(ip->length));
    auto& rate_limits = native_rate_limits();
    auto const existing = rate_limits.find(key);
    if (existing != rate_limits.end()) return &existing->second;
    if (!create_if_missing) return nullptr;
    return &rate_limits.try_emplace(key).first->second;
}

static bool native_net_fail_bool(const char* message) {
    native_set_net_last_error(message);
    return false;
}

static int64_t native_net_fail_int(const char* message) {
    native_set_net_last_error(message);
    return -1;
}

static VjNativeString* native_net_fail_string(const char* message) {
    native_set_net_last_error(message);
    return vj::runtime::native_make_string_impl("", 0);
}


namespace vj::runtime {

#ifdef VJ_HAS_LIBUV
static std::string native_http_decode_component(const char* data, size_t length) {
    std::string result;
    result.reserve(length);
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        if (c == '+') {
            result.push_back(' ');
            continue;
        }
        if (c == '%' && i + 2 < length) {
            int const hi = native_hex_value(data[i + 1]);
            int const lo = native_hex_value(data[i + 2]);
            if (hi >= 0 && lo >= 0) {
                result.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        result.push_back(static_cast<char>(c));
    }
    return result;
}

static std::string native_http_query_lookup(std::string_view query,
                                            std::string_view wanted) {
    std::string result;
    size_t offset = 0;
    while (offset <= query.size()) {
        size_t const amp = query.find('&', offset);
        size_t const end = amp == std::string_view::npos ? query.size() : amp;
        if (end > offset) {
            size_t const equal = query.find('=', offset);
            bool const has_equal = equal != std::string_view::npos && equal < end;
            size_t const name_end = has_equal ? equal : end;
            std::string const name = native_http_decode_component(
                query.data() + offset, name_end - offset);
            if (name == wanted) {
                size_t const value_start = has_equal ? equal + 1 : end;
                result = native_http_decode_component(
                    query.data() + value_start, end - value_start);
            }
        }
        if (amp == std::string_view::npos) break;
        offset = amp + 1;
    }
    return result;
}

static std::string native_http_trim(std::string value) {
    size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
    size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return value.substr(start, end - start);
}

static std::string native_http_header(const VjPendingRequest* request, const char* name) {
    if (!request || !name) return {};
    for (size_t i = 0; i < request->header_count; ++i) {
        const VjPendingHeader& header = request->header_fields[i];
        if (!header.key) continue;
        size_t const length = std::strlen(name);
        if (std::strlen(header.key) != length) continue;
        bool equal = true;
        for (size_t j = 0; j < length; ++j) {
            if (std::tolower(static_cast<unsigned char>(header.key[j])) !=
                std::tolower(static_cast<unsigned char>(name[j]))) {
                equal = false;
                break;
            }
        }
        if (equal) return header.value ? header.value : "";
    }
    return {};
}

static int64_t native_http_json_string_map(
    const std::vector<std::pair<std::string, std::string>>& entries) {
    VjJsonValue* object = vj_json_object();
    if (!object) return native_null_bits_impl();
    for (const auto& entry : entries) {
        if (!vj_json_object_add_string(object, entry.first.c_str(), entry.second.c_str())) {
            vj_json_free(object);
            return native_null_bits_impl();
        }
    }
    return native_json_wrap_handle_impl(object);
}

static int64_t native_http_query_object(const char* text) {
    std::vector<std::pair<std::string, std::string>> entries;
    std::string input = text ? text : "";
    size_t offset = 0;
    while (offset <= input.size()) {
        size_t const amp = input.find('&', offset);
        size_t const end = amp == std::string::npos ? input.size() : amp;
        if (end > offset) {
            size_t const equal = input.find('=', offset);
            bool const in_pair = equal != std::string::npos && equal < end;
            size_t const name_end = in_pair ? equal : end;
            std::string name = native_http_decode_component(input.data() + offset,
                                                             name_end - offset);
            if (!name.empty()) {
                size_t const value_start = in_pair ? equal + 1 : end;
                entries.emplace_back(name, native_http_decode_component(
                    input.data() + value_start, end - value_start));
            }
        }
        if (amp == std::string::npos) break;
        offset = amp + 1;
    }
    return native_http_json_string_map(entries);
}

static int64_t native_http_cookie_object(const std::string& header) {
    std::vector<std::pair<std::string, std::string>> entries;
    size_t offset = 0;
    while (offset <= header.size()) {
        size_t const semi = header.find(';', offset);
        size_t const end = semi == std::string::npos ? header.size() : semi;
        std::string segment = native_http_trim(header.substr(offset, end - offset));
        size_t const equal = segment.find('=');
        if (equal != std::string::npos && equal > 0) {
            std::string name = native_http_trim(segment.substr(0, equal));
            std::string value = native_http_decode_component(
                segment.data() + equal + 1, segment.size() - equal - 1);
            if (!name.empty()) entries.emplace_back(std::move(name), std::move(value));
        }
        if (semi == std::string::npos) break;
        offset = semi + 1;
    }
    return native_http_json_string_map(entries);
}

static int64_t native_http_box_text(const char* text, size_t length) {
    // A borrowed transport slice is allowed to represent an empty value with
    // a null pointer, but a null pointer can never carry a non-zero length.
    // Clamp the length before entering native string allocation; otherwise a
    // stale/invalid frame slice makes the allocator copy bytes from an empty
    // sentinel and can fault inside native_box_string_value_impl().
    if (!text) length = 0;
    VjNativeString* value = native_make_string_impl(text ? text : "", length);
    if (!value) return native_null_bits_impl();
    int64_t const bits = native_box_string_value_impl(value);
    vj_heap_free(value);
    return bits;
}

static int64_t native_http_body_value(const VjPendingRequest* request, int64_t headers_bits) {
    if (!request || !request->body || request->body_len == 0) return native_null_bits_impl();
    std::string content_type = native_http_header(request, "content-type");
    for (char& c : content_type) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (content_type.find("multipart/") == 0) {
        // Multipart remains on the general VJ parser until its native parser
        // has the same field/file contract. Do not silently change semantics.
        (void)headers_bits;
        return native_null_bits_impl();
    }
    if (content_type.find("application/x-www-form-urlencoded") == 0) {
        return native_http_query_object(request->body);
    }
    std::string trimmed = native_http_trim(std::string(request->body, request->body_len));
    bool looks_json = !trimmed.empty() &&
        (trimmed.front() == '{' || trimmed.front() == '[' || trimmed.front() == '"' ||
         trimmed.front() == 't' || trimmed.front() == 'f' || trimmed.front() == 'n' ||
         trimmed.front() == '-' || std::isdigit(static_cast<unsigned char>(trimmed.front())));
    if (content_type.find("text/") == 0 || content_type.find("application/octet-stream") == 0) {
        return native_http_box_text(request->body, request->body_len);
    }
    if (content_type.find("json") != std::string::npos || looks_json) {
        VjNativeString* value = native_make_string_impl(request->body, request->body_len);
        if (!value) return native_null_bits_impl();
        int64_t const parsed = native_builtin_json_parse_value_impl(value);
        vj_heap_free(value);
        return parsed;
    }
    return native_null_bits_impl();
}

struct NativeRequestFrameContext {
    static constexpr size_t inline_header_capacity = 16;

    VjPendingRequest request{};
    vj::runtime::VjHttpRequestFrame frame{};
    std::array<vj::runtime::VjHttpBorrowedHeader, inline_header_capacity> inline_headers{};
    std::vector<vj::runtime::VjHttpBorrowedHeader> frame_headers;
    size_t frame_header_count = 0;
    vj::runtime::VjHttpBorrowedRouteParam inline_route_param{};
    std::string path;
    std::string query;
    std::string original_url;
    std::string protocol;
    std::string hostname;
    std::string ip;
    int64_t headers_bits = 0;
    int64_t query_bits = 0;
    int64_t cookies_bits = 0;
    int64_t body_bits = 0;
    int64_t body_value_bits = 0;
    int64_t params_bits = 0;
    int64_t route_bits = 0;
    int64_t path_bits = 0;
    int64_t query_text_bits = 0;
    int64_t method_bits = 0;
    int64_t route_path_bits = 0;
    int64_t original_url_bits = 0;
    int64_t base_url_bits = 0;
    // Transport metadata is parsed once per request owner. Keep the boxed
    // string values alongside the parsed bytes so repeated Request field
    // reads do not allocate another VJ string for the same value.
    int64_t ip_bits = 0;
    int64_t hostname_bits = 0;
    int64_t protocol_bits = 0;
    std::string route_method;
    std::string base_url;
    std::string route_path;
    std::string route_param_name;
    std::string route_param_value;
    bool route_direct = false;
    bool request_metadata_loaded = false;
    bool transport_metadata_loaded = false;
    // A managed Request frame can be destroyed before its async route settles.
    // In that case the response lifetime still owns this context and the
    // frame destructor must not return it to the pool for another request.
    bool async_lifetime_owned = false;
};

static bool native_http_lifetime_trace_enabled() {
    static const bool enabled =
        ::vj::runtime::runtime_diagnostic_config().native_lifetime_trace_set;
    return enabled;
}

// libuv separates long-lived handles from one-shot request records and returns
// completed records to an owner-local pool.  Do the same for the native HTTP
// frame context: it owns only one request, is never shared between workers,
// and can be recycled only after the lazy Request object has released its
// frame.  Retaining the vectors/strings also avoids repeating allocator and
// capacity growth work on the common keep-alive path.
class NativeRequestFrameContextPool {
public:
    static constexpr size_t kMaxEntries = 32;

    ~NativeRequestFrameContextPool() {
        for (size_t index = 0; index < count_; ++index) delete entries_[index];
    }

    NativeRequestFrameContext* take() {
        if (count_ == 0) return new (std::nothrow) NativeRequestFrameContext{};
        NativeRequestFrameContext* const context = entries_[--count_];
        entries_[count_] = nullptr;
        if (native_http_lifetime_trace_enabled()) {
            std::fprintf(stderr, "[VJ_LIFETIME] frame.take context=%p pooled_remaining=%zu\n",
                         static_cast<void*>(context), count_);
        }
        return context;
    }

    bool recycle(NativeRequestFrameContext* context) {
        if (!context || count_ == kMaxEntries) return false;
        if (native_http_lifetime_trace_enabled()) {
            std::fprintf(stderr, "[VJ_LIFETIME] frame.recycle context=%p pooled_before=%zu\n",
                         static_cast<void*>(context), count_);
        }
        context->request = {};
        context->frame = {};
        context->frame_headers.clear();
        context->frame_header_count = 0;
        context->path.clear();
        context->query.clear();
        context->original_url.clear();
        context->protocol.clear();
        context->hostname.clear();
        context->ip.clear();
        context->headers_bits = 0;
        context->query_bits = 0;
        context->cookies_bits = 0;
        context->body_bits = 0;
        context->body_value_bits = 0;
        context->params_bits = 0;
        context->route_bits = 0;
        context->path_bits = 0;
        context->query_text_bits = 0;
        context->method_bits = 0;
        context->route_path_bits = 0;
        context->original_url_bits = 0;
        context->base_url_bits = 0;
        context->ip_bits = 0;
        context->hostname_bits = 0;
        context->protocol_bits = 0;
        context->route_method.clear();
        context->base_url.clear();
        context->route_path.clear();
        context->route_param_name.clear();
        context->route_param_value.clear();
        context->route_direct = false;
        context->request_metadata_loaded = false;
        context->transport_metadata_loaded = false;
        context->async_lifetime_owned = false;
        entries_[count_++] = context;
        return true;
    }

private:
    std::array<NativeRequestFrameContext*, kMaxEntries> entries_{};
    size_t count_ = 0;
};

static thread_local NativeRequestFrameContextPool g_native_request_frame_context_pool;

static void native_http_recycle_frame_context(NativeRequestFrameContext* context) {
    if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr, "[VJ_LIFETIME] frame.recycle.request context=%p\n",
                     static_cast<void*>(context));
    }
    if (!g_native_request_frame_context_pool.recycle(context)) delete context;
}

static char* native_http_duplicate_pending_c_string(const char* value) {
    if (!value) return nullptr;
    size_t const length = std::strlen(value);
    auto* const copy = static_cast<char*>(vj_heap_alloc(length + 1));
    if (!copy) return nullptr;
    std::memcpy(copy, value, length);
    copy[length] = '\0';
    return copy;
}

static char* native_http_duplicate_pending_bytes(const char* value, size_t length) {
    if (!value) return nullptr;
    auto* const copy = static_cast<char*>(vj_heap_alloc(length + 1));
    if (!copy) return nullptr;
    if (length != 0) std::memcpy(copy, value, length);
    copy[length] = '\0';
    return copy;
}

static bool native_http_promote_pending_request(VjPendingRequest* request) {
    if (!request || (request->flags & VJ_PENDING_REQUEST_FIELDS_BORROWED) == 0) {
        return true;
    }

    VjPendingRequest owned = *request;
    owned.flags = (request->flags & ~VJ_PENDING_REQUEST_FIELDS_BORROWED) |
        VJ_PENDING_REQUEST_FIELDS_OWNED;
    owned.method = native_http_duplicate_pending_c_string(request->method);
    owned.uri = native_http_duplicate_pending_c_string(request->uri);
    owned.query = native_http_duplicate_pending_c_string(request->query);
    owned.body = native_http_duplicate_pending_bytes(request->body, request->body_len);
    owned.headers = native_http_duplicate_pending_c_string(request->headers);
    owned.header_fields = nullptr;

    bool valid = (!request->method || owned.method) &&
        (!request->uri || owned.uri) &&
        (!request->query || owned.query) &&
        (!request->body || owned.body) &&
        (!request->headers || owned.headers);
    if (valid && request->header_count != 0) {
        if (!request->header_fields) {
            valid = false;
        } else {
            owned.header_fields = static_cast<VjPendingHeader*>(
                vj_heap_calloc(request->header_count, sizeof(VjPendingHeader)));
            valid = owned.header_fields != nullptr;
            for (size_t index = 0; valid && index < request->header_count; ++index) {
                owned.header_fields[index].key = native_http_duplicate_pending_c_string(
                    request->header_fields[index].key);
                owned.header_fields[index].value = native_http_duplicate_pending_c_string(
                    request->header_fields[index].value);
                valid = (!request->header_fields[index].key ||
                         owned.header_fields[index].key) &&
                    (!request->header_fields[index].value ||
                     owned.header_fields[index].value);
            }
        }
    }
    if (!valid) {
        vj_backend_pending_request_release(&owned);
        return false;
    }

    *request = owned;
    return true;
}

// A direct frame is valid only for the current owner turn. Promotion must
// therefore create a second pending-request record whose bytes are owned by
// the new lazy Request; copying the frame pointers alone would make an
// asynchronous continuation observe freed transport storage.
static bool native_http_clone_pending_request(const VjPendingRequest& source,
                                              VjPendingRequest* clone) {
    if (!clone || source.abi_version != VJ_PENDING_REQUEST_ABI_VERSION ||
        source.ev_type != VJ_NET_EV_HTTP ||
        (source.flags & VJ_PENDING_REQUEST_BODY_STAGED) != 0 ||
        (source.body_len != 0 && source.body == nullptr)) {
        return false;
    }
    *clone = source;
    clone->backend_opaque = nullptr;
    clone->flags = (source.flags &
                    ~(VJ_PENDING_REQUEST_FIELDS_OWNED |
                      VJ_PENDING_REQUEST_FIELDS_BORROWED |
                      VJ_PENDING_REQUEST_BODY_STAGED)) |
        VJ_PENDING_REQUEST_FIELDS_BORROWED;
    return native_http_promote_pending_request(clone);
}

static std::string native_http_frame_header(
    const vj::runtime::VjHttpRequestFrame& frame, const char* name) {
    if (!name) return {};
    const size_t requested_length = std::strlen(name);
    for (size_t index = 0; index < frame.header_count; ++index) {
        const vj::runtime::VjHttpBorrowedHeader& header = frame.headers[index];
        if (header.name.size != requested_length || !header.name.data) continue;
        bool matches = true;
        for (size_t character = 0; character < requested_length; ++character) {
            const unsigned char actual = static_cast<unsigned char>(header.name.data[character]);
            const unsigned char expected = static_cast<unsigned char>(name[character]);
            if (std::tolower(actual) != std::tolower(expected)) {
                matches = false;
                break;
            }
        }
        if (matches) {
            return std::string(header.value.data ? header.value.data : "", header.value.size);
        }
    }
    return {};
}

static VjNativeString* native_http_request_frame_header(void* opaque,
                                                        const VjNativeString* name,
                                                        bool trim) {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    const auto* frame = context ? &context->frame : nullptr;
    if (!trim) return vj::runtime::native_net_http_frame_header_impl(frame, name);
    if (!frame || !name || name->length <= 0) return native_make_string_impl("", 0);
    for (size_t index = 0; index < frame->header_count; ++index) {
        const vj::runtime::VjHttpBorrowedHeader& header = frame->headers[index];
        if (!native_case_insensitive_equals(header.name.data, header.name.size,
                                             name->chars, static_cast<size_t>(name->length))) {
            continue;
        }
        size_t start = 0;
        size_t end = header.value.size;
        while (start < end && std::isspace(static_cast<unsigned char>(header.value.data[start]))) {
            ++start;
        }
        while (end > start && std::isspace(static_cast<unsigned char>(header.value.data[end - 1]))) {
            --end;
        }
        return native_make_string_impl(header.value.data + start, end - start);
    }
    return native_make_string_impl("", 0);
}

static void native_http_load_request_metadata(NativeRequestFrameContext* context);

static VjNativeString* native_http_request_frame_query(void* opaque,
                                                       const VjNativeString* name) {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context || !name || name->length < 0) return native_make_string_impl("", 0);
    native_http_load_request_metadata(context);
    std::string const result = native_http_query_lookup(
        context->query, std::string_view(name->chars, static_cast<size_t>(name->length)));
    return native_make_string_impl(result.data(), result.size());
}

static std::string native_http_request_ip(const VjPendingRequest& request) {
    std::string ip = native_http_header(&request, "x-forwarded-for");
    size_t const comma = ip.find(',');
    if (comma != std::string::npos) ip.resize(comma);
    ip = native_http_trim(ip);
    if (ip.empty()) ip = native_http_trim(native_http_header(&request, "x-real-ip"));
    return ip;
}

static std::string native_http_request_hostname(const VjPendingRequest& request) {
    std::string hostname = native_http_trim(native_http_header(&request, "host"));
    if (!hostname.empty() && hostname.front() == '[') {
        size_t const close = hostname.find(']');
        if (close != std::string::npos && close > 1) hostname = hostname.substr(1, close - 1);
    } else if (hostname.find(':') == hostname.rfind(':') &&
               hostname.find(':') != std::string::npos) {
        hostname.resize(hostname.find(':'));
    }
    return hostname;
}

static std::string native_http_request_protocol(const VjPendingRequest& request) {
    std::string protocol = native_http_header(&request, "x-forwarded-proto");
    for (char& value : protocol) {
        value = static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
    }
    return protocol == "https" ? "https" : "http";
}

static void native_http_load_request_metadata(NativeRequestFrameContext* context) {
    if (!context || context->request_metadata_loaded) return;

    size_t const question = context->request.uri
        ? std::string(context->request.uri).find('?') : std::string::npos;
    std::string uri = context->request.uri ? context->request.uri : "";
    context->path = question == std::string::npos ? uri : uri.substr(0, question);
    context->query = question == std::string::npos
        ? (context->request.query ? context->request.query : "")
        : uri.substr(question + 1);
    context->path = native_http_trim(context->path);
    if (context->path.empty()) context->path = "/";
    if (context->path != "*" && context->path.front() != '/') context->path.insert(0, "/");
    context->original_url = context->path;
    if (!context->query.empty()) context->original_url += "?" + context->query;
    context->protocol = native_http_request_protocol(context->request);
    context->hostname = native_http_request_hostname(context->request);
    context->ip = native_http_request_ip(context->request);
    context->frame.query = {context->query.data(), context->query.size()};
    context->request_metadata_loaded = true;
}

static void native_http_load_request_transport_metadata(NativeRequestFrameContext* context) {
    if (!context || context->transport_metadata_loaded) return;
    context->protocol = native_http_request_protocol(context->request);
    context->hostname = native_http_request_hostname(context->request);
    context->ip = native_http_request_ip(context->request);
    context->transport_metadata_loaded = true;
}

bool native_net_http_frame_secure_impl(const vj::runtime::VjHttpRequestFrame* frame) {
    auto* const context = frame
        ? static_cast<NativeRequestFrameContext*>(frame->owner) : nullptr;
    if (!context) return false;
    native_http_load_request_transport_metadata(context);
    return context->protocol == "https";
}

bool native_net_http_frame_hostname_equals_impl(
    const vj::runtime::VjHttpRequestFrame* frame, const char* expected,
    int64_t expected_len) {
    auto* const context = frame
        ? static_cast<NativeRequestFrameContext*>(frame->owner) : nullptr;
    if (!context || !expected || expected_len < 0) return false;
    native_http_load_request_transport_metadata(context);
    return context->hostname.size() == static_cast<size_t>(expected_len) &&
           std::memcmp(context->hostname.data(), expected,
                       static_cast<size_t>(expected_len)) == 0;
}

bool native_net_http_frame_hostname_is_local_impl(
    const vj::runtime::VjHttpRequestFrame* frame) {
    auto* const context = frame
        ? static_cast<NativeRequestFrameContext*>(frame->owner) : nullptr;
    if (!context) return false;
    native_http_load_request_transport_metadata(context);

    std::string_view const hostname(context->hostname);
    static constexpr std::string_view local_hosts[] = {
        "localhost", "127.0.0.1", "::1", "[::1]"
    };
    for (std::string_view const local_host : local_hosts) {
        if (hostname.size() != local_host.size()) continue;
        bool matches = true;
        for (size_t index = 0; index < hostname.size(); ++index) {
            if (std::tolower(static_cast<unsigned char>(hostname[index])) !=
                std::tolower(static_cast<unsigned char>(local_host[index]))) {
                matches = false;
                break;
            }
        }
        if (matches) return true;
    }
    return false;
}

static void native_http_request_frame_release(void* opaque,
                                              vj::runtime::VjHttpRequestFrame* /*frame*/) noexcept {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context) return;
    vj_backend_pending_request_release(&context->request);
}

static void native_http_request_frame_destroy(void* opaque) {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context) return;
    context->frame.release();
    if (!context->async_lifetime_owned) {
        native_http_recycle_frame_context(context);
    } else if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_LIFETIME] frame.destroy.defer context=%p async_owner=1\n",
                     static_cast<void*>(context));
    }
}

static int64_t native_http_request_frame_load(void* opaque, int64_t field_index) {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context || field_index < 0 ||
        field_index >= static_cast<int64_t>(VJ_HTTP_REQUEST_FIELD_COUNT)) {
        return native_null_bits_impl();
    }
    VjPendingRequest const& request = context->request;
    vj::runtime::VjHttpRequestFrame const& frame = context->frame;
    switch (field_index) {
        case static_cast<int64_t>(VjHttpRequestField::method):
            if (!context->method_bits) {
                native_http_profile_request_method_boxed_cache(false);
                context->method_bits = native_http_box_text(frame.method.data, frame.method.size);
            } else {
                native_http_profile_request_method_boxed_cache(true);
            }
            return context->method_bits;
        case static_cast<int64_t>(VjHttpRequestField::path):
            native_http_load_request_metadata(context);
            if (!context->path_bits) {
                native_http_profile_request_path_boxed_cache(false);
                context->path_bits = native_http_box_text(context->path.data(), context->path.size());
            } else {
                native_http_profile_request_path_boxed_cache(true);
            }
            return context->path_bits;
        case static_cast<int64_t>(VjHttpRequestField::query):
            native_http_load_request_metadata(context);
            if (!context->query_text_bits) {
                native_http_profile_request_query_boxed_cache(false);
                context->query_text_bits = native_http_box_text(
                    context->query.data(), context->query.size());
            } else {
                native_http_profile_request_query_boxed_cache(true);
            }
            return context->query_text_bits;
        case static_cast<int64_t>(VjHttpRequestField::queryParams):
            native_http_load_request_metadata(context);
            if (!context->query_bits) context->query_bits = native_http_query_object(context->query.c_str());
            return context->query_bits;
        case static_cast<int64_t>(VjHttpRequestField::body):
            if (!context->body_bits) context->body_bits = native_http_box_text(frame.body.data, frame.body.size);
            return context->body_bits;
        case static_cast<int64_t>(VjHttpRequestField::bodyValue):
            if (!context->body_value_bits) {
                if (!context->headers_bits) context->headers_bits = native_http_json_string_map([&] {
                    std::vector<std::pair<std::string, std::string>> entries;
                    for (size_t i = 0; i < frame.header_count; ++i) {
                        const auto& header = frame.headers[i];
                        if (header.name.data) entries.emplace_back(
                            std::string(header.name.data, header.name.size),
                            std::string(header.value.data ? header.value.data : "", header.value.size));
                    }
                    return entries;
                }());
                context->body_value_bits = native_http_body_value(&request, context->headers_bits);
            }
            return context->body_value_bits;
        case static_cast<int64_t>(VjHttpRequestField::headers):
            if (!context->headers_bits) context->headers_bits = native_http_json_string_map([&] {
                std::vector<std::pair<std::string, std::string>> entries;
                for (size_t i = 0; i < frame.header_count; ++i) {
                    const auto& header = frame.headers[i];
                    if (header.name.data) entries.emplace_back(
                        std::string(header.name.data, header.name.size),
                        std::string(header.value.data ? header.value.data : "", header.value.size));
                }
                return entries;
            }());
            return context->headers_bits;
        case static_cast<int64_t>(VjHttpRequestField::connId):
            return native_box_int_value_impl(static_cast<int64_t>(request.conn_id));
        case static_cast<int64_t>(VjHttpRequestField::serverId):
            return native_box_int_value_impl(request.server_id);
        case static_cast<int64_t>(VjHttpRequestField::params):
            if (!context->params_bits) {
                int64_t const params_object = native_array_new_with_capacity_impl(
                    static_cast<int64_t>(frame.route_param_count));
                context->params_bits = params_object;
                uint32_t const param_type = native_net_type_id_by_name(
                    "RequestParam", "std.httpTypes");
                for (size_t index = 0; context->params_bits &&
                                      index < frame.route_param_count; ++index) {
                    int64_t const param = native_rt_object_new_typed_impl(2, param_type);
                    if (!param) break;
                    native_rt_object_set_static_field_name_impl(param, 0, "name");
                    native_rt_object_set_static_field_name_impl(param, 1, "value");
                    native_rt_object_set_field_impl(
                        param, 0, native_http_box_text(frame.route_params[index].name.data,
                                                       frame.route_params[index].name.size));
                    native_rt_object_set_field_impl(
                        param, 1, native_http_box_text(frame.route_params[index].value.data,
                                                       frame.route_params[index].value.size));
                    int64_t const boxed_param = native_box_object_bits_impl(param);
                    if (!native_array_push_impl(context->params_bits, boxed_param)) break;
                }
                context->params_bits = native_box_object_bits_impl(params_object);
            }
            return context->params_bits;
        case static_cast<int64_t>(VjHttpRequestField::cookies):
            if (!context->cookies_bits) {
                context->cookies_bits = native_http_cookie_object(native_http_frame_header(frame, "cookie"));
            }
            return context->cookies_bits;
        case static_cast<int64_t>(VjHttpRequestField::ip):
            native_http_load_request_transport_metadata(context);
            if (!context->ip_bits) {
                native_http_profile_transport_boxed_cache(false);
                context->ip_bits = native_http_box_text(context->ip.data(), context->ip.size());
            } else {
                native_http_profile_transport_boxed_cache(true);
            }
            return context->ip_bits;
        case static_cast<int64_t>(VjHttpRequestField::hostname):
            native_http_load_request_transport_metadata(context);
            if (!context->hostname_bits) {
                native_http_profile_transport_boxed_cache(false);
                context->hostname_bits = native_http_box_text(
                    context->hostname.data(), context->hostname.size());
            } else {
                native_http_profile_transport_boxed_cache(true);
            }
            return context->hostname_bits;
        case static_cast<int64_t>(VjHttpRequestField::protocol):
            native_http_load_request_transport_metadata(context);
            if (!context->protocol_bits) {
                native_http_profile_transport_boxed_cache(false);
                context->protocol_bits = native_http_box_text(
                    context->protocol.data(), context->protocol.size());
            } else {
                native_http_profile_transport_boxed_cache(true);
            }
            return context->protocol_bits;
        case static_cast<int64_t>(VjHttpRequestField::secure):
            native_http_load_request_transport_metadata(context);
            return native_box_bool_value_impl(context->protocol == "https");
        case static_cast<int64_t>(VjHttpRequestField::baseUrl):
            if (!context->base_url_bits) {
                native_http_profile_request_base_url_boxed_cache(false);
                context->base_url_bits = native_http_box_text(
                    context->base_url.data(), context->base_url.size());
            } else {
                native_http_profile_request_base_url_boxed_cache(true);
            }
            return context->base_url_bits;
        case static_cast<int64_t>(VjHttpRequestField::routePath):
            if (!context->route_path_bits) {
                native_http_profile_request_route_path_boxed_cache(false);
                context->route_path_bits = native_http_box_text(
                    context->route_path.data(), context->route_path.size());
            } else {
                native_http_profile_request_route_path_boxed_cache(true);
            }
            return context->route_path_bits;
        case static_cast<int64_t>(VjHttpRequestField::route):
            if (!context->route_bits) {
                uint32_t const route_type = native_net_type_id_by_name(
                    "RequestRoute", "std.httpTypes");
                int64_t const route_object = native_rt_object_new_typed_impl(3, route_type);
                context->route_bits = route_object;
                static const char* const route_names[] = {"method", "path", "direct"};
                for (int64_t i = 0; i < 3; ++i) {
                    native_rt_object_set_static_field_name_impl(
                        context->route_bits, i, route_names[i]);
                }
                native_rt_object_set_field_impl(
                    context->route_bits, 0,
                    native_http_box_text(context->route_method.data(), context->route_method.size()));
                native_rt_object_set_field_impl(
                    context->route_bits, 1,
                    native_http_box_text(context->route_path.data(), context->route_path.size()));
                    native_rt_object_set_field_impl(
                        context->route_bits, 2, native_box_bool_value_impl(context->route_direct));
                context->route_bits = native_box_object_bits_impl(route_object);
            }
            return context->route_bits;
        case static_cast<int64_t>(VjHttpRequestField::originalUrl):
            native_http_load_request_metadata(context);
            if (!context->original_url_bits) {
                native_http_profile_request_original_url_boxed_cache(false);
                context->original_url_bits = native_http_box_text(
                    context->original_url.data(), context->original_url.size());
            } else {
                native_http_profile_request_original_url_boxed_cache(true);
            }
            return context->original_url_bits;
        default:
            return native_null_bits_impl();
    }
}

static int64_t native_http_request_frame_length(void* opaque, int64_t field_index) {
    auto* context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context || field_index != static_cast<int64_t>(VjHttpRequestField::body)) return -1;
    return static_cast<int64_t>(context->frame.body.size);
}

static bool native_http_request_frame_route_context(
    void* opaque, const char* method, std::size_t method_size,
    const char* base_url, std::size_t base_url_size,
    const char* route_path, std::size_t route_path_size, bool direct) {
    auto* const context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context || !method || !base_url || !route_path) return false;
    context->route_method.assign(method, method_size);
    context->base_url.assign(base_url, base_url_size);
    context->route_path.assign(route_path, route_path_size);
    context->route_direct = direct;
    return true;
}

static int64_t native_http_request_route_field_load(void* opaque, int64_t field_index) {
    auto* const context = static_cast<NativeRequestFrameContext*>(opaque);
    if (!context) return native_null_bits_impl();
    switch (field_index) {
        case 0:
            return native_http_box_text(context->route_method.data(),
                                        context->route_method.size());
        case 1:
            return native_http_box_text(context->route_path.data(),
                                        context->route_path.size());
        case 2:
            return native_box_bool_value_impl(context->route_direct);
        default:
            return native_null_bits_impl();
    }
}

int64_t native_rt_http_managed_request_field(int64_t handle, int64_t field_index) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::request || !token->frame) {
        return native_null_bits_impl();
    }
    return token->frame->field_loader
        ? token->frame->field_loader(token->frame->owner, field_index)
        : native_http_request_frame_load(token->frame->owner, field_index);
}

int64_t native_rt_http_managed_request_field_length(int64_t handle, int64_t field_index) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::request || !token->frame) {
        return -1;
    }
    return token->frame->field_length_loader
        ? token->frame->field_length_loader(token->frame->owner, field_index)
        : native_http_request_frame_length(token->frame->owner, field_index);
}

VjNativeString* native_rt_http_managed_request_header(
    int64_t handle, const VjNativeString* name, bool trim) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::request || !token->frame) {
        return native_make_string_impl("", 0);
    }
    VjNativeString* value = native_net_http_frame_header_impl(token->frame, name);
    if (!trim) return value;
    VjNativeString* trimmed = string_trim_impl(value);
    vj_heap_free(value);
    return trimmed;
}

VjNativeString* native_rt_http_managed_request_query(
    int64_t handle, const VjNativeString* name) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::request || !token->frame ||
        !name) {
        return native_make_string_impl("", 0);
    }
    // Keep the managed-frame fast accessor on the same semantic owner as the
    // ordinary frame accessor: percent-decode names and values, and let the
    // last occurrence win for repeated query keys. Duplicating this parser
    // here had caused the fixed-frame lane to return the first raw value.
    return native_http_request_frame_query(token->frame->owner, name);
}

VjNativeString* native_rt_http_managed_request_id(int64_t handle) {
    auto* token = native_http_managed_frame_token(handle);
    return native_http_frame_request_id_impl(token ? token->frame : nullptr);
}

int64_t native_rt_http_managed_response_field(int64_t handle, int64_t field_index) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response || !token->frame) {
        return native_null_bits_impl();
    }
    switch (field_index) {
        case static_cast<int64_t>(VjHttpResponseField::server):
            return native_box_int_value_impl(token->frame->server_id);
        case static_cast<int64_t>(VjHttpResponseField::connection):
            return native_box_int_value_impl(static_cast<int64_t>(token->frame->connection_id));
        case static_cast<int64_t>(VjHttpResponseField::status):
            return native_box_int_value_impl(token->status);
        default:
            return native_null_bits_impl();
    }
}

int64_t native_rt_http_managed_response_set_status(int64_t handle, int64_t status) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response ||
        status < 100 || status > 999) return 0;
    token->status = status;
    return handle;
}

int64_t native_rt_http_managed_response_set_header(
    int64_t handle, const VjNativeString* name, const VjNativeString* value) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response || !name || !value ||
        name->length <= 0 || value->length < 0 ||
        std::memchr(name->chars, '\r', static_cast<size_t>(name->length)) != nullptr ||
        std::memchr(name->chars, '\n', static_cast<size_t>(name->length)) != nullptr ||
        std::memchr(value->chars, '\r', static_cast<size_t>(value->length)) != nullptr ||
        std::memchr(value->chars, '\n', static_cast<size_t>(value->length)) != nullptr) return 0;
    token->headers.append(name->chars, static_cast<size_t>(name->length));
    token->headers.append(": ");
    token->headers.append(value->chars, static_cast<size_t>(value->length));
    token->headers.append("\r\n");
    return handle;
}

int64_t native_rt_http_managed_response_set_api_headers(int64_t handle) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response) return 0;
    token->apply_api_transport_headers = true;
    return handle;
}

bool native_rt_http_managed_response_send_json(int64_t handle, int64_t data_bits) {
    auto* token = native_http_managed_frame_token(handle);
    if (!token || token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink) {
        return false;
    }
    NativeJsonBuffer body;
    if (!native_builtin_json_stringify_value_owned_impl(data_bits, &body)) return false;
    VjHttpResponseSink* const owner_sink = g_vj_http_response_sink
        ? g_vj_http_response_sink : token->sink;
    std::string headers = "Content-Type: application/json\r\n";
    if (owner_sink == token->sink) {
        headers.append(token->headers);
    } else {
        VjHttpBorrowedSlice const owner_headers = owner_sink->headers();
        if (owner_headers.data && owner_headers.size != 0) {
            headers.append(owner_headers.data, owner_headers.size);
        }
    }
    VjHttpResponseCommit commit{};
    commit.status = owner_sink == token->sink
        ? static_cast<int32_t>(token->status) : owner_sink->status();
    commit.headers = {headers.data(), headers.size()};
    commit.body = {body.data(), body.size()};
    commit.apply_api_transport_headers = owner_sink == token->sink
        ? token->apply_api_transport_headers : owner_sink->apply_api_transport_headers();
    bool const committed = owner_sink->commit(commit);
    return committed;
}

extern "C" int64_t vj_net_http_direct_request_field(
    int64_t handle, int64_t field_index) {
    VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(handle);
    return frame && frame->field_loader
        ? frame->field_loader(frame->owner, field_index)
        : frame ? native_http_request_frame_load(frame->owner, field_index)
                 : native_null_bits_impl();
}

extern "C" int64_t vj_net_http_direct_request_field_length(
    int64_t handle, int64_t field_index) {
    VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(handle);
    return frame && frame->field_length_loader
        ? frame->field_length_loader(frame->owner, field_index)
        : frame ? native_http_request_frame_length(frame->owner, field_index) : -1;
}

extern "C" VjNativeString* vj_net_http_direct_request_header(
    int64_t handle, const VjNativeString* name, bool trim) {
    VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(handle);
    if (!frame) return native_make_string_impl("", 0);
    VjNativeString* value = native_net_http_frame_header_impl(frame, name);
    if (!trim || !value) return value;
    VjNativeString* const trimmed = string_trim_impl(value);
    vj_heap_free(value);
    return trimmed;
}

extern "C" VjNativeString* vj_net_http_direct_request_query(
    int64_t handle, const VjNativeString* name) {
    VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(handle);
    if (!frame || !name) return native_make_string_impl("", 0);
    std::string_view const query(frame->query.data ? frame->query.data : "",
                                 frame->query.size);
    std::string const result = native_http_query_lookup(
        query, std::string_view(name->chars, static_cast<size_t>(name->length)));
    return native_make_string_impl(result.data(), result.size());
}

extern "C" VjNativeString* vj_net_http_direct_request_id(int64_t handle) {
    VjHttpRequestFrame* const frame = vj_net_http_direct_request_frame(handle);
    return native_http_frame_request_id_impl(frame);
}

static NativeRequestFrameContext* native_http_prepare_frame(
    VjPendingRequest* request, bool materialize_request_fields,
    NativeRequestFrameContext* storage = nullptr) {
    if (!request || request->ev_type != VJ_NET_EV_HTTP) return 0;

    auto* context = storage;
    if (!context) {
        context = g_native_request_frame_context_pool.take();
    }
    if (!context) return 0;
    if (materialize_request_fields && !native_http_promote_pending_request(request)) {
        if (!storage) native_http_recycle_frame_context(context);
        return 0;
    }
    context->request = *request;
    *request = {};

    context->frame.server_id = context->request.server_id;
    // The frame carries the shape produced by the request-frame owner, not a
    // value copied from the route plan. The route guard must compare these
    // independently so a stale or incompatible sidecar can deopt safely.
    static thread_local uint32_t request_shape_cache = 0;
    if (request_shape_cache == 0) {
        request_shape_cache = native_net_type_id_by_name(
            "Request", "std.httpTypes");
    }
    context->frame.shape_id = request_shape_cache;
    context->frame.connection_id = context->request.conn_id;
    context->frame.method = {context->request.method,
                             context->request.method ? std::strlen(context->request.method) : 0};
    context->frame.uri = {context->request.uri,
                          context->request.uri ? std::strlen(context->request.uri) : 0};
    context->frame.query = {
        context->request.query,
        context->request.query ? std::strlen(context->request.query) : 0
    };
    context->frame.body = {context->request.body, context->request.body_len};
    if (context->request.header_count > NativeRequestFrameContext::inline_header_capacity) {
        context->frame_headers.reserve(context->request.header_count);
    }
    for (size_t index = 0; index < context->request.header_count; ++index) {
        const VjPendingHeader& header = context->request.header_fields[index];
        vj::runtime::VjHttpBorrowedHeader const borrowed_header{
            {header.key, header.key ? std::strlen(header.key) : 0},
            {header.value, header.value ? std::strlen(header.value) : 0},
        };
        if (index < NativeRequestFrameContext::inline_header_capacity) {
            context->inline_headers[index] = borrowed_header;
        } else {
            context->frame_headers.push_back(borrowed_header);
        }
    }
    context->frame_header_count = context->request.header_count;
    context->frame.headers = context->request.header_count <=
            NativeRequestFrameContext::inline_header_capacity
        ? context->inline_headers.data() : context->frame_headers.data();
    context->frame.header_count = context->frame_header_count;
    context->frame.route_params = nullptr;
    context->frame.route_param_count = 0;
    context->frame.owner = context;
    context->frame.field_loader = native_http_request_frame_load;
    context->frame.field_length_loader = native_http_request_frame_length;
    context->frame.route_context_loader = native_http_request_frame_route_context;
    context->frame.route_field_loader = native_http_request_route_field_load;
    context->frame.release_fn = native_http_request_frame_release;

    return context;
}

static NativeRequestFrameContext* native_http_clone_frame_context(
    const NativeRequestFrameContext* source) {
    if (!source || source->frame.field_loader != native_http_request_frame_load ||
        source->frame.owner != source ||
        source->frame.route_param_count > 1 ||
        (source->frame.route_param_count != 0 && !source->frame.route_params)) {
        return nullptr;
    }

    VjPendingRequest cloned_request{};
    if (!native_http_clone_pending_request(source->request, &cloned_request)) return nullptr;

    NativeRequestFrameContext* const promoted =
        g_native_request_frame_context_pool.take();
    if (!promoted) {
        vj_backend_pending_request_release(&cloned_request);
        return nullptr;
    }
    if (!native_http_prepare_frame(&cloned_request, false, promoted)) {
        vj_backend_pending_request_release(&cloned_request);
        native_http_recycle_frame_context(promoted);
        return nullptr;
    }

    promoted->route_method = source->route_method;
    promoted->base_url = source->base_url;
    promoted->route_path = source->route_path;
    promoted->route_direct = source->route_direct;
    if (source->frame.route_param_count == 1) {
        const vj::runtime::VjHttpBorrowedRouteParam& parameter =
            source->frame.route_params[0];
        if ((parameter.name.size != 0 && !parameter.name.data) ||
            (parameter.value.size != 0 && !parameter.value.data)) {
            promoted->frame.release();
            native_http_recycle_frame_context(promoted);
            return nullptr;
        }
        promoted->route_param_name.assign(
            parameter.name.data ? parameter.name.data : "", parameter.name.size);
        promoted->route_param_value.assign(
            parameter.value.data ? parameter.value.data : "", parameter.value.size);
        promoted->inline_route_param = {
            {promoted->route_param_name.data(), promoted->route_param_name.size()},
            {promoted->route_param_value.data(), promoted->route_param_value.size()},
        };
        promoted->frame.route_params = &promoted->inline_route_param;
        promoted->frame.route_param_count = 1;
    }
    return promoted;
}

static int64_t native_http_lazy_typed_request_from_context(
    NativeRequestFrameContext* context, const char* route_method = nullptr,
    const char* route_path = nullptr, VjPendingRequest** bound_request = nullptr,
    const char* route_base_url = nullptr) {
    if (!context) return 0;
    bool const debug_timing = std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG") != nullptr;
    auto const debug_step = [&](const char* stage,
                                std::chrono::steady_clock::time_point started) {
        if (!debug_timing) return;
        double const elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] stage=%s elapsed_ms=%.3f\n", stage, elapsed);
    };
    auto step_started = std::chrono::steady_clock::now();
    if (bound_request) *bound_request = &context->request;
    if (route_method) context->route_method = route_method;
    if (route_path) context->route_path = route_path;
    if (route_base_url) context->base_url = route_base_url;
    if (route_method || route_path || route_base_url) context->route_direct = true;
    debug_step("typed_register_metadata", step_started);
    // Linked application metadata is immutable for the lifetime of the
    // runtime. Keep the resolved shape id thread-local so every request does
    // not reacquire the introspection registry lock. A zero result is not
    // cached, preserving retry behavior if metadata registration is delayed.
    static thread_local uint32_t request_type_cache = 0;
    if (request_type_cache == 0) {
        request_type_cache = native_net_type_id_by_name(
            "Request", "std.httpTypes");
    }
    uint32_t const request_type = request_type_cache;
    if (request_type == 0) {
        context->frame.release();
        native_http_recycle_frame_context(context);
        return 0;
    }
    debug_step("typed_type_lookup", step_started);
    context->frame.shape_id = request_type;

    step_started = std::chrono::steady_clock::now();
    int64_t const result = native_rt_http_request_frame_new_impl(
        request_type, native_http_request_frame_load, native_http_request_frame_length,
        native_http_request_frame_header, native_http_request_frame_query,
        native_http_request_frame_destroy, context);
    if (!result) {
        context->frame.release();
        native_http_recycle_frame_context(context);
        return 0;
    }
    debug_step("typed_object_allocate", step_started);
    (void)native_rt_object_mark_http_request_frame_impl(result, request_type);
    debug_step("typed_object_mark", step_started);
    step_started = std::chrono::steady_clock::now();
    int64_t const boxed_result = native_box_object_bits_impl(result);
    int64_t const tracked_result = native_track_returned_aggregate_impl(boxed_result);
    debug_step("typed_return_track", step_started);
    native_http_profile_boundary(
        NativeHttpProfileBoundary::managed_value_materialization);
    return tracked_result;
}

static int64_t native_http_lazy_typed_request(VjPendingRequest* request,
                                              const char* route_method = nullptr,
                                              const char* route_path = nullptr,
                                              VjPendingRequest** bound_request = nullptr) {
    NativeRequestFrameContext* const context = native_http_prepare_frame(request, true);
    return native_http_lazy_typed_request_from_context(
        context, route_method, route_path, bound_request);
}

static NativeRequestFrameContext* native_http_promote_frame_context(
    NativeRequestFrameContext* context, NativeRequestFrameContext* stack_storage) {
    if (!context || context != stack_storage) return context;
    NativeRequestFrameContext* const promoted =
        g_native_request_frame_context_pool.take();
    if (!promoted) return nullptr;
    if (!native_http_prepare_frame(&context->request, true, promoted)) {
        native_http_recycle_frame_context(promoted);
        return nullptr;
    }
    context->frame = {};
    return promoted;
}

static int64_t native_http_typed_request(const VjPendingRequest* request) { // NOLINT(readability-function-size)
    if (!request || request->ev_type != VJ_NET_EV_HTTP) return 0;
    native_net_register_linked_metadata();
    static thread_local uint32_t request_type_cache = 0;
    static thread_local uint32_t route_type_cache = 0;
    if (request_type_cache == 0) {
        request_type_cache = native_net_type_id_by_name(
            "Request", "std.httpTypes");
    }
    if (route_type_cache == 0) {
        route_type_cache = native_net_type_id_by_name(
            "RequestRoute", "std.httpTypes");
    }
    uint32_t const request_type = request_type_cache;
    uint32_t const route_type = route_type_cache;
    if (request_type == 0 || route_type == 0) return 0;

    std::string uri = request->uri ? request->uri : "";
    size_t const question = uri.find('?');
    std::string path = question == std::string::npos ? uri : uri.substr(0, question);
    std::string query = question == std::string::npos ? (request->query ? request->query : "")
                                                        : uri.substr(question + 1);
    path = native_http_trim(path);
    if (path.empty()) path = "/";
    if (path != "*" && path.front() != '/') path.insert(path.begin(), '/');
    std::string original_url = path;
    if (!query.empty()) original_url += "?" + query;

    std::string protocol = native_http_header(request, "x-forwarded-proto");
    for (char& c : protocol) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (protocol != "https") protocol = "http";
    std::string hostname = native_http_header(request, "host");
    hostname = native_http_trim(hostname);
    if (!hostname.empty() && hostname.front() == '[') {
        size_t const close = hostname.find(']');
        if (close != std::string::npos && close > 1) hostname = hostname.substr(1, close - 1);
    } else if (hostname.find(':') == hostname.rfind(':') && hostname.find(':') != std::string::npos) {
        hostname.resize(hostname.find(':'));
    }
    std::string ip = native_http_header(request, "x-forwarded-for");
    size_t const comma = ip.find(',');
    if (comma != std::string::npos) ip.resize(comma);
    ip = native_http_trim(ip);
    if (ip.empty()) ip = native_http_trim(native_http_header(request, "x-real-ip"));

    int64_t const headers_bits = native_http_json_string_map([&] {
        std::vector<std::pair<std::string, std::string>> entries;
        for (size_t i = 0; i < request->header_count; ++i) {
            if (request->header_fields[i].key) entries.emplace_back(
                request->header_fields[i].key,
                request->header_fields[i].value ? request->header_fields[i].value : "");
        }
        return entries;
    }());
    int64_t const query_bits = native_http_query_object(query.c_str());
    int64_t const cookies_bits = native_http_cookie_object(native_http_header(request, "cookie"));
    int64_t const body_bits = native_http_box_text(request->body, request->body_len);
    int64_t const body_value_bits = native_http_body_value(request, headers_bits);
    int64_t const params_bits = native_array_new_sized_impl(0);
    int64_t const route_bits = native_rt_object_new_typed_impl(3, route_type);
    int64_t const result = native_rt_object_new_typed_impl(19, request_type);
    if (!headers_bits || !query_bits || !cookies_bits || !params_bits || !route_bits || !result) {
        return 0;
    }

    static const char* const request_names[] = {
        "method", "path", "query", "queryParams", "body", "bodyValue", "headers",
        "connId", "serverId", "params", "cookies", "ip", "hostname", "protocol",
        "secure", "baseUrl", "routePath", "route", "originalUrl"};
    for (int64_t i = 0; i < 19; ++i) vj_rt_object_set_field_name(result, i, request_names[i]);
    static const char* const route_names[] = {"method", "path", "direct"};
    for (int64_t i = 0; i < 3; ++i) vj_rt_object_set_field_name(route_bits, i, route_names[i]);
    auto set_request_text = [result](int64_t index, const std::string& value) {
        vj_rt_object_set_field(result, index, native_http_box_text(value.data(), value.size()));
    };
    set_request_text(0, request->method ? request->method : "");
    set_request_text(1, path);
    set_request_text(2, query);
    vj_rt_object_set_field(result, 3, query_bits);
    vj_rt_object_set_field(result, 4, body_bits);
    vj_rt_object_set_field(result, 5, body_value_bits);
    vj_rt_object_set_field(result, 6, headers_bits);
    vj_rt_object_set_field(result, 7, native_box_int_value_impl(static_cast<int64_t>(request->conn_id)));
    vj_rt_object_set_field(result, 8, native_box_int_value_impl(request->server_id));
    vj_rt_object_set_field(result, 9, params_bits);
    vj_rt_object_set_field(result, 10, cookies_bits);
    set_request_text(11, ip);
    set_request_text(12, hostname);
    set_request_text(13, protocol);
    vj_rt_object_set_field(result, 14, native_box_bool_value_impl(protocol == "https"));
    set_request_text(15, "");
    set_request_text(16, "");
    vj_rt_object_set_field(route_bits, 0, native_http_box_text("", 0));
    vj_rt_object_set_field(route_bits, 1, native_http_box_text("", 0));
    vj_rt_object_set_field(route_bits, 2, native_box_bool_value_impl(false));
    vj_rt_object_set_field(result, 17, route_bits);
    set_request_text(18, original_url);
    return native_track_returned_aggregate_impl(native_box_object_bits_impl(result));
}
#endif

#ifdef VJ_HAS_LIBUV
static char* native_pending_to_json(const VjPendingRequest* r) {
    if (r->body_len > 0 && r->body != nullptr) {
        vj_net_stage_poll_body(r->server_id, r->conn_id, r->body, r->body_len);
    }

    VjJsonValue* value = vj_backend_json_poll_event_value(r);
    if (!value) return nullptr;
    char* json = vj_json_stringify(value);
    vj_json_free(value);
    return json;
}
#endif

VjNativeString* native_net_http_get_impl(const VjNativeString* url) {
#ifdef VJ_HAS_LIBUV
    char* url_c = native_duplicate_slice(url);
    if (!url_c) {
        return native_net_fail_string("native std/net http_get failed: invalid URL");
    }
    int status = 0;
    char* body = vj_backend_http_get(url_c, &status);
    vj_heap_free(url_c);
    if (!body) {
        char* err = vj_backend_http_last_error();
        native_set_net_last_error(err ? err : "HTTP GET failed");
        vj_heap_free(err);
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(body, strlen(body));
    vj_heap_free(body);
    native_set_net_last_error("");
    (void)status;
    return out;
#else
    (void)url;
    return native_net_fail_string("native std/net backend not implemented: http_get");
#endif
}

VjNativeString* native_net_http_post_impl(const VjNativeString* url, const VjNativeString* body,
                                 const VjNativeString* content_type) {
#ifdef VJ_HAS_LIBUV
    char* url_c = native_duplicate_slice(url);
    char* body_c = native_duplicate_slice(body);
    char* ct_c = native_duplicate_slice(content_type);
    if (!url_c) {
        vj_heap_free(body_c);
        vj_heap_free(ct_c);
        return native_net_fail_string("native std/net http_post failed: invalid URL");
    }
    int status = 0;
    char* resp = vj_backend_http_post(url_c, body_c, ct_c, &status);
    vj_heap_free(url_c);
    vj_heap_free(body_c);
    vj_heap_free(ct_c);
    if (!resp) {
        char* err = vj_backend_http_last_error();
        native_set_net_last_error(err ? err : "HTTP POST failed");
        vj_heap_free(err);
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(resp, strlen(resp));
    vj_heap_free(resp);
    native_set_net_last_error("");
    (void)status;
    return out;
#else
    (void)url;
    (void)body;
    (void)content_type;
    return native_net_fail_string("native std/net backend not implemented: http_post");
#endif
}





VjNativeString* native_net_http_request_impl(const VjNativeString* method, const VjNativeString* url,
                                    const VjNativeString* headers,
                                    const VjNativeString* body) {
    if (!method || !url) {
        return native_net_fail_string("native std/net http_request failed: invalid arguments");
    }

#ifdef VJ_HAS_LIBUV
    char* method_c = native_duplicate_slice(method);
    char* url_c = native_duplicate_slice(url);
    char* headers_c = native_duplicate_slice(headers);
    char* body_c = native_duplicate_slice(body);
    if (!method_c || !url_c) {
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        return native_net_fail_string("native std/net http_request failed: argument allocation failed");
    }
    int status = 0;
    char* response = vj_backend_http_request(method_c, url_c, body_c, headers_c, &status);
    vj_heap_free(method_c);
    vj_heap_free(url_c);
    vj_heap_free(headers_c);
    vj_heap_free(body_c);
    if (!response) {
        char* err = vj_backend_http_last_error();
        native_set_net_last_error(err ? err : "HTTP request failed");
        vj_heap_free(err);
        return native_make_string_impl("", 0);
    }
    VjNativeString* result = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    native_set_net_last_error("");
    (void)status;
    return result;
#else
    (void)method;
    (void)url;
    (void)headers;
    (void)body;
    return native_net_fail_string("native std/net backend not implemented: http_request");
#endif
}

int64_t native_net_http_status_impl(const VjNativeString* url) {
#ifdef VJ_HAS_LIBUV
    char* url_c = native_duplicate_slice(url);
    if (!url_c) {
        return 0;
    }
    int status = 0;
    char* resp = vj_backend_http_request("HEAD", url_c, "", "", &status);
    if (resp) {
        vj_heap_free(resp);
    }
    vj_heap_free(url_c);
    native_set_net_last_error("");
    return status;
#else
    (void)url;
    return native_net_fail_int("native std/net backend not implemented: http_status");
#endif
}

static int64_t native_net_http_error_object(const char* operation, const char* code,
                                            const char* url, const char* message) {
    int64_t const object = vj_rt_object_new(6);
    if (!object) return 0;
    const char* const names[] = {"domain", "code", "operation", "url", "message", "nativeCode"};
    const char* const values[] = {"net", code, operation, url ? url : "", message};
    for (size_t index = 0; index < 5; ++index) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(index), names[index]);
        VjNativeString* const value = vj_string_from_bytes(
            values[index], static_cast<int64_t>(strlen(values[index])));
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(index), boxed);
    }
    vj_rt_object_set_field_name(object, 5, names[5]);
    vj_rt_object_set_field(object, 5, native_box_int_value_impl(0));
    return object;
}

static int64_t native_net_http_raise_error(const char* operation, const char* code,
                                           const char* url, const char* message) {
    int64_t const object = native_net_http_error_object(operation, code, url, message);
    VjNativeString* const error_message = vj_string_from_bytes(
        message, static_cast<int64_t>(strlen(message)));
    if (!object || !error_message) {
        vj_heap_free(error_message);
        return native_net_fail_int("native std/net checked HTTP operation failed to allocate error");
    }
    vj_native_throw_net_error(object, error_message);
    return -1;
}

int64_t native_net_http_status_checked_impl(const VjNativeString* url) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        return native_net_http_raise_error(
            "httpStatus", "invalidUrl", url ? url->chars : "",
            "HTTP status requires a non-empty URL");
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        return native_net_http_raise_error(
            "httpStatus", "allocation", url->chars, "HTTP status URL allocation failed");
    }
    int status = 0;
    char* const response = vj_backend_http_request("HEAD", url_c, "", "", &status);
    if (!response) {
        char* const backend_error = vj_backend_http_last_error();
        int64_t const result = native_net_http_raise_error(
            "httpStatus", "transport", url_c,
            backend_error ? backend_error : "HTTP status request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return result;
    }
    vj_heap_free(response);
    vj_heap_free(url_c);
    native_set_net_last_error("");
    return status;
#else
    (void)url;
    return native_net_http_raise_error(
        "httpStatus", "unsupported", "",
        "native std/net backend not implemented: http_status_checked");
#endif
}

int64_t native_net_http_status_checked_with_timeout_impl(const VjNativeString* url,
                                                        int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        return native_net_http_raise_error(
            "httpStatus", "invalidUrl", url ? url->chars : "",
            "HTTP status requires a non-empty URL");
    }
    if (timeout_ms < 0) {
        return native_net_http_raise_error(
            "httpStatus", "invalidArgument", url->chars,
            "HTTP status timeoutMs must be zero or positive");
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        return native_net_http_raise_error(
            "httpStatus", "allocation", url->chars, "HTTP status URL allocation failed");
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    bool const success = vj_backend_http_status_with_timeout(
        url_c, timeout_ms, &status, &error_code);
    if (!success) {
        const char* code = "transport";
        switch (error_code) {
            case VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT: code = "invalidArgument"; break;
            case VJ_BACKEND_HTTP_ERROR_INVALID_URL: code = "invalidUrl"; break;
            case VJ_BACKEND_HTTP_ERROR_TIMEOUT: code = "timeout"; break;
            case VJ_BACKEND_HTTP_ERROR_ALLOCATION: code = "allocation"; break;
            default: break;
        }
        char* const backend_error = vj_backend_http_last_error();
        int64_t const result = native_net_http_raise_error(
            "httpStatus", code, url_c,
            backend_error ? backend_error : "HTTP status request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return result;
    }
    vj_heap_free(url_c);
    native_set_net_last_error("");
    return status;
#else
    (void)url;
    (void)timeout_ms;
    return native_net_http_raise_error(
        "httpStatus", "unsupported", "",
        "native std/net backend not implemented: http_status_checked_with_timeout");
#endif
}

int64_t native_net_http_status_checked_with_cancellation_impl(
    const VjNativeString* url, uint64_t cancellation_token) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        return native_net_http_raise_error(
            "httpStatus", "invalidUrl", url ? url->chars : "",
            "HTTP status requires a non-empty URL");
    }
    VjFuture* const cancellation_future =
        native_task_cancellation_token_future_impl(cancellation_token);
    if (!cancellation_future) {
        return native_net_http_raise_error(
            "httpStatus", "invalidArgument", url->chars,
            "HTTP status requires a live cancellation token");
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        vj_future_release(cancellation_future);
        return native_net_http_raise_error(
            "httpStatus", "allocation", url->chars, "HTTP status URL allocation failed");
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    bool const success = vj_backend_http_status_with_cancellation(
        url_c, cancellation_future, &status, &error_code);
    vj_future_release(cancellation_future);
    if (!success) {
        const char* code = "transport";
        switch (error_code) {
            case VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT: code = "invalidArgument"; break;
            case VJ_BACKEND_HTTP_ERROR_INVALID_URL: code = "invalidUrl"; break;
            case VJ_BACKEND_HTTP_ERROR_CANCELLED: code = "cancelled"; break;
            case VJ_BACKEND_HTTP_ERROR_ALLOCATION: code = "allocation"; break;
            default: break;
        }
        char* const backend_error = vj_backend_http_last_error();
        int64_t const result = native_net_http_raise_error(
            "httpStatus", code, url_c,
            backend_error ? backend_error : "HTTP status request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return result;
    }
    vj_heap_free(url_c);
    native_set_net_last_error("");
    return status;
#else
    (void)url;
    (void)cancellation_token;
    return native_net_http_raise_error(
        "httpStatus", "unsupported", "",
        "native std/net backend not implemented: http_status_checked_with_cancellation");
#endif
}

VjNativeString* native_net_http_get_checked_impl(const VjNativeString* url) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpGet", "invalidUrl", url ? url->chars : "",
            "HTTP GET requires a non-empty URL");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET URL allocation failed");
        return nullptr;
    }
    int status = 0;
    char* const body = vj_backend_http_get(url_c, &status);
    if (!body) {
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpGet", "transport", url_c,
            backend_error ? backend_error : "HTTP GET request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(body, strlen(body));
    vj_heap_free(body);
    vj_heap_free(url_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)native_net_http_raise_error(
        "httpGet", "unsupported", "",
        "native std/net backend not implemented: http_get_checked");
    return nullptr;
#endif
}

VjNativeString* native_net_http_get_checked_with_timeout_impl(const VjNativeString* url,
                                                              int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpGet", "invalidUrl", url ? url->chars : "",
            "HTTP GET requires a non-empty URL");
        return nullptr;
    }
    if (timeout_ms < 0) {
        (void)native_net_http_raise_error(
            "httpGet", "invalidArgument", url->chars,
            "HTTP GET timeoutMs must be zero or positive");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET URL allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const body = vj_backend_http_get_with_timeout(
        url_c, timeout_ms, &status, &error_code);
    if (!body) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_TIMEOUT) code = "timeout";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpGet", code, url_c,
            backend_error ? backend_error : "HTTP GET request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(body, strlen(body));
    vj_heap_free(body);
    vj_heap_free(url_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)timeout_ms;
    (void)native_net_http_raise_error(
        "httpGet", "unsupported", "",
        "native std/net backend not implemented: http_get_checked_with_timeout");
    return nullptr;
#endif
}

VjNativeString* native_net_http_get_checked_with_cancellation_impl(
    const VjNativeString* url, uint64_t cancellation_token) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpGet", "invalidUrl", url ? url->chars : "",
            "HTTP GET requires a non-empty URL");
        return nullptr;
    }
    VjFuture* const cancellation_future =
        native_task_cancellation_token_future_impl(cancellation_token);
    if (!cancellation_future) {
        (void)native_net_http_raise_error(
            "httpGet", "invalidArgument", url->chars,
            "HTTP GET requires a live cancellation token");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    if (!url_c) {
        vj_future_release(cancellation_future);
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET URL allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const body = vj_backend_http_get_with_cancellation(
        url_c, cancellation_future, &status, &error_code);
    vj_future_release(cancellation_future);
    if (!body) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_CANCELLED) code = "cancelled";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpGet", code, url_c,
            backend_error ? backend_error : "HTTP GET request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(body, strlen(body));
    vj_heap_free(body);
    vj_heap_free(url_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpGet", "allocation", url->chars, "HTTP GET response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)cancellation_token;
    (void)native_net_http_raise_error(
        "httpGet", "unsupported", "",
        "native std/net backend not implemented: http_get_checked_with_cancellation");
    return nullptr;
#endif
}

VjNativeString* native_net_http_post_checked_impl(const VjNativeString* url,
                                                  const VjNativeString* body,
                                                  const VjNativeString* content_type) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidUrl", url ? url->chars : "",
            "HTTP POST requires a non-empty URL");
        return nullptr;
    }
    if (!body || !content_type) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidArgument", url->chars,
            "HTTP POST requires body and content type strings");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    char* const body_c = native_duplicate_slice(body);
    char* const content_type_c = native_duplicate_slice(content_type);
    if (!url_c || !body_c || !content_type_c) {
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST argument allocation failed");
        return nullptr;
    }
    int status = 0;
    char* const response = vj_backend_http_post(url_c, body_c, content_type_c, &status);
    if (!response) {
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpPost", "transport", url_c,
            backend_error ? backend_error : "HTTP POST request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(url_c);
    vj_heap_free(body_c);
    vj_heap_free(content_type_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)body;
    (void)content_type;
    (void)native_net_http_raise_error(
        "httpPost", "unsupported", "",
        "native std/net backend not implemented: http_post_checked");
    return nullptr;
#endif
}

VjNativeString* native_net_http_post_checked_with_timeout_impl(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidUrl", url ? url->chars : "",
            "HTTP POST requires a non-empty URL");
        return nullptr;
    }
    if (!body || !content_type) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidArgument", url->chars,
            "HTTP POST requires body and content type strings");
        return nullptr;
    }
    if (timeout_ms < 0) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidArgument", url->chars,
            "HTTP POST timeoutMs must be zero or positive");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    char* const body_c = native_duplicate_slice(body);
    char* const content_type_c = native_duplicate_slice(content_type);
    if (!url_c || !body_c || !content_type_c) {
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST argument allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const response = vj_backend_http_post_with_timeout(
        url_c, body_c, content_type_c, timeout_ms, &status, &error_code);
    if (!response) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_TIMEOUT) code = "timeout";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpPost", code, url_c,
            backend_error ? backend_error : "HTTP POST request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(url_c);
    vj_heap_free(body_c);
    vj_heap_free(content_type_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)body;
    (void)content_type;
    (void)timeout_ms;
    (void)native_net_http_raise_error(
        "httpPost", "unsupported", "",
        "native std/net backend not implemented: http_post_checked_with_timeout");
    return nullptr;
#endif
}

VjNativeString* native_net_http_post_checked_with_cancellation_impl(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, uint64_t cancellation_token) {
#ifdef VJ_HAS_LIBUV
    if (!url || url->length <= 0 || strlen(url->chars) != static_cast<size_t>(url->length)) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidUrl", url ? url->chars : "",
            "HTTP POST requires a non-empty URL");
        return nullptr;
    }
    if (!body || !content_type) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidArgument", url->chars,
            "HTTP POST requires body and content type strings");
        return nullptr;
    }
    VjFuture* const cancellation_future =
        native_task_cancellation_token_future_impl(cancellation_token);
    if (!cancellation_future) {
        (void)native_net_http_raise_error(
            "httpPost", "invalidArgument", url->chars,
            "HTTP POST requires a live cancellation token");
        return nullptr;
    }
    char* const url_c = native_duplicate_slice(url);
    char* const body_c = native_duplicate_slice(body);
    char* const content_type_c = native_duplicate_slice(content_type);
    if (!url_c || !body_c || !content_type_c) {
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        vj_future_release(cancellation_future);
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST argument allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const response = vj_backend_http_post_with_cancellation(
        url_c, body_c, content_type_c, cancellation_future, &status, &error_code);
    vj_future_release(cancellation_future);
    if (!response) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_CANCELLED) code = "cancelled";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpPost", code, url_c,
            backend_error ? backend_error : "HTTP POST request failed");
        vj_heap_free(backend_error);
        vj_heap_free(url_c);
        vj_heap_free(body_c);
        vj_heap_free(content_type_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(url_c);
    vj_heap_free(body_c);
    vj_heap_free(content_type_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpPost", "allocation", url->chars, "HTTP POST response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)url;
    (void)body;
    (void)content_type;
    (void)cancellation_token;
    (void)native_net_http_raise_error(
        "httpPost", "unsupported", "",
        "native std/net backend not implemented: http_post_checked_with_cancellation");
    return nullptr;
#endif
}

VjNativeString* native_net_http_request_checked_with_timeout_impl(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    if (!method || method->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url ? url->chars : "",
            "HTTP request requires a non-empty method");
        return nullptr;
    }
    if (!url || url->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidUrl", url ? url->chars : "",
            "HTTP request requires a non-empty URL");
        return nullptr;
    }
    if (!headers || !body) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url->chars,
            "HTTP request requires headers and body strings");
        return nullptr;
    }
    if (timeout_ms < 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url->chars,
            "HTTP request timeoutMs must be zero or positive");
        return nullptr;
    }
    char* const method_c = native_duplicate_slice_allow_empty(method);
    char* const url_c = native_duplicate_slice_allow_empty(url);
    char* const headers_c = native_duplicate_slice_allow_empty(headers);
    char* const body_c = native_duplicate_slice_allow_empty(body);
    if (!method_c || !url_c || !headers_c || !body_c) {
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request argument allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const response = vj_backend_http_request_with_timeout(
        method_c, url_c, body_c, headers_c, timeout_ms, &status, &error_code);
    if (!response) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_TIMEOUT) code = "timeout";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpRequest", code, url_c,
            backend_error ? backend_error : "HTTP request failed");
        vj_heap_free(backend_error);
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(method_c);
    vj_heap_free(url_c);
    vj_heap_free(headers_c);
    vj_heap_free(body_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)method;
    (void)url;
    (void)headers;
    (void)body;
    (void)timeout_ms;
    (void)native_net_http_raise_error(
        "httpRequest", "unsupported", "",
        "native std/net backend not implemented: http_request_checked_with_timeout");
    return nullptr;
#endif
}

VjNativeString* native_net_http_request_checked_with_cancellation_impl(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    uint64_t cancellation_token) {
#ifdef VJ_HAS_LIBUV
    if (!method || method->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url ? url->chars : "",
            "HTTP request requires a non-empty method");
        return nullptr;
    }
    if (!url || url->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidUrl", url ? url->chars : "",
            "HTTP request requires a non-empty URL");
        return nullptr;
    }
    if (!headers || !body) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url->chars,
            "HTTP request requires headers and body strings");
        return nullptr;
    }
    VjFuture* const cancellation_future =
        native_task_cancellation_token_future_impl(cancellation_token);
    if (!cancellation_future) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url->chars,
            "HTTP request requires a live cancellation token");
        return nullptr;
    }
    char* const method_c = native_duplicate_slice_allow_empty(method);
    char* const url_c = native_duplicate_slice_allow_empty(url);
    char* const headers_c = native_duplicate_slice_allow_empty(headers);
    char* const body_c = native_duplicate_slice_allow_empty(body);
    if (!method_c || !url_c || !headers_c || !body_c) {
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        vj_future_release(cancellation_future);
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request argument allocation failed");
        return nullptr;
    }
    int status = 0;
    int error_code = VJ_BACKEND_HTTP_ERROR_NONE;
    char* const response = vj_backend_http_request_with_cancellation(
        method_c, url_c, body_c, headers_c, cancellation_future, &status, &error_code);
    vj_future_release(cancellation_future);
    if (!response) {
        const char* code = "transport";
        if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_ARGUMENT) code = "invalidArgument";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_INVALID_URL) code = "invalidUrl";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_CANCELLED) code = "cancelled";
        else if (error_code == VJ_BACKEND_HTTP_ERROR_ALLOCATION) code = "allocation";
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpRequest", code, url_c,
            backend_error ? backend_error : "HTTP request failed");
        vj_heap_free(backend_error);
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(method_c);
    vj_heap_free(url_c);
    vj_heap_free(headers_c);
    vj_heap_free(body_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)method;
    (void)url;
    (void)headers;
    (void)body;
    (void)cancellation_token;
    (void)native_net_http_raise_error(
        "httpRequest", "unsupported", "",
        "native std/net backend not implemented: http_request_checked_with_cancellation");
    return nullptr;
#endif
}

VjNativeString* native_net_http_request_checked_impl(const VjNativeString* method,
                                                      const VjNativeString* url,
                                                      const VjNativeString* headers,
                                                      const VjNativeString* body) {
#ifdef VJ_HAS_LIBUV
    if (!method || method->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url ? url->chars : "",
            "HTTP request requires a non-empty method");
        return nullptr;
    }
    if (!url || url->length <= 0) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidUrl", url ? url->chars : "",
            "HTTP request requires a non-empty URL");
        return nullptr;
    }
    if (!headers || !body) {
        (void)native_net_http_raise_error(
            "httpRequest", "invalidArgument", url->chars,
            "HTTP request requires headers and body strings");
        return nullptr;
    }
    char* const method_c = native_duplicate_slice_allow_empty(method);
    char* const url_c = native_duplicate_slice_allow_empty(url);
    char* const headers_c = native_duplicate_slice_allow_empty(headers);
    char* const body_c = native_duplicate_slice_allow_empty(body);
    if (!method_c || !url_c || !headers_c || !body_c) {
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request argument allocation failed");
        return nullptr;
    }
    int status = 0;
    char* const response = vj_backend_http_request(method_c, url_c, body_c, headers_c, &status);
    if (!response) {
        char* const backend_error = vj_backend_http_last_error();
        (void)native_net_http_raise_error(
            "httpRequest", "transport", url_c,
            backend_error ? backend_error : "HTTP request failed");
        vj_heap_free(backend_error);
        vj_heap_free(method_c);
        vj_heap_free(url_c);
        vj_heap_free(headers_c);
        vj_heap_free(body_c);
        return nullptr;
    }
    VjNativeString* const output = native_make_string_impl(response, strlen(response));
    vj_heap_free(response);
    vj_heap_free(method_c);
    vj_heap_free(url_c);
    vj_heap_free(headers_c);
    vj_heap_free(body_c);
    if (!output) {
        (void)native_net_http_raise_error(
            "httpRequest", "allocation", url->chars,
            "HTTP request response allocation failed");
        return nullptr;
    }
    native_set_net_last_error("");
    (void)status;
    return output;
#else
    (void)method;
    (void)url;
    (void)headers;
    (void)body;
    (void)native_net_http_raise_error(
        "httpRequest", "unsupported", "",
        "native std/net backend not implemented: http_request_checked");
    return nullptr;
#endif
}

int64_t native_net_listen_impl(const VjNativeString* url) {
#ifdef VJ_HAS_LIBUV
    auto const listen_start = std::chrono::steady_clock::now();
    char* url_c = native_duplicate_slice(url);
    if (!url_c) {
        return native_net_fail_int("native std/net listen failed: missing URL");
    }

    if (strncmp(url_c, "wss://", 6) == 0) {
        native_set_net_last_error(
            "WebSocket TLS is not supported; use ws:// behind a TLS-terminating proxy");
        vj_heap_free(url_c);
        return -1;
    }

    int id = -1;
    if (strncmp(url_c, "ws://", 5) == 0) {
        id = vj_backend_listen_ws(url_c);
        if (id < 0) {
            char* err = vj_backend_ws_last_error();
            native_set_net_last_error(err ? err : "WebSocket listen failed");
            vj_heap_free(err);
        } else {
            native_set_net_last_error("");
        }
    } else {
        id = vj_backend_listen(url_c);
        if (id < 0) {
            char* err = vj_backend_http_last_error();
            native_set_net_last_error(err ? err : "HTTP listen failed");
            vj_heap_free(err);
        } else {
            native_set_net_last_error("");
        }
    }
    vj_heap_free(url_c);
    if (id >= 0) {
        const double duration_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - listen_start).count();
        vj_native_startup_trace_event("native.listener.bound", duration_ms);
        vj_native_startup_trace_event("native.listener.ready", duration_ms);
    }
    return id;
#else
    (void)url;
    return native_net_fail_int("native std/net backend not implemented: listen");
#endif
}

VjNativeString* native_net_server_poll_impl(int64_t server_id, int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    auto const poll_start = std::chrono::steady_clock::now();
    VjPendingRequest req;
    memset(&req, 0, sizeof(req));

    int remaining = vj_backend_server_poll((int)server_id, (int)timeout_ms, &req);
    if (remaining == 0 && req.ev_type == 0) {
        remaining = vj_backend_ws_server_poll((int)server_id, (int)timeout_ms, &req);
    }
    if (req.ev_type == 0) {
        native_set_net_last_error("");
        return native_make_string_impl("", 0);
    }
    native_http_profile_request_dequeued(server_id, static_cast<int64_t>(req.conn_id), poll_start);
    if (req.abi_version != VJ_PENDING_REQUEST_ABI_VERSION ||
        (req.flags & VJ_PENDING_REQUEST_FIELDS_OWNED) == 0 ||
        (req.body_len > 0 && req.body == nullptr &&
         (req.flags & VJ_PENDING_REQUEST_BODY_STAGED) == 0)) {
        vj_backend_pending_request_release(&req);
        return native_net_fail_string("native std/net server poll failed: unsupported pending-request ABI");
    }

    // A transport connection id may be reused for a later HTTP request. Reset
    // the completed request's response state before handing the new request to
    // generated native code.
    if (req.ev_type == VJ_NET_EV_HTTP) {
        vj_net_response_reset(server_id, (int64_t)req.conn_id);
    }

    char* json = native_pending_to_json(&req);
    vj_backend_pending_request_release(&req);

    if (!json) {
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(json, strlen(json));
    vj_heap_free(json);
    native_set_net_last_error("");
    (void)remaining;
    return out;
#else
    (void)server_id;
    (void)timeout_ms;
    native_set_net_last_error("");
    return native_make_string_impl("", 0);
#endif
}

int64_t native_net_server_poll_value_impl(int64_t server_id, int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    auto const poll_start = std::chrono::steady_clock::now();
    VjPendingRequest req;
    memset(&req, 0, sizeof(req));
    int const remaining = vj_backend_server_poll((int)server_id, (int)timeout_ms, &req);
    if (remaining == 0 && req.ev_type == 0) {
        (void)vj_backend_ws_server_poll((int)server_id, (int)timeout_ms, &req);
    }
    if (req.ev_type == 0) {
        return native_null_bits_impl();
    }
    native_http_profile_request_dequeued(server_id, static_cast<int64_t>(req.conn_id), poll_start);
    if (req.abi_version != VJ_PENDING_REQUEST_ABI_VERSION ||
        (req.flags & VJ_PENDING_REQUEST_FIELDS_OWNED) == 0 ||
        (req.body_len > 0 && req.body == nullptr &&
         (req.flags & VJ_PENDING_REQUEST_BODY_STAGED) == 0)) {
        vj_backend_pending_request_release(&req);
        native_set_net_last_error("native std/net server poll failed: unsupported pending-request ABI");
        return native_null_bits_impl();
    }

    if (req.ev_type == VJ_NET_EV_HTTP) {
        vj_net_response_reset(server_id, (int64_t)req.conn_id);
    }
    if (req.body_len > 0 && req.body != nullptr) {
        vj_net_stage_poll_body((int)server_id, req.conn_id, req.body, req.body_len);
    }

    VjJsonValue* json = vj_backend_json_poll_event_value(&req);
    vj_backend_pending_request_release(&req);
    if (!json) {
        native_set_net_last_error("native std/net server poll failed: event allocation");
        return native_null_bits_impl();
    }
    native_set_net_last_error("");
    return native_json_wrap_handle_impl(json);
#else
    (void)server_id;
    (void)timeout_ms;
    native_set_net_last_error("");
    return native_null_bits_impl();
#endif
}

int64_t native_net_server_poll_request_impl(int64_t server_id, int64_t timeout_ms) {
#ifdef VJ_HAS_LIBUV
    // Keep the fully materialized Request probe out of the default path. It
    // still allocates every field; production needs a lazy transport frame.
    static const bool typed_request_enabled = [] {
        const char* value = std::getenv("VJ_NATIVE_TYPED_REQUEST");
        return value != nullptr && std::strcmp(value, "0") != 0;
    }();
    static const bool lazy_request_enabled = [] {
        const char* value = std::getenv("VJ_NATIVE_LAZY_REQUEST");
        return value != nullptr && std::strcmp(value, "0") != 0;
    }();
    auto const poll_start = std::chrono::steady_clock::now();
    VjPendingRequest request;
    memset(&request, 0, sizeof(request));
    int const remaining = vj_backend_server_poll(static_cast<int>(server_id),
                                                  static_cast<int>(timeout_ms), &request);
    if (remaining == 0 && request.ev_type == 0) {
        (void)vj_backend_ws_server_poll(static_cast<int>(server_id),
                                        static_cast<int>(timeout_ms), &request);
    }
    if (request.ev_type == 0) return native_null_bits_impl();
    native_http_profile_request_dequeued(server_id, static_cast<int64_t>(request.conn_id), poll_start);
    if (request.abi_version != VJ_PENDING_REQUEST_ABI_VERSION ||
        (request.flags & VJ_PENDING_REQUEST_FIELDS_OWNED) == 0 ||
        (request.body_len > 0 && request.body == nullptr &&
         (request.flags & VJ_PENDING_REQUEST_BODY_STAGED) == 0)) {
        vj_backend_pending_request_release(&request);
        native_set_net_last_error("native std/net server poll request failed: unsupported pending-request ABI");
        return native_null_bits_impl();
    }
    if (request.ev_type == VJ_NET_EV_HTTP) {
        vj_net_response_reset(static_cast<int>(server_id), static_cast<int64_t>(request.conn_id));
        int64_t const lazy = lazy_request_enabled ? native_http_lazy_typed_request(&request) : 0;
        if (lazy != 0) {
            native_set_net_last_error("");
            return lazy;
        }
        int64_t const typed = typed_request_enabled ? native_http_typed_request(&request) : 0;
        if (typed != 0) {
            vj_backend_pending_request_release(&request);
            native_set_net_last_error("");
            return typed;
        }
    }

    // Non-HTTP events and unsupported typed-request construction retain the
    // structured event contract rather than dropping a dequeued request.
    if (request.body_len > 0 && request.body != nullptr) {
        vj_net_stage_poll_body(static_cast<int>(server_id), request.conn_id,
                               request.body, request.body_len);
    }
    VjJsonValue* event = vj_backend_json_poll_event_value(&request);
    vj_backend_pending_request_release(&request);
    if (!event) return native_null_bits_impl();
    native_set_net_last_error("");
    return native_json_wrap_handle_impl(event);
#else
    (void)server_id;
    (void)timeout_ms;
    native_set_net_last_error("");
    return native_null_bits_impl();
#endif
}

static std::mutex& poll_body_mutex() {
    static std::mutex mutex;
    return mutex;
}

static std::unordered_map<std::string, std::string>& poll_body_store() {
    static std::unordered_map<std::string, std::string> store;
    return store;
}

static std::string native_poll_body_key(int64_t server_id, int64_t conn_id) {
    return std::to_string(server_id) + ":" + std::to_string(conn_id);
}

void native_net_stage_poll_body_impl(int server_id, uint64_t conn_id, const char* body, size_t body_len) {
    if (!body || body_len == 0) {
        return;
    }
    std::lock_guard<std::mutex> const lk(poll_body_mutex());
    poll_body_store()[native_poll_body_key(server_id, (int64_t)conn_id)] =
        std::string(body, body_len);
}

VjNativeString* native_net_take_poll_body_impl(int64_t server_id, int64_t conn_id) {
    const std::string key = native_poll_body_key(server_id, conn_id);
    std::lock_guard<std::mutex> const lk(poll_body_mutex());
    auto& store = poll_body_store();
    auto it = store.find(key);
    if (it == store.end()) {
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(it->second.data(), it->second.size());
    store.erase(it);
    return out;
}

static bool native_net_server_reply_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                         const VjNativeString* headers,
                                         const VjNativeString* body,
                                         bool suppress_response_body) {
    if (!native_begin_response_commit(server_id, conn_id)) {
        return false;
    }

    bool has_declared_len = false;
    size_t declared_len = 0;
    bool const declared_len_valid =
        native_get_content_length(headers, has_declared_len, declared_len);
    const size_t body_len = body ? (size_t)body->length : 0;

    if (has_declared_len && !declared_len_valid) {
        native_set_net_last_error("native server reply failed: invalid Content-Length header");
        native_finish_response_commit(server_id, conn_id, false);
        return false;
    }
    if (has_declared_len && declared_len != body_len) {
        native_set_net_last_error("native server reply failed: Content-Length does not match body length");
        native_finish_response_commit(server_id, conn_id, false);
        return false;
    }

    auto const reply_start = std::chrono::steady_clock::now();
    // The integrated owner loop installs a request-local response sink. Keep
    // the public std.net ABI unchanged, but let the real callback path commit
    // directly through that sink instead of looking up a writer by connection
    // id in the global server maps.
    if (g_vj_http_response_sink != nullptr) {
        std::string owned_headers;
        vj::runtime::VjHttpBorrowedSlice const sink_headers =
            g_vj_http_response_sink->headers();
        std::string_view managed_headers;
        if (g_native_http_managed_response_token_slot.kind ==
                NativeHttpManagedFrameToken::Kind::response &&
            g_native_http_managed_response_token_slot.sink == g_vj_http_response_sink &&
            !g_native_http_managed_response_token_slot.release_deferred) {
            managed_headers = g_native_http_managed_response_token_slot.headers;
        } else {
            for (const NativeHttpManagedFrameToken& token :
                 g_native_http_managed_frame_tokens) {
                if (token.kind == NativeHttpManagedFrameToken::Kind::response &&
                    token.sink == g_vj_http_response_sink && !token.release_deferred) {
                    managed_headers = token.headers;
                    break;
                }
            }
        }
        if ((sink_headers.data && sink_headers.size != 0) || !managed_headers.empty()) {
            owned_headers.assign(headers ? headers->chars : "",
                                 headers ? static_cast<size_t>(headers->length) : 0);
            if (sink_headers.data && sink_headers.size != 0) {
                owned_headers.append(sink_headers.data, sink_headers.size);
            }
            owned_headers.append(managed_headers.data(), managed_headers.size());
        }
        vj::runtime::VjHttpResponseCommit commit{};
        commit.status = static_cast<int32_t>(status);
        commit.headers = owned_headers.empty()
            ? vj::runtime::VjHttpBorrowedSlice{
                  headers ? headers->chars : "",
                  headers ? static_cast<size_t>(headers->length) : 0}
            : vj::runtime::VjHttpBorrowedSlice{
                  owned_headers.data(), owned_headers.size()};
        commit.body = {body ? body->chars : "", body_len};
        auto const transport_submit_start = std::chrono::steady_clock::now();
        if (!g_vj_http_response_sink->commit(commit)) {
            native_set_net_last_error("native server reply failed: response sink rejected commit");
            native_finish_response_commit(server_id, conn_id, false);
            return false;
        }
        native_http_profile_reply(server_id, conn_id, transport_submit_start);
        native_set_response_payload(server_id, conn_id, status, headers,
                                    suppress_response_body ? nullptr : body);
        native_finish_response_commit(server_id, conn_id, true);
        return true;
    }
#ifdef VJ_HAS_LIBUV
    if (vj_backend_has_active_http_servers()) {
        char* headers_c = native_duplicate_slice(headers);
        const char* body_ptr = body ? body->chars : "";
        bool const transport_ok = vj_backend_server_reply(
            (int)server_id, (uint64_t)conn_id, (int)status, headers_c, body_ptr, body_len, nullptr);
        vj_heap_free(headers_c);
        if (!transport_ok) {
            char* err = vj_backend_http_last_error();
            native_set_net_last_error(err ? err : "HTTP server reply failed");
            vj_heap_free(err);
            native_finish_response_commit(server_id, conn_id, false);
            return false;
        }
    }
#endif

    native_set_response_payload(server_id, conn_id, status, headers,
                                suppress_response_body ? nullptr : body);
    native_finish_response_commit(server_id, conn_id, true);
    native_http_profile_reply(server_id, conn_id, reply_start);
    return true;
}

bool native_net_server_reply_public_impl(int64_t server_id, int64_t conn_id, int64_t status,
                         const VjNativeString* headers, const VjNativeString* body) {
    return native_net_server_reply_impl(server_id, conn_id, status, headers, body, false);
}

bool native_net_server_reply_head_impl(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body) {
    return native_net_server_reply_impl(server_id, conn_id, status, headers, body, true);
}

bool native_net_server_reply_json_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                       const VjNativeString* headers, int64_t body_bits,
                                       bool suppress_response_body) {
    NativeJsonBuffer serialized;
    if (!native_builtin_json_stringify_value_owned_impl(body_bits, &serialized)) {
        return false;
    }
    VjNativeString* body = native_make_string_impl(serialized.data(), serialized.size());
    if (!body) return false;
    bool const result = native_net_server_reply_impl(
        server_id, conn_id, status, headers, body, suppress_response_body);
    vj_heap_free(body);
    return result;
}

VjNativeString* native_net_get_header_impl(const VjNativeString* event_json, const VjNativeString* name) {
    yyjson_doc* doc = yyjson_read(event_json ? event_json->chars : "",
                                  event_json ? (size_t)event_json->length : 0, 0);
    if (!doc) {
        return native_make_string_impl("", 0);
    }

    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* headers = yyjson_obj_get(root, "headers");
    if (!yyjson_is_obj(headers) || !name || name->length <= 0) {
        yyjson_doc_free(doc);
        return native_make_string_impl("", 0);
    }

    yyjson_obj_iter iter = yyjson_obj_iter_with(headers);
    yyjson_val* key = nullptr;
    yyjson_val* value = nullptr;
    while ((key = yyjson_obj_iter_next(&iter))) {
        value = yyjson_obj_iter_get_val(key);
        const char* raw_key = yyjson_get_str(key);
        if (!raw_key || !yyjson_is_str(value)) {
            continue;
        }
        if (native_case_insensitive_equals(raw_key, yyjson_get_len(key), name->chars,
                                           (size_t)name->length)) {
            const char* raw_value = yyjson_get_str(value);
            size_t const raw_len = yyjson_get_len(value);
            VjNativeString* out = native_make_string_impl(raw_value ? raw_value : "", raw_len);
            yyjson_doc_free(doc);
            return out;
        }
    }

    yyjson_doc_free(doc);
    return native_make_string_impl("", 0);
}

bool native_net_server_stop_impl(int64_t server_id) {
#ifdef VJ_HAS_LIBUV
    bool ok = vj_backend_server_stop((int)server_id);
    if (!ok) {
        ok = vj_backend_ws_server_stop((int)server_id);
        if (!ok) {
            char* err = vj_backend_http_last_error();
            native_set_net_last_error(err ? err : "HTTP server stop failed");
            vj_heap_free(err);
            native_http_profile_report();
            return false;
        }
    }
    if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_LIFETIME] server.stop server=%lld active=%zu\n",
                     static_cast<long long>(server_id),
                     native_integrated_active_lifetime_count());
    }
    (void)native_integrated_finalize_stopped_lifetimes(server_id);
    native_set_net_last_error("");
    native_http_profile_report();
    return true;
#else
    (void)server_id;
    native_set_net_last_error("");
    native_http_profile_report();
    return true;
#endif
}

void native_net_http_profile_flush_impl() {
    native_http_profile_report();
}

struct NativeIntegratedMiddlewareStep {
    std::string path;
    NativeHttpMiddlewareHandler handler;
    void* error_frame_handler = nullptr;
    // A middleware may be unable to use the frame ABI while still being
    // safely executable on the same owner-local Request/Response objects.
    // Keep its ordinary callable here instead of rejecting the whole plan.
    int64_t managed_handler_bits = 0;
    void* direct_handler = nullptr;
    mutable vj::vm::VjVmHandlerEntry vm_handler_entry{};
    bool error_next = false;
    bool error_handler = false;
};

using NativeHttpErrorFrameHandler = std::uint64_t (*)(
    int64_t error_bits, VjHttpRequestFrame* frame, VjHttpResponseSink* sink);

struct NativeIntegratedStaticRoute {
    std::string method;
    std::string path;
    std::string base_url;
    // Stable source identity used by the future persisted route artifact.
    // This is intentionally separate from the process-local callable bits.
    std::string handler_identity;
    int64_t handler_bits = 0;
    // Async handlers use a continuation-owned managed frame-token ABI. They
    // must not be admitted to the synchronous borrowed-frame sidecar, but
    // they can still avoid public Request/Response materialization when the
    // owner retains the frame context until the async activation settles.
    int64_t async_handler_bits = 0;
    // Ordinary handlers with the stable v1 aggregate ABI are validated once
    // while the immutable route plan is built.  The request path can then
    // invoke the target directly, matching a monomorphic call site.
    void* direct_handler = nullptr;
    bool frame_handler = false;
    void* auto_frame_handler = nullptr;
    bool closure_frame_handler = false;
    void* closure_target = nullptr;
    vj::runtime::NativeHttpAutoHandlerKind auto_handler_kind =
        vj::runtime::NativeHttpAutoHandlerKind::generic;
    int64_t registration_index = -1;
    std::string tail_param_prefix;
    std::string tail_param_name;
    uint32_t request_shape_id = 0;
    std::vector<NativeIntegratedMiddlewareStep> middleware;
    // Middleware composition is immutable for the lifetime of a route plan.
    // Cache these classifications at publication time so the request path
    // does not rescan the same vector for every request.
    bool has_frame_middleware = false;
    bool has_vm_middleware = false;
    bool has_managed_middleware = false;
    uint64_t auto_handler_generation = 0;
    uint64_t type_metadata_generation = 0;
    struct Feedback {
        std::atomic<uint64_t> invocations{0};
        std::atomic<bool> promoted{false};
    };
    std::shared_ptr<Feedback> feedback;
    // VM/source handlers do not have an AOT function pointer, but they still
    // need a listener-owned monomorphic entry plan.  The plan is mutable
    // execution state attached to the immutable route identity and is
    // invalidated by the same closure/code guards as the aggregate entry.
    mutable vj::vm::VjVmHandlerEntry vm_handler_entry{};
};

struct NativeIntegratedRouteKey {
    std::string_view method;
    std::string_view path;

    bool operator==(const NativeIntegratedRouteKey& other) const noexcept {
        return method == other.method && path == other.path;
    }
};

struct NativeIntegratedRouteKeyHash {
    size_t operator()(const NativeIntegratedRouteKey& key) const noexcept {
        size_t const method_hash = std::hash<std::string_view>{}(key.method);
        size_t const path_hash = std::hash<std::string_view>{}(key.path);
        return method_hash ^ (path_hash + static_cast<size_t>(UINT64_C(0x9e3779b9)) +
                              (method_hash << 6) + (method_hash >> 2));
    }
};

struct NativeIntegratedRegisteredRoute {
    std::string method;
    std::string path;
};

enum class NativeIntegratedRouteMissDecision : uint8_t {
    canonical,
    not_found,
    method_not_allowed,
};

struct NativeIntegratedRouteMissInfo {
    NativeIntegratedRouteMissDecision decision =
        NativeIntegratedRouteMissDecision::canonical;
    std::vector<std::string> allowed_methods;
};

struct NativeIntegratedRoutePlan {
    std::vector<NativeIntegratedStaticRoute> exact_routes;
    // Keep the complete valid route surface separately from the optimized
    // callable set. Error dispatch must distinguish an unknown path from a
    // known path with a method mismatch even when the matching handler is
    // managed or asynchronous and therefore cannot enter this plan.
    std::vector<NativeIntegratedRegisteredRoute> registered_routes;
    std::vector<NativeIntegratedMiddlewareStep> app_middleware;
    std::vector<NativeIntegratedMiddlewareStep> app_error_middleware;
    bool app_has_frame_middleware = false;
    bool app_has_vm_middleware = false;
    bool app_has_managed_middleware = false;
    // The vector preserves registration order for diagnostics and ownership;
    // this index makes the steady-state exact lookup O(1). The first entry
    // wins so duplicate routes retain the existing Express precedence rule.
    std::unordered_map<NativeIntegratedRouteKey, size_t, NativeIntegratedRouteKeyHash>
        exact_route_index;
    uint64_t auto_handler_generation = 0;
    uint64_t type_metadata_generation = 0;
    // A plan can be validly built with zero optimized exact routes when all
    // current handlers are managed or a sidecar has not arrived yet. Keep
    // generation tracking independent from `enabled` so a later registration
    // can make that plan eligible and trigger a rebuild.
    bool generation_tracked = false;
    bool enabled = false;
};

static bool native_integrated_route_plan_stale(
    const NativeIntegratedRoutePlan& plan) {
    return native_net_http_route_plan_generation_stale_impl(
        plan.generation_tracked, plan.auto_handler_generation,
        plan.type_metadata_generation);
}

static bool native_integrated_route_call_target_matches(
    const NativeIntegratedStaticRoute& route) {
    if (!route.direct_handler || !route.handler_bits) return true;
    if (route.auto_frame_handler != nullptr &&
        native_net_http_auto_handler_generation_impl() != route.auto_handler_generation) {
        return false;
    }
    if (route.request_shape_id != 0 &&
        native_net_type_metadata_generation() != route.type_metadata_generation) {
        return false;
    }
    if (route.closure_frame_handler) {
        return native_net_find_http_closure_frame_handler_target_impl(route.handler_bits) ==
               route.closure_target;
    }
    // The route plan is immutable, but the callable target is still a managed
    // value. Revalidate the current callable target against the immutable
    // target captured with the route plan before using either a compiler
    // sidecar or the legacy direct entry. This keeps auto sidecars inside the
    // same deoptimization contract instead of silently trusting registration.
    if (route.auto_frame_handler != nullptr) {
        // Compiler-registered sidecars already carry an authenticated ordinary
        // function entry. AOT-local entries are not required to be discoverable
        // through dladdr, so validate the current tagged function identity
        // directly against that captured registration target.
        return native_http_handler_abi_v1_target_identity_matches_impl(
            route.handler_bits, route.direct_handler);
    }
    return native_http_handler_abi_v1_target_impl(route.handler_bits) ==
           route.direct_handler;
}

struct NativeIntegratedHttpContext {
    int64_t app_bits = 0;
    int64_t handler_bits = 0;
    // The callback may run on a libuv transport thread rather than the VM owner thread.
    // Keep the originating VM explicit so native runtime calls observe the
    // correct execution context instead of relying on an unrelated TLS value.
    VjVM* vm = nullptr;
    vj::vm::VjVmHandlerEntry handler_entry;
    NativeHttpWorkerState worker_state;
    NativeIntegratedRoutePlan route_plan;
    // App transport settings are immutable after listener construction.
    // Cache their native representation instead of re-reading dynamic app
    // fields and copying strings for every request.
    std::string default_headers;
    std::string admin_headers;
    bool logging_enabled = false;
    bool startup_first_request_published = false;
};

static NativeIntegratedRoutePlan native_integrated_build_route_plan(int64_t app_bits,
                                                                    VjVM* vm);
static std::unordered_map<void*, NativeIntegratedRoutePlan> g_prepared_route_plans;

static bool native_net_prepare_restored_route_plan_internal(const char* application_global) {
    const NativeNetHostBackend* const host_backend = native_net_host_backend();
    if (!host_backend || !host_backend->owner_vm || !host_backend->get_global ||
        !application_global || application_global[0] == '\0') {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr, "[VJ_ROUTE_PLAN] prepared_plan_unavailable host_backend=%d owner=%d global=%d name=%s\n",
                         host_backend ? 1 : 0,
                         host_backend && host_backend->owner_vm ? 1 : 0,
                         host_backend && host_backend->get_global ? 1 : 0,
                         application_global ? application_global : "<null>");
        }
        return false;
    }
    void* const owner_vm = host_backend->owner_vm();
    uint64_t application_bits = 0;
    if (!owner_vm || !host_backend->get_global(application_global, &application_bits) ||
        application_bits == 0) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr, "[VJ_ROUTE_PLAN] prepared_plan_global_missing vm=%p name=%s bits=%llu\n",
                         owner_vm, application_global,
                         static_cast<unsigned long long>(application_bits));
        }
        return false;
    }
    NativeIntegratedRoutePlan plan = native_integrated_build_route_plan(
        static_cast<int64_t>(application_bits), static_cast<VjVM*>(owner_vm));
    if (!plan.enabled) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr, "[VJ_ROUTE_PLAN] prepared_plan_build_disabled\n");
        }
        return false;
    }
    g_prepared_route_plans.insert_or_assign(owner_vm, std::move(plan));
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] prepared_plan_cached vm=%p\n", owner_vm);
    }
    return true;
}

static bool native_net_take_prepared_route_plan_internal(void* owner_vm, void* route_plan_out) {
    if (!owner_vm || !route_plan_out) return false;
    auto iterator = g_prepared_route_plans.find(owner_vm);
    if (iterator == g_prepared_route_plans.end()) return false;
    auto* plan = static_cast<NativeIntegratedRoutePlan*>(route_plan_out);
    *plan = std::move(iterator->second);
    g_prepared_route_plans.erase(iterator);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] prepared_plan_consumed vm=%p\n", owner_vm);
    }
    return true;
}

static void native_integrated_write_route_artifact(
    const NativeIntegratedRoutePlan& plan) {
    const char* const path = std::getenv("VJ_ROUTE_ARTIFACT_WRITE");
    const char* const target = std::getenv("VJ_ROUTE_ARTIFACT_TARGET");
    if (!path || path[0] == '\0' || !target || target[0] == '\0') return;

    std::vector<VjRouteArtifactRouteRecord> records;
    records.reserve(plan.exact_routes.size());
    uint64_t fingerprint_state[2] = {
        UINT64_C(1469598103934665603), UINT64_C(1099511628211)};
    auto fingerprint_bytes = [&](const char* value) {
        if (!value) return;
        for (const unsigned char* cursor =
                 reinterpret_cast<const unsigned char*>(value);
             *cursor != 0; ++cursor) {
            fingerprint_state[0] ^= *cursor;
            fingerprint_state[0] *= fingerprint_state[1];
            fingerprint_state[1] ^= fingerprint_state[0] >> 29U;
        }
    };
    auto middleware_fingerprint = [](const NativeIntegratedStaticRoute& route) {
        uint64_t hash = UINT64_C(1469598103934665603);
        auto mix_bytes = [&hash](const char* value) {
            if (!value) return;
            for (const unsigned char* cursor =
                     reinterpret_cast<const unsigned char*>(value);
                 *cursor != 0; ++cursor) {
                hash ^= *cursor;
                hash *= UINT64_C(1099511628211);
            }
        };
        auto mix_u8 = [&hash](uint8_t value) {
            hash ^= value;
            hash *= UINT64_C(1099511628211);
        };
        for (const NativeIntegratedMiddlewareStep& step : route.middleware) {
            mix_bytes(step.path.c_str());
            mix_u8(step.error_next ? 1 : 0);
            mix_u8(step.error_handler ? 1 : 0);
            mix_u8(step.direct_handler ? 1 : 0);
            mix_u8(step.managed_handler_bits ? 1 : 0);
        }
        return hash;
    };
    for (const NativeIntegratedStaticRoute& route : plan.exact_routes) {
        records.push_back({route.method.c_str(), route.path.c_str(),
                           route.base_url.c_str(), route.handler_identity.c_str(),
                           middleware_fingerprint(route),
                           route.registration_index});
        fingerprint_bytes(route.method.c_str());
        fingerprint_bytes(route.path.c_str());
        fingerprint_bytes(route.handler_identity.c_str());
    }
    uint8_t fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE] = {};
    std::memcpy(fingerprint, fingerprint_state, sizeof(uint64_t));
    std::memcpy(fingerprint + sizeof(uint64_t),
                &plan.type_metadata_generation, sizeof(plan.type_metadata_generation));
    const VjRouteArtifactStatus status = vj_route_artifact_write_routes_file(
        records.data(), records.size(), path, 0, 0, target, fingerprint);
    if (status != VJ_ROUTE_ARTIFACT_OK && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] artifact_write_failed status=%u\n",
                     static_cast<unsigned>(status));
    }
}

static bool native_integrated_validate_route_artifact(
    const NativeIntegratedRoutePlan& plan) {
    const char* const path = std::getenv("VJ_ROUTE_ARTIFACT_READ");
    const char* const target = std::getenv("VJ_ROUTE_ARTIFACT_TARGET");
    if (!path || path[0] == '\0' || !target || target[0] == '\0') return true;

    uint64_t fingerprint_state[2] = {
        UINT64_C(1469598103934665603), UINT64_C(1099511628211)};
    auto fingerprint_bytes = [&](const char* value) {
        if (!value) return;
        for (const unsigned char* cursor =
                 reinterpret_cast<const unsigned char*>(value);
             *cursor != 0; ++cursor) {
            fingerprint_state[0] ^= *cursor;
            fingerprint_state[0] *= fingerprint_state[1];
            fingerprint_state[1] ^= fingerprint_state[0] >> 29U;
        }
    };
    for (const NativeIntegratedStaticRoute& route : plan.exact_routes) {
        fingerprint_bytes(route.method.c_str());
        fingerprint_bytes(route.path.c_str());
        fingerprint_bytes(route.handler_identity.c_str());
    }
    uint8_t fingerprint[VJ_ROUTE_ARTIFACT_FINGERPRINT_SIZE] = {};
    std::memcpy(fingerprint, fingerprint_state, sizeof(uint64_t));
    std::memcpy(fingerprint + sizeof(uint64_t),
                &plan.type_metadata_generation, sizeof(plan.type_metadata_generation));

    uint8_t* payload = nullptr;
    size_t payload_size = 0;
    VjRouteArtifactHeader header{};
    const VjRouteArtifactStatus read_status = vj_route_artifact_read_file(
        path, &payload, &payload_size, &header, 0, 0, target, fingerprint);
    if (read_status != VJ_ROUTE_ARTIFACT_OK) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] artifact_read_failed status=%u path=%s\n",
                         static_cast<unsigned>(read_status), path);
        }
        return false;
    }

    std::vector<VjRouteArtifactDecodedRoute> decoded(plan.exact_routes.size());
    size_t decoded_count = 0;
    const VjRouteArtifactStatus decode_status = vj_route_artifact_decode_routes(
        payload, payload_size, decoded.data(), decoded.size(), &decoded_count);
    bool valid = decode_status == VJ_ROUTE_ARTIFACT_OK &&
                 decoded_count == plan.exact_routes.size();
    if (valid) {
        for (size_t index = 0; index < decoded_count; ++index) {
            const NativeIntegratedStaticRoute& route = plan.exact_routes[index];
            const VjRouteArtifactDecodedRoute& saved = decoded[index];
            valid = saved.method_size == route.method.size() &&
                    std::memcmp(saved.method, route.method.data(), route.method.size()) == 0 &&
                    saved.path_size == route.path.size() &&
                    std::memcmp(saved.path, route.path.data(), route.path.size()) == 0 &&
                    saved.base_url_size == route.base_url.size() &&
                    std::memcmp(saved.base_url, route.base_url.data(), route.base_url.size()) == 0 &&
                    saved.handler_identity_size == route.handler_identity.size() &&
                    std::memcmp(saved.handler_identity, route.handler_identity.data(),
                                saved.handler_identity_size) == 0 &&
                    saved.registration_index == route.registration_index;
            if (!valid) break;
        }
    }
    vj_route_artifact_free(payload);
    if (!valid && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr,
                     "[VJ_ROUTE_PLAN] artifact_admission_rejected status=%u decoded=%zu expected=%zu\n",
                     static_cast<unsigned>(decode_status), decoded_count,
                     plan.exact_routes.size());
    }
    if (valid && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] artifact_admitted routes=%zu\n",
                     decoded_count);
    }
    return valid;
}

static std::string native_integrated_string_value(int64_t value_bits) {
    VjNativeString* value = native_unbox_string_value_impl(value_bits);
    if (!value) return {};
    std::string result(native_string_data_impl(value),
                       static_cast<size_t>(native_string_length_impl(value)));
    vj_heap_free(value);
    return result;
}

static int64_t native_integrated_object_field(int64_t object_bits, int64_t index) {
    if (!object_bits || index < 0) return 0;
    return native_net_object_field(object_bits, index);
}

// Native aggregate lowering stores primitive struct fields as machine values,
// while boxed runtime objects store NaN-boxed VJ values. Route metadata can
// come from either representation, so decode tagged values and preserve raw
// integers instead of turning negative native markers into zero.
static int64_t native_integrated_int_field(int64_t object_bits, int64_t index) {
    int64_t const bits = native_integrated_object_field(object_bits, index);
    int64_t const decoded = native_unbox_int_value_impl(bits);
    constexpr uint64_t kQnan = UINT64_C(0x7FF8000000000000);
    constexpr uint64_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
    constexpr uint64_t kTagMask = UINT64_C(0x0007000000000000);
    constexpr uint64_t kIntTag = UINT64_C(0x0002000000000000);
    constexpr uint64_t kBoolTag = UINT64_C(0x0001000000000000);
    uint64_t const value_bits = static_cast<uint64_t>(bits);
    bool const boxed_primitive = (value_bits & (kQnanTagMask | kTagMask)) ==
        (kQnan | kIntTag) || (value_bits & (kQnanTagMask | kTagMask)) ==
        (kQnan | kBoolTag);
    if (decoded != 0 || boxed_primitive) {
        return decoded;
    }
    return bits;
}

static bool native_integrated_chain_empty(int64_t chain_bits) {
    return chain_bits != 0 && native_unbox_int_value_impl(
        native_integrated_object_field(chain_bits, 0)) == 0;
}

static bool native_integrated_chain_has_frame_middleware(
    const std::vector<NativeIntegratedMiddlewareStep>& steps) {
    return std::any_of(steps.begin(), steps.end(),
                       [](const NativeIntegratedMiddlewareStep& step) {
                           return step.handler.frame_handler != nullptr;
                       });
}

static bool native_integrated_chain_has_managed_middleware(
    const std::vector<NativeIntegratedMiddlewareStep>& steps) {
    return std::any_of(steps.begin(), steps.end(),
                       [](const NativeIntegratedMiddlewareStep& step) {
                           return step.managed_handler_bits != 0 &&
                               !step.vm_handler_entry.ready;
                       });
}

static bool native_integrated_chain_has_vm_middleware(
    const std::vector<NativeIntegratedMiddlewareStep>& steps) {
    return std::any_of(steps.begin(), steps.end(),
                       [](const NativeIntegratedMiddlewareStep& step) {
                           return step.vm_handler_entry.ready;
                       });
}

static bool native_integrated_chain_async_frame_safe(
    const std::vector<NativeIntegratedMiddlewareStep>& steps) {
    return std::all_of(steps.begin(), steps.end(),
                       [](const NativeIntegratedMiddlewareStep& step) {
                           if (step.vm_handler_entry.ready && !step.error_next &&
                               !step.error_handler) {
                               return true;
                           }
                           return step.managed_handler_bits == 0 &&
                               step.handler.frame_handler != nullptr &&
                               (step.handler.static_decision ==
                                    VjHttpMiddlewareDecision::continue_request ||
                                step.handler.static_decision ==
                                    VjHttpMiddlewareDecision::response_committed);
                       });
}

static bool native_integrated_chain_has_error_frame_handler(
    const std::vector<NativeIntegratedMiddlewareStep>& steps) {
    return std::any_of(steps.begin(), steps.end(),
                       [](const NativeIntegratedMiddlewareStep& step) {
                           return step.error_handler && step.error_frame_handler != nullptr;
                       });
}

static bool native_integrated_feedback_tier_enabled() {
    const char* const value = std::getenv("VJ_NATIVE_HTTP_FEEDBACK_TIER");
    // Feedback is part of the normal execution contract, not a benchmark-only
    // mode. This mirrors V8's baseline-first pipeline: collect route feedback
    // during ordinary execution and use the explicit zero value only to turn
    // the controller off for diagnostics or A/B experiments.
    return value == nullptr || std::strcmp(value, "0") != 0;
}

static bool native_integrated_route_frame_entry(
    const NativeIntegratedStaticRoute& route) {
    // A VM baseline entry is invoked through the VM frame boundary below; it
    // is not the native sidecar ABI consumed by the planned-frame branch.
    // Keep this admission predicate restricted to handlers with an actual
    // native/closure frame sidecar so a VM callable cannot be passed to the
    // native fn2 frame trampoline and reported as INVALID_HTTP_HANDLER_ABI.
    if (!route.frame_handler) return false;
    // Parameter sidecars are the only source of route variables in the frame
    // plan. Their aggregate fallback does not reconstruct the matched tail
    // binding, so delaying them would change handler semantics rather than
    // provide a valid baseline tier.
    if (route.auto_handler_kind ==
        vj::runtime::NativeHttpAutoHandlerKind::tail_param_json_string) {
        return true;
    }
    if (!route.auto_frame_handler || !native_integrated_feedback_tier_enabled()) {
        return true;
    }
    if (!route.feedback) return true;
    // The compiler has already authenticated this sidecar's ordinary
    // Request/Response ABI and its response effects while building the route
    // plan. It is therefore a baseline entry, not an optimizing entry that
    // needs to wait for heat. This is the same separation V8 makes between a
    // callable baseline code object and later feedback-directed optimization:
    // collect feedback on the first call, but do not materialize a managed
    // aggregate merely to manufacture a hotness sample.
    constexpr uint64_t default_threshold = 32;
    uint64_t threshold = default_threshold;
    if (const char* const value = std::getenv("VJ_NATIVE_HTTP_FEEDBACK_THRESHOLD")) {
        char* end = nullptr;
        unsigned long long const parsed = std::strtoull(value, &end, 10);
        if (end != value && *end == '\0' && parsed > 0) threshold = parsed;
    }
    uint64_t const count = route.feedback->invocations.fetch_add(
        1, std::memory_order_relaxed) + 1;
    bool newly_promoted = false;
    if (count >= threshold) {
        bool expected = false;
        newly_promoted = route.feedback->promoted.compare_exchange_strong(
                expected, true, std::memory_order_acq_rel,
                std::memory_order_acquire);
        if (newly_promoted && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] feedback tier-up method=%s path=%s invocations=%llu threshold=%llu\n",
                         route.method.c_str(), route.path.c_str(),
                         static_cast<unsigned long long>(count),
                         static_cast<unsigned long long>(threshold));
        }
    }
    native_http_profile_route_feedback(newly_promoted);
    return true;
}

static bool native_integrated_compile_middleware_chain(
    int64_t chain_bits, bool development_error_body,
    std::vector<NativeIntegratedMiddlewareStep>* output, bool error_chain = false,
    VjVM* vm = nullptr) {
    (void)development_error_body;
    if (!output) return false;
    output->clear();
    // Express represents an empty application/error middleware chain as
    // null.  Null is the valid zero-step chain, not a malformed chain.
    if (!chain_bits) return true;
    int64_t const count = native_integrated_int_field(chain_bits, 0);
    if (count == 0) return true;
    if (count < 0) return false;

    // MiddlewareChain { count, entryRecords, middlewareHandlers,
    //                   middlewareErrorNextHandlers, errorMiddlewareHandlers }
    int64_t const records = native_integrated_object_field(chain_bits, 1);
    int64_t const next_handlers = native_integrated_object_field(chain_bits, 2);
    int64_t const error_next_handlers = native_integrated_object_field(chain_bits, 3);
    int64_t const error_handlers = native_integrated_object_field(chain_bits, 4);
    if (!records || !next_handlers || !error_next_handlers ||
        (error_chain && !error_handlers) ||
        count > native_net_array_length(records)) {
        return false;
    }
    output->reserve(static_cast<size_t>(count));
    for (int64_t index = 0; index < count; ++index) {
        int64_t const record = native_net_array_get_at(records, index);
        if (!record) return false;
        int64_t const kind = native_integrated_int_field(record, 3);
        // MiddlewareEntryRecord uses 3 for an error handler; kind 2 is the
        // ordinary request middleware whose continuation carries HttpError.
        if (error_chain && kind != 3) return false;
        if (!error_chain && kind != 1 && kind != 2) return false;
        int64_t const handler_index = native_integrated_int_field(record, 4);
        int64_t const handlers = error_chain ? error_handlers
            : (kind == 1 ? next_handlers : error_next_handlers);
        if (handler_index < 0 || handler_index >= native_net_array_length(handlers)) return false;
        int64_t const handler = native_net_array_get_at(handlers, handler_index);
        NativeHttpMiddlewareHandler const middleware_handler =
            native_net_find_http_middleware_handler_impl(handler);
        // Kind 2 carries an HttpError through its third callable argument.
        // The ordinary frame sidecar ABI only supplies a zero-argument next
        // callback, so never execute a kind-2 entry through that ABI even if
        // a stale or incomplete compiler classification registered one.
        if (!error_chain && kind == 2 && middleware_handler.frame_handler) {
            return false;
        }
        if (error_chain) {
            if (!handler) return false;
        } else if (!middleware_handler.frame_handler) {
            if (!handler) return false;
        } else if (middleware_handler.static_decision !=
                       VjHttpMiddlewareDecision::continue_request &&
                   middleware_handler.static_decision !=
                       VjHttpMiddlewareDecision::response_committed &&
                   middleware_handler.static_decision !=
                       VjHttpMiddlewareDecision::error) {
            return false;
        }
        // Error middleware has the same three-aggregate machine ABI as the
        // ordinary middleware entrypoint: (HttpError, Request, Response).
        // Resolve and validate it while constructing the immutable route plan
        // so request dispatch does not repeat signature lookup or fall back to
        // the reflective call path.
        void* const direct_handler = middleware_handler.frame_handler
            ? nullptr : native_http_middleware_abi_v1_target_impl(handler);
        NativeIntegratedMiddlewareStep step{};
        step.path = native_integrated_string_value(
            native_integrated_object_field(record, 1));
        step.handler = middleware_handler;
        step.error_frame_handler = middleware_handler.error_frame_handler;
        step.direct_handler = direct_handler;
        step.managed_handler_bits = middleware_handler.frame_handler ? 0 : handler;
        step.error_next = !error_chain && kind == 2;
        step.error_handler = error_chain;
        if (!error_chain && kind == 1 && !middleware_handler.frame_handler && vm &&
            &vj::vm::vj_vm_prepare_handler_entry_if_ready_impl != nullptr) {
            (void)vj::vm::vj_vm_prepare_handler_entry_if_ready_impl(
                vm, VjValue{static_cast<uint64_t>(handler)}, &step.vm_handler_entry);
            if (step.vm_handler_entry.ready && step.vm_handler_entry.closure &&
                step.vm_handler_entry.closure->function &&
                (step.vm_handler_entry.closure->function->is_async ||
                 step.vm_handler_entry.closure->function->has_async_calls)) {
                step.vm_handler_entry = {};
            }
            if (step.vm_handler_entry.ready) step.managed_handler_bits = 0;
        }
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG") && !error_chain && kind == 1) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] middleware path=%s vm_frame=%d native_frame=%d managed=%lld\n",
                         step.path.c_str(), step.vm_handler_entry.ready ? 1 : 0,
                         middleware_handler.frame_handler ? 1 : 0,
                         static_cast<long long>(step.managed_handler_bits));
        }
        output->push_back(std::move(step));
    }
    return true;
}

// Route-plan publication intentionally admits only already-materialized VM
// middleware bodies.  A source run may publish the listener before a cold
// middleware body is materialized, however.  Keeping that state permanently
// on the managed aggregate path makes every request allocate public
// Request/Response values even though the VM frame-middleware ABI is already
// available.  Prepare each synchronous source middleware entry once at its
// first real request, then let the normal frame-chain selector use the
// listener-owned entry on all subsequent requests.
static void native_integrated_prepare_vm_middleware_chain(
    VjVM* vm, std::vector<NativeIntegratedMiddlewareStep>& steps) {
#if !defined(VJ_NATIVE_NET_STANDALONE)
    if (!vm || !vj_vm_task_is_owner_thread(vm) ||
        &vj::vm::vj_vm_prepare_handler_entry_impl == nullptr) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] vm middleware preparation skipped vm=%p owner=%d api=%d\n",
                         static_cast<void*>(vm), vm ? (vj_vm_task_is_owner_thread(vm) ? 1 : 0) : 0,
                         &vj::vm::vj_vm_prepare_handler_entry_impl != nullptr ? 1 : 0);
        }
        return;
    }
    for (NativeIntegratedMiddlewareStep& step : steps) {
        if (step.error_next || step.error_handler || step.managed_handler_bits == 0 ||
            step.vm_handler_entry.ready) {
            continue;
        }
        bool const prepared = vj::vm::vj_vm_prepare_handler_entry_impl(
                vm, VjValue{static_cast<uint64_t>(step.managed_handler_bits)},
                &step.vm_handler_entry);
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] vm middleware prepare bits=%lld prepared=%d ready=%d\n",
                         static_cast<long long>(step.managed_handler_bits), prepared ? 1 : 0,
                         step.vm_handler_entry.ready ? 1 : 0);
        }
        if (!prepared) {
            continue;
        }
        if (step.vm_handler_entry.closure && step.vm_handler_entry.closure->function &&
            (step.vm_handler_entry.closure->function->is_async ||
             step.vm_handler_entry.closure->function->has_async_calls)) {
            // Async middleware needs the managed continuation/owner path. It
            // must not be admitted to the synchronous frame ABI.
            step.vm_handler_entry = {};
            continue;
        }
        step.managed_handler_bits = 0;
    }
#else
    (void)vm;
    (void)steps;
#endif
}

static bool native_integrated_methods_may_overlap(std::string_view pattern_method,
                                                  std::string_view candidate_method) {
    return pattern_method == "*" || candidate_method == "*" ||
           pattern_method == candidate_method ||
           (candidate_method == "HEAD" && pattern_method == "GET");
}

static bool native_integrated_pattern_may_match_exact(std::string_view pattern,
                                                      std::string_view candidate) {
    if (pattern.find('{') != std::string_view::npos ||
        pattern.find('(') != std::string_view::npos) {
        return true;
    }
    size_t const wildcard = pattern.find('*');
    if (wildcard != std::string_view::npos) {
        return candidate.starts_with(pattern.substr(0, wildcard));
    }

    size_t pattern_start = 0;
    size_t candidate_start = 0;
    while (true) {
        size_t const pattern_end = pattern.find('/', pattern_start);
        size_t const candidate_end = candidate.find('/', candidate_start);
        std::string_view const pattern_segment = pattern.substr(
            pattern_start, pattern_end == std::string_view::npos
                ? pattern.size() - pattern_start : pattern_end - pattern_start);
        std::string_view const candidate_segment = candidate.substr(
            candidate_start, candidate_end == std::string_view::npos
                ? candidate.size() - candidate_start : candidate_end - candidate_start);
        bool const dynamic_segment = !pattern_segment.empty() && pattern_segment.front() == ':';
        if (!dynamic_segment && pattern_segment != candidate_segment) return false;
        bool const pattern_done = pattern_end == std::string_view::npos;
        bool const candidate_done = candidate_end == std::string_view::npos;
        if (pattern_done || candidate_done) return pattern_done && candidate_done;
        pattern_start = pattern_end + 1;
        candidate_start = candidate_end + 1;
    }
}

static bool native_integrated_error_path_matches(std::string_view pattern,
                                                 std::string_view candidate) {
    // Regex-style patterns are deliberately left to the canonical router. An
    // over-approximation here could turn a real 404 into a false 405.
    if (pattern.find('{') != std::string_view::npos ||
        pattern.find('(') != std::string_view::npos) {
        return false;
    }
    return native_integrated_pattern_may_match_exact(pattern, candidate);
}

static NativeIntegratedRouteMissInfo native_integrated_route_miss_info(
    const NativeIntegratedRoutePlan& plan, const VjPendingRequest& request,
    const NativeIntegratedStaticRoute* planned_route) {
    NativeIntegratedRouteMissInfo result;
    if (planned_route != nullptr || !request.method || !request.uri) return result;

    std::string_view method(request.method);
    std::string_view path(request.uri);
    size_t const query = path.find('?');
    if (query != std::string_view::npos) path = path.substr(0, query);

    bool path_match = false;
    bool method_match = false;
    bool unknown_path_match = false;
    bool has_get = false;
    bool has_head = false;
    bool has_options = false;
    for (const NativeIntegratedRegisteredRoute& route : plan.registered_routes) {
        bool const supported_path = route.path.find('{') == std::string::npos &&
            route.path.find('(') == std::string::npos;
        if (!supported_path) {
            unknown_path_match = true;
            continue;
        }
        if (!native_integrated_error_path_matches(route.path, path)) continue;
        path_match = true;
        has_get = has_get || route.method == "GET" || route.method == "*";
        has_head = has_head || route.method == "HEAD" || route.method == "*";
        has_options = has_options || route.method == "OPTIONS" || route.method == "*";
        if (std::find(result.allowed_methods.begin(), result.allowed_methods.end(),
                      route.method) == result.allowed_methods.end()) {
            result.allowed_methods.push_back(route.method);
        }
        method_match = method_match || route.method == method || route.method == "*" ||
            (method == "HEAD" && route.method == "GET");
    }
    if (!path_match) {
        if (unknown_path_match) return result;
        result.decision = NativeIntegratedRouteMissDecision::not_found;
        return result;
    }
    if (has_get && !has_head &&
        std::find(result.allowed_methods.begin(), result.allowed_methods.end(), "HEAD") ==
            result.allowed_methods.end()) {
        result.allowed_methods.push_back("HEAD");
    }
    if (!has_options &&
        std::find(result.allowed_methods.begin(), result.allowed_methods.end(), "OPTIONS") ==
            result.allowed_methods.end()) {
        result.allowed_methods.push_back("OPTIONS");
    }
    // OPTIONS is handled by the canonical dispatcher because it commits a
    // 204 Allow response instead of running application error middleware.
    if (method == "OPTIONS" || method_match) return result;
    result.decision = NativeIntegratedRouteMissDecision::method_not_allowed;
    return result;
}

static bool native_integrated_parse_tail_param_route(std::string_view path,
                                                     std::string* prefix_out,
                                                     std::string* name_out);

static bool native_integrated_prior_pattern_may_claim(int64_t route_records,
                                                      int64_t candidate_index,
                                                      std::string_view candidate_method,
                                                      std::string_view candidate_path) {
    for (int64_t index = 0; index < candidate_index; ++index) {
        int64_t const record = native_net_array_get_at(route_records, index);
        if (!record ||
            !native_unbox_bool_value_impl(native_integrated_object_field(record, 0)) ||
            !native_unbox_bool_value_impl(native_integrated_object_field(record, 1))) {
            continue;
        }
        std::string const method = native_integrated_string_value(
            native_integrated_object_field(record, 2));
        std::string const path = native_integrated_string_value(
            native_integrated_object_field(record, 3));
        bool const is_pattern = path.find(':') != std::string::npos ||
            path.find('*') != std::string::npos || path.find('{') != std::string::npos ||
            path.find('(') != std::string::npos;
        if (!is_pattern || !native_integrated_methods_may_overlap(method, candidate_method)) {
            continue;
        }
        std::string prefix;
        std::string name;
        if (native_integrated_parse_tail_param_route(path, &prefix, &name)) {
            std::string candidate_prefix;
            std::string candidate_name;
            if (!native_integrated_parse_tail_param_route(candidate_path, &candidate_prefix,
                                                          &candidate_name) ||
                candidate_prefix != prefix) {
                continue;
            }
        }
        if (!native_integrated_pattern_may_match_exact(path, candidate_path)) continue;
        return true;
    }
    return false;
}

static bool native_integrated_parse_tail_param_route(std::string_view path,
                                                     std::string* prefix_out,
                                                     std::string* name_out) {
    if (!prefix_out || !name_out || path.size() < 3 || path.find('*') != std::string_view::npos ||
        path.find('{') != std::string_view::npos || path.find('(') != std::string_view::npos) {
        return false;
    }
    size_t const marker = path.rfind(':');
    if (marker == std::string_view::npos || marker == 0 || path[marker - 1] != '/' ||
        marker + 1 >= path.size() || path.find(':') != marker ||
        path.find('/', marker + 1) != std::string_view::npos) {
        return false;
    }
    for (size_t index = marker + 1; index < path.size(); ++index) {
        char const ch = path[index];
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_') return false;
    }
    prefix_out->assign(path.data(), marker);
    name_out->assign(path.data() + marker + 1, path.size() - marker - 1);
    return !prefix_out->empty();
}

static NativeIntegratedRoutePlan native_integrated_build_route_plan(int64_t app_bits,
                                                                    VjVM* vm = nullptr) {
    NativeIntegratedRoutePlan plan;
    const char* debug_env = std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG");
    bool const debug = debug_env && std::strcmp(debug_env, "0") != 0;
    if (!app_bits) {
        if (debug) std::fprintf(stderr, "[VJ_ROUTE_PLAN] disabled: empty app\n");
        return plan;
    }
    plan.generation_tracked = true;
    plan.app_has_frame_middleware = native_integrated_chain_has_frame_middleware(
        plan.app_middleware);
    plan.app_has_vm_middleware = native_integrated_chain_has_vm_middleware(
        plan.app_middleware);
    plan.app_has_managed_middleware = native_integrated_chain_has_managed_middleware(
        plan.app_middleware);
    for (NativeIntegratedStaticRoute& route : plan.exact_routes) {
        route.has_frame_middleware = native_integrated_chain_has_frame_middleware(
            route.middleware);
        route.has_vm_middleware = native_integrated_chain_has_vm_middleware(
            route.middleware);
        route.has_managed_middleware = native_integrated_chain_has_managed_middleware(
            route.middleware);
    }
    plan.auto_handler_generation = native_net_http_auto_handler_generation_impl();
    plan.type_metadata_generation = native_net_type_metadata_generation();
    // Linked metadata is immutable for the lifetime of this application.
    // Register it while compiling the route plan, never from the request
    // callback's typed Request construction path.
    native_net_register_linked_metadata();
    plan.auto_handler_generation = native_net_http_auto_handler_generation_impl();
    plan.type_metadata_generation = native_net_type_metadata_generation();
    uint32_t const request_shape_id = native_net_type_id_by_name(
        "Request", "std.httpTypes");
    if (request_shape_id == 0) {
        if (debug) std::fprintf(stderr, "[VJ_ROUTE_PLAN] disabled: missing Request shape\n");
        return plan;
    }
    if (debug) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] build app=%lld\n",
                     static_cast<long long>(app_bits));
    }

    bool const profile = native_http_profile_enabled();

    // App { router, middleware, errorMiddleware, enableLogging, enableCors, ... }
    int64_t const app_middleware = native_integrated_object_field(app_bits, 1);
    int64_t const app_error_middleware = native_integrated_object_field(app_bits, 2);
    std::string const app_environment = native_integrated_string_value(
        native_integrated_object_field(app_bits, 5));
    bool const development_error_body = app_environment == "development";
    if (profile) {
        std::fprintf(stderr,
                     "[VJ_HTTP_PROFILE] route_plan app=%lld middleware=%lld error=%lld\n",
                     static_cast<long long>(app_bits),
                     static_cast<long long>(app_middleware),
                     static_cast<long long>(app_error_middleware));
    }
    if (!native_integrated_compile_middleware_chain(
            app_middleware, development_error_body, &plan.app_middleware, false, vm) ||
        !native_integrated_compile_middleware_chain(
            app_error_middleware, development_error_body, &plan.app_error_middleware, true, vm)) {
        if (debug) std::fprintf(stderr, "[VJ_ROUTE_PLAN] disabled: app middleware\n");
        return plan;
    }

    int64_t const router = native_integrated_object_field(app_bits, 0);
    if (!router) {
        if (debug) std::fprintf(stderr, "[VJ_ROUTE_PLAN] disabled: no router\n");
        return plan;
    }
    // Keep these offsets synchronized with routerCore.Router. The native
    // route plan reads the emitted aggregate directly and must not silently
    // reinterpret a neighboring array when the public Router shape changes.
    constexpr int64_t router_route_records_field = 0;
    constexpr int64_t router_param_handlers_field = 3;
    constexpr int64_t router_direct_handlers_field = 4;
    constexpr int64_t router_direct_handler_names_field = 5;
    // `directHandlerNames` is a persisted Router field between
    // `directHandlers` and `asyncHandlers`; keep the native owner aligned with
    // the current source aggregate instead of reading neighboring arrays.
    constexpr int64_t router_async_handlers_field = 6;
    constexpr int64_t router_route_middlewares_field = 7;
    constexpr int64_t router_first_pattern_route_index_field = 12;
    constexpr int64_t router_native_handlers_field = 14;
    int64_t const param_handlers = native_integrated_object_field(
        router, router_param_handlers_field);
    int64_t const route_records = native_integrated_object_field(
        router, router_route_records_field);
    int64_t const direct_handlers = native_integrated_object_field(
        router, router_direct_handlers_field);
    int64_t const direct_handler_names = native_integrated_object_field(
        router, router_direct_handler_names_field);
    int64_t const async_handlers = native_integrated_object_field(
        router, router_async_handlers_field);
    int64_t const route_middlewares = native_integrated_object_field(
        router, router_route_middlewares_field);
    int64_t const first_pattern_route_index = native_integrated_int_field(
        router, router_first_pattern_route_index_field);
    int64_t const native_handlers = native_integrated_object_field(
        router, router_native_handlers_field);
    int64_t const route_count = native_net_array_length(route_records);
    if (profile) {
        std::fprintf(stderr,
                     "[VJ_HTTP_PROFILE] route_plan router=%lld records=%lld count=%lld handlers=%lld middlewares=%lld params=%lld\n",
                     static_cast<long long>(router),
                     static_cast<long long>(route_records),
                     static_cast<long long>(route_count),
                     static_cast<long long>(direct_handlers),
                     static_cast<long long>(route_middlewares),
                     static_cast<long long>(native_net_array_length(param_handlers)));
    }
    if (native_net_array_length(param_handlers) != 0 || !route_records ||
        (!direct_handlers && !async_handlers) || !route_middlewares || route_count <= 0) {
        if (debug) std::fprintf(stderr, "[VJ_ROUTE_PLAN] disabled: invalid route arrays\n");
        return plan;
    }

    plan.exact_routes.reserve(static_cast<size_t>(route_count));
    for (int64_t index = 0; index < route_count; ++index) {
        int64_t const record = native_net_array_get_at(route_records, index);
        if (!record) continue;
        // RouteRecordInfo { present, valid, method, path, baseUrl,
        //                    directIndex, routeMiddlewareIndex, asyncIndex }
        if (!native_unbox_bool_value_impl(native_integrated_object_field(record, 0)) ||
            !native_unbox_bool_value_impl(native_integrated_object_field(record, 1))) {
            continue;
        }
        std::string method = native_integrated_string_value(
            native_integrated_object_field(record, 2));
        std::string path = native_integrated_string_value(
            native_integrated_object_field(record, 3));
        std::string base_url = native_integrated_string_value(
            native_integrated_object_field(record, 4));
        std::string tail_param_prefix;
        std::string tail_param_name;
        bool const tail_param_route = native_integrated_parse_tail_param_route(path,
                                                                                &tail_param_prefix,
                                                                                &tail_param_name);
        if (method.empty() || path.empty() || (!tail_param_route &&
            (path.find(':') != std::string::npos || path.find('*') != std::string::npos ||
             path.find('{') != std::string::npos || path.find('(') != std::string::npos))) {
            // Unsupported route patterns remain visible to the canonical
            // router, but cannot be classified by the native error index.
            if (!method.empty() && !path.empty()) {
                plan.registered_routes.push_back({method, path});
            }
            continue;
        }
        // Preserve every valid registration for error classification before
        // optimized-route admission filters out async or managed handlers.
        plan.registered_routes.push_back({method, path});
        // An earlier pattern only blocks this exact route when it can claim
        // the same HTTP method. Express resolves method before dispatching a
        // route handler, so an earlier GET parameter route cannot shadow a
        // later POST exact route.
        if (first_pattern_route_index >= 0 && index > first_pattern_route_index &&
            native_integrated_prior_pattern_may_claim(route_records, index, method, path)) {
            if (debug) std::fprintf(stderr,
                                    "[VJ_ROUTE_PLAN] skip route index=%lld due to overlapping prior pattern\n",
                                    static_cast<long long>(index));
            continue;
        }
        int64_t const direct_index_bits = native_integrated_object_field(record, 5);
        int64_t const route_middleware_bits = native_integrated_object_field(record, 6);
        int64_t const direct_index = native_integrated_int_field(record, 5);
        int64_t const route_middleware_index = native_integrated_int_field(record, 6);
        int64_t const async_index = native_integrated_int_field(record, 7);
        if (debug) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] metadata raw_direct=%lld raw_middleware=%lld\n",
                         static_cast<long long>(direct_index_bits),
                         static_cast<long long>(route_middleware_bits));
        }
        if (route_middleware_index < -1 ||
            route_middleware_index >= native_net_array_length(route_middlewares)) {
            continue;
        }
        // Async routes resume through the owner continuation and must never be
        // claimed by the synchronous frame/sink route plan.
        bool const async_handler = async_index >= 0;
        if (async_handler && (!async_handlers ||
                              async_index >= native_net_array_length(async_handlers))) {
            continue;
        }
        std::vector<NativeIntegratedMiddlewareStep> compiled_middleware;
        if (route_middleware_index >= 0) {
            int64_t const route_middleware = native_net_array_get_at(
                route_middlewares, route_middleware_index);
            if (!native_integrated_compile_middleware_chain(
                    route_middleware, development_error_body, &compiled_middleware)) {
                continue;
            }
        }
        bool frame_handler = !async_handler && direct_index <= -2;
        int64_t handler_index = frame_handler ? -2 - direct_index : direct_index;
        int64_t const handler = async_handler
            ? native_net_array_get_at(async_handlers, async_index)
            : native_net_array_get_at(frame_handler ? native_handlers : direct_handlers,
                                       handler_index);
        if (!handler) continue;
        std::string handler_identity;
        if (!async_handler && direct_index >= 0 && direct_handler_names &&
            direct_index < native_net_array_length(direct_handler_names)) {
            handler_identity = native_integrated_string_value(
                native_net_array_get_at(direct_handler_names, direct_index));
        }
        if (handler_identity.empty()) {
            VjNativeString* callable_name =
                vj::runtime::native_string_callable_name_impl(handler);
            if (callable_name) {
                handler_identity.assign(callable_name->chars, callable_name->length);
            }
        }
        if (!async_handler && frame_handler && !native_http_frame_handler_abi_v2_is_eligible(handler)) {
            if (debug) std::fprintf(stderr,
                                    "[VJ_ROUTE_PLAN] skip invalid frame handler index=%lld\n",
                                    static_cast<long long>(handler_index));
            continue;
        }
        void* direct_handler = !async_handler && frame_handler
            ? nullptr : native_http_handler_abi_v1_target_impl(handler);
        if (async_handler) direct_handler = nullptr;
        // The compiler may register a verified frame/sink sidecar for a
        // normal RouteHandler. The response sink retains the original
        // request owner, so the transport still applies HEAD's no-body rule
        // while calculating Content-Length from the logical response body.
        void* auto_frame_handler = nullptr;
        bool closure_frame_handler = false;
        void* closure_target = nullptr;
        vj::runtime::NativeHttpAutoHandlerKind auto_handler_kind =
            vj::runtime::NativeHttpAutoHandlerKind::generic;
        std::string route_tail_param_name = tail_param_route
            ? tail_param_name : std::string();
        if (!async_handler && !frame_handler) {
            vj::runtime::NativeHttpAutoHandler const auto_handler =
                vj::runtime::native_net_find_http_auto_handler_impl(handler);
            auto_frame_handler = auto_handler.frame_handler;
            if (auto_handler.ordinary_handler) {
                // This target is supplied by the compiler together with the
                // verified sidecar. It remains usable even when the AOT
                // executable does not publish a symbol for reflection.
                direct_handler = auto_handler.ordinary_handler;
            }
            auto_handler_kind = auto_handler.kind;
            route_tail_param_name = auto_handler.tail_param_name;
            if (auto_handler_kind == vj::runtime::NativeHttpAutoHandlerKind::tail_param_json_string &&
                (!tail_param_route || auto_handler.tail_param_name != tail_param_name)) {
                auto_frame_handler = nullptr;
            }
            frame_handler = auto_frame_handler != nullptr;
            if (!frame_handler) {
                closure_target = native_net_find_http_closure_frame_handler_target_impl(handler);
                closure_frame_handler = closure_target != nullptr &&
                    native_http_frame_closure_abi_v2_is_eligible(handler);
                frame_handler = closure_frame_handler;
            }
        }
        // Aggregate handlers need the complete public Request.params array.
        // Any verified frame sidecar can instead consume the matched parameter
        // from the borrowed frame slot; handlers without one remain on the
        // canonical managed route.
        // A tail-parameter source handler can use the VM frame entry just as
        // an AOT sidecar can.  Only standalone/native routes without either
        // frame representation must remain on the canonical router, because
        // their aggregate ABI requires a public Request.params array.
        if (tail_param_route && !frame_handler && !async_handler && vm == nullptr) {
            continue;
        }
        // The async token ABI is deliberately all-or-nothing for this entry:
        // a managed middleware step would require materializing public
        // Request/Response objects before the continuation can be resumed.
        // Keep such routes on the canonical path until a middleware frame
        // entry with equivalent next/error semantics is available.
        if (async_handler &&
            (!native_integrated_chain_async_frame_safe(plan.app_middleware) ||
             !native_integrated_chain_async_frame_safe(compiled_middleware))) {
            if (debug) std::fprintf(stderr,
                                    "[VJ_ROUTE_PLAN] skip async route index=%lld: middleware requires aggregate entry\n",
                                    static_cast<long long>(index));
            continue;
        }
        if (debug) {
            bool const uses_frame_plan = frame_handler ||
                native_integrated_chain_has_frame_middleware(plan.app_middleware) ||
                std::any_of(plan.app_middleware.begin(), plan.app_middleware.end(),
                            [](const NativeIntegratedMiddlewareStep& step) {
                                return step.vm_handler_entry.ready;
                            }) ||
                native_integrated_chain_has_frame_middleware(compiled_middleware);
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] route method=%s path=%s direct_index=%lld async_index=%lld handler_index=%lld async=%d frame=%d\n",
                         method.c_str(), path.c_str(), static_cast<long long>(direct_index),
                         static_cast<long long>(async_index),
                         static_cast<long long>(handler_index), async_handler ? 1 : 0,
                         uses_frame_plan ? 1 : 0);
        }
        size_t const route_index = plan.exact_routes.size();
        plan.exact_routes.push_back(
            {std::move(method), std::move(path), std::move(base_url),
             std::move(handler_identity),
             async_handler ? 0 : handler, async_handler ? handler : 0, direct_handler,
             frame_handler,
             auto_frame_handler,
             closure_frame_handler,
             closure_target,
             auto_handler_kind, index, std::move(tail_param_prefix),
             std::move(route_tail_param_name), request_shape_id,
             std::move(compiled_middleware),
             false, false, false,
             native_net_http_auto_handler_generation_impl(),
             native_net_type_metadata_generation(),
             std::make_shared<NativeIntegratedStaticRoute::Feedback>()});
        if (vm && !async_handler && !frame_handler &&
            &vj::vm::vj_vm_prepare_handler_entry_if_ready_impl != nullptr) {
            (void)vj::vm::vj_vm_prepare_handler_entry_if_ready_impl(
                vm, VjValue{static_cast<uint64_t>(handler)},
                &plan.exact_routes.back().vm_handler_entry);
            if (plan.exact_routes.back().vm_handler_entry.ready &&
                plan.exact_routes.back().vm_handler_entry.closure &&
                plan.exact_routes.back().vm_handler_entry.closure->function &&
                (plan.exact_routes.back().vm_handler_entry.closure->function->is_async ||
                 plan.exact_routes.back().vm_handler_entry.closure->function->has_async_calls)) {
                plan.exact_routes.back().vm_handler_entry = {};
            }
        }
        if (!tail_param_route) {
            plan.exact_route_index.emplace(
                NativeIntegratedRouteKey{plan.exact_routes[route_index].method,
                                         plan.exact_routes[route_index].path},
                route_index);
        }
    }
    plan.auto_handler_generation = native_net_http_auto_handler_generation_impl();
    plan.type_metadata_generation = native_net_type_metadata_generation();
    plan.enabled = !plan.exact_routes.empty();
    if (profile || debug) {
        std::fprintf(stderr, "[VJ_HTTP_PROFILE] route_plan enabled=%d exact_routes=%zu\n",
                     plan.enabled ? 1 : 0, plan.exact_routes.size());
    }
    return plan;
}

static void native_integrated_refresh_route_plan_if_stale(
    NativeIntegratedHttpContext* context) {
    if (!context) return;
    bool const route_plan_stale = native_integrated_route_plan_stale(context->route_plan);
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(
            stderr,
            "[VJ_ROUTE_PLAN] generation_check tracked=%d stale=%d "
            "plan_auto=%llu current_auto=%llu plan_type=%llu current_type=%llu\n",
            context->route_plan.generation_tracked ? 1 : 0,
            route_plan_stale ? 1 : 0,
            static_cast<unsigned long long>(context->route_plan.auto_handler_generation),
            static_cast<unsigned long long>(native_net_http_auto_handler_generation_impl()),
            static_cast<unsigned long long>(context->route_plan.type_metadata_generation),
                         static_cast<unsigned long long>(native_net_type_metadata_generation()));
    }
    if (!route_plan_stale) return;

    uint64_t const old_auto_handler_generation =
        context->route_plan.auto_handler_generation;
    uint64_t const old_type_metadata_generation =
        context->route_plan.type_metadata_generation;
    NativeIntegratedRoutePlan refreshed_plan =
        native_integrated_build_route_plan(context->app_bits, context->vm);
    if (!refreshed_plan.generation_tracked) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] refresh rejected: generations not tracked\n");
        }
        return;
    }

    context->route_plan = std::move(refreshed_plan);
    native_http_profile_route_plan_refresh();
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(
            stderr,
            "[VJ_ROUTE_PLAN] refresh old_auto=%llu new_auto=%llu "
            "old_type=%llu new_type=%llu enabled=%d\n",
            static_cast<unsigned long long>(old_auto_handler_generation),
            static_cast<unsigned long long>(context->route_plan.auto_handler_generation),
            static_cast<unsigned long long>(old_type_metadata_generation),
            static_cast<unsigned long long>(context->route_plan.type_metadata_generation),
            context->route_plan.enabled ? 1 : 0);
    }
}

static NativeIntegratedStaticRoute* native_integrated_find_route(
    NativeIntegratedRoutePlan& plan, const VjPendingRequest& request) {
    if (!plan.enabled || !request.method || !request.uri) return nullptr;
    std::string_view const method(request.method);
    std::string_view uri(request.uri);
    size_t const query = uri.find('?');
    if (query != std::string_view::npos) uri = uri.substr(0, query);
    auto find = [&](std::string_view candidate_method)
        -> NativeIntegratedStaticRoute* {
        auto const found = plan.exact_route_index.find(
            NativeIntegratedRouteKey{candidate_method, uri});
        return found == plan.exact_route_index.end()
            ? nullptr : &plan.exact_routes[found->second];
    };
    NativeIntegratedStaticRoute* exact_route = find(method);
    NativeIntegratedStaticRoute* tail_param_route = nullptr;
    for (NativeIntegratedStaticRoute& candidate : plan.exact_routes) {
        bool const method_matches = candidate.method == method || candidate.method == "*" ||
                                    (method == "HEAD" && candidate.method == "GET");
        if (candidate.tail_param_prefix.empty() ||
            !method_matches || !uri.starts_with(candidate.tail_param_prefix) ||
            uri.size() <= candidate.tail_param_prefix.size()) {
            continue;
        }
        std::string_view const value = uri.substr(candidate.tail_param_prefix.size());
        if (value.find('/') != std::string_view::npos) continue;
        if (!tail_param_route || candidate.registration_index <
                                 tail_param_route->registration_index) {
            tail_param_route = &candidate;
        }
    }
    if (tail_param_route && (!exact_route || tail_param_route->registration_index <
                             exact_route->registration_index)) {
        return tail_param_route;
    }
    if (exact_route) return exact_route;
    if (NativeIntegratedStaticRoute* route = find("*")) return route;
    if (method == "HEAD") return find("GET");
    return nullptr;
}

static void native_integrated_populate_route_params(
    NativeRequestFrameContext* context, const NativeIntegratedStaticRoute& route) {
    if (!context) return;
    context->frame.route_params = nullptr;
    context->frame.route_param_count = 0;
    context->route_param_name.clear();
    context->route_param_value.clear();
    context->route_method = route.method;
    context->base_url = route.base_url;
    context->route_path = route.path;
    context->route_direct = true;
    if (route.tail_param_name.empty() ||
        route.tail_param_prefix.empty() ||
        !context->request.uri) {
        return;
    }
    std::string_view uri(context->request.uri);
    size_t const question = uri.find('?');
    if (question != std::string_view::npos) uri = uri.substr(0, question);
    if (!uri.starts_with(route.tail_param_prefix) ||
        uri.size() <= route.tail_param_prefix.size()) {
        return;
    }
    std::string_view const value = uri.substr(route.tail_param_prefix.size());
    if (value.find('/') != std::string_view::npos) return;
    context->route_param_name = route.tail_param_name;
    context->route_param_value.assign(value.data(), value.size());
    context->inline_route_param = {
        {context->route_param_name.data(), context->route_param_name.size()},
        {context->route_param_value.data(), context->route_param_value.size()},
    };
    context->frame.route_params = &context->inline_route_param;
    context->frame.route_param_count = 1;
    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] populated_param name=%s value=%s count=%zu\n",
                     context->route_param_name.c_str(), context->route_param_value.c_str(),
                     context->frame.route_param_count);
    }
}

static bool native_integrated_middleware_path_matches(std::string_view pattern,
                                                       std::string_view path) {
    if (pattern.empty()) return true;
    if (pattern == "/") return !path.empty() && path.front() == '/';
    if (pattern == path) return true;
    return path.size() > pattern.size() && path.starts_with(pattern) &&
           path[pattern.size()] == '/';
}

struct NativeManagedMiddlewareInvocation {
    bool next_called = false;
    bool error_next_called = false;
    int64_t error_bits = 0;
};

static thread_local NativeManagedMiddlewareInvocation*
    g_native_managed_middleware_invocation = nullptr;

// A VJ first-class function is passed through the native LLVM ABI as a bare
// code pointer.  Do not wrap this zero-argument continuation in VjNative:
// that object uses the (argc, argv) native builtin ABI and is not callable as
// a VJ function pointer from vj_closure_call_values.
static int64_t native_http_managed_middleware_next_zero() {
    if (g_native_managed_middleware_invocation != nullptr) {
        g_native_managed_middleware_invocation->next_called = true;
    }
    return 0;
}

// Error-next middleware receives a typed HttpError aggregate, not the
// zero-argument continuation used by ordinary middleware. The callback copies
// the exact aggregate handle into the owner-local invocation record and roots
// it before the managed handler returns, so the subsequent native error chain
// can consume the original error without reconstructing a generic 500.
static int64_t native_http_managed_middleware_next_error(int64_t error_bits) {
    if (g_native_managed_middleware_invocation != nullptr && error_bits != 0) {
        g_native_managed_middleware_invocation->error_next_called = true;
        g_native_managed_middleware_invocation->error_bits = error_bits;
        (void)native_track_returned_aggregate_impl(error_bits);
    }
    return 0;
}

static int64_t native_http_managed_middleware_next_bits() {
    static std::once_flag once;
    static int64_t next_bits = 0;
    std::call_once(once, [] {
        next_bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(
            &native_http_managed_middleware_next_zero));
    });
    return next_bits;
}

static int64_t native_http_managed_middleware_next_error_bits() {
    static std::once_flag once;
    static int64_t next_bits = 0;
    std::call_once(once, [] {
        next_bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(
            &native_http_managed_middleware_next_error));
    });
    return next_bits;
}

extern "C" int64_t vj_net_http_managed_request_token(
    vj::runtime::VjHttpRequestFrame* frame, vj::runtime::VjHttpResponseSink* sink) {
    return vj::runtime::native_rt_http_managed_request_token_create(frame, sink);
}

extern "C" int64_t vj_net_http_managed_response_token(
    vj::runtime::VjHttpRequestFrame* frame, vj::runtime::VjHttpResponseSink* sink) {
    return vj::runtime::native_rt_http_managed_response_token_create(frame, sink);
}

// Keep the VM application runtime dependent on a narrow weak C bridge. The
// native host archive is still owned by the final executable; a strong C++
// reference here would pull the whole transport object into the application
// runtime archive and collide with its VM-owned interop symbols.
extern "C" int64_t vj_net_native_response_frame_for_request(
    int64_t server_id, int64_t conn_id, int64_t request_bits) {
    return vj::runtime::native_net_response_frame_for_request_impl(
        server_id, conn_id, request_bits);
}

extern "C" int64_t vj_net_native_response_frame_for_request_with_headers(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const VjNativeString* header_lines) {
    return vj::runtime::native_net_response_frame_for_request_with_headers_impl(
        server_id, conn_id, request_bits, header_lines);
}

extern "C" int64_t vj_net_native_response_frame_for_request_with_header_text(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const char* header_lines, size_t header_length) {
    return vj::runtime::native_net_response_frame_for_request_with_header_text_impl(
        server_id, conn_id, request_bits, header_lines, header_length);
}

extern "C" void vj_net_http_managed_tokens_release(
    int64_t request_handle, int64_t response_handle) {
    vj::runtime::native_rt_http_managed_tokens_release(request_handle, response_handle);
}

extern "C" void* vj_net_http_managed_middleware_next() {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(
        native_http_managed_middleware_next_bits()));
}

static thread_local NativeManagedMiddlewareInvocation
    g_native_managed_frame_bridge_invocation;
static thread_local NativeManagedMiddlewareInvocation*
    g_native_managed_frame_bridge_previous = nullptr;

extern "C" void vj_net_http_managed_middleware_begin() {
    g_native_managed_frame_bridge_invocation = {};
    g_native_managed_frame_bridge_previous = g_native_managed_middleware_invocation;
    g_native_managed_middleware_invocation = &g_native_managed_frame_bridge_invocation;
}

extern "C" int64_t vj_net_http_managed_middleware_finish(
    vj::runtime::VjHttpResponseSink* sink) {
    auto* invocation = g_native_managed_middleware_invocation;
    int64_t decision = static_cast<int64_t>(vj::runtime::VjHttpMiddlewareDecision::invalid);
    if (invocation && invocation->next_called && sink &&
        sink->state() == vj::runtime::VjHttpResponseState::ready) {
        decision = static_cast<int64_t>(vj::runtime::VjHttpMiddlewareDecision::continue_request);
    } else if (sink && sink->state() == vj::runtime::VjHttpResponseState::committed) {
        decision = static_cast<int64_t>(vj::runtime::VjHttpMiddlewareDecision::response_committed);
    }
    g_native_managed_middleware_invocation = g_native_managed_frame_bridge_previous;
    g_native_managed_frame_bridge_previous = nullptr;
    return decision;
}

static bool native_net_json_string_writer_callback(void* context, const char* data,
                                                   size_t length) {
    auto* const output = static_cast<std::string*>(context);
    if (!output || (!data && length != 0)) return false;
    try {
        output->append(data ? data : "", length);
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

static bool native_integrated_build_middleware_error_body(
    const NativeHttpMiddlewareHandler& handler, std::string& body) {
    if (handler.error_status < 100 || handler.error_status > 599) return false;
    try {
        body.clear();
        body.reserve(64 + handler.error_message.size());
        body.append("{\"error\":{\"status\":");
        char status[32];
        auto const converted = std::to_chars(
            status, status + sizeof(status), handler.error_status);
        if (converted.ec != std::errc{}) return false;
        body.append(status, static_cast<size_t>(converted.ptr - status));
        body.append(",\"message\":");
        if (!vj::stdlib::vj_json_write_string_impl(
                handler.error_message.data(), handler.error_message.size(), &body,
                native_net_json_string_writer_callback)) {
            return false;
        }
        body.append(",\"details\":{}}}");
    } catch (const std::bad_alloc&) {
        return false;
    }
    return true;
}

static bool native_integrated_commit_middleware_error(
    const NativeHttpMiddlewareHandler& handler, VjHttpResponseSink* sink) {
    if (!sink) return false;
    std::string body;
    if (!native_integrated_build_middleware_error_body(handler, body)) return false;
    static constexpr char headers[] = "Content-Type: application/json\r\n";
    bool const committed = native_net_http_response_static_impl(
        sink, handler.error_status, headers, sizeof(headers) - 1, body.data(), body.size());
    return committed;
}

static int64_t native_integrated_make_response(int64_t request_bits, int64_t server_id,
                                               uint64_t connection_id,
                                               std::string_view header_lines = {});

// One synchronous owner-local continuation record carries the managed
// boundary state across app and route middleware. The pointers are borrowed
// only for the callback invocation; the request/response handles become
// owned by the managed values once materialization succeeds.
struct NativeIntegratedManagedContinuation {
    int64_t* request_bits = nullptr;
    int64_t* response_bits = nullptr;
    NativeRequestFrameContext** frame_context = nullptr;
    const char* route_method = nullptr;
    const char* route_base_url = nullptr;
    const char* route_path = nullptr;
    VjPendingRequest** bound_request = nullptr;
    int64_t server_id = -1;
    uint64_t connection_id = 0;
    int64_t* error_bits = nullptr;
};

static VjHttpMiddlewareDecision native_integrated_run_middleware_chain(
    const std::vector<NativeIntegratedMiddlewareStep>& steps,
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink,
    NativeIntegratedManagedContinuation* continuation = nullptr) {
    if (!frame || !sink) return VjHttpMiddlewareDecision::invalid;
    int64_t request_bits = continuation && continuation->request_bits
        ? *continuation->request_bits : 0;
    int64_t response_bits = continuation && continuation->response_bits
        ? *continuation->response_bits : 0;
    std::string_view path(frame->uri.data ? frame->uri.data : "", frame->uri.size);
    size_t const query = path.find('?');
    if (query != std::string_view::npos) path = path.substr(0, query);
    for (const NativeIntegratedMiddlewareStep& step : steps) {
        if (!native_integrated_middleware_path_matches(step.path, path)) continue;
        VjHttpMiddlewareDecision decision = VjHttpMiddlewareDecision::invalid;
        if (step.handler.frame_handler) {
            if (step.handler.request_shape_id == 0 ||
                frame->shape_id != step.handler.request_shape_id) {
                return VjHttpMiddlewareDecision::invalid;
            }
            uint64_t raw_decision = static_cast<uint64_t>(VjHttpMiddlewareDecision::invalid);
            if (!native_call_http_frame_middleware_direct_target_impl(
                    step.handler.frame_handler, frame, sink, &raw_decision)) {
                return VjHttpMiddlewareDecision::invalid;
            }
            decision = static_cast<VjHttpMiddlewareDecision>(raw_decision);
        }
#if !defined(VJ_NATIVE_NET_STANDALONE)
        else if (step.vm_handler_entry.ready && !step.error_next &&
                 &vj::vm::vj_vm_invoke_http_frame_middleware_entry_impl != nullptr &&
                   !step.error_handler) {
            bool next_called = false;
            vj::vm::VjTierInvokeResult const result =
                vj::vm::vj_vm_invoke_http_frame_middleware_entry_impl(
                    &step.vm_handler_entry, frame, sink, &next_called);
            if (result == vj::vm::VjTierInvokeResult::Success) {
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr,
                                 "[VJ_ROUTE_PLAN] middleware_vm path=%s next=%d sink=%d\n",
                                 step.path.c_str(), next_called ? 1 : 0,
                                 static_cast<int>(sink->state()));
                }
                if (next_called) {
                    decision = VjHttpMiddlewareDecision::continue_request;
                } else {
                    decision = sink->state() == VjHttpResponseState::committed
                        ? VjHttpMiddlewareDecision::response_committed
                        : VjHttpMiddlewareDecision::invalid;
                }
            } else if (result == vj::vm::VjTierInvokeResult::Error ||
                       result == vj::vm::VjTierInvokeResult::Suspended) {
                return VjHttpMiddlewareDecision::invalid;
            }
            if (result == vj::vm::VjTierInvokeResult::Success) {
                switch (decision) {
                    case VjHttpMiddlewareDecision::continue_request:
                        return sink->state() == VjHttpResponseState::ready
                            ? VjHttpMiddlewareDecision::continue_request
                            : VjHttpMiddlewareDecision::invalid;
                    case VjHttpMiddlewareDecision::response_committed:
                        return sink->state() == VjHttpResponseState::committed
                            ? decision : VjHttpMiddlewareDecision::invalid;
                    default:
                        return decision;
                }
            }
        }
#endif
        if (!step.handler.frame_handler &&
            !(step.vm_handler_entry.ready && !step.error_next && !step.error_handler)) {
            if (step.managed_handler_bits == 0) {
                return VjHttpMiddlewareDecision::invalid;
            }
            if ((request_bits == 0 || response_bits == 0) && continuation &&
                continuation->frame_context && *continuation->frame_context) {
                request_bits = native_http_lazy_typed_request_from_context(
                    *continuation->frame_context, continuation->route_method,
                    continuation->route_path, continuation->bound_request,
                    continuation->route_base_url);
                if (request_bits != 0) {
                    response_bits = native_integrated_make_response(
                        request_bits, continuation->server_id,
                        continuation->connection_id);
                }
                if (request_bits == 0 || response_bits == 0) {
                    *continuation->frame_context = nullptr;
                    return VjHttpMiddlewareDecision::invalid;
                }
                *continuation->frame_context = nullptr;
                if (continuation->request_bits) *continuation->request_bits = request_bits;
                if (continuation->response_bits) *continuation->response_bits = response_bits;
            }
            if (request_bits == 0 || response_bits == 0) return VjHttpMiddlewareDecision::invalid;
            NativeManagedMiddlewareInvocation invocation{};
            NativeManagedMiddlewareInvocation* const previous =
                g_native_managed_middleware_invocation;
            g_native_managed_middleware_invocation = &invocation;
            native_http_profile_boundary(NativeHttpProfileBoundary::managed_middleware_call);
            int64_t const next_bits = step.error_next
                ? native_http_managed_middleware_next_error_bits()
                : native_http_managed_middleware_next_bits();
            bool const called = step.direct_handler
                ? native_call_fn3_direct_target_impl(
                      step.direct_handler, request_bits, response_bits,
                      next_bits)
                : native_call_fn3_impl(
                      step.managed_handler_bits, request_bits, response_bits,
                      next_bits);
            g_native_managed_middleware_invocation = previous;
            if (!called) return VjHttpMiddlewareDecision::invalid;
            if (step.error_next && invocation.error_next_called) {
                if (continuation && continuation->error_bits) {
                    *continuation->error_bits = invocation.error_bits;
                }
                return VjHttpMiddlewareDecision::error;
            }
            if (invocation.next_called) {
                decision = VjHttpMiddlewareDecision::continue_request;
            } else {
                decision = sink->state() == VjHttpResponseState::committed
                    ? VjHttpMiddlewareDecision::response_committed
                    : VjHttpMiddlewareDecision::invalid;
            }
        }
        switch (decision) {
            case VjHttpMiddlewareDecision::continue_request:
                if (sink->state() != VjHttpResponseState::ready) {
                    return VjHttpMiddlewareDecision::invalid;
                }
                continue;
            case VjHttpMiddlewareDecision::response_committed:
                return sink->state() == VjHttpResponseState::committed
                    ? decision : VjHttpMiddlewareDecision::invalid;
            case VjHttpMiddlewareDecision::error:
                return sink->state() == VjHttpResponseState::ready &&
                               native_integrated_commit_middleware_error(step.handler, sink)
                    ? decision : VjHttpMiddlewareDecision::invalid;
            case VjHttpMiddlewareDecision::pending:
                return decision;
            case VjHttpMiddlewareDecision::invalid:
                return decision;
        }
        return VjHttpMiddlewareDecision::invalid;
    }
    return VjHttpMiddlewareDecision::continue_request;
}

struct NativeIntegratedResponseContext {
    int64_t request_bits = 0;
    int64_t server_id = -1;
    uint64_t connection_id = 0;
    VjHttpResponseSink* sink = nullptr;
    int64_t headers_bits = 0;
    int64_t locals_bits = 0;
    std::string header_lines;
};

static void native_integrated_root_response(int64_t response_bits);

// Response model values are request-owned in the common synchronous path.
// Keep their small native sidecar in the same owner-local pool as the HTTP
// frame record.  The sidecar is returned only from the lazy object's destroy
// callback, so an escaped Response still has its full lifetime.
class NativeIntegratedResponseContextPool {
public:
    static constexpr size_t kMaxEntries = 32;

    ~NativeIntegratedResponseContextPool() {
        for (size_t index = 0; index < count_; ++index) delete entries_[index];
    }

    NativeIntegratedResponseContext* take() {
        if (count_ == 0) return new (std::nothrow) NativeIntegratedResponseContext{};
        NativeIntegratedResponseContext* const context = entries_[--count_];
        entries_[count_] = nullptr;
        return context;
    }

    bool recycle(NativeIntegratedResponseContext* context) {
        if (!context || count_ == kMaxEntries) return false;
        *context = {};
        entries_[count_++] = context;
        return true;
    }

private:
    std::array<NativeIntegratedResponseContext*, kMaxEntries> entries_{};
    size_t count_ = 0;
};

static thread_local NativeIntegratedResponseContextPool
    g_native_integrated_response_context_pool;

static std::string_view native_trim_http_text(std::string_view value) {
    size_t start = 0;
    while (start < value.size() &&
           std::isspace(static_cast<unsigned char>(value[start]))) {
        ++start;
    }
    size_t end = value.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(start, end - start);
}

static bool native_integrated_populate_response_headers(
    int64_t headers_bits, std::string_view header_lines) {
    size_t offset = 0;
    while (offset < header_lines.size()) {
        size_t const line_end = header_lines.find('\n', offset);
        size_t end = line_end == std::string_view::npos ? header_lines.size() : line_end;
        if (end > offset && header_lines[end - 1] == '\r') --end;
        std::string_view const line = native_trim_http_text(
            header_lines.substr(offset, end - offset));
        if (!line.empty()) {
            size_t const colon = line.find(':');
            if (colon != std::string_view::npos && colon > 0) {
                std::string_view const name = native_trim_http_text(line.substr(0, colon));
                std::string_view const value = native_trim_http_text(line.substr(colon + 1));
                if (!name.empty()) {
                    VjNativeString* const key = native_make_string_impl(name.data(), name.size());
                    VjNativeString* const text = native_make_string_impl(value.data(), value.size());
                    bool const stored = key && text &&
                        native_builtin_json_static_object_set_string_impl(
                            headers_bits, key, text);
                    vj_heap_free(key);
                    vj_heap_free(text);
                    if (!stored) return false;
                }
            }
        }
        offset = line_end == std::string_view::npos ? header_lines.size() : line_end + 1;
    }
    return true;
}

static int64_t native_integrated_response_load(void* opaque, int64_t field_index) {
    auto* context = static_cast<NativeIntegratedResponseContext*>(opaque);
    if (!context || field_index < 0 || field_index >= 6) {
        return native_null_bits_impl();
    }
    switch (field_index) {
        case 0:
            return native_box_int_value_impl(context->server_id);
        case 1:
            return native_box_int_value_impl(static_cast<int64_t>(context->connection_id));
        case 2:
            return native_box_int_value_impl(200);
        case 3:
            if (!context->headers_bits) {
                context->headers_bits = native_builtin_json_object_new_value_impl();
                if (context->headers_bits && !context->header_lines.empty() &&
                    !native_integrated_populate_response_headers(
                        context->headers_bits, context->header_lines)) {
                    return native_null_bits_impl();
                }
            }
            return context->headers_bits;
        case 4:
            if (!context->locals_bits) {
                context->locals_bits = native_builtin_json_object_new_value_impl();
            }
            return context->locals_bits;
        case 5:
            return context->request_bits;
        default:
            return native_null_bits_impl();
    }
}

static void native_integrated_response_destroy(void* opaque) {
    auto* const context = static_cast<NativeIntegratedResponseContext*>(opaque);
    if (!g_native_integrated_response_context_pool.recycle(context)) delete context;
}

static VjHttpResponseSink* native_integrated_response_sink(int64_t response_bits) {
    int64_t const field_count = native_rt_object_field_count_impl(response_bits);
    if (field_count != static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return nullptr;
    }
    void* source_context = nullptr;
    if (!native_rt_object_get_lazy_context_impl(
            response_bits, native_integrated_response_load, &source_context)) {
        return nullptr;
    }
    auto* const context = static_cast<NativeIntegratedResponseContext*>(source_context);
    return context ? context->sink : nullptr;
}

static int64_t native_integrated_make_response(int64_t request_bits, int64_t server_id,
                                               uint64_t connection_id,
                                               std::string_view header_lines) {
    // The linked application metadata is immutable for the lifetime of this
    // owner thread. Resolve the Response shape once, just like Request, so a
    // managed fallback does not reacquire the introspection registry lock for
    // every request. A zero result is deliberately not cached: metadata may
    // be registered after the first callback during startup.
    static thread_local uint32_t response_type_cache = 0;
    if (response_type_cache == 0) {
        response_type_cache = native_net_type_id_by_name(
            "Response", "std.httpTypes");
    }
    uint32_t const response_type = response_type_cache;
    if (!request_bits || response_type == 0) return 0;
    auto* context = g_native_integrated_response_context_pool.take();
    if (!context) return 0;
    context->request_bits = request_bits;
    context->server_id = server_id;
    context->connection_id = connection_id;
    context->sink = g_vj_http_response_sink;
    context->header_lines.assign(header_lines.data(), header_lines.size());
    int64_t const response = native_rt_object_new_lazy_impl(
        6, response_type, native_integrated_response_load,
        native_integrated_response_destroy, context);
    if (!response) {
        if (!g_native_integrated_response_context_pool.recycle(context)) delete context;
        return 0;
    }
    native_integrated_root_response(response);
    static const char* const names[] = {
        "serverId", "connId", "statusCode", "headers", "locals", "req"};
    for (int64_t index = 0; index < 6; ++index) {
        native_rt_object_set_static_field_name_impl(response, index, names[index]);
    }
    (void)native_rt_object_mark_http_response_frame_impl(response, response_type);
    return native_track_returned_aggregate_impl(native_box_object_bits_impl(response));
}

int64_t native_net_promote_http_request_impl(int64_t request_bits) {
    if (!request_bits) return 0;

    VjHttpRequestFrame* frame = vj_net_http_direct_request_frame(request_bits);
    if (!frame) {
        int64_t const token_frame_bits = native_rt_http_managed_request_token_frame(request_bits);
        if (token_frame_bits != 0) {
            frame = reinterpret_cast<VjHttpRequestFrame*>(
                static_cast<uintptr_t>(token_frame_bits));
        }
    }
    if (frame) {
        if (frame->field_loader != native_http_request_frame_load || !frame->owner) return 0;
        auto* const source = static_cast<NativeRequestFrameContext*>(frame->owner);
        NativeRequestFrameContext* const promoted =
            native_http_clone_frame_context(source);
        return promoted
            ? native_http_lazy_typed_request_from_context(promoted)
            : 0;
    }

    // An already-managed native Request has stable owned transport storage.
    // Promotion is idempotent for that representation, which lets the same
    // framework code run through a native route-plan miss or fixed-frame
    // fallback without manufacturing a second aggregate.
    if (native_rt_object_field_count_impl(request_bits) ==
            static_cast<int64_t>(VJ_HTTP_REQUEST_FIELD_COUNT)) {
        void* source_context = nullptr;
        if (native_rt_object_get_lazy_context_impl(
                request_bits, native_http_request_frame_load, &source_context) &&
            source_context != nullptr) {
            return request_bits;
        }
    }
    return 0;
}

int64_t native_net_response_frame_for_request_impl(int64_t server_id, int64_t conn_id,
                                                   int64_t request_bits) {
    return native_integrated_make_response(request_bits, server_id,
                                           static_cast<uint64_t>(conn_id));
}

int64_t native_net_response_frame_for_request_with_headers_impl(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const VjNativeString* header_lines) {
    std::string_view const text = header_lines && header_lines->length > 0
        ? std::string_view(header_lines->chars, static_cast<size_t>(header_lines->length))
        : std::string_view{};
    return native_integrated_make_response(request_bits, server_id,
                                           static_cast<uint64_t>(conn_id), text);
}

int64_t native_net_response_frame_for_request_with_header_text_impl(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const char* header_lines, size_t header_length) {
    std::string_view const text = header_lines && header_length != 0
        ? std::string_view(header_lines, header_length) : std::string_view{};
    return native_integrated_make_response(request_bits, server_id,
                                           static_cast<uint64_t>(conn_id), text);
}

int64_t native_net_request_frame_with_middleware_context_impl(
    int64_t request_bits, int64_t method_bits, int64_t middleware_path_bits) {
    (void)request_bits;
    (void)method_bits;
    (void)middleware_path_bits;
    // The integrated native route owner already carries middleware metadata
    // in its frame plan. Generic native aggregate rebind remains an explicit
    // unsupported representation and uses the immutable source fallback.
    return 0;
}

int64_t native_net_request_frame_with_route_context_impl(
    int64_t request_bits, int64_t method_bits, int64_t base_url_bits,
    int64_t route_path_bits, int64_t direct_bits) {
    if (!request_bits ||
        vj_net_http_direct_request_frame(request_bits) != nullptr ||
        native_rt_http_managed_request_token_frame(request_bits) != 0) {
        return 0;
    }
    if (native_rt_object_field_count_impl(request_bits) !=
            static_cast<int64_t>(VJ_HTTP_REQUEST_FIELD_COUNT)) {
        return 0;
    }
    void* source_context = nullptr;
    if (!native_rt_object_get_lazy_context_impl(
            request_bits, native_http_request_frame_load, &source_context)) {
        return 0;
    }
    auto* const context = static_cast<NativeRequestFrameContext*>(source_context);
    if (!context || context->base_url_bits || context->route_path_bits ||
        context->route_bits) {
        // Route metadata is an owner-local lazy view. Once one of these public
        // fields has been loaded, replacing the owner state would leave the
        // object with a stale cached value.
        return 0;
    }

    VjNativeString* const method = native_unbox_string_value_impl(method_bits);
    VjNativeString* const base_url = native_unbox_string_value_impl(base_url_bits);
    VjNativeString* const route_path = native_unbox_string_value_impl(route_path_bits);
    if (!method || !base_url || !route_path) {
        if (method) vj_heap_free(method);
        if (base_url) vj_heap_free(base_url);
        if (route_path) vj_heap_free(route_path);
        return 0;
    }
    context->route_method.assign(
        native_string_data_impl(method),
        static_cast<size_t>(native_string_length_impl(method)));
    context->base_url.assign(
        native_string_data_impl(base_url),
        static_cast<size_t>(native_string_length_impl(base_url)));
    context->route_path.assign(
        native_string_data_impl(route_path),
        static_cast<size_t>(native_string_length_impl(route_path)));
    context->route_direct = native_unbox_bool_value_impl(direct_bits);
    vj_heap_free(method);
    vj_heap_free(base_url);
    vj_heap_free(route_path);
    return request_bits;
}

int64_t native_net_response_frame_clone_with_api_headers_impl(
    int64_t response_bits, int64_t request_id_bits) {
    (void)request_id_bits;
    return native_rt_http_response_frame_clone_with_api_headers_impl(response_bits);
}

int64_t native_net_response_frame_clone_with_status_impl(
    int64_t response_bits, int64_t status) {
    return native_rt_http_response_frame_clone_with_status_impl(response_bits, status);
}

int64_t native_net_response_frame_clone_with_header_impl(
    int64_t response_bits, int64_t name_bits, int64_t value_bits) {
    VjNativeString* const name = native_unbox_string_value_impl(name_bits);
    VjNativeString* const value = native_unbox_string_value_impl(value_bits);
    if (!name || !value) {
        vj_heap_free(name);
        vj_heap_free(value);
        return 0;
    }
    int64_t const result = native_rt_http_response_frame_clone_with_header_impl(
        response_bits, name, value);
    vj_heap_free(name);
    vj_heap_free(value);
    return result;
}

int64_t native_net_response_frame_with_request_context_impl(
    int64_t response_bits, int64_t request_bits) {
    if (!response_bits || !request_bits) return 0;
    // Direct and managed response capabilities already carry the request
    // owner and cannot escape into a separately rebound aggregate.
    if (vj_net_http_direct_response_sink(response_bits) != nullptr ||
        native_rt_http_managed_response_token_frame(response_bits) != 0) {
        return 0;
    }
    if (native_rt_object_field_count_impl(response_bits) !=
        static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return 0;
    }
    void* source_context = nullptr;
    if (!native_rt_object_get_lazy_context_impl(
            response_bits, native_integrated_response_load, &source_context)) {
        return 0;
    }
    auto* const context = static_cast<NativeIntegratedResponseContext*>(source_context);
    if (!context) return 0;
    return native_integrated_make_response(
        request_bits, context->server_id, context->connection_id, context->header_lines);
}

int64_t native_net_promote_http_response_impl(int64_t response_bits,
                                              int64_t request_bits) {
    if (!response_bits || !request_bits) return 0;
    if (native_rt_http_managed_response_token_frame(response_bits) != 0) {
        return response_bits;
    }
    if (VjHttpResponseSink* const sink =
            vj_net_http_direct_response_sink(response_bits)) {
        // An async native route publishes a lifetime-owned response token
        // before entering source-level middleware. Return that existing owner
        // instead of exposing the borrowed direct sink to the continuation.
        if (g_native_http_managed_response_token_slot.handle != 0 &&
            g_native_http_managed_response_token_slot.sink == sink &&
            !g_native_http_managed_response_token_slot.release_deferred) {
            return g_native_http_managed_response_token_slot.handle;
        }
        for (const NativeHttpManagedFrameToken& token :
             g_native_http_managed_frame_tokens) {
            if (token.kind == NativeHttpManagedFrameToken::Kind::response &&
                token.sink == sink && !token.release_deferred) {
                return token.handle;
            }
        }
        return 0;
    }
    return native_net_response_frame_with_request_context_impl(
        response_bits, request_bits);
}

int64_t native_net_response_frame_reply_json_impl(int64_t response_bits, int64_t body_bits,
                                                  int64_t) {
    if (response_bits == 0) {
        return 0;
    }
    // Direct and managed response capabilities are borrowed transport values,
    // not VJ objects. Test those representations before asking the object
    // runtime for a field count; otherwise the frame terminal returns its
    // unsupported-value result and the source fallback tries to clone the
    // borrowed capability as a heap Response object.
    if (vj_net_http_direct_response_sink(response_bits) != nullptr ||
        native_http_managed_frame_token(response_bits) != nullptr) {
        return native_rt_http_response_frame_send_json_impl(response_bits, body_bits) ? 1 : -1;
    }
    if (native_rt_object_field_count_impl(response_bits) !=
            static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return 0;
    }
    return native_rt_http_response_frame_send_json_impl(response_bits, body_bits) ? 1 : -1;
}

int64_t native_net_response_frame_reply_json_with_api_headers_impl(
    int64_t response_bits, int64_t body_bits) {
    if (response_bits == 0) {
        return 0;
    }

    // The direct and managed frame owners carry the policy bit beside the
    // response sink. The generic aggregate remains an explicit semantic
    // fallback and uses the existing immutable clone before sending.
    if (VjHttpResponseSink* const direct_sink = vj_net_http_direct_response_sink(response_bits)) {
        if (!direct_sink->set_api_transport_headers()) return -1;
        return native_rt_http_response_frame_send_json_impl(response_bits, body_bits)
            ? 1 : -1;
    }
    if (NativeHttpManagedFrameToken* const token =
            native_http_managed_frame_token(response_bits)) {
        if (token->kind != NativeHttpManagedFrameToken::Kind::response || !token->sink) {
            return -1;
        }
        token->apply_api_transport_headers = true;
        return native_rt_http_response_frame_send_json_impl(response_bits, body_bits)
            ? 1 : -1;
    }

    if (native_rt_object_field_count_impl(response_bits) !=
            static_cast<int64_t>(VJ_HTTP_RESPONSE_FIELD_COUNT)) {
        return 0;
    }

    if (VjHttpResponseSink* const owner_sink = native_integrated_response_sink(response_bits)) {
        if (!owner_sink->set_api_transport_headers()) return -1;
        return native_rt_http_response_frame_send_json_impl(response_bits, body_bits)
            ? 1 : -1;
    }

    int64_t const clone = native_rt_http_response_frame_clone_with_api_headers_impl(response_bits);
    if (!clone) return 0;
    native_track_returned_value_impl(clone);
    bool const committed = native_rt_http_response_frame_send_json_impl(clone, body_bits);
    native_runtime_release_returned_value_impl(clone);
    return committed ? 1 : -1;
}

static int64_t native_integrated_make_http_error(int64_t status,
                                                 std::string_view message,
                                                 std::string_view code,
                                                 std::string_view method = {},
                                                 std::string_view path = {},
                                                 const std::vector<std::string>* allowed_methods =
                                                     nullptr) {
    uint32_t const error_type = native_net_type_id_by_name(
        "HttpError", "vj-express/errorCore");
    if (error_type == 0) return 0;
    int64_t const error = native_rt_object_new_typed_impl(4, error_type);
    if (!error) return 0;
    auto box_string = [](std::string_view value) {
        VjNativeString* const string = native_make_string_impl(value.data(), value.size());
        if (!string) return native_null_bits_impl();
        int64_t const bits = native_box_string_value_impl(string);
        vj_heap_free(string);
        return bits;
    };
    (void)native_rt_object_set_field_impl(error, 0, native_box_int_value_impl(status));
    (void)native_rt_object_set_field_impl(error, 1, box_string(message));
    (void)native_rt_object_set_field_impl(error, 2, box_string(code));
    int64_t details = native_builtin_json_object_new_value_impl();
    if (details != 0) {
        auto set_detail = [&](const char* key, std::string_view value) {
            VjNativeString* const name = native_make_string_impl(key, std::strlen(key));
            VjNativeString* const text = native_make_string_impl(value.data(), value.size());
            if (name && text) {
                (void)native_builtin_json_object_set_value_impl(
                    details, name, native_box_string_value_impl(text));
            }
            vj_heap_free(name);
            vj_heap_free(text);
        };
        if (!method.empty()) set_detail("method", method);
        if (!path.empty()) set_detail("path", path);
        if (allowed_methods != nullptr) {
            int64_t const allowed = native_builtin_json_array_new_value_impl();
            if (allowed != 0) {
                for (const std::string& allowed_method : *allowed_methods) {
                    (void)native_builtin_json_array_push_value_impl(
                        allowed, box_string(allowed_method));
                }
                VjNativeString* const name = native_make_string_impl(
                    "allowed_methods", sizeof("allowed_methods") - 1);
                if (name) {
                    (void)native_builtin_json_object_set_value_impl(details, name, allowed);
                }
                vj_heap_free(name);
            }
        }
    }
    (void)native_rt_object_set_field_impl(error, 3, details);
    return native_track_returned_aggregate_impl(native_box_object_bits_impl(error));
}

static bool native_integrated_run_error_chain(
    const std::vector<NativeIntegratedMiddlewareStep>& steps,
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink, int64_t error_bits,
    int64_t request_bits, int64_t response_bits) {
    if (!frame || !sink || !error_bits) return false;
    std::string_view path(frame->uri.data ? frame->uri.data : "", frame->uri.size);
    size_t const query = path.find('?');
    if (query != std::string_view::npos) path = path.substr(0, query);
    for (const NativeIntegratedMiddlewareStep& step : steps) {
        if (!step.error_handler ||
            !native_integrated_middleware_path_matches(step.path, path)) {
            continue;
        }
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] error-chain path=%s frame=%p ordinary=%lld direct=%p state=%d\n",
                         step.path.c_str(), static_cast<void*>(frame),
                         static_cast<long long>(step.managed_handler_bits),
                         step.direct_handler, static_cast<int>(sink->state()));
        }
        if (step.error_frame_handler) {
            (void)native_call_fn3_direct_target_impl(
                step.error_frame_handler, error_bits,
                static_cast<int64_t>(reinterpret_cast<uintptr_t>(frame)),
                static_cast<int64_t>(reinterpret_cast<uintptr_t>(sink)));
            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                std::fprintf(stderr, "[VJ_ROUTE_PLAN] error-chain frame state=%d\n",
                             static_cast<int>(sink->state()));
            }
            if (sink->state() == VjHttpResponseState::committed) return true;
            continue;
        }
        if (step.handler.frame_handler) {
            uint64_t raw_decision = static_cast<uint64_t>(VjHttpMiddlewareDecision::invalid);
            if (!native_call_http_frame_middleware_direct_target_impl(
                    step.handler.frame_handler, frame, sink, &raw_decision)) {
                continue;
            }
            VjHttpMiddlewareDecision const decision =
                static_cast<VjHttpMiddlewareDecision>(raw_decision);
            if (decision == VjHttpMiddlewareDecision::response_committed &&
                sink->state() == VjHttpResponseState::committed) {
                return true;
            }
            if (decision == VjHttpMiddlewareDecision::error &&
                sink->state() == VjHttpResponseState::ready &&
                native_integrated_commit_middleware_error(step.handler, sink)) {
                return true;
            }
            continue;
        }
        if (!step.managed_handler_bits ||
            (!step.direct_handler && step.managed_handler_bits == 0)) {
            continue;
        }
        // A frame error sidecar may intentionally be the first lowering tier
        // for a route miss, before public Request/Response values exist. A
        // managed error handler cannot run in that state; leave it to the
        // canonical dispatcher instead of manufacturing partial aggregates.
        if (request_bits == 0 || response_bits == 0) continue;
        bool const called = step.direct_handler
            ? native_call_fn3_direct_target_impl(
                  step.direct_handler, error_bits, request_bits, response_bits)
            : native_call_fn3_impl(step.managed_handler_bits, error_bits,
                                   request_bits, response_bits);
        if (!called) {
            continue;
        }
        if (sink->state() == VjHttpResponseState::committed) return true;
    }
    return sink->state() == VjHttpResponseState::committed;
}

struct NativeIntegratedResponseLifetime;

struct NativeIntegratedResponseRoot {
    int64_t value_bits = 0;
    ::NativeDynamicValueOwnership ownership{};
};

struct NativeIntegratedResponseOwner {
    VjPendingRequest* request = nullptr;
    int64_t server_id = -1;
    uint64_t connection_id = 0;
    // Listener settings are immutable and outlive the synchronous request.
    // Borrow them instead of copying the complete default header block for
    // every response commit.
    std::string_view default_headers{};
    std::string_view admin_headers{};
    bool logging_enabled = false;
    std::chrono::steady_clock::time_point request_start{};
    std::atomic<std::size_t> pending_tasks{0};
    std::vector<NativeIntegratedResponseRoot> response_roots;
    std::atomic<bool> callback_active{true};
    std::atomic<bool> cleanup_scheduled{false};
    bool trace_first_request = false;
    bool trace_dispatch_published = false;
    bool trace_commit_published = false;
    NativeIntegratedResponseLifetime* lifetime = nullptr;
};

static bool native_integrated_response_commit(
    void* opaque, const vj::runtime::VjHttpResponseCommit* commit) noexcept;
static bool native_integrated_response_commit_owned(
    void* opaque, std::int32_t status, vj::runtime::VjHttpBorrowedSlice content_type,
    vj::runtime::VjHttpBorrowedSlice extra_headers, std::string&& body,
    bool apply_api_transport_headers) noexcept;
static void native_integrated_response_cancel(void* opaque) noexcept;

struct NativeIntegratedResponseLifetime {
    NativeIntegratedResponseOwner owner;
    vj::runtime::VjHttpResponseSink sink;
    NativeRequestFrameContext* async_frame_context = nullptr;
    int64_t async_request_token = 0;
    int64_t async_response_token = 0;
    bool async_settlement_owned = false;

    NativeIntegratedResponseLifetime()
        : sink(&owner, native_integrated_response_commit,
               native_integrated_response_cancel,
               native_integrated_response_commit_owned) {
        owner.lifetime = this;
    }

    void reset_for_reuse() noexcept {
        owner.request = nullptr;
        owner.server_id = -1;
        owner.connection_id = 0;
        owner.default_headers = {};
        owner.admin_headers = {};
        owner.logging_enabled = false;
        owner.request_start = {};
        owner.pending_tasks.store(0, std::memory_order_release);
        owner.response_roots.clear();
        owner.callback_active.store(true, std::memory_order_release);
        owner.cleanup_scheduled.store(false, std::memory_order_release);
        owner.trace_first_request = false;
        owner.trace_dispatch_published = false;
        owner.trace_commit_published = false;
        owner.lifetime = this;
        sink.reset_for_reuse(&owner);
        async_frame_context = nullptr;
        async_request_token = 0;
        async_response_token = 0;
        async_settlement_owned = false;
    }
};

// The reuse pool is thread-local, so it cannot by itself describe which
// response lifetimes are still owned by an active VM during shutdown.
static std::mutex g_native_integrated_lifetime_registry_mutex;
static std::unordered_set<NativeIntegratedResponseLifetime*>
    g_native_integrated_active_lifetimes;

static void native_integrated_register_lifetime(
    NativeIntegratedResponseLifetime* lifetime) {
    if (!lifetime) return;
    std::lock_guard<std::mutex> lock(g_native_integrated_lifetime_registry_mutex);
    g_native_integrated_active_lifetimes.insert(lifetime);
}

static void native_integrated_unregister_lifetime(
    NativeIntegratedResponseLifetime* lifetime) {
    if (!lifetime) return;
    std::lock_guard<std::mutex> lock(g_native_integrated_lifetime_registry_mutex);
    g_native_integrated_active_lifetimes.erase(lifetime);
}

static size_t native_integrated_active_lifetime_count() {
    std::lock_guard<std::mutex> lock(g_native_integrated_lifetime_registry_mutex);
    return g_native_integrated_active_lifetimes.size();
}

static bool native_integrated_lifetime_is_active(
    NativeIntegratedResponseLifetime* lifetime) {
    if (!lifetime) return false;
    std::lock_guard<std::mutex> lock(g_native_integrated_lifetime_registry_mutex);
    return g_native_integrated_active_lifetimes.contains(lifetime);
}

// V8's fast allocation paths keep short-lived activation metadata cheap while
// retaining its layout and ownership invariants. The integrated HTTP owner
// has the same opportunity after a terminal response: the lifetime is
// released only when its callback is inactive, its sink is terminal, and no
// async task retains it. Recycle only on the owner thread so the pool remains
// lock-free and cannot cross VM ownership boundaries.
class NativeIntegratedResponseLifetimePool {
public:
    static constexpr std::size_t kMaxEntries = 32;

    ~NativeIntegratedResponseLifetimePool() {
        for (std::size_t index = 0; index < count_; ++index) {
            delete entries_[index];
        }
    }

    NativeIntegratedResponseLifetime* take() {
        if (count_ == 0) {
            auto* const lifetime = new (std::nothrow) NativeIntegratedResponseLifetime{};
            native_integrated_register_lifetime(lifetime);
            if (native_http_lifetime_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_LIFETIME] response.take lifetime=%p fresh=1 active=%zu\n",
                             static_cast<void*>(lifetime),
                             native_integrated_active_lifetime_count());
            }
            return lifetime;
        }
        NativeIntegratedResponseLifetime* const lifetime = entries_[--count_];
        entries_[count_] = nullptr;
        lifetime->reset_for_reuse();
        native_integrated_register_lifetime(lifetime);
        if (native_http_lifetime_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_LIFETIME] response.take lifetime=%p fresh=0 pooled_remaining=%zu active=%zu\n",
                         static_cast<void*>(lifetime), count_,
                         native_integrated_active_lifetime_count());
        }
        return lifetime;
    }

    bool recycle(NativeIntegratedResponseLifetime* lifetime) noexcept {
        if (!lifetime || count_ == kMaxEntries) return false;
        native_integrated_unregister_lifetime(lifetime);
        if (native_http_lifetime_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_LIFETIME] response.recycle lifetime=%p server=%lld conn=%llu sink=%d pending=%zu\n",
                         static_cast<void*>(lifetime),
                         static_cast<long long>(lifetime->owner.server_id),
                         static_cast<unsigned long long>(lifetime->owner.connection_id),
                         static_cast<int>(lifetime->sink.state()),
                         lifetime->owner.pending_tasks.load(std::memory_order_acquire));
        }
        entries_[count_++] = lifetime;
        return true;
    }

private:
    std::array<NativeIntegratedResponseLifetime*, kMaxEntries> entries_{};
    std::size_t count_ = 0;
};

static thread_local NativeIntegratedResponseLifetimePool
    g_native_integrated_response_lifetime_pool;

struct NativeIntegratedAsyncSettlement {
    NativeIntegratedResponseLifetime* lifetime = nullptr;
    const std::vector<NativeIntegratedMiddlewareStep>* error_chain = nullptr;
    std::string method;
    std::string path;
};

// A route settlement is owner-thread callback metadata. The Promise result
// and response lifetime remain separately owned; only this short-lived record
// is recycled. Keep string capacity across uses because the route metadata is
// copied here to survive route-plan refresh while an async response is
// pending.
class NativeIntegratedAsyncSettlementPool {
public:
    static constexpr std::size_t kMaxEntries = 32;

    ~NativeIntegratedAsyncSettlementPool() {
        for (std::size_t index = 0; index < count_; ++index) {
            delete entries_[index];
        }
    }

    NativeIntegratedAsyncSettlement* take() {
        if (count_ == 0) return new (std::nothrow) NativeIntegratedAsyncSettlement{};
        NativeIntegratedAsyncSettlement* const settlement = entries_[--count_];
        entries_[count_] = nullptr;
        settlement->lifetime = nullptr;
        settlement->error_chain = nullptr;
        return settlement;
    }

    void recycle(NativeIntegratedAsyncSettlement* settlement) noexcept {
        if (!settlement) return;
        settlement->lifetime = nullptr;
        settlement->error_chain = nullptr;
        settlement->method.clear();
        settlement->path.clear();
        if (count_ == kMaxEntries) {
            delete settlement;
            return;
        }
        entries_[count_++] = settlement;
    }

private:
    std::array<NativeIntegratedAsyncSettlement*, kMaxEntries> entries_{};
    std::size_t count_ = 0;
};

static thread_local NativeIntegratedAsyncSettlementPool
    g_native_integrated_async_settlement_pool;

static void native_integrated_async_settlement_release(
    NativeIntegratedAsyncSettlement* settlement) noexcept {
    g_native_integrated_async_settlement_pool.recycle(settlement);
}

static void native_integrated_async_settlement(void* user_data, bool fulfilled,
                                                uint64_t bits) {
    auto* const settlement = static_cast<NativeIntegratedAsyncSettlement*>(user_data);
    if (!settlement || !settlement->lifetime) {
        native_integrated_async_settlement_release(settlement);
        return;
    }
    NativeIntegratedResponseLifetime* const lifetime = settlement->lifetime;
    VjHttpResponseSink* const sink = &lifetime->sink;
    if (!fulfilled && sink->state() == VjHttpResponseState::ready &&
        lifetime->async_frame_context) {
        VjHttpRequestFrame* const frame = &lifetime->async_frame_context->frame;
        int64_t const error_bits = native_integrated_make_http_error(
            500, "The API could not complete the request.",
            "ROUTE_HANDLER_RUNTIME_ERROR", settlement->method, settlement->path);
        bool handled = settlement->error_chain && native_integrated_run_error_chain(
            *settlement->error_chain, frame, sink, error_bits,
            lifetime->async_request_token, lifetime->async_response_token);
        if (!handled && sink->state() == VjHttpResponseState::ready) {
            static constexpr char error_headers[] =
                "Content-Type: application/json; charset=utf-8\r\n";
            static constexpr char error_body[] =
                "{\"error\":\"ROUTE_HANDLER_RUNTIME_ERROR\",\"message\":"
                "\"The API could not complete the request.\"}";
            (void)native_net_http_response_static_impl(
                sink, 500, error_headers, sizeof(error_headers) - 1,
                error_body, sizeof(error_body) - 1);
        }
    }
    if (async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] route.settle server=%lld conn=%llu path=%s fulfilled=%d sink=%d pending=%zu\n",
                     static_cast<long long>(lifetime->owner.server_id),
                     static_cast<unsigned long long>(lifetime->owner.connection_id),
                     settlement->path.c_str(), fulfilled ? 1 : 0,
                     static_cast<int>(sink->state()),
                     lifetime->owner.pending_tasks.load(std::memory_order_acquire));
    }
    if (lifetime->async_settlement_owned) {
        lifetime->async_settlement_owned = false;
        vj_net_http_response_task_release(sink);
    }
    native_integrated_async_settlement_release(settlement);
    (void)bits;
}

static void native_integrated_root_response(int64_t response_bits) {
    VjHttpResponseSink* const sink = g_vj_http_response_sink;
    if (!sink) return;
    auto* const owner = static_cast<NativeIntegratedResponseOwner*>(sink->owner());
    if (!owner) return;
    NativeIntegratedResponseRoot root{};
    root.value_bits = response_bits;
    if (!native_retain_stored_json_dynamic_value_impl(
            static_cast<uint64_t>(response_bits), &root.ownership,
            false, true, false)) {
        return;
    }
    owner->response_roots.push_back(std::move(root));
}

static void native_integrated_response_lifetime_delete(void* opaque) {
    auto* const lifetime = static_cast<NativeIntegratedResponseLifetime*>(opaque);
    if (lifetime) {
        if (native_http_lifetime_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_LIFETIME] response.delete lifetime=%p server=%lld conn=%llu frame=%p request=%p sink=%d pending=%zu\n",
                         static_cast<void*>(lifetime),
                         static_cast<long long>(lifetime->owner.server_id),
                         static_cast<unsigned long long>(lifetime->owner.connection_id),
                         static_cast<void*>(lifetime->async_frame_context),
                         static_cast<void*>(lifetime->owner.request),
                         static_cast<int>(lifetime->sink.state()),
                         lifetime->owner.pending_tasks.load(std::memory_order_acquire));
        }
        if (lifetime->async_request_token != 0 || lifetime->async_response_token != 0) {
            native_rt_http_managed_tokens_release(
                lifetime->async_request_token, lifetime->async_response_token);
            lifetime->async_request_token = 0;
            lifetime->async_response_token = 0;
        }
        if (lifetime->async_frame_context) {
            lifetime->async_frame_context->frame.release();
            native_http_recycle_frame_context(lifetime->async_frame_context);
            lifetime->async_frame_context = nullptr;
        }
        for (NativeIntegratedResponseRoot& root : lifetime->owner.response_roots) {
            native_release_json_dynamic_value_impl(&root.ownership);
        }
        lifetime->owner.response_roots.clear();
        if (!g_native_integrated_response_lifetime_pool.recycle(lifetime)) {
            delete lifetime;
        }
    }
}

static size_t native_integrated_finalize_stopped_lifetimes(int64_t server_id) {
    std::vector<NativeIntegratedResponseLifetime*> candidates;
    {
        std::lock_guard<std::mutex> lock(g_native_integrated_lifetime_registry_mutex);
        for (NativeIntegratedResponseLifetime* lifetime :
             g_native_integrated_active_lifetimes) {
            if (lifetime && lifetime->owner.server_id == server_id) {
                candidates.push_back(lifetime);
            }
        }
    }

    size_t finalized = 0;
    for (NativeIntegratedResponseLifetime* lifetime : candidates) {
        if (!lifetime || lifetime->owner.callback_active.load(std::memory_order_acquire) ||
            lifetime->owner.pending_tasks.load(std::memory_order_acquire) != 0) {
            continue;
        }
        if (lifetime->sink.state() == vj::runtime::VjHttpResponseState::ready) {
            (void)lifetime->sink.cancel();
        }
        if (lifetime->sink.state() == vj::runtime::VjHttpResponseState::ready ||
            lifetime->owner.cleanup_scheduled.exchange(true, std::memory_order_acq_rel)) {
            continue;
        }
        native_integrated_response_lifetime_delete(lifetime);
        ++finalized;
    }
    if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_LIFETIME] server.finalize server=%lld finalized=%zu remaining=%zu\n",
                     static_cast<long long>(server_id), finalized,
                     native_integrated_active_lifetime_count());
    }
    return finalized;
}

static void native_integrated_response_lifetime_maybe_release(
    NativeIntegratedResponseLifetime* lifetime) noexcept {
    if (!native_integrated_lifetime_is_active(lifetime) ||
        lifetime->owner.callback_active.load(std::memory_order_acquire) ||
        lifetime->owner.pending_tasks.load(std::memory_order_acquire) != 0 ||
        lifetime->sink.state() == vj::runtime::VjHttpResponseState::ready ||
        lifetime->owner.cleanup_scheduled.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    if (!next_tick_enqueue_owned_impl(
            native_integrated_response_lifetime_delete, lifetime,
            native_integrated_response_lifetime_delete)) {
        lifetime->owner.cleanup_scheduled.store(false, std::memory_order_release);
    }
}

static void native_integrated_response_lifetime_check(void* opaque) {
    auto* const lifetime = static_cast<NativeIntegratedResponseLifetime*>(opaque);
    if (!native_integrated_lifetime_is_active(lifetime)) return;
    native_integrated_response_lifetime_maybe_release(lifetime);
}

// The canonical VM dispatcher can create an async Promise from a lazily
// materialized Request frame even when the route did not use the dedicated
// async-frame entry. In that case the frame object may be collected during the
// owner callback, while the response sink still has pending continuations.
// Transfer the context to the response lifetime before the callback returns so
// frame destruction cannot recycle it into another request.
static void native_integrated_retain_async_request_frame(
    NativeIntegratedResponseLifetime* lifetime) noexcept {
    if (!lifetime || lifetime->async_frame_context ||
        lifetime->owner.pending_tasks.load(std::memory_order_acquire) == 0 ||
        !lifetime->owner.request) {
        return;
    }
    auto* const context = reinterpret_cast<NativeRequestFrameContext*>(
        lifetime->owner.request);
    if (&context->request != lifetime->owner.request) return;
    context->async_lifetime_owned = true;
    lifetime->async_frame_context = context;
    if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_LIFETIME] frame.retain.async lifetime=%p context=%p server=%lld conn=%llu pending=%zu\n",
                     static_cast<void*>(lifetime), static_cast<void*>(context),
                     static_cast<long long>(lifetime->owner.server_id),
                     static_cast<unsigned long long>(lifetime->owner.connection_id),
                     lifetime->owner.pending_tasks.load(std::memory_order_acquire));
    }
}

static std::string native_integrated_request_header(const VjPendingRequest* request,
                                                    std::string_view name) {
    if (!request || !request->header_fields) return {};
    for (size_t index = 0; index < request->header_count; ++index) {
        const VjPendingHeader& header = request->header_fields[index];
        if (!header.key || !header.value) continue;
        std::string_view key(header.key);
        if (key.size() != name.size()) continue;
        bool equal = true;
        for (size_t offset = 0; offset < key.size(); ++offset) {
            if (std::tolower(static_cast<unsigned char>(key[offset])) !=
                std::tolower(static_cast<unsigned char>(name[offset]))) {
                equal = false;
                break;
            }
        }
        if (equal) return header.value;
    }
    return {};
}

static bool native_integrated_admin_path(std::string_view path) {
    return path == "/admin" || path == "/manageV2" ||
           (path.size() > 7 && path.substr(0, 7) == "/admin/") ||
           (path.size() > 10 && path.substr(0, 10) == "/manageV2/");
}

static void native_integrated_log_response(const NativeIntegratedResponseOwner& owner,
                                           int status) noexcept {
    if (!owner.logging_enabled || !owner.request) return;
    char timestamp[32]{};
    std::time_t const now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local);
    std::string path = owner.request->uri ? owner.request->uri : "";
    size_t const query = path.find('?');
    if (query != std::string::npos) path.resize(query);
    std::string request_id = native_integrated_request_header(owner.request, "X-Request-ID");
    if (request_id.empty()) request_id = "-";
    double const elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - owner.request_start).count();
    std::fprintf(stdout, "[%s] %s %s %d req=%s %.3fms\n", timestamp,
                 owner.request->method ? owner.request->method : "", path.c_str(), status,
                 request_id.c_str(), elapsed_ms);
    std::fflush(stdout);
}

static bool native_integrated_build_response_headers(
    const NativeIntegratedResponseOwner& owner, vj::runtime::VjHttpBorrowedSlice content_type,
    vj::runtime::VjHttpBorrowedSlice extra,
    bool apply_api_transport_headers, std::string* output) noexcept {
    if (!output) return false;
    output->reserve(owner.default_headers.size() + owner.admin_headers.size() +
                    extra.size + (apply_api_transport_headers ? 96 : 0));
    output->append(owner.default_headers.data(), owner.default_headers.size());
    output->append(owner.admin_headers.data(), owner.admin_headers.size());
    if (content_type.data && content_type.size != 0) {
        output->append(content_type.data, content_type.size);
    }
    if (extra.data && extra.size != 0) output->append(extra.data, extra.size);
    if (apply_api_transport_headers) {
        std::string request_id = native_integrated_request_header(owner.request, "X-Request-ID");
        if (request_id.empty()) {
            request_id = native_integrated_request_header(owner.request, "X-Correlation-ID");
        }
        if (request_id.empty()) {
            request_id = "req-" + std::to_string(owner.connection_id) + "-" +
                std::to_string(owner.server_id);
        }
        if (request_id.find_first_of("\r\n") == std::string::npos) {
            output->append("X-Request-ID: ");
            output->append(request_id);
            output->append("\r\n");
        }
        output->append("Cache-Control: no-store, max-age=0, must-revalidate\r\n");
    }
    return true;
}

static bool native_integrated_response_commit(
    void* opaque, const vj::runtime::VjHttpResponseCommit* commit) noexcept {
#ifdef VJ_HAS_LIBUV
    auto* owner = static_cast<NativeIntegratedResponseOwner*>(opaque);
    if (!owner || !commit || commit->status < 100 || commit->status > 999) {
        return false;
    }
    if (owner->trace_first_request && !owner->trace_commit_published) {
        owner->trace_commit_published = true;
        vj::runtime::startup_trace_process_event(
            "startup.request.response.commit", 0.0);
    }
    if (native_http_lifetime_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_LIFETIME] response.commit lifetime=%p server=%lld conn=%llu request=%p frame=%p sink=%d pending=%zu body=%zu\n",
                     static_cast<void*>(owner->lifetime),
                     static_cast<long long>(owner->server_id),
                     static_cast<unsigned long long>(owner->connection_id),
                     static_cast<void*>(owner->request),
                     static_cast<void*>(owner->lifetime ? owner->lifetime->async_frame_context : nullptr),
                     static_cast<int>(owner->lifetime ? owner->lifetime->sink.state()
                                                       : vj::runtime::VjHttpResponseState::failed),
                     owner->pending_tasks.load(std::memory_order_acquire),
                     commit->body.size);
    }
    std::string headers;
    if (!native_integrated_build_response_headers(
            *owner, {}, commit->headers, commit->apply_api_transport_headers, &headers)) {
        return false;
    }
    // Both the direct callback and the poll path retain the transport writer
    // in the backend's connection-owned tables. A Promise continuation runs
    // after the borrowed callback request is released, so the response must
    // consume that table entry by server/connection identity rather than
    // dereferencing the callback-local backend_opaque state.
    auto const reply_start = std::chrono::steady_clock::now();
    bool const transport_ok = native_net_reply_bytes_host(
        static_cast<int>(owner->server_id), owner->connection_id, commit->status,
        headers.data(),
        commit->body.data ? commit->body.data : "", commit->body.size,
        nullptr);
    if (transport_ok) {
        native_http_profile_reply(owner->server_id,
                                  static_cast<int64_t>(owner->connection_id),
                                  reply_start);
        native_integrated_log_response(*owner, commit->status);
    }
    // The sink changes its terminal state immediately after this callback
    // returns. Recheck on the following owner turn so the async lifetime is
    // never reclaimed while VjHttpResponseSink is still in its commit call.
    (void)next_tick_enqueue_owned_impl(
        native_integrated_response_lifetime_check, owner->lifetime,
        [](void*) {});
    return transport_ok;
#else
    (void)opaque;
    (void)commit;
    return false;
#endif
}

static bool native_integrated_response_commit_owned(
    void* opaque, std::int32_t status, vj::runtime::VjHttpBorrowedSlice content_type,
    vj::runtime::VjHttpBorrowedSlice extra_headers,
    std::string&& body, bool apply_api_transport_headers) noexcept {
#ifdef VJ_HAS_LIBUV
    auto* owner = static_cast<NativeIntegratedResponseOwner*>(opaque);
    if (!owner || status < 100 || status > 999) return false;
    if (owner->trace_first_request && !owner->trace_commit_published) {
        owner->trace_commit_published = true;
        vj::runtime::startup_trace_process_event(
            "startup.request.response.commit", 0.0);
    }
    std::string headers;
    if (!native_integrated_build_response_headers(
            *owner, content_type, extra_headers, apply_api_transport_headers, &headers)) {
        return false;
    }
    auto const reply_start = std::chrono::steady_clock::now();
    bool const transport_ok = native_net_reply_owned_raw_host(
        static_cast<int>(owner->server_id), owner->connection_id, status,
        headers.data(), headers.size(), std::move(body));
    if (transport_ok) {
        native_http_profile_reply(owner->server_id,
                                  static_cast<int64_t>(owner->connection_id),
                                  reply_start);
        native_integrated_log_response(*owner, status);
    }
    (void)next_tick_enqueue_owned_impl(
        native_integrated_response_lifetime_check, owner->lifetime,
        [](void*) {});
    return transport_ok;
#else
    (void)opaque;
    (void)status;
    (void)extra_headers;
    (void)body;
    (void)apply_api_transport_headers;
    return false;
#endif
}

static void native_integrated_response_cancel(void* opaque) noexcept {
    // The transport owns cancellation of an unfinished writer. The sink still
    // reaches a terminal state so a late handler commit cannot race a teardown.
    (void)opaque;
}

static bool native_integrated_async_trace_enabled() {
    return async_trace_enabled();
}

// Start an async route with a continuation-owned frame view. The tokens are
// ordinary aggregate words from the compiler's point of view, but their
// backing frame and transport sink belong to the response lifetime and remain
// valid until every native async task releases its sink reference. No public
// Request/Response aggregate is created on this path.
static bool native_integrated_async_frame_entry(
    NativeIntegratedResponseLifetime* lifetime,
    const NativeIntegratedRoutePlan& plan,
    const NativeIntegratedStaticRoute& route, VjPendingRequest* request,
    VjVM* vm = nullptr) {
    if (!lifetime || !request || route.async_handler_bits == 0) return false;
    NativeRequestFrameContext* const frame_context = native_http_prepare_frame(
        request, true, nullptr);
    if (!frame_context) return false;
    native_integrated_populate_route_params(frame_context, route);

    lifetime->async_frame_context = frame_context;
    frame_context->async_lifetime_owned = true;
    lifetime->owner.request = &frame_context->request;
    lifetime->sink.set_request_frame(&frame_context->frame);
    lifetime->async_request_token = native_rt_http_managed_request_token_create(
        &frame_context->frame, &lifetime->sink);
    lifetime->async_response_token = native_rt_http_managed_response_token_create(
        &frame_context->frame, &lifetime->sink);
    if (lifetime->async_request_token == 0 || lifetime->async_response_token == 0) {
        return false;
    }
    VjHttpMiddlewareDecision decision = native_integrated_run_middleware_chain(
        plan.app_middleware, &frame_context->frame, &lifetime->sink);
    if (decision == VjHttpMiddlewareDecision::continue_request) {
        decision = native_integrated_run_middleware_chain(
            route.middleware, &frame_context->frame, &lifetime->sink);
    }
    if (decision != VjHttpMiddlewareDecision::continue_request) {
        if (native_integrated_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] frame_entry middleware_decision=%d route=%s\n",
                         static_cast<int>(decision), route.path.c_str());
        }
        return lifetime->sink.state() == vj::runtime::VjHttpResponseState::committed;
    }
    if (vm && frame_context->frame.route_context_loader) {
        (void)frame_context->frame.route_context_loader(
            frame_context, route.method.data(), route.method.size(),
            route.base_url.data(), route.base_url.size(), route.path.data(),
            route.path.size(), true);
    }
    int64_t async_result_bits = 0;
    bool invoked = false;
    VjValue async_result = vj_value_null();
#if !defined(VJ_NATIVE_NET_STANDALONE)
    if (vm && &vj::vm::vj_vm_invoke_async_http_frame_entry_impl != nullptr) {
        vj::runtime::VjHttpAsyncRouteMetadata const route_metadata{
            {route.method.data(), route.method.size()},
            {route.base_url.data(), route.base_url.size()},
            {route.path.data(), route.path.size()},
            true,
        };
        vj::vm::VjTierInvokeResult const vm_result =
            vj::vm::vj_vm_invoke_async_http_frame_entry_impl(
                vm, VjValue{static_cast<uint64_t>(route.async_handler_bits)},
                &frame_context->frame, &lifetime->sink, &route_metadata,
                &async_result);
        invoked = vm_result == vj::vm::VjTierInvokeResult::Success;
        async_result_bits = static_cast<int64_t>(async_result.bits);
        if (native_integrated_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] vm_frame_handler result=%d invoked=%d\n",
                         static_cast<int>(vm_result), invoked ? 1 : 0);
        }
    } else {
#else
    {
#endif
        invoked = native_call_fn2_value_impl(
            route.async_handler_bits, lifetime->async_request_token,
            lifetime->async_response_token, &async_result_bits);
        async_result = VjValue{static_cast<uint64_t>(async_result_bits)};
    }
    if (native_integrated_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] wrapper.result called=%d bits=%llu promise=%lld\n",
                     invoked ? 1 : 0,
                     static_cast<unsigned long long>(async_result.bits),
                     static_cast<long long>(
                         vj_js_promise_unbox_value_bits(async_result.bits)));
    }
    if (invoked) {
        VjJsPromiseHandle const promise = vj_js_promise_unbox_value_bits(async_result.bits);
        if (!promise) {
            if (native_integrated_async_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_NATIVE_ASYNC] frame_entry no_promise bits=%llu\n",
                             static_cast<unsigned long long>(async_result.bits));
            }
            invoked = false;
        } else {
            auto* const settlement = g_native_integrated_async_settlement_pool.take();
            if (!settlement) {
                if (native_integrated_async_trace_enabled()) {
                    std::fprintf(stderr,
                                 "[VJ_NATIVE_ASYNC] frame_entry settlement_alloc_failed\n");
                }
                invoked = false;
            } else {
                settlement->lifetime = lifetime;
                settlement->error_chain = &plan.app_error_middleware;
                settlement->method = route.method;
                settlement->path = route.path;
                if (!vj_net_http_response_task_acquire(&lifetime->sink)) {
                    if (native_integrated_async_trace_enabled()) {
                        std::fprintf(stderr,
                                     "[VJ_NATIVE_ASYNC] frame_entry response_acquire_failed owner=%p\n",
                                     lifetime->sink.owner());
                    }
                    native_integrated_async_settlement_release(settlement);
                    invoked = false;
                } else {
                    lifetime->async_settlement_owned = true;
                    if (!vj_js_promise_subscribe_settle(
                            promise, native_integrated_async_settlement, settlement)) {
                        if (native_integrated_async_trace_enabled()) {
                            std::fprintf(stderr,
                                         "[VJ_NATIVE_ASYNC] frame_entry subscribe_failed promise=%llu\n",
                                         static_cast<unsigned long long>(promise));
                        }
                        lifetime->async_settlement_owned = false;
                        vj_net_http_response_task_release(&lifetime->sink);
                        native_integrated_async_settlement_release(settlement);
                        invoked = false;
                    }
                }
            }
        }
    }
    if (native_integrated_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] frame_entry route=%s invoked=%d request_token=%lld response_token=%lld\n",
                     route.path.c_str(), invoked ? 1 : 0,
                     static_cast<long long>(lifetime->async_request_token),
                     static_cast<long long>(lifetime->async_response_token));
    }
    return invoked;
}

extern "C" vj::runtime::VjHttpResponseSink* vj_net_http_current_response_sink(void) {
    return g_vj_http_response_sink;
}

extern "C" void vj_net_http_task_response_scope_enter(
    vj::runtime::VjHttpResponseSink* sink) {
    g_vj_http_response_sink = sink;
}

extern "C" void vj_net_http_task_response_scope_leave(void) {
    g_vj_http_response_sink = nullptr;
}

extern "C" bool vj_net_http_response_task_acquire(
    vj::runtime::VjHttpResponseSink* sink) {
    if (!sink) return false;
    auto* const owner = static_cast<NativeIntegratedResponseOwner*>(sink->owner());
    if (!owner) return false;
    sink->retain_async();
    owner->pending_tasks.fetch_add(1, std::memory_order_acq_rel);
    return true;
}

extern "C" void vj_net_http_response_task_release(
    vj::runtime::VjHttpResponseSink* sink) {
    if (!sink) return;
    auto* const owner = static_cast<NativeIntegratedResponseOwner*>(sink->owner());
    if (!owner) return;
    const std::size_t previous = owner->pending_tasks.load(std::memory_order_acquire);
    if (previous != 0) {
        owner->pending_tasks.fetch_sub(1, std::memory_order_acq_rel);
    }
    if (async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] response.task.release server=%lld conn=%llu previous=%zu current=%zu sink=%d\n",
                     static_cast<long long>(owner->server_id),
                     static_cast<unsigned long long>(owner->connection_id),
                     previous,
                     owner->pending_tasks.load(std::memory_order_acquire),
                     static_cast<int>(sink->state()));
    }
    if (sink->release_async()) {
        vj::runtime::native_rt_http_managed_tokens_collect(sink);
    }
    native_integrated_response_lifetime_maybe_release(owner->lifetime);
}

class NativeHttpDirectCapabilityScope {
public:
    NativeHttpDirectCapabilityScope(VjHttpRequestFrame* frame, VjHttpResponseSink* sink) {
        reset(frame, sink);
    }

    NativeHttpDirectCapabilityScope(const NativeHttpDirectCapabilityScope&) = delete;
    NativeHttpDirectCapabilityScope& operator=(const NativeHttpDirectCapabilityScope&) = delete;

    ~NativeHttpDirectCapabilityScope() {
        if (active_) vj_net_http_direct_capability_scope_leave();
    }

    void reset(VjHttpRequestFrame* frame, VjHttpResponseSink* sink) {
        if (!frame || !sink) return;
        vj_net_http_direct_capability_scope_enter(frame, sink);
        active_ = true;
    }

private:
    bool active_ = false;
};

static void native_integrated_http_request_callback(void* opaque, VjPendingRequest* request) {
    auto* context = static_cast<NativeIntegratedHttpContext*>(opaque);
    if (!context || !request) return;
    native_http_profile_callback_entry(request->server_id,
                                       static_cast<int64_t>(request->conn_id));
    vj::vm::VmExecutionScope vm_execution_scope(
        context->vm, context->vm
            ? vj::vm::VmExecutionContextPolicy::RequireVm
            : vj::vm::VmExecutionContextPolicy::PreserveWhenEmpty);
    if (context->vm && !vm_execution_scope) {
        (void)vj_backend_server_reply_bytes(
            request->server_id, request->conn_id, 500,
            "Content-Type: text/plain\r\n",
            "VJ request reached a non-owner VM thread", 40, nullptr);
        return;
    }
    NativeHttpWorkerState* const previous_worker_state = g_native_active_http_worker_state;
    g_native_active_http_worker_state = &context->worker_state;
    auto const request_start = std::chrono::steady_clock::now();

    int64_t const request_server_id = request->server_id;
    uint64_t const request_connection_id = request->conn_id;
    NativeHttpProfileOwnerCpuScope owner_cpu_scope(
        request_server_id, static_cast<int64_t>(request_connection_id));
    if (native_integrated_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] request.begin server=%lld conn=%llu ev=%d uri=%s\n",
                     static_cast<long long>(request_server_id),
                     static_cast<unsigned long long>(request_connection_id),
                     request->ev_type, request->uri ? request->uri : "");
    }
    // The integrated listener callback receives the next request on a
    // keep-alive connection directly, without passing through the legacy poll
    // entry points that reset the per-connection response state. Reset at the
    // request boundary so an earlier committed aggregate response cannot
    // reject the next response on the same transport connection.
    if (!native_net_response_reset_impl(request_server_id,
                                        static_cast<int64_t>(request_connection_id))) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] response state reset failed server=%lld conn=%llu\n",
                         static_cast<long long>(request_server_id),
                         static_cast<unsigned long long>(request_connection_id));
        }
    }
    const NativeNetHostBackend* const request_host_backend = native_net_host_backend();
    if (request_host_backend && request_host_backend->reset_request_state &&
        !request_host_backend->reset_request_state(
            static_cast<int>(request_server_id), request_connection_id)) {
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] VM request state reset failed server=%lld conn=%llu\n",
                         static_cast<long long>(request_server_id),
                         static_cast<unsigned long long>(request_connection_id));
        }
    }
    native_request_scope_begin_impl();
    auto* const response_lifetime = g_native_integrated_response_lifetime_pool.take();
    if (!response_lifetime) {
        (void)vj_backend_server_reply_bytes(
            request->server_id, request->conn_id, 500,
            "Content-Type: text/plain\r\n",
            "VJ response owner allocation failed", 36, nullptr);
        native_request_scope_end_impl();
        g_native_active_http_worker_state = previous_worker_state;
        return;
    }
    NativeIntegratedResponseOwner& response_owner = response_lifetime->owner;
    vj::runtime::VjHttpResponseSink& response_sink = response_lifetime->sink;
    response_owner.request = request;
    response_owner.trace_first_request = !context->startup_first_request_published;
    response_owner.trace_dispatch_published = false;
    response_owner.trace_commit_published = false;
    if (response_owner.trace_first_request) {
        vj::runtime::startup_trace_process_event(
            "startup.request.dispatch.begin", 0.0);
    }
    response_owner.server_id = request->server_id;
    response_owner.connection_id = request->conn_id;
    // The pending request owns `uri` for the duration of this callback. Keep
    // the listener hot path borrowed while checking the small admin-path
    // exception; copying the complete URI here needlessly allocates before
    // the fixed-frame route entry has even been selected.
    std::string_view request_path(request->uri ? request->uri : "");
    size_t const request_query = request_path.find('?');
    if (request_query != std::string::npos) request_path = request_path.substr(0, request_query);
    if (native_integrated_admin_path(request_path)) {
        response_owner.admin_headers = context->admin_headers;
    }
    response_owner.default_headers = context->default_headers;
    response_owner.logging_enabled = context->logging_enabled;
    response_owner.request_start = request_start;
    response_sink.set_transport_identity(request->server_id, request->conn_id);
    vj::runtime::VjHttpResponseSink* const previous_sink =
        g_vj_http_response_sink;
    g_vj_http_response_sink = &response_sink;
    NativeIntegratedStaticRoute* const planned_route =
        native_integrated_find_route(context->route_plan, *request);
    // Async routes intentionally stay out of the synchronous native route
    // plan. When the application dispatcher is reached for an exact route
    // that exists only in the async registration table, execute that
    // dispatcher through the owning VM call boundary. This preserves the VM
    // activation required by await/resume instead of treating the Promise
    // continuation as an unrelated native callable.
    bool async_route_dispatch = planned_route == nullptr;
    bool const async_frame_entry_attempted =
        planned_route != nullptr && planned_route->async_handler_bits != 0;
    bool async_frame_entry_handled = false;
    if (async_frame_entry_attempted) async_route_dispatch = true;
    if (async_route_dispatch && request->method && request->uri) {
        std::string_view dispatch_path(request->uri);
        const size_t query = dispatch_path.find('?');
        if (query != std::string_view::npos) dispatch_path = dispatch_path.substr(0, query);
        bool registered_method_route = false;
        for (const NativeIntegratedRegisteredRoute& route :
             context->route_plan.registered_routes) {
            if (route.method == request->method && route.path == dispatch_path) {
                registered_method_route = true;
                break;
            }
        }
        async_route_dispatch = registered_method_route;
    }
    if (planned_route != nullptr) native_http_profile_route_plan_hit();
    bool planned_frame_entry = planned_route != nullptr
        ? native_integrated_route_frame_entry(*planned_route) : false;
    if (planned_route != nullptr && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
        bool const uses_frame_plan = planned_frame_entry ||
            async_frame_entry_attempted ||
            context->route_plan.app_has_frame_middleware ||
            context->route_plan.app_has_vm_middleware ||
            planned_route->has_frame_middleware;
        vj::runtime::VjHttpRouteEntryMode const entry_mode = uses_frame_plan
            ? vj::runtime::VjHttpRouteEntryMode::borrowed_frame
            : vj::runtime::VjHttpRouteEntryMode::managed_aggregate;
        std::fprintf(stderr, "[VJ_ROUTE_PLAN] request method=%s uri=%s frame=%d entry=%s\n",
                     request->method ? request->method : "", request->uri ? request->uri : "",
                     uses_frame_plan ? 1 : 0,
                     entry_mode == vj::runtime::VjHttpRouteEntryMode::borrowed_frame
                         ? "borrowed_frame" : "managed_aggregate");
    }
    // The fixed-frame entry is the canonical ordinary-handler ABI.  Keeping
    // it opt-in made the product path silently fall back to the legacy
    // aggregate/request materialization path whenever the environment did not
    // carry an experiment flag.  That reverses the intended ownership model:
    // the compatibility aggregate must be the explicit diagnostic fallback,
    // not the default.  Preserve an explicit `VJ_NATIVE_FIXED_FRAME=0` for
    // A/B and failure diagnosis while making the optimized ABI authoritative.
    const char* frame_enabled = std::getenv("VJ_NATIVE_FIXED_FRAME");
    bool const use_fixed_frame = !frame_enabled || std::strcmp(frame_enabled, "0") != 0;
    int64_t event_bits = 0;
    bool dispatch_app_event = false;
    if (planned_route != nullptr && planned_route->async_handler_bits != 0) {
        native_http_profile_boundary(NativeHttpProfileBoundary::borrowed_frame_entry);
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] boundary method=%s path=%s reason=async_frame_entry\n",
                         planned_route->method.c_str(), planned_route->path.c_str());
        }
        async_frame_entry_handled = native_integrated_async_frame_entry(
            response_lifetime, context->route_plan, *planned_route, request,
            context->vm);
        if (!async_frame_entry_handled && std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] async frame entry rejected route=%s\n",
                         planned_route->path.c_str());
        }
    } else if (planned_route != nullptr && !async_frame_entry_attempted) {
        // A cold source middleware body is not ready when the immutable route
        // plan is first published.  Materialize that body at the first real
        // request boundary so the same request can enter the VM frame chain;
        // otherwise the listener would remain on the aggregate fallback for
        // its entire lifetime and pay public Request/Response construction on
        // every request.
        native_integrated_prepare_vm_middleware_chain(
            context->vm, context->route_plan.app_middleware);
        native_integrated_prepare_vm_middleware_chain(
            context->vm, planned_route->middleware);
        if (context->vm && planned_route->handler_bits != 0 &&
            !planned_route->vm_handler_entry.ready &&
            &vj::vm::vj_vm_prepare_handler_entry_impl != nullptr) {
            (void)vj::vm::vj_vm_prepare_handler_entry_impl(
                context->vm,
                VjValue{static_cast<uint64_t>(planned_route->handler_bits)},
                &planned_route->vm_handler_entry);
            if (planned_route->vm_handler_entry.ready &&
                planned_route->vm_handler_entry.closure &&
                planned_route->vm_handler_entry.closure->function &&
                (planned_route->vm_handler_entry.closure->function->is_async ||
                 planned_route->vm_handler_entry.closure->function->has_async_calls)) {
                planned_route->vm_handler_entry = {};
            }
        }
        // Handler preparation above can complete the VM baseline entry on the
        // first real request. Re-evaluate admission now; otherwise the route
        // remains permanently on the managed aggregate path even though its
        // fixed-frame callable is ready for this and all later requests.
        planned_frame_entry = native_integrated_route_frame_entry(*planned_route);
        bool const has_frame_middleware =
            context->route_plan.app_has_frame_middleware ||
            planned_route->has_frame_middleware;
        bool const has_vm_middleware =
            context->route_plan.app_has_vm_middleware ||
            planned_route->has_vm_middleware;
        bool const has_managed_middleware =
            context->route_plan.app_has_managed_middleware ||
            planned_route->has_managed_middleware;
        // A source/VM callable is not a native middleware ABI target.  Keep
        // the managed chain on the VM dispatcher; the frame plan can still
        // own routes whose complete middleware chain has a frame contract.
        // Invoking a VM-managed middleware through the native three-word ABI
        // can stall at the call boundary and leaves the transport with a
        // synthetic 503 instead of running `next()`.
        bool const vm_managed_middleware = context->vm && has_managed_middleware;
        if (planned_frame_entry && !has_managed_middleware) {
            native_http_profile_boundary(NativeHttpProfileBoundary::borrowed_frame_entry);
        } else {
            native_http_profile_boundary(NativeHttpProfileBoundary::managed_aggregate_entry);
        }
        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
            const char* entry_reason = planned_frame_entry
                ? "frame_entry"
                : (has_managed_middleware
                    ? "managed_middleware"
                    : (planned_route->auto_frame_handler != nullptr
                        ? "feedback_not_promoted" : "no_frame_sidecar"));
            std::fprintf(stderr,
                         "[VJ_ROUTE_PLAN] boundary method=%s path=%s reason=%s\n",
                         planned_route->method.c_str(), planned_route->path.c_str(), entry_reason);
        }
        // A planned route still has to enter the owner-local frame path when
        // an app/route middleware only has the managed aggregate ABI. Skipping
        // this branch would invoke the route directly and bypass middleware
        // policy such as origin rejection and request-size limits.
        if ((planned_frame_entry || has_frame_middleware || has_vm_middleware ||
             has_managed_middleware) &&
            !vm_managed_middleware) {
            bool const managed_middleware = has_managed_middleware;
            auto const debug_stage = [&](const char* stage,
                                          std::chrono::steady_clock::time_point started) {
                if (!std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) return;
                double const elapsed = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - started).count();
                std::fprintf(stderr, "[VJ_ROUTE_PLAN] stage=%s elapsed_ms=%.3f\n",
                             stage, elapsed);
            };
            NativeRequestFrameContext stack_frame_context{};
            // A typed Request owns its frame context until GC destruction. A
            // managed middleware can require that object even when the final
            // route handler has a frame sidecar, so stack storage is valid only
            // for the frame-only path.
            bool const heap_context = managed_middleware || !planned_frame_entry;
            auto stage_started = std::chrono::steady_clock::now();
            NativeRequestFrameContext* frame_context = native_http_prepare_frame(
                request, heap_context, heap_context ? nullptr : &stack_frame_context);
            if (frame_context != nullptr) {
                debug_stage("frame_prepare", stage_started);
                response_owner.request = &frame_context->request;
                VjHttpRequestFrame* execution_frame = &frame_context->frame;
                response_sink.set_request_frame(execution_frame);
                NativeHttpDirectCapabilityScope direct_capability(
                    execution_frame, &response_sink);
                // The frame-only path does not materialize a typed Request;
                // the frame owner established its canonical Request shape at
                // creation time, and the route guard compares it below.
                native_integrated_populate_route_params(frame_context, *planned_route);
                int64_t response_bits = 0;
                int64_t middleware_error_bits = 0;
                bool route_handler_failed = false;
                bool const call_target_guard_valid =
                    native_integrated_route_call_target_matches(*planned_route);
                NativeRequestFrameContext** const managed_frame_context = &frame_context;
                NativeIntegratedManagedContinuation managed_continuation{
                    &event_bits, &response_bits, managed_frame_context,
                    planned_route->method.c_str(), planned_route->base_url.c_str(),
                    planned_route->path.c_str(),
                    &response_owner.request, request_server_id, request_connection_id};
                managed_continuation.error_bits = &middleware_error_bits;
                auto commit_middleware_error = [&](int64_t error_bits) {
                    if (!error_bits || response_sink.state() !=
                            vj::runtime::VjHttpResponseState::ready) {
                        return response_sink.state() ==
                            vj::runtime::VjHttpResponseState::committed;
                    }
                    bool const handled = native_integrated_run_error_chain(
                        context->route_plan.app_error_middleware, execution_frame,
                        &response_sink, error_bits, event_bits, response_bits);
                    if (!handled && response_sink.state() ==
                            vj::runtime::VjHttpResponseState::ready) {
                        static constexpr char error_headers[] =
                            "Content-Type: application/json; charset=utf-8\r\n";
                        static constexpr char error_body[] =
                            "{\"error\":\"internal_error\",\"message\":"
                            "\"The API could not complete the request.\"}";
                        (void)native_net_http_response_static_impl(
                            &response_sink, 500, error_headers,
                            sizeof(error_headers) - 1, error_body,
                            sizeof(error_body) - 1);
                    }
                    return response_sink.state() ==
                        vj::runtime::VjHttpResponseState::committed;
                };
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr, "[VJ_ROUTE_PLAN] app middleware begin managed=%d\n",
                                 managed_middleware ? 1 : 0);
                }
                stage_started = std::chrono::steady_clock::now();
                VjHttpMiddlewareDecision decision = native_integrated_run_middleware_chain(
                    context->route_plan.app_middleware, execution_frame, &response_sink,
                    &managed_continuation);
                debug_stage("app_middleware", stage_started);
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr, "[VJ_ROUTE_PLAN] app middleware end decision=%d sink=%d\n",
                                 static_cast<int>(decision), static_cast<int>(response_sink.state()));
                }
                if (decision == VjHttpMiddlewareDecision::continue_request) {
                    stage_started = std::chrono::steady_clock::now();
                    decision = native_integrated_run_middleware_chain(
                        planned_route->middleware, execution_frame, &response_sink,
                        &managed_continuation);
                    debug_stage("route_middleware", stage_started);
                }
                if (decision == VjHttpMiddlewareDecision::error) {
                    (void)commit_middleware_error(middleware_error_bits);
                } else if (decision == VjHttpMiddlewareDecision::continue_request) {
                    stage_started = std::chrono::steady_clock::now();
                    if (planned_frame_entry) {
                        if (planned_route->request_shape_id == 0 ||
                            execution_frame->shape_id != planned_route->request_shape_id) {
                            route_handler_failed = true;
                            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                std::fprintf(stderr,
                                             "[VJ_ROUTE_PLAN] frame shape guard rejected expected=%u actual=%u\n",
                                             planned_route->request_shape_id,
                                             execution_frame->shape_id);
                            }
                        }
                        if (!call_target_guard_valid) {
                            route_handler_failed = true;
                            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                std::fprintf(stderr,
                                             "[VJ_ROUTE_PLAN] call target guard rejected cached target\n");
                            }
                        }
                    }
                    if (planned_frame_entry) {
                        if (!route_handler_failed) {
                            bool const handler_ok = planned_route->closure_frame_handler
                                ? native_call_http_frame_closure_impl(
                                      planned_route->handler_bits, execution_frame,
                                      &response_sink)
                                : planned_route->auto_frame_handler
                                ? ([&] {
                                bool const invoked = native_call_fn2_direct_target_impl(
                                    planned_route->auto_frame_handler,
                                    static_cast<int64_t>(reinterpret_cast<uintptr_t>(
                                        execution_frame)),
                                    static_cast<int64_t>(reinterpret_cast<uintptr_t>(
                                        &response_sink)));
                                // The v2 frame ABI is void-returning, so the
                                // sink state is its completion contract. A
                                // failed sidecar commit must enter the same
                                // single reconstruction boundary as a native
                                // frame handler failure; treating invocation
                                // as success would suppress the canonical
                                // aggregate fallback.
                                return invoked && response_sink.state() ==
                                    vj::runtime::VjHttpResponseState::committed;
                                })()
                                : native_call_http_frame_handler_fast_impl(
                                    planned_route->handler_bits, execution_frame,
                                    &response_sink);
                            route_handler_failed = !handler_ok;
                            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                VjNativeString* const failure =
                                    native_dispatch_error_code_name_impl();
                                std::fprintf(
                                    stderr,
                                    "[VJ_ROUTE_PLAN] frame_handler route=%s ok=%d sink_state=%d failure=%s\n",
                                    planned_route->path.c_str(),
                                    handler_ok ? 1 : 0,
                                    static_cast<int>(response_sink.state()),
                                    failure ? failure->chars : "");
                                if (failure) vj_heap_free(failure);
                            }
                        }
                        if (route_handler_failed &&
                            response_sink.state() == VjHttpResponseState::ready) {
                            // A compiler-emitted sidecar retains the ordinary
                            // aggregate handler identity. Rebuild Request and
                            // Response from this same owner-local record, then
                            // retry that identity exactly once. This is the
                            // deoptimization boundary; never invoke the frame
                            // entry a second time after it has failed.
                            vj_native_feedback_boundary("deopt");
                            native_http_profile_boundary(
                                NativeHttpProfileBoundary::deopt_reconstruction);
                            if (event_bits == 0) {
                                NativeRequestFrameContext* const promoted =
                                    native_http_promote_frame_context(
                                        frame_context, &stack_frame_context);
                                if (promoted != nullptr) {
                                    frame_context = promoted;
                                    execution_frame = &frame_context->frame;
                                    direct_capability.reset(execution_frame, &response_sink);
                                    // Promotion rebuilds the frame from the
                                    // pending request and therefore clears
                                    // derived route state. Rehydrate the
                                    // route-owned parameter view before the
                                    // managed Request is materialized; this
                                    // keeps the deoptimized frame equivalent
                                    // to the stack frame that failed the
                                    // native entry guard.
                                    native_integrated_populate_route_params(
                                        frame_context, *planned_route);
                                    event_bits = native_http_lazy_typed_request_from_context(
                                        frame_context, nullptr, nullptr,
                                        &response_owner.request);
                                    frame_context = nullptr;
                                    if (event_bits != 0) {
                                        response_bits = native_integrated_make_response(
                                            event_bits, request_server_id, request_connection_id);
                                    }
                                }
                            }
                            if (event_bits != 0 && response_bits != 0 &&
                                ((planned_route->auto_frame_handler != nullptr &&
                                  planned_route->direct_handler != nullptr) ||
                                 planned_route->closure_frame_handler)) {
                                bool managed_ok = false;
                                if (planned_route->closure_frame_handler) {
                                    managed_ok = native_call_fn2_impl(
                                        planned_route->handler_bits, event_bits, response_bits);
                                } else {
                                    managed_ok = call_target_guard_valid
                                        ? native_call_fn2_direct_target_impl(
                                              planned_route->direct_handler, event_bits, response_bits)
                                        : native_call_fn2_direct_impl(
                                              planned_route->handler_bits, event_bits, response_bits);
                                }
                                native_http_profile_boundary(
                                    NativeHttpProfileBoundary::managed_handler_call);
                                route_handler_failed = !managed_ok;
                                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                    std::fprintf(stderr,
                                                 "[VJ_ROUTE_PLAN] deopt=managed_reconstruct ok=%d sink_state=%d\n",
                                                 managed_ok ? 1 : 0,
                                                 static_cast<int>(response_sink.state()));
                                }
                            } else if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                std::fprintf(stderr,
                                             "[VJ_ROUTE_PLAN] deopt=terminal_no_managed_handler sink_state=%d\n",
                                             static_cast<int>(response_sink.state()));
                            }
                            if (route_handler_failed && event_bits != 0 && response_bits != 0) {
                                int64_t const error_bits = native_integrated_make_http_error(
                                    500, "The API could not complete the request.",
                                    "INTERNAL_ERROR", execution_frame->method.data
                                        ? std::string_view(execution_frame->method.data,
                                                           execution_frame->method.size)
                                        : std::string_view{},
                                    execution_frame->uri.data
                                        ? std::string_view(execution_frame->uri.data,
                                                           execution_frame->uri.size)
                                        : std::string_view{});
                                bool const handled = native_integrated_run_error_chain(
                                    context->route_plan.app_error_middleware,
                                    execution_frame, &response_sink, error_bits,
                                    event_bits, response_bits);
                                if (!handled && response_sink.state() ==
                                        VjHttpResponseState::ready) {
                                    static constexpr char error_headers[] =
                                        "Content-Type: application/json; charset=utf-8\r\n";
                                    static constexpr char error_body[] =
                                        "{\"error\":\"internal_error\",\"message\":"
                                        "\"The API could not complete the request.\"}";
                                    (void)native_net_http_response_static_impl(
                                        &response_sink, 500, error_headers,
                                        sizeof(error_headers) - 1, error_body,
                                        sizeof(error_body) - 1);
                                }
                            }
                        }
                        } else {
                            bool vm_frame_handled = false;
                            if (context->vm && !managed_middleware &&
                                planned_route->vm_handler_entry.ready &&
                                &vj::vm::vj_vm_invoke_http_frame_entry_discard_impl != nullptr) {
                                vj::vm::VjTierInvokeResult const vm_result =
                                    vj::vm::vj_vm_invoke_http_frame_entry_discard_impl(
                                        &planned_route->vm_handler_entry,
                                        execution_frame, &response_sink);
                                vm_frame_handled =
                                    vm_result != vj::vm::VjTierInvokeResult::NotHandled &&
                                    (response_sink.state() == VjHttpResponseState::committed ||
                                     native_net_response_sent_impl(
                                         request_server_id, request_connection_id) ||
                                     (native_net_host_backend() &&
                                      native_net_host_backend()->response_sent &&
                                      native_net_host_backend()->response_sent(
                                          request_server_id, request_connection_id)));
                                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                                    std::fprintf(stderr,
                                                 "[VJ_ROUTE_PLAN] route_vm_frame path=%s result=%d handled=%d sink=%d\n",
                                                 planned_route->path.c_str(),
                                                 static_cast<int>(vm_result),
                                                 vm_frame_handled ? 1 : 0,
                                                 static_cast<int>(response_sink.state()));
                                }
                            }
                            if (!managed_middleware) {
                                if (!vm_frame_handled) {
                                    event_bits = native_http_lazy_typed_request_from_context(
                                        frame_context, planned_route->method.c_str(),
                                        planned_route->path.c_str(), &response_owner.request,
                                        planned_route->base_url.c_str());
                                    frame_context = nullptr;
                                    if (event_bits != 0) {
                                        response_bits = native_integrated_make_response(
                                            event_bits, request_server_id, request_connection_id);
                                    }
                                }
                            }
                            if (!vm_frame_handled && event_bits != 0 && response_bits != 0) {
                                bool handler_ok = false;
                                if (planned_route->direct_handler && call_target_guard_valid) {
                                    native_http_profile_boundary(
                                        NativeHttpProfileBoundary::managed_handler_call);
                                    handler_ok = native_call_fn2_direct_target_impl(
                                        planned_route->direct_handler, event_bits, response_bits);
                                } else {
                                    native_http_profile_boundary(
                                        NativeHttpProfileBoundary::managed_handler_call);
                                    handler_ok = native_call_fn2_direct_impl(
                                        planned_route->handler_bits, event_bits, response_bits);
                                }
                                route_handler_failed = !handler_ok;
                                if (route_handler_failed &&
                                    response_sink.state() == VjHttpResponseState::ready) {
                                    int64_t const error_bits = native_integrated_make_http_error(
                                        500, "The API could not complete the request.",
                                        "INTERNAL_ERROR", execution_frame->method.data
                                            ? std::string_view(execution_frame->method.data,
                                                               execution_frame->method.size)
                                            : std::string_view{},
                                        execution_frame->uri.data
                                            ? std::string_view(execution_frame->uri.data,
                                                               execution_frame->uri.size)
                                            : std::string_view{});
                                    bool const handled = native_integrated_run_error_chain(
                                        context->route_plan.app_error_middleware,
                                        execution_frame, &response_sink, error_bits,
                                        event_bits, response_bits);
                                    if (!handled && response_sink.state() ==
                                            VjHttpResponseState::ready) {
                                        static constexpr char error_headers[] =
                                            "Content-Type: application/json; charset=utf-8\r\n";
                                        static constexpr char error_body[] =
                                            "{\"error\":\"internal_error\",\"message\":"
                                            "\"The API could not complete the request.\"}";
                                        (void)native_net_http_response_static_impl(
                                            &response_sink, 500, error_headers,
                                            sizeof(error_headers) - 1, error_body,
                                            sizeof(error_body) - 1);
                                    }
                                }
                            }
                        }
                    debug_stage("route_handler", stage_started);
                } else if (decision == VjHttpMiddlewareDecision::invalid ||
                           decision == VjHttpMiddlewareDecision::pending) {
                    bool const dispatch_failed = native_dispatch_error_has_impl();
                    if (dispatch_failed && response_sink.state() ==
                            VjHttpResponseState::ready) {
                        int64_t const error_bits = native_integrated_make_http_error(
                            500, "The API could not complete the request.",
                            "INTERNAL_ERROR",
                            execution_frame->method.data
                                ? std::string_view(execution_frame->method.data,
                                                   execution_frame->method.size)
                                : std::string_view{},
                            execution_frame->uri.data
                                ? std::string_view(execution_frame->uri.data,
                                                   execution_frame->uri.size)
                                : std::string_view{});
                        bool const handled = native_integrated_run_error_chain(
                            context->route_plan.app_error_middleware, execution_frame,
                            &response_sink, error_bits, event_bits, response_bits);
                        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                            std::fprintf(stderr,
                                         "[VJ_ROUTE_PLAN] middleware dispatch failure handled=%d sink_state=%d\n",
                                         handled ? 1 : 0,
                                         static_cast<int>(response_sink.state()));
                        }
                        if (!handled && response_sink.state() == VjHttpResponseState::ready) {
                            static constexpr char error_headers[] =
                                "Content-Type: application/json; charset=utf-8\r\n";
                            static constexpr char error_body[] =
                                "{\"error\":\"internal_error\",\"message\":"
                                "\"The API could not complete the request.\"}";
                            (void)native_net_http_response_static_impl(
                                &response_sink, 500, error_headers,
                                sizeof(error_headers) - 1, error_body,
                                sizeof(error_body) - 1);
                        }
                    }
                    // No emitted synchronous plan returns `pending`. An
                    // invalid decision returns to the canonical app dispatcher
                    // only while the response sink is still untouched.
                    if (!dispatch_failed && response_sink.state() ==
                            VjHttpResponseState::ready && heap_context) {
                        event_bits = native_http_lazy_typed_request_from_context(
                            frame_context, nullptr, nullptr, &response_owner.request);
                        frame_context = nullptr;
                        dispatch_app_event = event_bits != 0;
                    }
                }
                if (frame_context != nullptr) {
                    frame_context->frame.release();
                    if (heap_context) delete frame_context;
                }
                // A route plan may encounter an Express semantic branch that
                // the native middleware plan does not own yet (notably an
                // error-next continuation). Preserve the same request and
                // hand it back to the canonical dispatcher while the sink is
                // still untouched; ending the transport here leaves the
                // client waiting until its timeout.
                if (response_sink.state() == VjHttpResponseState::ready &&
                    event_bits != 0) {
                    dispatch_app_event = true;
                }
            } else if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                std::fprintf(stderr, "[VJ_ROUTE_PLAN] frame preparation failed\n");
            }
        } else {
            // A source/VM ordinary handler has no native function pointer and
            // therefore cannot use the AOT sidecar ABI.  It can still enter
            // the same borrowed frame contract through a VM-owned baseline
            // entry.  This is the real VM fixed-frame path: the handler sees
            // capability values, not materialized public Request/Response
            // aggregates.
            bool vm_frame_handled = false;
            NativeRequestFrameContext* vm_frame_context = nullptr;
            NativeRequestFrameContext* route_context = nullptr;
            if (vm_managed_middleware) {
                event_bits = native_http_lazy_typed_request(
                    request, planned_route->method.c_str(),
                    planned_route->path.c_str(), &response_owner.request);
                dispatch_app_event = event_bits != 0;
            }
            if (context->vm &&
                !vm_managed_middleware &&
                &vj::vm::vj_vm_invoke_http_frame_entry_discard_impl != nullptr) {
                if (!planned_route->vm_handler_entry.ready) {
                    (void)vj::vm::vj_vm_prepare_handler_entry_impl(
                        context->vm,
                        VjValue{static_cast<uint64_t>(planned_route->handler_bits)},
                        &planned_route->vm_handler_entry);
                }
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr,
                                 "[VJ_ROUTE_PLAN] vm_frame_attempt vm=%p handler=%lld entry=%d\n",
                                 static_cast<void*>(context->vm),
                                 static_cast<long long>(planned_route->handler_bits),
                                 planned_route->vm_handler_entry.ready ? 1 : 0);
                }
                vm_frame_context = native_http_prepare_frame(request, true, nullptr);
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr, "[VJ_ROUTE_PLAN] vm_frame_context=%p\n",
                                 static_cast<void*>(vm_frame_context));
                }
                if (vm_frame_context != nullptr) {
                    // The VM frame entry may suspend into the canonical async
                    // dispatcher. Reserve the context for the response
                    // lifetime before invoking user code; otherwise the
                    // managed Request wrapper can destroy and recycle it
                    // while the Promise continuation still references the
                    // same frame.
                    vm_frame_context->async_lifetime_owned = true;
                    response_lifetime->async_frame_context = vm_frame_context;
                    response_owner.request = &vm_frame_context->request;
                    response_sink.set_request_frame(&vm_frame_context->frame);
                    NativeHttpDirectCapabilityScope direct_capability(
                        &vm_frame_context->frame, &response_sink);
                    native_integrated_populate_route_params(
                        vm_frame_context, *planned_route);
                    if (vm_frame_context->frame.route_context_loader) {
                        (void)vm_frame_context->frame.route_context_loader(
                            vm_frame_context,
                            planned_route->method.data(), planned_route->method.size(),
                            planned_route->base_url.data(), planned_route->base_url.size(),
                            planned_route->path.data(), planned_route->path.size(), true);
                    }
                    bool const shape_valid = planned_route->request_shape_id == 0 ||
                        vm_frame_context->frame.shape_id == planned_route->request_shape_id;
                    if (shape_valid && planned_route->vm_handler_entry.ready) {
                        vj::vm::VjTierInvokeResult const result =
                            vj::vm::vj_vm_invoke_http_frame_entry_discard_impl(
                                &planned_route->vm_handler_entry,
                                &vm_frame_context->frame, &response_sink);
                        vm_frame_handled =
                            result != vj::vm::VjTierInvokeResult::NotHandled &&
                             (response_sink.state() ==
                                 vj::runtime::VjHttpResponseState::committed ||
                             native_net_response_sent_impl(
                                 request_server_id, request_connection_id) ||
                             (native_net_host_backend() &&
                              native_net_host_backend()->response_sent &&
                              native_net_host_backend()->response_sent(
                                  static_cast<int>(request_server_id),
                                  request_connection_id)));
                        if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                            std::fprintf(stderr,
                                         "[VJ_ROUTE_PLAN] vm_frame_result=%d sink=%d handled=%d\n",
                                         static_cast<int>(result),
                                         static_cast<int>(response_sink.state()),
                                         vm_frame_handled ? 1 : 0);
                        }
                        if (result == vj::vm::VjTierInvokeResult::NotHandled) {
                            planned_route->vm_handler_entry.ready = false;
                        }
                    }
                    if (vm_frame_handled) {
                        response_lifetime->async_frame_context = nullptr;
                        vm_frame_context->async_lifetime_owned = false;
                        response_sink.set_request_frame(nullptr);
                        response_owner.request = nullptr;
                        vm_frame_context->frame.release();
                        native_http_recycle_frame_context(vm_frame_context);
                        vm_frame_context = nullptr;
                    }
                }
            }
            if (!vm_frame_handled && vm_frame_context != nullptr) {
                // A failed VM frame entry deoptimizes exactly once into the
                // canonical aggregate handler, using the same frame owner so
                // the request is not polled or parsed a second time.
                event_bits = native_http_lazy_typed_request_from_context(
                    vm_frame_context, planned_route->method.c_str(),
                    planned_route->path.c_str(), &response_owner.request,
                    planned_route->base_url.c_str());
                vm_frame_context = nullptr;
                dispatch_app_event = event_bits != 0;
            }
            if (!vm_frame_handled && event_bits == 0 && context->vm == nullptr) {
                route_context = native_http_prepare_frame(
                    request, true, nullptr);
                event_bits = native_http_lazy_typed_request_from_context(
                    route_context, planned_route->method.c_str(), planned_route->path.c_str(),
                    &response_owner.request, planned_route->base_url.c_str());
                dispatch_app_event = event_bits != 0;
            }
            if (!vm_frame_handled && !dispatch_app_event && event_bits != 0) {
                int64_t const response_bits = native_integrated_make_response(
                    event_bits, request_server_id, request_connection_id);
                if (response_bits != 0) {
                    bool const handler_ok = planned_route->direct_handler
                        ? native_call_fn2_direct_target_impl(
                              planned_route->direct_handler, event_bits, response_bits)
                        : native_call_fn2_direct_impl(
                              planned_route->handler_bits, event_bits, response_bits);
                    if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                        VjNativeString* const failure = native_dispatch_error_code_name_impl();
                        std::fprintf(stderr,
                                     "[VJ_ROUTE_PLAN] handler ok=%d sink_state=%d failure=%s\n",
                                     handler_ok ? 1 : 0,
                                     static_cast<int>(response_sink.state()),
                                     failure ? failure->chars : "");
                        if (failure) vj_heap_free(failure);
                    }
                    if (!handler_ok && response_sink.state() == VjHttpResponseState::ready) {
                        // A route without a frame sidecar still owns the same
                        // HTTP error contract. Rebuild only the error frame
                        // after the aggregate handler has failed so custom
                        // error middleware can observe the original request
                        // and response owner without retrying the handler.
                        bool handled = false;
                        if (route_context != nullptr) {
                            VjHttpRequestFrame* const error_frame = &route_context->frame;
                            int64_t const error_bits = native_integrated_make_http_error(
                                500, "The API could not complete the request.",
                                "INTERNAL_ERROR",
                                error_frame->method.data
                                    ? std::string_view(error_frame->method.data,
                                                       error_frame->method.size)
                                    : std::string_view{},
                                error_frame->uri.data
                                    ? std::string_view(error_frame->uri.data,
                                                       error_frame->uri.size)
                                    : std::string_view{});
                            handled = native_integrated_run_error_chain(
                                context->route_plan.app_error_middleware, error_frame,
                                &response_sink, error_bits, event_bits, response_bits);
                        }
                        if (!handled && response_sink.state() == VjHttpResponseState::ready) {
                            static constexpr char error_headers[] =
                                "Content-Type: application/json; charset=utf-8\r\n";
                            static constexpr char error_body[] =
                                "{\"error\":\"internal_error\",\"message\":"
                                "\"The API could not complete the request.\"}";
                            (void)native_net_http_response_static_impl(
                                &response_sink, 500, error_headers,
                                sizeof(error_headers) - 1, error_body,
                                sizeof(error_body) - 1);
                        }
                    }
                }
            }
        }
    } else if (!async_frame_entry_attempted && use_fixed_frame) {
        event_bits = native_http_lazy_typed_request(request, nullptr, nullptr,
                                                     &response_owner.request);
        dispatch_app_event = event_bits != 0;
    } else if (!async_frame_entry_attempted) {
        // A route miss can stay on the owner-local frame when the complete app
        // middleware chain is frame-safe and a registered error-frame sidecar
        // exists. This keeps the common 404/error path from materializing
        // public Request/Response values before custom error middleware runs.
        NativeIntegratedRouteMissInfo const miss_info =
            native_integrated_route_miss_info(context->route_plan, *request, planned_route);
        bool const error_frame_fast_path =
            miss_info.decision != NativeIntegratedRouteMissDecision::canonical &&
            !native_integrated_chain_has_managed_middleware(context->route_plan.app_middleware) &&
            native_integrated_chain_has_error_frame_handler(
                context->route_plan.app_error_middleware);
        if (error_frame_fast_path) {
            NativeRequestFrameContext* frame_context = native_http_prepare_frame(
                request, true, nullptr);
            bool handled = false;
            if (frame_context != nullptr) {
                VjHttpRequestFrame* const execution_frame = &frame_context->frame;
                NativeHttpDirectCapabilityScope direct_capability(
                    execution_frame, &response_sink);
                VjHttpMiddlewareDecision decision = native_integrated_run_middleware_chain(
                    context->route_plan.app_middleware, execution_frame, &response_sink);
                if (decision == VjHttpMiddlewareDecision::continue_request) {
                    std::string uri = execution_frame->uri.data
                        ? std::string(execution_frame->uri.data, execution_frame->uri.size)
                        : std::string{};
                    size_t const query = uri.find('?');
                    if (query != std::string::npos) uri.resize(query);
                    bool const method_not_allowed = miss_info.decision ==
                        NativeIntegratedRouteMissDecision::method_not_allowed;
                    int64_t const error_status = method_not_allowed ? 405 : 404;
                    std::string const message = method_not_allowed
                        ? "Method not allowed for " + uri : "Cannot find " + uri;
                    std::string const error_code = method_not_allowed
                        ? "METHOD_NOT_ALLOWED" : "NOT_FOUND";
                    int64_t const error_bits = native_integrated_make_http_error(
                        error_status, message, error_code,
                        execution_frame->method.data
                            ? std::string_view(execution_frame->method.data,
                                               execution_frame->method.size)
                            : std::string_view{},
                        uri,
                        method_not_allowed ? &miss_info.allowed_methods : nullptr);
                    handled = native_integrated_run_error_chain(
                        context->route_plan.app_error_middleware, execution_frame,
                        &response_sink, error_bits, 0, 0);
                } else {
                    handled = response_sink.state() == VjHttpResponseState::committed;
                }
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr,
                                 "[VJ_ROUTE_PLAN] request method=%s uri=%s frame=1 entry=%s error_fast_path=1 status=%lld handled=%d\n",
                                 execution_frame->method.data ? execution_frame->method.data : "",
                                 execution_frame->uri.data ? execution_frame->uri.data : "",
                                 handled ? "error_frame" : "managed_aggregate",
                                 static_cast<long long>(
                                     miss_info.decision == NativeIntegratedRouteMissDecision::method_not_allowed
                                         ? 405 : 404),
                                 handled ? 1 : 0);
                }
                frame_context->frame.release();
                delete frame_context;
            }
            if (!handled) {
                event_bits = native_http_lazy_typed_request(
                    request, nullptr, nullptr, &response_owner.request);
                dispatch_app_event = event_bits != 0;
            }
        } else {
            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                std::fprintf(stderr,
                             "[VJ_ROUTE_PLAN] request method=%s uri=%s frame=0 entry=managed_aggregate fallback=unplanned_route\n",
                             request->method ? request->method : "",
                             request->uri ? request->uri : "");
            }
            event_bits = native_http_lazy_typed_request(request, nullptr, nullptr,
                                                         &response_owner.request);
            dispatch_app_event = event_bits != 0;
        }
    }
    if (async_frame_entry_attempted && !async_frame_entry_handled) {
        // A failed async-frame contract must re-enter the canonical dispatcher
        // with the same request, preserving correctness after target
        // invalidation or an allocation failure during activation setup. The
        // request has already moved into the owner frame, so transfer that
        // exact context to the lazy object instead of reading the emptied
        // transport record a second time.
        if (response_lifetime->async_frame_context &&
            response_owner.pending_tasks.load(std::memory_order_acquire) == 0) {
            NativeRequestFrameContext* const transferred =
                response_lifetime->async_frame_context;
            response_lifetime->async_frame_context = nullptr;
            event_bits = native_http_lazy_typed_request_from_context(
                transferred, planned_route ? planned_route->method.c_str() : nullptr,
                planned_route ? planned_route->path.c_str() : nullptr,
                &response_owner.request,
                planned_route ? planned_route->base_url.c_str() : nullptr);
            if (event_bits != 0) {
                native_rt_http_managed_tokens_release(
                    response_lifetime->async_request_token,
                    response_lifetime->async_response_token);
                response_lifetime->async_request_token = 0;
                response_lifetime->async_response_token = 0;
            }
        } else {
            event_bits = native_http_lazy_typed_request(
                request, nullptr, nullptr, &response_owner.request);
        }
        dispatch_app_event = event_bits != 0;
    }
    if (dispatch_app_event && event_bits != 0) {
        bool handled_by_cached_vm_entry = false;
        bool const vm_entry_api_available =
            &vj::vm::vj_vm_invoke_handler_entry_discard_impl != nullptr &&
            &vj::vm::vj_vm_prepare_handler_entry_impl != nullptr;
        if (!async_route_dispatch && context->handler_entry.ready && context->vm &&
            vm_entry_api_available) {
            VjValue const app_value{
                static_cast<uint64_t>(context->app_bits)};
            VjValue const event_value{static_cast<uint64_t>(event_bits)};
            vj::vm::VjTierInvokeResult const entry_result =
                vj::vm::vj_vm_invoke_handler_entry_discard_impl(
                    &context->handler_entry, app_value, event_value);
            if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                std::fprintf(stderr,
                             "[VJ_ROUTE_PLAN] vm_dispatch result=%d sink=%d event=%lld\n",
                             static_cast<int>(entry_result),
                             static_cast<int>(response_sink.state()),
                             static_cast<long long>(event_bits));
            }
            if (entry_result == vj::vm::VjTierInvokeResult::Success ||
                entry_result == vj::vm::VjTierInvokeResult::Suspended) {
                handled_by_cached_vm_entry = true;
            } else if (entry_result == vj::vm::VjTierInvokeResult::Error) {
                handled_by_cached_vm_entry = true;
            } else {
                context->handler_entry.ready = false;
            }
        }
        // Listener setup can precede baseline materialization for the entry
        // function. Treat that as a cold cache miss, not a permanent fallback;
        // the next request is the first point at which the compiled identity
        // may exist. The same retry also repairs a post-reload code identity.
        if (!handled_by_cached_vm_entry && !async_route_dispatch && context->vm &&
            vm_entry_api_available) {
            (void)vj::vm::vj_vm_prepare_handler_entry_impl(
                context->vm, VjValue{static_cast<uint64_t>(context->handler_bits)},
                &context->handler_entry);
            if (context->handler_entry.ready) {
                VjValue const app_value{
                    static_cast<uint64_t>(context->app_bits)};
                VjValue const event_value{static_cast<uint64_t>(event_bits)};
                vj::vm::VjTierInvokeResult const retry_result =
                    vj::vm::vj_vm_invoke_handler_entry_discard_impl(
                        &context->handler_entry, app_value, event_value);
                if (retry_result == vj::vm::VjTierInvokeResult::Success ||
                    retry_result == vj::vm::VjTierInvokeResult::Suspended ||
                    retry_result == vj::vm::VjTierInvokeResult::Error) {
                    handled_by_cached_vm_entry = true;
                }
            }
        }
        if (!handled_by_cached_vm_entry && async_route_dispatch && context->vm) {
            VjValue const dispatcher{static_cast<uint64_t>(context->handler_bits)};
            VjValue call_args[2] = {
                VjValue{static_cast<uint64_t>(context->app_bits)},
                VjValue{static_cast<uint64_t>(event_bits)}};
            VjValue result = vj_value_null();
            native_http_profile_boundary(NativeHttpProfileBoundary::managed_handler_call);
            vj::vm::VjTierInvokeResult const dispatch_result =
                vj::vm::vj_vm_invoke_async_handler_owner_impl(
                context->vm, dispatcher, call_args[0], call_args[1], &result,
                &response_sink);
            (void)dispatch_result;
        } else if (!handled_by_cached_vm_entry) {
            native_http_profile_boundary(NativeHttpProfileBoundary::dynamic_boundary_entry);
            native_http_profile_boundary(NativeHttpProfileBoundary::managed_handler_call);
            (void)native_call_fn2_direct_impl(
                context->handler_bits, context->app_bits, event_bits);
        }
    }
    if (native_integrated_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] request.dispatched server=%lld conn=%llu event=%lld sink=%d app=%d\n",
                     static_cast<long long>(request_server_id),
                     static_cast<unsigned long long>(request_connection_id),
                     static_cast<long long>(event_bits),
                     static_cast<int>(response_sink.state()),
                     dispatch_app_event ? 1 : 0);
    }
    if (response_owner.trace_first_request && !response_owner.trace_dispatch_published) {
        response_owner.trace_dispatch_published = true;
        vj::runtime::startup_trace_process_event(
            "startup.request.handler.return", 0.0);
    }
    native_integrated_retain_async_request_frame(response_lifetime);
    // The transport callback only publishes the request outcome and returns
    // to the owner poll loop. Promise reactions and parked continuations are
    // deliberately drained by the owner checkpoint after this callback has
    // released its borrowed request/frame views. This is the same boundary as
    // V8's explicit microtask checkpoint: completion callbacks must not run
    // user code recursively inside another transport callback.
    if (response_sink.state() == vj::runtime::VjHttpResponseState::ready &&
        response_owner.pending_tasks.load(std::memory_order_acquire) == 0) {
        (void)response_sink.cancel();
    }
    if (!context->startup_first_request_published) {
        context->startup_first_request_published = true;
        vj::runtime::startup_trace_process_event(
            "startup.request.first.complete", 0.0);
    }
    vj::runtime::startup_trace_process_event("startup.request.complete", 0.0);
    // The libuv facade invokes this callback synchronously while it is
    // draining a ready request. Refresh before returning to that facade;
    // code after the callback in the owner poll loop is not reached when the
    // backend callback is registered.
    // The backend request and any frame slices are callback-local. An async
    // continuation may still use the owner, but it must never dereference
    // those borrowed objects after this callback returns.
    response_owner.request = nullptr;
    response_owner.callback_active.store(false, std::memory_order_release);
    native_integrated_refresh_route_plan_if_stale(context);
    g_vj_http_response_sink = previous_sink;
    native_request_scope_end_impl();
    g_native_active_http_worker_state = previous_worker_state;
    if (native_integrated_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] request.end server=%lld conn=%llu sink=%d\n",
                     static_cast<long long>(request_server_id),
                     static_cast<unsigned long long>(request_connection_id),
                     static_cast<int>(response_sink.state()));
    }
    native_integrated_response_lifetime_maybe_release(response_lifetime);
}

bool native_net_server_run_native_workers_impl(int64_t server_id, int64_t app_bits,
                                               int64_t handler_bits, int64_t worker_count) {
#ifdef VJ_HAS_LIBUV
    // This is an explicit native-only execution mode. The normal VJ loop
    // remains the default until cross-thread framework state has passed the
    // real listener stress gate.
    const char* enabled = std::getenv("VJ_NATIVE_WORKERS");
    const char* integrated = std::getenv("VJ_NATIVE_INTEGRATED");
    // Node enters its owner-thread event loop by default after initialization.
    // Keep the same contract for VJ source services: the legacy poll/dispatch
    // loop is an explicit diagnostic opt-out, not the normal execution mode.
    bool const integrated_enabled = !integrated || std::strcmp(integrated, "0") != 0;
    if (native_http_profile_enabled()) {
        std::fprintf(stderr,
                     "[VJ_HTTP_PROFILE] native_workers integrated=%d workers=%s route_plan=%s\n",
                     integrated_enabled ? 1 : 0, enabled ? enabled : "<unset>",
                     std::getenv("VJ_NATIVE_ROUTE_PLAN") ? std::getenv("VJ_NATIVE_ROUTE_PLAN")
                                                          : "<unset>");
    }
    if ((!enabled || std::strcmp(enabled, "0") == 0) && !integrated_enabled) {
        return false;
    }
    if (app_bits == 0 || handler_bits == 0) {
        std::fprintf(stderr, "[VJ_NATIVE_WORKERS] disabled: app_bits=%lld handler_bits=%lld\n",
                     static_cast<long long>(app_bits), static_cast<long long>(handler_bits));
        return false;
    }
    if (server_id < 0) {
        native_set_net_last_error("native worker loop failed: invalid server id");
        return false;
    }

    if (integrated_enabled) {
        if (native_http_profile_enabled()) {
            std::fprintf(stderr,
                         "[VJ_EXECUTION_MODE] runtime-entry mode=integrated-native server=%lld\n",
                         static_cast<long long>(server_id));
        }
        NativeIntegratedHttpContext context{};
        context.app_bits = app_bits;
        context.handler_bits = handler_bits;
        const NativeNetHostBackend* const host_backend = native_net_host_backend();
        context.vm = host_backend && host_backend->owner_vm
            ? static_cast<VjVM*>(host_backend->owner_vm())
            : vj_vm_current();
        if (context.vm &&
            &vj::vm::vj_vm_prepare_handler_entry_impl != nullptr) {
            (void)vj::vm::vj_vm_prepare_handler_entry_impl(
                context.vm, VjValue{static_cast<uint64_t>(handler_bits)},
                &context.handler_entry);
        }
        // App fields 6 and 7 are the JSON-backed settings/locals bags. The
        // cached transport header strings are the trailing fields 8 and 9;
        // reading the bags here silently omitted transport headers from
        // integrated response commits.
        context.default_headers = native_integrated_string_value(
            native_integrated_object_field(app_bits, 8));
        context.admin_headers = native_integrated_string_value(
            native_integrated_object_field(app_bits, 9));
        context.logging_enabled = native_unbox_bool_value_impl(
            native_integrated_object_field(app_bits, 3));
        // Canonical integrated dispatch constructs typed Request values even
        // when no route plan is requested. Register linked shapes before the
        // first callback so the ordinary handler lane cannot fail closed at
        // request_type lookup merely because route-plan compilation was off.
        native_net_register_linked_metadata();
        // Native executables intentionally have no VjVM. The generated native
        // entry owns its runtime directly; only VM/source callbacks need TLS
        // VM entry. Rejecting this case silently forced the native executable
        // back through the old poll loop and made the integrated path inert.
        const char* route_plan_enabled = std::getenv("VJ_NATIVE_ROUTE_PLAN");
        if (!route_plan_enabled || std::strcmp(route_plan_enabled, "0") != 0) {
            const bool restored_route_plan = context.vm &&
                native_net_take_prepared_route_plan_internal(
                    static_cast<void*>(context.vm), &context.route_plan);
            if (!restored_route_plan) {
                context.route_plan = native_integrated_build_route_plan(app_bits, context.vm);
            }
            native_integrated_write_route_artifact(context.route_plan);
            if (!native_integrated_validate_route_artifact(context.route_plan)) {
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr,
                                 "[VJ_ROUTE_PLAN] integrated_admission_rejected: route artifact\n");
                }
                return false;
            }
            // Integrated ownership is admitted only when the immutable route
            // plan is actually executable. A partial plan must not consume
            // the listener and turn an otherwise valid VM request into a
            // synthetic 503; the caller can then retain the VM owner loop.
            if (!context.route_plan.enabled) {
                if (std::getenv("VJ_NATIVE_ROUTE_PLAN_DEBUG")) {
                    std::fprintf(stderr,
                                 "[VJ_ROUTE_PLAN] integrated_admission_rejected\n");
                }
                return false;
            }
        }
        bool const callback_registered = native_net_set_request_callback(
            static_cast<int>(server_id), native_integrated_http_request_callback, &context);
        if (!callback_registered) {
            native_set_net_last_error("native integrated listener failed: callback registration failed");
            return false;
        }
        // `listen()` only proves that the socket is bound.  The application is
        // not ready until the dispatcher and its immutable route plan are
        // installed, which is the boundary Node exposes after app setup.
        // Emitted native executables link the private native runtime archive,
        // not the compiler application's process-local StartupTrace owner.
        // Use the native C ABI so the archive remains self-contained.
        vj_native_startup_trace_event("application.dispatcher.ready", 0.0);
        constexpr unsigned kNativeHttpRequestBatch = 16;
        uint64_t owner_transport_polls = 0;
        uint64_t owner_checkpoint_runs = 0;
        uint64_t owner_uv_pumps = 0;
        uint64_t owner_loop_iterations = 0;
        bool owner_first_transport_turn_published = false;
        double owner_transport_poll_ms = 0.0;
        double owner_checkpoint_ms = 0.0;
        double owner_uv_pump_ms = 0.0;
        while (!vj_runtime_shutdown_requested()) {
            ++owner_loop_iterations;
            // A native deployment may publish a compiler-produced metadata
            // artifact atomically while this listener remains active. Poll it
            // on the owner loop so registry replacement and route-plan
            // invalidation share the same thread-affinity contract as request
            // dispatch; a failed or partial write is retried on the next turn.
            (void)native_metadata_watch_publish_if_changed();
            // Keep libuv's IO thread free to observe peer disconnects while
            // the native owner executes an async route.  The callback is
            // deliberately consumed here, after server_poll transfers the
            // owned request, rather than running inside libuv's receive
            // callback and blocking its close event.
            unsigned transport_events_in_batch = 0;
            for (unsigned batch_index = 0;
                 batch_index < kNativeHttpRequestBatch &&
                 !vj_runtime_shutdown_requested(); ++batch_index) {
                // A future completion may enqueue a parked native activation
                // after the previous transport batch has drained. Run the
                // owner task checkpoint before selecting a blocking poll; an
                // owner with runnable work must never sleep in uv_run until
                // unrelated network input arrives.
                size_t const pre_poll_tasks = native_task_pump_ready_impl(16);
                // A completed libuv database task resumes through the VM task
                // runtime, not the native fiber queue.  If the previous
                // checkpoint made such a continuation runnable, checking only
                // `pre_poll_tasks` below lets the listener enter a blocking
                // transport poll with work already waiting on its owner.
                // Keep the same owner-thread boundary used by the post-batch
                // checkpoint and consume a bounded VM batch before deciding
                // whether blocking I/O is allowed.
                size_t pre_poll_vm_tasks = 0;
                if (context.vm) {
                    vj::vm::VmExecutionScope vm_execution_scope(context.vm);
                    if (!vm_execution_scope) {
                        native_set_net_last_error(
                            "integrated listener lost VM owner-thread admission");
                        break;
                    }
                    pre_poll_vm_tasks = vj::vm::vj_vm_pump_owner_tasks_impl(
                        context.vm, 16);
                }
                (void)vj_event_loop_drain_once();
                const bool pre_poll_queue_pending =
                    vj_event_loop_next_tick_pending() != 0 ||
                    vj_event_loop_microtask_pending() != 0;
                // A parked native/VM await can have no ready continuation yet
                // while its libuv work or timer is still in flight.  The
                // integrated native transport has no visibility into that
                // queue, so an unbounded socket poll here can sleep past the
                // completion and strand the request until unrelated traffic
                // arrives.  Keep the owner wait bounded exactly like the VM
                // HTTP owner loop; once the async source settles, the next
                // turn pumps it and resumes the continuation.
                VjPendingRequest request{};
                const size_t live_native_tasks = native_task_live_handles_impl();
                const bool owner_has_async_continuation =
                    live_native_tasks != 0 || vj_task_uv_has_pending_language_work();
                // A suspended native handler is itself an owner-loop
                // obligation, even while the underlying future is between
                // completion publication and ready-queue insertion. The
                // transport backend does not share the native task wakeup
                // with every provider poll, so keep the owner wait bounded
                // while such a continuation is live.
                // Only the first poll in a transport batch may wait for a
                // future network event. Once this turn has already observed
                // one request, subsequent polls are a non-blocking drain;
                // an in-flight async continuation must not add another 1 ms
                // sleep between ready requests in the same batch.
                const bool can_block_for_transport = batch_index == 0 &&
                    pre_poll_tasks == 0 && pre_poll_vm_tasks == 0 &&
                    !pre_poll_queue_pending &&
                    !owner_has_async_continuation;
                const int timeout_ms = can_block_for_transport
                    ? VJ_BACKEND_POLL_UNTIL_EVENT
                    : (batch_index == 0 && owner_has_async_continuation ? 1 : 0);
                auto const transport_poll_start = std::chrono::steady_clock::now();
                if (!owner_first_transport_turn_published) {
                    owner_first_transport_turn_published = true;
                    vj_native_startup_trace_event("native.owner.loop.first-turn", 0.0);
                }
                (void)native_net_server_poll(static_cast<int>(server_id), timeout_ms, &request);
                ++owner_transport_polls;
                owner_transport_poll_ms += std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - transport_poll_start).count();
                native_http_profile_owner_phase(
                    NativeHttpProfileOwnerPhase::transport_poll,
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - transport_poll_start).count());
                if (request.ev_type == 0) break;
                vj_native_startup_trace_event("native.owner.transport.first-event", 0.0);
                ++transport_events_in_batch;
                native_integrated_http_request_callback(&context, &request);
                native_net_release_pending_request(&request);
                native_integrated_refresh_route_plan_if_stale(&context);
            }
            // An async VJ handler can park after this batch has drained the
            // last transport request.  Node still runs its owner checkpoints
            // between I/O callbacks, so completion must not depend on a new
            // socket event arriving.  Keep worker completion and Promise
            // reactions on this VM owner; no callback is entered from the
            // libuv worker thread and the bounded pump cannot monopolize the
            // listener loop.
            vj::vm::VmExecutionScope vm_execution_scope(
                context.vm, context.vm
                    ? vj::vm::VmExecutionContextPolicy::RequireVm
                    : vj::vm::VmExecutionContextPolicy::PreserveWhenEmpty);
            if (context.vm && !vm_execution_scope) {
                native_set_net_last_error(
                    "integrated listener lost VM owner-thread admission");
                break;
            }
            // The event-loop host pump is installed by the VM task runtime
            // and by the native task runtime respectively. Run one owner
            // checkpoint after the transport batch even when libuv has no
            // remaining handle: a completed worker may already have queued a
            // continuation while the UV pending-work predicate is false.
            // This is the owner-loop boundary; it is deliberately outside
            // the transport callback and therefore cannot block libuv input.
            // The integrated listener owns the same VJ libuv realm as the VM
            // task runtime. A transport batch can leave that realm with a
            // database/file/timer completion even when the native task queue
            // is still empty; without one non-blocking UV turn here, an async
            // frame handler can remain parked until unrelated socket input
            // arrives. Keep this checkpoint outside the transport callback so
            // libuv input remains non-blocking and Promise resume stays on the
            // listener owner.
            auto const uv_pump_start = std::chrono::steady_clock::now();
            (void)vj::stdlib::vj_task_uv_pump_impl();
            ++owner_uv_pumps;
            owner_uv_pump_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - uv_pump_start).count();
            native_http_profile_owner_phase(
                NativeHttpProfileOwnerPhase::uv_pump,
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - uv_pump_start).count());
            const bool owner_queue_pending =
                vj_event_loop_next_tick_pending() != 0 ||
                vj_event_loop_microtask_pending() != 0;
            const bool owner_checkpoint_skipped =
                transport_events_in_batch == 0 && !owner_queue_pending;
            auto const owner_checkpoint_start = std::chrono::steady_clock::now();
            const size_t owner_checkpoint =
                !owner_checkpoint_skipped ? vj_event_loop_drain_once() : 0;
            native_http_profile_owner_phase(
                NativeHttpProfileOwnerPhase::owner_checkpoint,
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - owner_checkpoint_start).count());
            ++owner_checkpoint_runs;
            owner_checkpoint_ms += std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - owner_checkpoint_start).count();
            const size_t native_task_checkpoint = native_task_pump_ready_impl(16);
            // Do not enter the VM task scheduler merely because the native
            // listener reached a checkpoint.  The scheduler owns a VM lock
            // and task queue bookkeeping; probing it once per transport turn
            // is measurable on the ordinary request path.  A completion
            // publisher wakes the owner and marks the queue pending, so this
            // admission check preserves the same resume semantics without a
            // lock/dispatcher round trip when no continuation is runnable.
            const bool vm_tasks_pending =
#if defined(VJ_NATIVE_NET_STANDALONE)
                false;
#else
                context.vm && vj_vm_task_has_pending(context.vm);
#endif
            const size_t vm_task_checkpoint = vm_tasks_pending
                ? vj::vm::vj_vm_pump_owner_tasks_impl(context.vm, 16) : 0;
            const bool post_checkpoint_queue_pending =
                vj_event_loop_next_tick_pending() != 0 ||
                vj_event_loop_microtask_pending() != 0;
            if (native_task_checkpoint != 0 || vm_task_checkpoint != 0 ||
                post_checkpoint_queue_pending) {
                (void)vj_event_loop_drain_once();
            }
            // A VM continuation can submit another libuv operation before it
            // parks again (the common database-backed route does exactly
            // this).  One UV pump before the VM queue is insufficient: the
            // newly submitted operation would otherwise be left behind while
            // the next iteration decides that no VM task is ready and enters a
            // blocking transport poll.  Perform a bounded owner-local
            // handshake so every ready phase published by one scheduler is
            // observed by the next one before blocking is permitted.
            size_t followup_native_tasks = 0;
            size_t followup_vm_tasks = 0;
            for (unsigned followup_checkpoint = 0;
                 followup_checkpoint < 8U; ++followup_checkpoint) {
                (void)vj::stdlib::vj_task_uv_pump_impl();
                followup_native_tasks += native_task_pump_ready_impl(16);
                const bool followup_vm_tasks_pending =
#if defined(VJ_NATIVE_NET_STANDALONE)
                    false;
#else
                    context.vm && vj_vm_task_has_pending(context.vm);
#endif
                if (followup_vm_tasks_pending) {
                    // `previous_vm` already owns the VM owner boundary for
                    // this entire checkpoint. Re-entering it here deadlocks
                    // as soon as a follow-up continuation is runnable on the
                    // non-recursive VM owner lock.
                    followup_vm_tasks +=
                        vj::vm::vj_vm_pump_owner_tasks_impl(context.vm, 16);
                }
                size_t const followup_microtasks = vj_event_loop_drain_once();
                if (followup_native_tasks == 0 && followup_vm_tasks == 0 &&
                    followup_microtasks == 0 &&
                    !vj_event_loop_next_tick_pending() &&
                    !vj_event_loop_microtask_pending()) {
                    break;
                }
            }
            if (native_integrated_async_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_NATIVE_ASYNC] owner.checkpoint ran=%zu native_tasks=%zu vm_tasks=%zu followup_native=%zu followup_vm=%zu skipped=%d\n",
                             owner_checkpoint, native_task_checkpoint, vm_task_checkpoint,
                             followup_native_tasks, followup_vm_tasks,
                             owner_checkpoint_skipped ? 1 : 0);
            }
            // A continuation may submit a response after the transport batch
            // has already been processed. Consume the owner-local readiness
            // transition before the next blocking poll; otherwise a response
            // can remain queued until unrelated socket input wakes libuv.
            for (unsigned followup_index = 0;
                 followup_index < kNativeHttpRequestBatch &&
                 !vj_runtime_shutdown_requested(); ++followup_index) {
                VjPendingRequest followup{};
                (void)native_net_server_poll(static_cast<int>(server_id), 0, &followup);
                if (followup.ev_type == 0) break;
                native_integrated_http_request_callback(&context, &followup);
                native_net_release_pending_request(&followup);
                native_integrated_refresh_route_plan_if_stale(&context);
            }
        }
        if (std::getenv("VJ_NATIVE_LIFECYCLE_TRACE")) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_LIFECYCLE] integrated-loop-exit server=%lld "
                         "shutdown=%d signal=%d iterations=%llu polls=%llu\n",
                         static_cast<long long>(server_id),
                         vj_runtime_shutdown_requested() ? 1 : 0,
                         vj_runtime_shutdown_signal(),
                         static_cast<unsigned long long>(owner_loop_iterations),
                         static_cast<unsigned long long>(owner_transport_polls));
            std::fflush(stderr);
        }
        if (native_http_profile_enabled()) {
            std::fprintf(stderr,
                         "[VJ_EXECUTION_PROFILE] mode=integrated-native polls=%llu poll_ms=%.3f checkpoints=%llu checkpoint_ms=%.3f uv_pumps=%llu uv_ms=%.3f\n",
                         static_cast<unsigned long long>(owner_transport_polls),
                         owner_transport_poll_ms,
                         static_cast<unsigned long long>(owner_checkpoint_runs),
                         owner_checkpoint_ms,
                         static_cast<unsigned long long>(owner_uv_pumps),
                         owner_uv_pump_ms);
        }
        (void)native_net_set_request_callback(static_cast<int>(server_id), nullptr, nullptr);
        (void)native_net_server_stop_impl(server_id);
        native_set_net_last_error("");
        return true;
    }

    unsigned count = worker_count > 0 ? static_cast<unsigned>(worker_count) : 0;
    if (native_http_profile_enabled()) {
        std::fprintf(stderr,
                     "[VJ_EXECUTION_MODE] runtime-entry mode=legacy-worker-fallback server=%lld\n",
                     static_cast<long long>(server_id));
    }
    if (count == 0) {
        char* end = nullptr;
        unsigned long const configured = std::strtoul(enabled, &end, 10);
        if (end != enabled && *end == '\0' && configured > 0) {
            count = static_cast<unsigned>(configured);
        } else {
            count = std::thread::hardware_concurrency();
        }
    }
    if (count == 0) count = 1;
    count = std::min(count, 8U);

    if (count > 1) {
        native_set_net_last_error(
            "native worker loop requires an isolated runtime per worker; shared runtime rejected");
        return false;
    }

    std::atomic<bool> stopped{false};
    auto worker = [server_id, app_bits, handler_bits, &stopped] {
        while (!vj_runtime_shutdown_requested()) {
            native_request_scope_begin_impl();
            int64_t const event_bits = native_net_server_poll_request_impl(server_id, 100);
            if (event_bits != 0) {
                (void)native_call_fn2_direct_impl(handler_bits, app_bits, event_bits);
            }
            native_request_scope_end_impl();
        }
        if (!stopped.exchange(true)) {
            (void)native_net_server_stop_impl(server_id);
        }
    };

    std::vector<std::thread> workers;
    workers.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        workers.emplace_back(worker);
    }
    for (std::thread& thread : workers) {
        thread.join();
    }
    if (!stopped.load()) {
        (void)native_net_server_stop_impl(server_id);
    }
    native_set_net_last_error("");
    return true;
#else
    (void)server_id;
    (void)app_bits;
    (void)handler_bits;
    (void)worker_count;
    return false;
#endif
}

VjNativeString* native_net_last_error_impl(void) {
    return native_make_string_impl(g_native_net_last_error, strlen(g_native_net_last_error));
}

bool native_net_ws_send_impl(int64_t server_id, int64_t conn_id, const VjNativeString* data) {
#ifdef VJ_HAS_LIBUV
    char* msg = native_duplicate_slice(data);
    if (!msg) {
        return native_net_fail_bool("native std/net ws_send failed: invalid message");
    }
    bool const ok = vj_backend_ws_send((int)server_id, (uint64_t)conn_id, msg);
    vj_heap_free(msg);
    if (!ok) {
        char* err = vj_backend_ws_last_error();
        native_set_net_last_error(err ? err : "WebSocket send failed");
        vj_heap_free(err);
        return false;
    }
    native_set_net_last_error("");
    return true;
#else
    (void)server_id;
    (void)conn_id;
    (void)data;
    return native_net_fail_bool("native std/net backend not implemented: ws_send");
#endif
}

bool native_net_serve_dir_impl(int64_t server_id, int64_t conn_id, const VjNativeString* uri_prefix,
                      const VjNativeString* dir_path) {
    (void)server_id;
    (void)conn_id;
    (void)uri_prefix;
    (void)dir_path;
    return native_net_fail_bool("native std/net backend not implemented: serve_dir");
}

VjNativeString* native_net_url_parse_impl(const VjNativeString* url) {
    (void)url;
    return native_net_fail_string("native std/net backend not implemented: url_parse");
}

VjNativeString* native_net_encode_url_impl(const VjNativeString* value) {
#ifdef VJ_HAS_LIBUV
    char* input = native_duplicate_slice(value);
    if (!input) {
        return native_make_string_impl("", 0);
    }
    char* encoded = vj_backend_url_encode(input);
    vj_heap_free(input);
    if (!encoded) {
        native_set_net_last_error("native std/net url encode failed");
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(encoded, strlen(encoded));
    vj_heap_free(encoded);
    native_set_net_last_error("");
    return out;
#else
    if (!value || value->length <= 0) {
        return native_make_string_impl("", 0);
    }

    size_t max_len = (size_t)value->length * 3;
    char* out = (char*)vj_heap_alloc(max_len > 0 ? max_len : 1);
    if (!out) {
        return native_make_string_impl("", 0);
    }
    size_t out_len = 0;
    static const char* hex = "0123456789ABCDEF";
    for (int64_t i = 0; i < value->length; ++i) {
        unsigned char ch = (unsigned char)value->chars[i];
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
            out[out_len++] = (char)ch;
        } else {
            out[out_len++] = '%';
            out[out_len++] = hex[(ch >> 4) & 0xF];
            out[out_len++] = hex[ch & 0xF];
        }
    }
    native_set_net_last_error("");
    VjNativeString* result = native_make_string_impl(out, out_len);
    vj_heap_free(out);
    return result;
#endif
}


VjNativeString* native_net_decode_url_impl(const VjNativeString* value) {
#ifdef VJ_HAS_LIBUV
    char* input = native_duplicate_slice(value);
    if (!input) {
        return native_make_string_impl("", 0);
    }
    char* decoded = vj_backend_url_decode(input);
    vj_heap_free(input);
    if (!decoded) {
        native_set_net_last_error("native std/net url decode failed");
        return native_make_string_impl("", 0);
    }
    VjNativeString* out = native_make_string_impl(decoded, strlen(decoded));
    vj_heap_free(decoded);
    native_set_net_last_error("");
    return out;
#else
    if (!value || value->length <= 0) {
        return native_make_string_impl("", 0);
    }

    char* out = (char*)vj_heap_alloc((size_t)value->length > 0 ? (size_t)value->length : 1);
    if (!out) {
        return native_make_string_impl("", 0);
    }
    size_t out_len = 0;
    for (int64_t i = 0; i < value->length; ++i) {
        char ch = value->chars[i];
        if (ch == '%' && i + 2 < value->length) {
            int hi = native_hex_value(value->chars[i + 1]);
            int lo = native_hex_value(value->chars[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out[out_len++] = (char)((hi << 4) | lo);
                i += 2;
                continue;
            }
        }
        if (ch == '+') {
            out[out_len++] = ' ';
        } else {
            out[out_len++] = ch;
        }
    }
    native_set_net_last_error("");
    VjNativeString* result = native_make_string_impl(out, out_len);
    vj_heap_free(out);
    return result;
#endif
}

int64_t native_net_tcp_connect_impl(const VjNativeString* url) {
    (void)url;
    return native_net_fail_int("native std/net backend not implemented: tcp_connect");
}

bool native_net_tcp_send_impl(int64_t conn_id, const VjNativeString* data) {
    (void)conn_id;
    (void)data;
    return native_net_fail_bool("native std/net backend not implemented: tcp_send");
}

VjNativeString* native_net_tcp_recv_impl(int64_t conn_id, int64_t timeout_ms) {
    (void)conn_id;
    (void)timeout_ms;
    return native_net_fail_string("native std/net backend not implemented: tcp_recv");
}

bool native_net_tcp_close_impl(int64_t conn_id) {
    (void)conn_id;
    native_set_net_last_error("");
    return true;
}

bool native_net_set_keepalive_impl(int64_t enabled) {
    g_native_keepalive_enabled = enabled != 0;
    native_set_net_last_error("");
    return true;
}

bool native_net_set_keepalive_timeout_impl(int64_t timeout_ms) {
    g_native_keepalive_timeout_ms = timeout_ms >= 0 ? timeout_ms : 0;
    native_set_net_last_error("");
    return true;
}

VjNativeString* native_net_pool_stats_impl(void) {
    int64_t total = 0;
    auto& rate_limits = native_rate_limits();
    for (auto const& entry : rate_limits) {
        if (entry.second.count > 0) {
            total++;
        }
    }
    char buffer[256];
    int const written = snprintf(buffer, sizeof(buffer),
                                 "{\"enabled\":%s,\"timeout_ms\":%lld,\"active\":0,"
                                 "\"idle\":0,\"total\":%lld,\"max\":16}",
                                 g_native_keepalive_enabled ? "true" : "false",
                                 (long long)g_native_keepalive_timeout_ms, (long long)total);
    if (written < 0) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_impl(buffer, (size_t)written);
}

bool native_net_init_tls_impl(const VjNativeString* cert, const VjNativeString* key) {
    (void)cert;
    (void)key;
    return native_net_fail_bool("native std/net backend not implemented: init_tls");
}

int64_t native_net_listen_tls_impl(const VjNativeString* url) {
    (void)url;
    return native_net_fail_int("native std/net backend not implemented: listen_tls");
}

int64_t native_net_create_redirect_impl(const VjNativeString* http_url, const VjNativeString* https_url) {
    (void)http_url;
    (void)https_url;
    return native_net_fail_int("native std/net backend not implemented: create_redirect");
}

static std::string native_rate_limit_trim(std::string value) {
    size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
    size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return value.substr(start, end - start);
}

static std::string native_rate_limit_frame_header(
    const vj::runtime::VjHttpRequestFrame& frame, std::string_view name) {
    for (size_t index = 0; index < frame.header_count; ++index) {
        const vj::runtime::VjHttpBorrowedHeader& header = frame.headers[index];
        if (header.name.data && native_case_insensitive_equals(
                header.name.data, header.name.size, name.data(), name.size())) {
            return std::string(header.value.data ? header.value.data : "", header.value.size);
        }
    }
    return {};
}

static std::string native_rate_limit_frame_ip(
    const vj::runtime::VjHttpRequestFrame& frame) {
    std::string ip = native_rate_limit_trim(
        native_rate_limit_frame_header(frame, "x-forwarded-for"));
    size_t const comma = ip.find(',');
    if (comma != std::string::npos) ip = native_rate_limit_trim(ip.substr(0, comma));
    if (ip.empty()) {
        ip = native_rate_limit_trim(native_rate_limit_frame_header(frame, "x-real-ip"));
    }
    return ip;
}

static bool native_rate_limit_request_key(int64_t request_bits, std::string* key) {
    if (!key) return false;
    // Native aggregate parameters may carry a direct frame capability inside
    // a boxed VJ integer. Recover only that representation before probing the
    // capability tags; ordinary boxed objects remain on the lazy public
    // header path and are never reinterpreted as frames.
    int64_t handle_bits = request_bits;
    uint64_t const raw_request_bits = static_cast<uint64_t>(request_bits);
    uint64_t const request_tag = (raw_request_bits & TAG_MASK) >> TAG_SHIFT;
    if ((raw_request_bits & QNAN_TAG_MASK) == QNAN && request_tag == VJ_TAG_INT) {
        handle_bits = static_cast<int64_t>(raw_request_bits & PAYLOAD_MASK);
    }
    const vj::runtime::VjHttpRequestFrame* frame = nullptr;
    frame = vj_net_http_direct_request_frame(handle_bits);
    if (!frame) {
        int64_t const managed_frame_bits =
            native_rt_http_managed_request_token_frame(handle_bits);
        if (managed_frame_bits != 0) {
            frame = reinterpret_cast<const vj::runtime::VjHttpRequestFrame*>(
                managed_frame_bits);
        }
    }
    if (frame) {
        *key = native_rate_limit_frame_ip(*frame);
        if (key->empty()) *key = "unknown";
        return true;
    }

    // The managed Request owner keeps transport headers borrowed in its frame
    // context. Read those headers through the lazy header loader so this
    // policy does not materialize Request.ip on the common native path. An
    // ordinary escaped Request uses the same public header semantics here;
    // its explicit ip field remains available to the existing public API.
    struct StackHeaderName {
        int64_t length;
        char chars[32];
    } forwarded_for{15, "x-forwarded-for"};
    struct StackHeaderName real_ip{10, "x-real-ip"};
    auto read_header = [&](const StackHeaderName& name) {
        return native_rt_http_request_frame_get_header_impl(
            handle_bits, reinterpret_cast<const VjNativeString*>(&name), 0);
    };
    VjNativeString* value = read_header(forwarded_for);
    std::string resolved = value
        ? std::string(value->chars, static_cast<size_t>(value->length)) : std::string{};
    vj_heap_free(value);
    resolved = native_rate_limit_trim(resolved);
    size_t const comma = resolved.find(',');
    if (comma != std::string::npos) {
        resolved = native_rate_limit_trim(resolved.substr(0, comma));
    }
    if (resolved.empty()) {
        value = read_header(real_ip);
        resolved = value
            ? std::string(value->chars, static_cast<size_t>(value->length)) : std::string{};
        vj_heap_free(value);
        resolved = native_rate_limit_trim(resolved);
    }
    *key = resolved.empty() ? "unknown" : std::move(resolved);
    return true;
}

int64_t native_net_rate_limit_check_impl(const VjNativeString* ip, int64_t window_ms, int64_t max_requests) {
    if (!ip || ip->length <= 0 || window_ms <= 0 || max_requests <= 0) {
        return 0;
    }

    int64_t const now = native_now_ms();
    NativeRateLimitRecord* const record = native_find_rate_limit_record(ip, true);
    if (!record) {
        return 0;
    }
    if (record->window_start_ms == 0 || now - record->window_start_ms >= window_ms ||
        record->window_ms != window_ms) {
        record->window_start_ms = now;
        record->window_ms = window_ms;
        record->count = 0;
    }
    if (record->count < max_requests) {
        record->count++;
    }
    native_set_net_last_error("");
    int64_t const remaining = max_requests - record->count;
    return remaining >= 0 ? remaining : 0;
}

bool native_net_rate_limit_exceeded_impl(const VjNativeString* ip, int64_t window_ms, int64_t max_requests) {
    if (!ip || ip->length <= 0 || window_ms <= 0 || max_requests <= 0) {
        return false;
    }

    int64_t const now = native_now_ms();
    NativeRateLimitRecord const* record = native_find_rate_limit_record(ip, false);
    if (!record) {
        native_set_net_last_error("");
        return false;
    }
    if (record->window_start_ms == 0 || now - record->window_start_ms >= window_ms) {
        native_set_net_last_error("");
        return false;
    }
    native_set_net_last_error("");
    return record->count >= max_requests;
}

int64_t native_net_rate_limit_default_max_requests_impl() {
    static const int64_t configured = []() -> int64_t {
        const char* const raw = std::getenv("VJBLOG_RATE_LIMIT_MAX_REQUESTS");
        if (!raw || raw[0] == '\0') return 100;
        uint64_t value = 0;
        for (const unsigned char character : std::string(raw)) {
            if (character < '0' || character > '9') return 100;
            constexpr uint64_t max_value =
                static_cast<uint64_t>(INT64_MAX);
            if (value > (max_value - static_cast<uint64_t>(character - '0')) / 10) {
                return 100;
            }
            value = value * 10 + static_cast<uint64_t>(character - '0');
        }
        return value > 0 ? static_cast<int64_t>(value) : 100;
    }();
    return configured;
}

int64_t native_net_rate_limit_reset_impl(const VjNativeString* ip) {
    if (!ip || ip->length <= 0) {
        return 0;
    }

    int64_t const now = native_now_ms();
    NativeRateLimitRecord const* record = native_find_rate_limit_record(ip, false);
    if (!record) {
        return 0;
    }
    int64_t const elapsed = now - record->window_start_ms;
    int64_t const remaining = record->window_ms - elapsed;
    return remaining > 0 ? remaining : 0;
}

int64_t native_net_rate_limit_check_request_impl(int64_t request_bits, int64_t window_ms,
                                                 int64_t max_requests) {
    if (window_ms <= 0 || max_requests <= 0) return 0;
    std::string key;
    if (!native_rate_limit_request_key(request_bits, &key)) return 0;
    int64_t const now = native_now_ms();
    auto& rate_limits = native_rate_limits();
    NativeRateLimitRecord& record = rate_limits[key];
    if (record.window_start_ms == 0 || now - record.window_start_ms >= window_ms ||
        record.window_ms != window_ms) {
        record.window_start_ms = now;
        record.window_ms = window_ms;
        record.count = 0;
    }
    if (record.count < max_requests) record.count++;
    native_set_net_last_error("");
    int64_t const remaining = max_requests - record.count;
    return remaining >= 0 ? remaining : 0;
}

bool native_net_rate_limit_exceeded_request_impl(int64_t request_bits, int64_t window_ms,
                                                 int64_t max_requests) {
    if (window_ms <= 0 || max_requests <= 0) return false;
    std::string key;
    if (!native_rate_limit_request_key(request_bits, &key)) return false;
    int64_t const now = native_now_ms();
    auto const& rate_limits = native_rate_limits();
    auto const it = rate_limits.find(key);
    if (it == rate_limits.end()) {
        native_set_net_last_error("");
        return false;
    }
    NativeRateLimitRecord const& record = it->second;
    if (record.window_start_ms == 0 || now - record.window_start_ms >= window_ms) {
        native_set_net_last_error("");
        return false;
    }
    native_set_net_last_error("");
    return record.count >= max_requests;
}

int64_t native_net_rate_limit_reset_request_impl(int64_t request_bits) {
    std::string key;
    if (!native_rate_limit_request_key(request_bits, &key)) return 0;
    int64_t const now = native_now_ms();
    auto const& rate_limits = native_rate_limits();
    auto const it = rate_limits.find(key);
    if (it == rate_limits.end()) return 0;
    NativeRateLimitRecord const& record = it->second;
    int64_t const elapsed = now - record.window_start_ms;
    int64_t const remaining = record.window_ms - elapsed;
    return remaining > 0 ? remaining : 0;
}

#ifdef VJ_HAS_LIBUV
// zlib's ABI typedefs and constants are conditionally supplied by the
// platform package; clang-tidy's include ownership model cannot resolve all
// supported package layouts here.
// NOLINTBEGIN(misc-include-cleaner)
static int native_normalize_gzip_level(int64_t level) {
    if (level < 0) {
        return Z_DEFAULT_COMPRESSION;
    }
    if (level > 9) {
        return 9;
    }
    return (int)level;
}

static bool native_gzip_compress(const char* body, size_t body_len, int64_t level,
                                 std::string& out) {
    const char* src = body ? body : "";
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    int const init = deflateInit2(&stream, native_normalize_gzip_level(level), Z_DEFLATED,
                                  MAX_WBITS + 16, 8, Z_DEFAULT_STRATEGY);
    if (init != Z_OK) {
        return false;
    }

    uLong const bound = deflateBound(&stream, (uLong)body_len);
    std::vector<unsigned char> buffer(bound);
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(src));
    stream.avail_in = (uInt)body_len;
    stream.next_out = buffer.data();
    stream.avail_out = (uInt)buffer.size();

    int const result = deflate(&stream, Z_FINISH);
    if (result != Z_STREAM_END) {
        deflateEnd(&stream);
        return false;
    }

    out.assign(reinterpret_cast<const char*>(buffer.data()), stream.total_out);
    deflateEnd(&stream);
    return true;
}
// NOLINTEND(misc-include-cleaner)
#endif

static bool native_net_server_reply_gzip_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                              const VjNativeString* headers,
                                              const VjNativeString* body, int64_t gzip_level,
                                              bool suppress_response_body) {
#ifdef VJ_HAS_LIBUV
    if (!native_begin_response_commit(server_id, conn_id)) {
        return false;
    }

    const char* body_ptr = body ? body->chars : "";
    const size_t body_len = body ? (size_t)body->length : 0;
    std::string compressed;
    if (!native_gzip_compress(body_ptr, body_len, gzip_level, compressed)) {
        native_set_net_last_error("native server reply gzip failed: compression failed");
        native_finish_response_commit(server_id, conn_id, false);
        return false;
    }

    char* headers_c = native_duplicate_slice(headers);
    std::string gzip_headers = headers_c ? headers_c : "";
    vj_heap_free(headers_c);
    gzip_headers += "Content-Encoding: gzip\r\n";
    gzip_headers += "Vary: Accept-Encoding\r\n";

    bool const transport_ok = vj_backend_server_reply_bytes(
        (int)server_id, (uint64_t)conn_id, (int)status, gzip_headers.c_str(), compressed.data(),
        compressed.size(), nullptr);
    if (!transport_ok) {
        char* err = vj_backend_http_last_error();
        native_set_net_last_error(err ? err : "HTTP server reply failed");
        vj_heap_free(err);
        native_finish_response_commit(server_id, conn_id, false);
        return false;
    }
    (void)transport_ok;

    VjNativeString* header_value = native_make_string_impl(gzip_headers.c_str(), gzip_headers.size());
    VjNativeString* body_value = native_make_string_impl(compressed.data(), compressed.size());
    native_set_response_payload(server_id, conn_id, status, header_value,
                                suppress_response_body ? nullptr : body_value);
    vj_heap_free(header_value);
    vj_heap_free(body_value);
    native_finish_response_commit(server_id, conn_id, true);
    return true;
#else
    (void)gzip_level;
    return native_net_server_reply_impl(server_id, conn_id, status, headers, body,
                                        suppress_response_body);
#endif
}

bool native_net_server_reply_gzip_impl(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body,
                              int64_t gzip_level) {
    return native_net_server_reply_gzip_impl(server_id, conn_id, status, headers, body,
                                             gzip_level, false);
}

bool native_net_server_reply_gzip_head_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                   const VjNativeString* headers, const VjNativeString* body,
                                   int64_t gzip_level) {
    return native_net_server_reply_gzip_impl(server_id, conn_id, status, headers, body,
                                             gzip_level, true);
}

bool native_net_response_sent_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    return slot >= 0 && native_http_worker_state().response_sent[slot].state ==
                             VjHttpResponseState::committed;
}

bool native_net_response_reset_impl(int64_t server_id, int64_t conn_id) {
    auto reset_response_state = [&](NativeHttpWorkerState& worker_state) {
        int sent_slot = -1;
        auto& response_sent = worker_state.response_sent;
        for (size_t index = 0; index < response_sent.size(); ++index) {
            if (response_sent[index].in_use &&
                response_sent[index].server_id == server_id &&
                response_sent[index].conn_id == conn_id) {
                sent_slot = static_cast<int>(index);
                break;
            }
        }
        if (sent_slot < 0) return;
        vj_heap_free(response_sent[sent_slot].headers);
        vj_heap_free(response_sent[sent_slot].body);
        response_sent[sent_slot].in_use = false;
        response_sent[sent_slot].state = VjHttpResponseState::ready;
        response_sent[sent_slot].status = 0;
        response_sent[sent_slot].headers = nullptr;
        response_sent[sent_slot].body = nullptr;
        response_sent[sent_slot].header_len = 0;
        response_sent[sent_slot].body_len = 0;
    };
    NativeHttpWorkerState& active_state = native_http_worker_state();
    reset_response_state(active_state);
    // An async continuation resumes after the request callback has returned,
    // so its response state is held by the owner default state rather than
    // the callback-local worker state. Keep both owner views synchronized at
    // the request boundary; otherwise a keep-alive connection can retain the
    // previous request's committed bit and reject the next response.
    NativeHttpWorkerState& default_state = native_default_http_worker_state();
    if (&default_state != &active_state) reset_response_state(default_state);
    int const err_slot = native_find_middleware_error_slot(server_id, conn_id, false);
    if (err_slot >= 0) {
        auto& middleware_errors = native_http_worker_state().middleware_errors;
        memset(&middleware_errors[err_slot], 0, sizeof(middleware_errors[err_slot]));
        middleware_errors[err_slot].in_use = false;
    }
    native_set_net_last_error("");
    return true;
}

bool native_net_response_mark_sent_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    if (slot < 0) {
        native_set_net_last_error("native response mark sent failed: unknown response state");
        return false;
    }
    NativeResponseSentEntry* record = &native_http_worker_state().response_sent[slot];
    if (record->state != VjHttpResponseState::ready) {
        native_set_net_last_error("native response mark sent failed: response is not ready");
        return false;
    }
    record->state = VjHttpResponseState::committed;
    native_set_net_last_error("");
    return true;
}

int64_t native_net_response_state_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    if (slot < 0) {
        return static_cast<int64_t>(VjHttpResponseState::invalid);
    }
    return static_cast<int64_t>(native_http_worker_state().response_sent[slot].state);
}

VjNativeString* native_net_response_headers_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    auto& response_sent = native_http_worker_state().response_sent;
    if (slot < 0 || !response_sent[slot].in_use || !response_sent[slot].headers) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_impl(response_sent[slot].headers,
                             (int64_t)response_sent[slot].header_len);
}

VjNativeString* native_net_response_body_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    auto& response_sent = native_http_worker_state().response_sent;
    if (slot < 0 || !response_sent[slot].in_use || !response_sent[slot].body) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_impl(response_sent[slot].body,
                             (int64_t)response_sent[slot].body_len);
}

int64_t native_net_response_status_impl(int64_t server_id, int64_t conn_id) {
    int const slot = native_find_response_sent_slot(server_id, conn_id, false);
    auto& response_sent = native_http_worker_state().response_sent;
    if (slot < 0 || !response_sent[slot].in_use) {
        return 0;
    }
    return response_sent[slot].status;
}


}  // namespace vj::runtime

namespace vj::runtime {

bool native_net_prepare_restored_route_plan_impl(const char* application_global) {
    return native_net_prepare_restored_route_plan_internal(application_global);
}

bool native_net_take_prepared_route_plan_impl(void* owner_vm, void* route_plan_out) {
    return native_net_take_prepared_route_plan_internal(owner_vm, route_plan_out);
}

}  // namespace vj::runtime
