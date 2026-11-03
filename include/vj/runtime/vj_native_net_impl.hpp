#pragma once

#include <string>

#include <stddef.h>
#include <stdint.h>

#include "vj/runtime/vj_http_execution_frame.hpp"

struct VjPendingRequest;
using VjNativeNetRequestCallback = void (*)(void* opaque, VjPendingRequest* request);
using VjNativeNetValueOwnershipProvider = bool (*)(int64_t value_bits);

struct VjNativeString;

namespace vj::runtime {

// Runtime-owned HTTP route execution may be loaded into either a native
// executable or the VM host.  The VM host must provide its already-created
// libuv realm here; otherwise the runtime archive would silently create a
// second server registry and could not see a listener created by `vj run`.
// The table is process-owned and remains valid until the host shuts down.
struct NativeNetHostBackend {
    bool (*set_request_callback)(int server_id, VjNativeNetRequestCallback callback,
                                 void* opaque);
    int (*server_poll)(int server_id, int timeout_ms, VjPendingRequest* request);
    void (*pending_request_release)(VjPendingRequest* request);
    bool (*reply_bytes)(int server_id, uint64_t connection_id, int status,
                        const char* headers, const char* body, size_t body_len,
                        const char* content_type);
    bool (*reply_owned_raw)(int server_id, uint64_t connection_id, int status,
                            const char* headers, size_t headers_size,
                            std::string&& body);
    bool (*server_stop)(int server_id);
    void (*register_linked_introspection_metadata)();
    uint32_t (*type_id_by_name)(const char* name, const char* module_name);
    uint64_t (*type_metadata_generation)();
    bool (*object_get_field)(int64_t object_bits, int64_t field_index,
                             int64_t* value_bits);
    bool (*array_length)(int64_t array_bits, int64_t* length);
    bool (*array_get_at)(int64_t array_bits, int64_t index, int64_t* value_bits);
    // Host-owned global lookup used by prepared restore. Native runtime code
    // must not link back to the VM implementation to inspect application state.
    bool (*get_global)(const char* name, uint64_t* value_bits);
    // The transport callback may run after the owner VM's TLS has been left.
    // Hosts therefore publish the owner explicitly for managed frame entry.
    void* (*owner_vm)();
    bool (*response_sent)(int server_id, uint64_t connection_id);
    // Reset VM-owned per-request middleware/response state when the integrated
    // listener delivers a new request without passing through server_poll.
    bool (*reset_request_state)(int server_id, uint64_t connection_id);
    // Install the native request-scope ownership predicate directly into the
    // VM module that owns public host-call validation.
    void (*set_value_ownership_provider)(VjNativeNetValueOwnershipProvider provider);
};

void native_net_set_host_backend_impl(const NativeNetHostBackend* backend);
const NativeNetHostBackend* native_net_host_backend_impl();
bool native_net_prepare_restored_route_plan_impl(const char* application_global);
bool native_net_take_prepared_route_plan_impl(void* owner_vm, void* route_plan_out);


VjNativeString* native_net_http_get_impl(const VjNativeString* url);
VjNativeString* native_net_http_get_checked_impl(const VjNativeString* url);
VjNativeString* native_net_http_get_checked_with_timeout_impl(const VjNativeString* url,
                                                              int64_t timeout_ms);
VjNativeString* native_net_http_get_checked_with_cancellation_impl(
    const VjNativeString* url, uint64_t cancellation_token);
VjNativeString* native_net_http_post_impl(const VjNativeString* url, const VjNativeString* body,
                                          const VjNativeString* content_type);
VjNativeString* native_net_http_post_checked_impl(const VjNativeString* url,
                                                  const VjNativeString* body,
                                                  const VjNativeString* content_type);
VjNativeString* native_net_http_post_checked_with_timeout_impl(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, int64_t timeout_ms);
VjNativeString* native_net_http_post_checked_with_cancellation_impl(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, uint64_t cancellation_token);
VjNativeString* native_net_http_request_checked_impl(const VjNativeString* method,
                                                      const VjNativeString* url,
                                                      const VjNativeString* headers,
                                                      const VjNativeString* body);
VjNativeString* native_net_http_request_checked_with_timeout_impl(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    int64_t timeout_ms);
VjNativeString* native_net_http_request_checked_with_cancellation_impl(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    uint64_t cancellation_token);
VjNativeString* native_net_http_request_impl(const VjNativeString* method,
                                             const VjNativeString* url,
                                             const VjNativeString* headers,
                                             const VjNativeString* body);
int64_t native_net_http_status_impl(const VjNativeString* url);
int64_t native_net_http_status_checked_impl(const VjNativeString* url);
int64_t native_net_http_status_checked_with_timeout_impl(const VjNativeString* url,
                                                        int64_t timeout_ms);
int64_t native_net_http_status_checked_with_cancellation_impl(
    const VjNativeString* url, uint64_t cancellation_token);
int64_t native_net_listen_impl(const VjNativeString* url);
VjNativeString* native_net_server_poll_impl(int64_t server_id, int64_t timeout_ms);
int64_t native_net_server_poll_value_impl(int64_t server_id, int64_t timeout_ms);
int64_t native_net_server_poll_request_impl(int64_t server_id, int64_t timeout_ms);
int64_t native_net_promote_http_request_impl(int64_t request_bits);
int64_t native_net_promote_http_response_impl(int64_t response_bits,
                                              int64_t request_bits);
int64_t native_net_response_frame_for_request_impl(int64_t server_id, int64_t conn_id,
                                                   int64_t request_bits);
int64_t native_net_response_frame_for_request_with_headers_impl(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const VjNativeString* header_lines);
int64_t native_net_response_frame_for_request_with_header_text_impl(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const char* header_lines, size_t header_length);
int64_t native_net_request_frame_with_middleware_context_impl(
    int64_t request_bits, int64_t method_bits, int64_t middleware_path_bits);
int64_t native_net_request_frame_with_route_context_impl(
    int64_t request_bits, int64_t method_bits, int64_t base_url_bits,
    int64_t route_path_bits, int64_t direct_bits);
int64_t native_net_response_frame_with_request_context_impl(
    int64_t response_bits, int64_t request_bits);
int64_t native_net_response_frame_clone_with_api_headers_impl(
    int64_t response_bits, int64_t request_id_bits);
int64_t native_net_response_frame_clone_with_status_impl(
    int64_t response_bits, int64_t status);
int64_t native_net_response_frame_clone_with_header_impl(
    int64_t response_bits, int64_t name_bits, int64_t value_bits);
int64_t native_net_response_frame_reply_json_impl(int64_t response_bits, int64_t body_bits,
                                                  int64_t suppress_response_body);
int64_t native_net_response_frame_reply_json_with_api_headers_impl(
    int64_t response_bits, int64_t body_bits);
bool native_net_server_run_native_workers_impl(int64_t server_id, int64_t app_bits,
                                               int64_t handler_bits, int64_t worker_count);
VjNativeString* native_net_http_frame_method_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
VjNativeString* native_net_http_frame_path_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
VjNativeString* native_net_http_frame_header_impl(
    const vj::runtime::VjHttpRequestFrame* frame, const VjNativeString* name);
bool native_net_http_frame_header_has_trimmed_text_impl(
    const vj::runtime::VjHttpRequestFrame* frame, const VjNativeString* name);
bool native_net_http_frame_header_equals_impl(
    const vj::runtime::VjHttpRequestFrame* frame, const char* name, int64_t name_len,
    const char* expected, int64_t expected_len);
VjNativeString* native_net_http_frame_body_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
int64_t native_net_http_frame_body_length_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
bool native_net_http_frame_secure_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
bool native_net_http_frame_hostname_equals_impl(
    const vj::runtime::VjHttpRequestFrame* frame, const char* expected,
    int64_t expected_len);
bool native_net_http_frame_hostname_is_local_impl(
    const vj::runtime::VjHttpRequestFrame* frame);
bool native_net_http_response_text_impl(
    vj::runtime::VjHttpResponseSink* sink, int64_t status,
    const VjNativeString* headers, const VjNativeString* body);
bool native_net_http_response_static_impl(
    vj::runtime::VjHttpResponseSink* sink, int64_t status,
    const char* headers, size_t headers_len, const char* body, size_t body_len);
bool native_net_http_response_frame_path_text_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len);
bool native_net_http_response_frame_header_text_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len, const char* name,
    size_t name_len);
bool native_net_http_response_frame_body_json_string_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len, const char* body_key,
    size_t body_key_len, const char* prefix, size_t prefix_len, const char* suffix,
    size_t suffix_len);
bool native_net_http_response_frame_tail_param_json_string_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len, const char* prefix,
    size_t prefix_len, const char* suffix, size_t suffix_len);
bool native_net_http_response_frame_json_plan_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, size_t field_count);
bool native_net_http_response_frame_json_plan_with_api_headers_impl(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, size_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, size_t field_count);
enum class NativeHttpAutoHandlerKind : uint8_t {
    generic = 0,
    tail_param_json_string = 1,
};

struct NativeHttpAutoHandler {
    // The compiler has already authenticated the ordinary handler ABI when it
    // emits this registration. Keep the exact target for deoptimization;
    // AOT-local symbols are not guaranteed to be discoverable through dlsym.
    void* ordinary_handler = nullptr;
    void* frame_handler = nullptr;
    NativeHttpAutoHandlerKind kind = NativeHttpAutoHandlerKind::generic;
    std::string tail_param_name;
    // The sidecar is valid only for the Request frame shape it was compiled
    // against. Zero means registration could not authenticate the metadata.
    uint32_t request_shape_id = 0;
};

void native_net_register_http_auto_handler_impl(void* ordinary_handler,
                                                void* frame_handler,
                                                int64_t kind,
                                                const char* tail_param_name,
                                                size_t tail_param_name_len);
NativeHttpAutoHandler native_net_find_http_auto_handler_impl(int64_t handler_bits);
void native_net_register_http_closure_frame_handler_impl(void* closure_target);
void* native_net_find_http_closure_frame_handler_target_impl(int64_t handler_bits);
uint64_t native_net_http_auto_handler_generation_impl();
bool native_net_http_route_plan_generation_stale_impl(
    bool generation_tracked, uint64_t auto_handler_generation,
    uint64_t type_metadata_generation);

struct NativeHttpMiddlewareHandler {
    void* frame_handler = nullptr;
    void* error_frame_handler = nullptr;
    VjHttpMiddlewareDecision static_decision = VjHttpMiddlewareDecision::invalid;
    int64_t error_status = 500;
    std::string error_message;
    uint32_t request_shape_id = 0;
};

void native_net_register_http_middleware_handler_impl(
    void* ordinary_handler, void* frame_handler, int64_t decision,
    int64_t error_status, const char* error_message, size_t error_message_len);
void native_net_register_http_error_handler_impl(
    void* ordinary_handler, void* error_frame_handler);
NativeHttpMiddlewareHandler native_net_find_http_middleware_handler_impl(
    int64_t handler_bits);
void native_net_stage_poll_body_impl(int server_id, uint64_t conn_id, const char* body,
                                     size_t body_len);
VjNativeString* native_net_take_poll_body_impl(int64_t server_id, int64_t conn_id);
bool native_net_server_reply_public_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                         const VjNativeString* headers,
                                         const VjNativeString* body);
bool native_net_server_reply_head_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                       const VjNativeString* headers,
                                       const VjNativeString* body);
bool native_net_server_reply_json_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                       const VjNativeString* headers, int64_t body_bits,
                                       bool suppress_response_body);
VjNativeString* native_net_get_header_impl(const VjNativeString* event_json,
                                           const VjNativeString* name);
bool native_net_server_stop_impl(int64_t server_id);
// Flush opt-in HTTP percentile diagnostics at the application shutdown
// boundary, including signal-driven server teardown where no individual
// listener stop callback is guaranteed to run.
void native_net_http_profile_flush_impl();
VjNativeString* native_net_last_error_impl(void);
bool native_net_ws_send_impl(int64_t server_id, int64_t conn_id, const VjNativeString* data);
bool native_net_serve_dir_impl(int64_t server_id, int64_t conn_id,
                               const VjNativeString* uri_prefix,
                               const VjNativeString* dir_path);
VjNativeString* native_net_url_parse_impl(const VjNativeString* url);
VjNativeString* native_net_encode_url_impl(const VjNativeString* value);
VjNativeString* native_net_decode_url_impl(const VjNativeString* value);
int64_t native_net_tcp_connect_impl(const VjNativeString* url);
bool native_net_tcp_send_impl(int64_t conn_id, const VjNativeString* data);
VjNativeString* native_net_tcp_recv_impl(int64_t conn_id, int64_t timeout_ms);
bool native_net_tcp_close_impl(int64_t conn_id);
bool native_net_set_keepalive_impl(int64_t enabled);
bool native_net_set_keepalive_timeout_impl(int64_t timeout_ms);
VjNativeString* native_net_pool_stats_impl(void);
bool native_net_init_tls_impl(const VjNativeString* cert, const VjNativeString* key);
int64_t native_net_listen_tls_impl(const VjNativeString* url);
int64_t native_net_create_redirect_impl(const VjNativeString* http_url,
                                        const VjNativeString* https_url);
int64_t native_net_rate_limit_check_impl(const VjNativeString* ip, int64_t window_ms,
                                         int64_t max_requests);
bool native_net_rate_limit_exceeded_impl(const VjNativeString* ip, int64_t window_ms,
                                         int64_t max_requests);
int64_t native_net_rate_limit_default_max_requests_impl();
int64_t native_net_rate_limit_reset_impl(const VjNativeString* ip);
int64_t native_net_rate_limit_check_request_impl(int64_t request_bits, int64_t window_ms,
                                                 int64_t max_requests);
bool native_net_rate_limit_exceeded_request_impl(int64_t request_bits, int64_t window_ms,
                                                 int64_t max_requests);
int64_t native_net_rate_limit_reset_request_impl(int64_t request_bits);
bool native_net_server_reply_gzip_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                       const VjNativeString* headers,
                                       const VjNativeString* body, int64_t gzip_level);
bool native_net_server_reply_gzip_head_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                            const VjNativeString* headers,
                                            const VjNativeString* body, int64_t gzip_level);
bool native_net_response_sent_impl(int64_t server_id, int64_t conn_id);
bool native_net_response_reset_impl(int64_t server_id, int64_t conn_id);
bool native_net_response_mark_sent_impl(int64_t server_id, int64_t conn_id);
int64_t native_net_response_state_impl(int64_t server_id, int64_t conn_id);
VjNativeString* native_net_response_headers_impl(int64_t server_id, int64_t conn_id);
VjNativeString* native_net_response_body_impl(int64_t server_id, int64_t conn_id);
int64_t native_net_response_status_impl(int64_t server_id, int64_t conn_id);
bool native_mw_error_raise_parts_impl(int64_t server_id, int64_t conn_id, int64_t status,
                                      const VjNativeString* message,
                                      const VjNativeString* code, int64_t details_bits);
bool native_mw_error_has_impl(int64_t server_id, int64_t conn_id);
int64_t native_mw_error_status_impl(int64_t server_id, int64_t conn_id);
VjNativeString* native_mw_error_message_impl(int64_t server_id, int64_t conn_id);
VjNativeString* native_mw_error_code_impl(int64_t server_id, int64_t conn_id);
int64_t native_mw_error_details_impl(int64_t server_id, int64_t conn_id);
bool native_mw_error_clear_impl(int64_t server_id, int64_t conn_id);

}  // namespace vj::runtime
