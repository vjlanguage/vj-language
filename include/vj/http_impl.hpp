#pragma once

#include "vj/http.hpp"

namespace vj::stdlib {

VjHttpHeaders* vj_http_headers_new_impl(void);
void vj_http_headers_free_impl(VjHttpHeaders* headers);
bool vj_http_headers_set_impl(VjHttpHeaders* headers, const char* name, const char* value);
const char* vj_http_headers_get_impl(const VjHttpHeaders* headers, const char* name);
bool vj_http_headers_has_impl(const VjHttpHeaders* headers, const char* name);
bool vj_http_headers_remove_impl(VjHttpHeaders* headers, const char* name);

VjUrl* vj_url_parse_impl(const char* url);
void vj_url_free_impl(VjUrl* url);
char* vj_url_build_impl(const VjUrl* url);
char* vj_url_encode_impl(const char* str);
char* vj_url_decode_impl(const char* str);

VjQueryParams* vj_query_parse_impl(const char* query);
void vj_query_free_impl(VjQueryParams* params);
const char* vj_query_get_impl(const VjQueryParams* params, const char* key);
bool vj_query_set_impl(VjQueryParams* params, const char* key, const char* value);
char* vj_query_build_impl(const VjQueryParams* params);

VjHttpRequest* vj_http_request_new_impl(VjHttpMethod method, const char* url);
void vj_http_request_free_impl(VjHttpRequest* request);
bool vj_http_request_set_body_impl(VjHttpRequest* request, const char* body, size_t len);
bool vj_http_request_set_body_string_impl(VjHttpRequest* request, const char* body);

VjHttpResponse* vj_http_response_new_impl(void);
void vj_http_response_free_impl(VjHttpResponse* response);
const char* vj_http_response_body_string_impl(const VjHttpResponse* response);

VjHttpServer* vj_http_server_new_impl(void);
void vj_http_server_free_impl(VjHttpServer* server);
bool vj_http_server_route_impl(VjHttpServer* server, VjHttpMethod method, const char* pattern,
                               VjHttpHandler handler);
bool vj_http_server_listen_impl(VjHttpServer* server, const char* host, int port);
void vj_http_server_stop_impl(VjHttpServer* server);
char* vj_http_server_process_impl(VjHttpServer* server, const char* raw_request);

void vj_server_response_status_impl(VjServerResponse* response, int code);
void vj_server_response_header_impl(VjServerResponse* response, const char* name, const char* value);
void vj_server_response_body_impl(VjServerResponse* response, const char* body);
void vj_server_response_json_impl(VjServerResponse* response, const char* json);
void vj_server_response_html_impl(VjServerResponse* response, const char* html);

const char* vj_http_method_name_impl(VjHttpMethod method);
VjHttpMethod vj_http_method_parse_impl(const char* str);
const char* vj_http_status_text_impl(int code);

} // namespace vj::stdlib
