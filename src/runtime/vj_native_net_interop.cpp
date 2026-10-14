/** @file vj_native_net_interop.cpp */
#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/runtime_shutdown.hpp"

extern "C" {
VjNativeString* vj_rt_http_request_frame_get_param(int64_t request_bits,
                                                    const VjNativeString* name,
                                                    int64_t type_id);

void vj_net_set_host_backend(const vj::runtime::NativeNetHostBackend* backend) {
    vj::runtime::native_net_set_host_backend_impl(backend);
}

void vj_net_register_http_error_handler(void* ordinary_handler,
                                        void* error_frame_handler) {
    vj::runtime::native_net_register_http_error_handler_impl(
        ordinary_handler, error_frame_handler);
}

VjNativeString* vj_net_http_get(const VjNativeString* url) {
    return vj::runtime::native_net_http_get_impl(url);
}
VjNativeString* vj_net_http_get_checked(const VjNativeString* url) {
    return vj::runtime::native_net_http_get_checked_impl(url);
}
VjNativeString* vj_net_http_get_checked_with_timeout(const VjNativeString* url,
                                                     int64_t timeout_ms) {
    return vj::runtime::native_net_http_get_checked_with_timeout_impl(url, timeout_ms);
}
VjNativeString* vj_net_http_get_checked_with_cancellation(
    const VjNativeString* url, uint64_t cancellation_token) {
    return vj::runtime::native_net_http_get_checked_with_cancellation_impl(
        url, cancellation_token);
}
VjNativeString* vj_net_http_post(const VjNativeString* url, const VjNativeString* body,
                                 const VjNativeString* content_type) {
    return vj::runtime::native_net_http_post_impl(url, body, content_type);
}
VjNativeString* vj_net_http_post_checked(const VjNativeString* url, const VjNativeString* body,
                                         const VjNativeString* content_type) {
    return vj::runtime::native_net_http_post_checked_impl(url, body, content_type);
}
VjNativeString* vj_net_http_post_checked_with_timeout(const VjNativeString* url,
                                                      const VjNativeString* body,
                                                      const VjNativeString* content_type,
                                                      int64_t timeout_ms) {
    return vj::runtime::native_net_http_post_checked_with_timeout_impl(
        url, body, content_type, timeout_ms);
}
VjNativeString* vj_net_http_post_checked_with_cancellation(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, uint64_t cancellation_token) {
    return vj::runtime::native_net_http_post_checked_with_cancellation_impl(
        url, body, content_type, cancellation_token);
}
VjNativeString* vj_net_http_request_checked(const VjNativeString* method, const VjNativeString* url,
                                            const VjNativeString* headers, const VjNativeString* body) {
    return vj::runtime::native_net_http_request_checked_impl(method, url, headers, body);
}
VjNativeString* vj_net_http_request(const VjNativeString* method, const VjNativeString* url,
                                    const VjNativeString* headers, const VjNativeString* body) {
    return vj::runtime::native_net_http_request_impl(method, url, headers, body);
}
VjNativeString* vj_net_http_request_checked_with_timeout(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    int64_t timeout_ms) {
    return vj::runtime::native_net_http_request_checked_with_timeout_impl(
        method, url, headers, body, timeout_ms);
}
VjNativeString* vj_net_http_request_checked_with_cancellation(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    uint64_t cancellation_token) {
    return vj::runtime::native_net_http_request_checked_with_cancellation_impl(
        method, url, headers, body, cancellation_token);
}
int64_t vj_net_http_status(const VjNativeString* url) {
    return vj::runtime::native_net_http_status_impl(url);
}
int64_t vj_net_http_status_checked(const VjNativeString* url) {
    return vj::runtime::native_net_http_status_checked_impl(url);
}
int64_t vj_net_http_status_checked_with_timeout(const VjNativeString* url,
                                                int64_t timeout_ms) {
    return vj::runtime::native_net_http_status_checked_with_timeout_impl(url, timeout_ms);
}
int64_t vj_net_http_status_checked_with_cancellation(
    const VjNativeString* url, uint64_t cancellation_token) {
    return vj::runtime::native_net_http_status_checked_with_cancellation_impl(
        url, cancellation_token);
}
int64_t vj_net_listen(const VjNativeString* url) {
    return vj::runtime::native_net_listen_impl(url);
}
VjNativeString* vj_net_server_poll(int64_t server_id, int64_t timeout_ms) {
    return vj::runtime::native_net_server_poll_impl(server_id, timeout_ms);
}
int64_t vj_net_server_poll_value(int64_t server_id, int64_t timeout_ms) {
    return vj::runtime::native_net_server_poll_value_impl(server_id, timeout_ms);
}
int64_t vj_net_server_poll_request(int64_t server_id, int64_t timeout_ms) {
    return vj::runtime::native_net_server_poll_request_impl(server_id, timeout_ms);
}
bool vj_net_server_run_native_workers(int64_t server_id, int64_t app_bits,
                                      int64_t handler_bits, int64_t worker_count) {
    return vj::runtime::native_net_server_run_native_workers_impl(server_id, app_bits, handler_bits,
                                                                   worker_count);
}
VjNativeString* vj_net_http_frame_method(const vj::runtime::VjHttpRequestFrame* frame) {
    return vj::runtime::native_net_http_frame_method_impl(frame);
}
VjNativeString* vj_net_http_frame_path(const vj::runtime::VjHttpRequestFrame* frame) {
    return vj::runtime::native_net_http_frame_path_impl(frame);
}
VjNativeString* vj_net_http_frame_header(const vj::runtime::VjHttpRequestFrame* frame,
                                         const VjNativeString* name) {
    return vj::runtime::native_net_http_frame_header_impl(frame, name);
}
bool vj_net_http_frame_header_has_trimmed_text(
    const vj::runtime::VjHttpRequestFrame* frame, const VjNativeString* name) {
    return vj::runtime::native_net_http_frame_header_has_trimmed_text_impl(frame, name);
}
bool vj_net_http_frame_header_equals(const vj::runtime::VjHttpRequestFrame* frame,
                                     const char* name, int64_t name_len,
                                     const char* expected, int64_t expected_len) {
    if (name_len < 0 || expected_len < 0) return false;
    return vj::runtime::native_net_http_frame_header_equals_impl(
        frame, name, name_len, expected, expected_len);
}
VjNativeString* vj_net_http_frame_body(const vj::runtime::VjHttpRequestFrame* frame) {
    return vj::runtime::native_net_http_frame_body_impl(frame);
}
VjNativeString* vj_net_http_request_param(int64_t request_bits,
                                          const VjNativeString* name) {
    // Keep the native-link ABI aligned with the VM binding.  The request
    // handle is already a validated direct-frame capability at this layer;
    // the runtime object interop owns the frame/type-id validation and the
    // returned native string lifetime.
    return vj_rt_http_request_frame_get_param(request_bits, name, 0);
}
int64_t vj_net_http_frame_body_length(const vj::runtime::VjHttpRequestFrame* frame) {
    return vj::runtime::native_net_http_frame_body_length_impl(frame);
}
bool vj_net_http_frame_secure(const vj::runtime::VjHttpRequestFrame* frame) {
    return vj::runtime::native_net_http_frame_secure_impl(frame);
}
bool vj_net_http_frame_hostname_equals(const vj::runtime::VjHttpRequestFrame* frame,
                                       const char* expected, int64_t expected_len) {
    return expected_len >= 0 &&
           vj::runtime::native_net_http_frame_hostname_equals_impl(frame, expected,
                                                                    expected_len);
}
bool vj_net_http_response_text(vj::runtime::VjHttpResponseSink* sink, int64_t status,
                               const VjNativeString* headers, const VjNativeString* body) {
    return vj::runtime::native_net_http_response_text_impl(sink, status, headers, body);
}
bool vj_net_http_response_static(vj::runtime::VjHttpResponseSink* sink, int64_t status,
                                 const char* headers, int64_t headers_len,
                                 const char* body, int64_t body_len) {
    if (headers_len < 0 || body_len < 0) return false;
    return vj::runtime::native_net_http_response_static_impl(
        sink, status, headers, static_cast<size_t>(headers_len), body,
        static_cast<size_t>(body_len));
}
bool vj_net_http_response_frame_path_text(vj::runtime::VjHttpResponseSink* sink,
                                          const vj::runtime::VjHttpRequestFrame* frame,
                                          int64_t status, const char* headers,
                                          int64_t headers_len) {
    if (headers_len < 0) return false;
    return vj::runtime::native_net_http_response_frame_path_text_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len));
}
bool vj_net_http_response_frame_header_text(vj::runtime::VjHttpResponseSink* sink,
                                            const vj::runtime::VjHttpRequestFrame* frame,
                                            int64_t status, const char* headers,
                                            int64_t headers_len, const char* name,
                                            int64_t name_len) {
    if (headers_len < 0 || name_len < 0) return false;
    return vj::runtime::native_net_http_response_frame_header_text_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len), name,
        static_cast<size_t>(name_len));
}
bool vj_net_http_response_frame_body_json_string(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, int64_t headers_len, const char* body_key,
    int64_t body_key_len, const char* prefix, int64_t prefix_len, const char* suffix,
    int64_t suffix_len) {
    if (headers_len < 0 || body_key_len < 0 || prefix_len < 0 || suffix_len < 0) return false;
    return vj::runtime::native_net_http_response_frame_body_json_string_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len), body_key,
        static_cast<size_t>(body_key_len), prefix, static_cast<size_t>(prefix_len), suffix,
        static_cast<size_t>(suffix_len));
}
bool vj_net_http_response_frame_tail_param_json_string(
    vj::runtime::VjHttpResponseSink* sink, const vj::runtime::VjHttpRequestFrame* frame,
    int64_t status, const char* headers, int64_t headers_len, const char* prefix,
    int64_t prefix_len, const char* suffix, int64_t suffix_len) {
    if (headers_len < 0 || prefix_len < 0 || suffix_len < 0) return false;
    return vj::runtime::native_net_http_response_frame_tail_param_json_string_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len), prefix,
        static_cast<size_t>(prefix_len), suffix, static_cast<size_t>(suffix_len));
}
bool vj_net_http_response_frame_json_plan(
    vj::runtime::VjHttpResponseSink* sink,
    const vj::runtime::VjHttpRequestFrame* frame, int64_t status,
    const char* headers, int64_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, int64_t field_count) {
    if (headers_len < 0 || field_count < 0) return false;
    return vj::runtime::native_net_http_response_frame_json_plan_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len), fields,
        static_cast<size_t>(field_count));
}
bool vj_net_http_response_frame_json_plan_with_api_headers(
    vj::runtime::VjHttpResponseSink* sink,
    const vj::runtime::VjHttpRequestFrame* frame, int64_t status,
    const char* headers, int64_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, int64_t field_count) {
    if (headers_len < 0 || field_count < 0) return false;
    return vj::runtime::native_net_http_response_frame_json_plan_with_api_headers_impl(
        sink, frame, status, headers, static_cast<size_t>(headers_len), fields,
        static_cast<size_t>(field_count));
}
void vj_net_register_http_auto_handler(void* ordinary_handler, void* frame_handler,
                                       int64_t kind, const char* tail_param_name,
                                       int64_t tail_param_name_len) {
    if (tail_param_name_len < 0) return;
    vj::runtime::native_net_register_http_auto_handler_impl(
        ordinary_handler, frame_handler, kind, tail_param_name,
        static_cast<size_t>(tail_param_name_len));
}
void vj_net_register_http_closure_frame_handler(void* closure_target) {
    vj::runtime::native_net_register_http_closure_frame_handler_impl(closure_target);
}
void vj_net_register_http_middleware_handler(
    void* ordinary_handler, void* frame_handler, int64_t decision,
    int64_t error_status, const char* error_message, int64_t error_message_len) {
    if (error_message_len < 0) return;
    vj::runtime::native_net_register_http_middleware_handler_impl(
        ordinary_handler, frame_handler, decision, error_status, error_message,
        static_cast<size_t>(error_message_len));
}
#if !defined(VJ_NATIVE_NET_HOST)
void vj_net_stage_poll_body(int server_id, uint64_t conn_id, const char* body, size_t body_len) {
    vj::runtime::native_net_stage_poll_body_impl(server_id, conn_id, body, body_len);
}
#endif
VjNativeString* vj_net_take_poll_body(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_take_poll_body_impl(server_id, conn_id);
}
bool vj_net_server_reply(int64_t server_id, int64_t conn_id, int64_t status,
                         const VjNativeString* headers, const VjNativeString* body) {
    return vj::runtime::native_net_server_reply_public_impl(server_id, conn_id, status, headers,
                                                             body);
}
bool vj_net_server_reply_head(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body) {
    return vj::runtime::native_net_server_reply_head_impl(server_id, conn_id, status, headers,
                                                          body);
}
bool vj_net_server_reply_json(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, int64_t body_bits) {
    return vj::runtime::native_net_server_reply_json_impl(
        server_id, conn_id, status, headers, body_bits, false);
}
bool vj_net_server_reply_json_head(int64_t server_id, int64_t conn_id, int64_t status,
                                   const VjNativeString* headers, int64_t body_bits) {
    return vj::runtime::native_net_server_reply_json_impl(
        server_id, conn_id, status, headers, body_bits, true);
}
int64_t vj_net_promote_http_request(int64_t request_bits) {
    return vj::runtime::native_net_promote_http_request_impl(request_bits);
}

int64_t vj_net_promote_http_response(int64_t response_bits,
                                      int64_t request_bits) {
    return vj::runtime::native_net_promote_http_response_impl(
        response_bits, request_bits);
}
int64_t vj_net_response_frame_for_request(int64_t server_id, int64_t conn_id,
                                          int64_t request_bits) {
    return vj::runtime::native_net_response_frame_for_request_impl(
        server_id, conn_id, request_bits);
}
int64_t vj_net_response_frame_for_request_with_headers(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const VjNativeString* header_lines) {
    return vj::runtime::native_net_response_frame_for_request_with_headers_impl(
        server_id, conn_id, request_bits, header_lines);
}
int64_t vj_net_request_frame_with_middleware_context(
    int64_t request_bits, int64_t method_bits, int64_t middleware_path_bits) {
    return vj::runtime::native_net_request_frame_with_middleware_context_impl(
        request_bits, method_bits, middleware_path_bits);
}
int64_t vj_net_request_frame_with_route_context(
    int64_t request_bits, int64_t method_bits, int64_t base_url_bits,
    int64_t route_path_bits, int64_t direct_bits) {
    return vj::runtime::native_net_request_frame_with_route_context_impl(
        request_bits, method_bits, base_url_bits, route_path_bits, direct_bits);
}
int64_t vj_net_response_frame_with_request_context(
    int64_t response_bits, int64_t request_bits) {
    return vj::runtime::native_net_response_frame_with_request_context_impl(
        response_bits, request_bits);
}
int64_t vj_net_response_frame_clone_with_api_headers(
    int64_t response_bits, int64_t request_id_bits) {
    return vj::runtime::native_net_response_frame_clone_with_api_headers_impl(
        response_bits, request_id_bits);
}
int64_t vj_net_response_frame_clone_with_status(int64_t response_bits, int64_t status) {
    return vj::runtime::native_net_response_frame_clone_with_status_impl(
        response_bits, status);
}
int64_t vj_net_response_frame_clone_with_header(
    int64_t response_bits, int64_t name_bits, int64_t value_bits) {
    return vj::runtime::native_net_response_frame_clone_with_header_impl(
        response_bits, name_bits, value_bits);
}
int64_t vj_net_response_frame_reply_json(int64_t response_bits, int64_t body_bits,
                                         int64_t suppress_response_body) {
    return vj::runtime::native_net_response_frame_reply_json_impl(
        response_bits, body_bits, suppress_response_body);
}
int64_t vj_net_response_frame_reply_json_with_api_headers(
    int64_t response_bits, int64_t body_bits) {
    return vj::runtime::native_net_response_frame_reply_json_with_api_headers_impl(
        response_bits, body_bits);
}
VjNativeString* vj_net_get_header(const VjNativeString* event_json, const VjNativeString* name) {
    return vj::runtime::native_net_get_header_impl(event_json, name);
}
bool vj_net_server_stop(int64_t server_id) {
    return vj::runtime::native_net_server_stop_impl(server_id);
}
bool vj_net_shutdown_requested(void) {
    return vj_runtime_shutdown_requested();
}
VjNativeString* vj_net_last_error(void) {
    return vj::runtime::native_net_last_error_impl();
}
bool vj_net_ws_send(int64_t server_id, int64_t conn_id, const VjNativeString* data) {
    return vj::runtime::native_net_ws_send_impl(server_id, conn_id, data);
}
bool vj_net_serve_dir(int64_t server_id, int64_t conn_id, const VjNativeString* uri_prefix,
                      const VjNativeString* dir_path) {
    return vj::runtime::native_net_serve_dir_impl(server_id, conn_id, uri_prefix, dir_path);
}
VjNativeString* vj_net_url_parse(const VjNativeString* url) {
    return vj::runtime::native_net_url_parse_impl(url);
}
VjNativeString* vj_net_encode_url(const VjNativeString* value) {
    return vj::runtime::native_net_encode_url_impl(value);
}
VjNativeString* vj_net_decode_url(const VjNativeString* value) {
    return vj::runtime::native_net_decode_url_impl(value);
}
int64_t vj_net_tcp_connect(const VjNativeString* url) {
    return vj::runtime::native_net_tcp_connect_impl(url);
}
bool vj_net_tcp_send(int64_t conn_id, const VjNativeString* data) {
    return vj::runtime::native_net_tcp_send_impl(conn_id, data);
}
VjNativeString* vj_net_tcp_recv(int64_t conn_id, int64_t timeout_ms) {
    return vj::runtime::native_net_tcp_recv_impl(conn_id, timeout_ms);
}
bool vj_net_tcp_close(int64_t conn_id) {
    return vj::runtime::native_net_tcp_close_impl(conn_id);
}
bool vj_net_set_keepalive(int64_t enabled) {
    return vj::runtime::native_net_set_keepalive_impl(enabled);
}
bool vj_net_set_keepalive_timeout(int64_t timeout_ms) {
    return vj::runtime::native_net_set_keepalive_timeout_impl(timeout_ms);
}
VjNativeString* vj_net_pool_stats(void) {
    return vj::runtime::native_net_pool_stats_impl();
}
bool vj_net_init_tls(const VjNativeString* cert, const VjNativeString* key) {
    return vj::runtime::native_net_init_tls_impl(cert, key);
}
int64_t vj_net_listen_tls(const VjNativeString* url) {
    return vj::runtime::native_net_listen_tls_impl(url);
}
int64_t vj_net_create_redirect(const VjNativeString* http_url, const VjNativeString* https_url) {
    return vj::runtime::native_net_create_redirect_impl(http_url, https_url);
}
int64_t vj_net_rate_limit_check(const VjNativeString* ip, int64_t window_ms, int64_t max_requests) {
    return vj::runtime::native_net_rate_limit_check_impl(ip, window_ms, max_requests);
}
bool vj_net_rate_limit_exceeded(const VjNativeString* ip, int64_t window_ms,
                                int64_t max_requests) {
    return vj::runtime::native_net_rate_limit_exceeded_impl(ip, window_ms, max_requests);
}
int64_t vj_net_rate_limit_default_max_requests(void) {
    return vj::runtime::native_net_rate_limit_default_max_requests_impl();
}
int64_t vj_net_rate_limit_reset(const VjNativeString* ip) {
    return vj::runtime::native_net_rate_limit_reset_impl(ip);
}
int64_t vj_net_rate_limit_check_request(int64_t request_bits, int64_t window_ms,
                                        int64_t max_requests) {
    return vj::runtime::native_net_rate_limit_check_request_impl(
        request_bits, window_ms, max_requests);
}
bool vj_net_rate_limit_exceeded_request(int64_t request_bits, int64_t window_ms,
                                        int64_t max_requests) {
    return vj::runtime::native_net_rate_limit_exceeded_request_impl(
        request_bits, window_ms, max_requests);
}
int64_t vj_net_rate_limit_reset_request(int64_t request_bits) {
    return vj::runtime::native_net_rate_limit_reset_request_impl(request_bits);
}
bool vj_net_server_reply_gzip(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body,
                              int64_t gzip_level) {
    return vj::runtime::native_net_server_reply_gzip_impl(server_id, conn_id, status, headers,
                                                          body, gzip_level);
}
bool vj_net_server_reply_gzip_head(int64_t server_id, int64_t conn_id, int64_t status,
                                   const VjNativeString* headers, const VjNativeString* body,
                                   int64_t gzip_level) {
    return vj::runtime::native_net_server_reply_gzip_head_impl(server_id, conn_id, status,
                                                               headers, body, gzip_level);
}
bool vj_net_response_sent(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_sent_impl(server_id, conn_id);
}
bool vj_net_response_reset(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_reset_impl(server_id, conn_id);
}
bool vj_net_response_mark_sent(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_mark_sent_impl(server_id, conn_id);
}
int64_t vj_net_response_state(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_state_impl(server_id, conn_id);
}
VjNativeString* vj_net_response_headers(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_headers_impl(server_id, conn_id);
}
VjNativeString* vj_net_response_body(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_body_impl(server_id, conn_id);
}
int64_t vj_net_response_status(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_net_response_status_impl(server_id, conn_id);
}

}
