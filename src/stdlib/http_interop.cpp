#include "vj/http_impl.hpp"

VjHttpHeaders* vj_http_headers_new(void) { return vj::stdlib::vj_http_headers_new_impl(); }
void vj_http_headers_free(VjHttpHeaders* headers) { vj::stdlib::vj_http_headers_free_impl(headers); }
bool vj_http_headers_set(VjHttpHeaders* headers, const char* name, const char* value) {
    return vj::stdlib::vj_http_headers_set_impl(headers, name, value);
}
const char* vj_http_headers_get(const VjHttpHeaders* headers, const char* name) {
    return vj::stdlib::vj_http_headers_get_impl(headers, name);
}
bool vj_http_headers_has(const VjHttpHeaders* headers, const char* name) {
    return vj::stdlib::vj_http_headers_has_impl(headers, name);
}
bool vj_http_headers_remove(VjHttpHeaders* headers, const char* name) {
    return vj::stdlib::vj_http_headers_remove_impl(headers, name);
}

VjUrl* vj_url_parse(const char* url) { return vj::stdlib::vj_url_parse_impl(url); }
void vj_url_free(VjUrl* url) { vj::stdlib::vj_url_free_impl(url); }
char* vj_url_build(const VjUrl* url) { return vj::stdlib::vj_url_build_impl(url); }
char* vj_url_encode(const char* str) { return vj::stdlib::vj_url_encode_impl(str); }
char* vj_url_decode(const char* str) { return vj::stdlib::vj_url_decode_impl(str); }

VjQueryParams* vj_query_parse(const char* query) { return vj::stdlib::vj_query_parse_impl(query); }
void vj_query_free(VjQueryParams* params) { vj::stdlib::vj_query_free_impl(params); }
const char* vj_query_get(const VjQueryParams* params, const char* key) {
    return vj::stdlib::vj_query_get_impl(params, key);
}
bool vj_query_set(VjQueryParams* params, const char* key, const char* value) {
    return vj::stdlib::vj_query_set_impl(params, key, value);
}
char* vj_query_build(const VjQueryParams* params) { return vj::stdlib::vj_query_build_impl(params); }

VjHttpRequest* vj_http_request_new(VjHttpMethod method, const char* url) {
    return vj::stdlib::vj_http_request_new_impl(method, url);
}
void vj_http_request_free(VjHttpRequest* request) {
    vj::stdlib::vj_http_request_free_impl(request);
}
bool vj_http_request_set_body(VjHttpRequest* request, const char* body, size_t len) {
    return vj::stdlib::vj_http_request_set_body_impl(request, body, len);
}
bool vj_http_request_set_body_string(VjHttpRequest* request, const char* body) {
    return vj::stdlib::vj_http_request_set_body_string_impl(request, body);
}

VjHttpResponse* vj_http_response_new(void) { return vj::stdlib::vj_http_response_new_impl(); }
void vj_http_response_free(VjHttpResponse* response) {
    vj::stdlib::vj_http_response_free_impl(response);
}
const char* vj_http_response_body_string(const VjHttpResponse* response) {
    return vj::stdlib::vj_http_response_body_string_impl(response);
}

VjHttpServer* vj_http_server_new(void) { return vj::stdlib::vj_http_server_new_impl(); }
void vj_http_server_free(VjHttpServer* server) { vj::stdlib::vj_http_server_free_impl(server); }
bool vj_http_server_route(VjHttpServer* server, VjHttpMethod method, const char* pattern,
                          VjHttpHandler* handler) {
    return vj::stdlib::vj_http_server_route_impl(server, method, pattern, handler);
}
bool vj_http_server_listen(VjHttpServer* server, const char* host, int port) {
    return vj::stdlib::vj_http_server_listen_impl(server, host, port);
}
void vj_http_server_stop(VjHttpServer* server) { vj::stdlib::vj_http_server_stop_impl(server); }
char* vj_http_server_process(VjHttpServer* server, const char* raw_request) {
    return vj::stdlib::vj_http_server_process_impl(server, raw_request);
}

void vj_server_response_status(VjServerResponse* response, int code) {
    vj::stdlib::vj_server_response_status_impl(response, code);
}
void vj_server_response_header(VjServerResponse* response, const char* name, const char* value) {
    vj::stdlib::vj_server_response_header_impl(response, name, value);
}
void vj_server_response_body(VjServerResponse* response, const char* body) {
    vj::stdlib::vj_server_response_body_impl(response, body);
}
void vj_server_response_json(VjServerResponse* response, const char* json) {
    vj::stdlib::vj_server_response_json_impl(response, json);
}
void vj_server_response_html(VjServerResponse* response, const char* html) {
    vj::stdlib::vj_server_response_html_impl(response, html);
}

const char* vj_http_method_name(VjHttpMethod method) {
    return vj::stdlib::vj_http_method_name_impl(method);
}
VjHttpMethod vj_http_method_parse(const char* str) {
    return vj::stdlib::vj_http_method_parse_impl(str);
}
const char* vj_http_status_text(int code) {
    return vj::stdlib::vj_http_status_text_impl(code);
}
