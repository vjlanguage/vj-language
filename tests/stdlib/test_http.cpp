/**
 * @file test_http.cpp
 * @brief Tests for HTTP client/server library
 */

#include <cstdio>
#include "test.h"
#include "vj/http.hpp"
#include "vj/http_view.hpp"

#include <cstring>
#include <cstdlib>


// ============================================================================
// URL Encoding/Decoding Tests
// ============================================================================

static void test_url_encode_simple(void) {
    char* encoded = vj_url_encode("hello");
    ASSERT(encoded != nullptr, "encoded should not be nullptr");
    ASSERT_STR_EQ("hello", encoded, "encode simple string");
    free(encoded);
}

static void test_url_encode_spaces(void) {
    char* encoded = vj_url_encode("hello world");
    ASSERT(encoded != nullptr, "encoded should not be nullptr");
    ASSERT_STR_EQ("hello%20world", encoded, "encode spaces");
    free(encoded);
}

static void test_url_encode_special(void) {
    char* encoded = vj_url_encode("a=1&b=2");
    ASSERT(encoded != nullptr, "encoded should not be nullptr");
    ASSERT_STR_EQ("a%3D1%26b%3D2", encoded, "encode special chars");
    free(encoded);
}

static void test_url_decode_simple(void) {
    char* decoded = vj_url_decode("hello");
    ASSERT(decoded != nullptr, "decoded should not be nullptr");
    ASSERT_STR_EQ("hello", decoded, "decode simple string");
    free(decoded);
}

static void test_url_decode_percent(void) {
    char* decoded = vj_url_decode("hello%20world");
    ASSERT(decoded != nullptr, "decoded should not be nullptr");
    ASSERT_STR_EQ("hello world", decoded, "decode percent encoding");
    free(decoded);
}

static void test_url_decode_plus(void) {
    char* decoded = vj_url_decode("hello+world");
    ASSERT(decoded != nullptr, "decoded should not be nullptr");
    ASSERT_STR_EQ("hello world", decoded, "decode plus as space");
    free(decoded);
}

static void test_url_decode_special(void) {
    char* decoded = vj_url_decode("a%3D1%26b%3D2");
    ASSERT(decoded != nullptr, "decoded should not be nullptr");
    ASSERT_STR_EQ("a=1&b=2", decoded, "decode special chars");
    free(decoded);
}

// ============================================================================
// URL Parsing Tests
// ============================================================================

static void test_url_parse_simple(void) {
    vj::UrlGuard url(vj_url_parse("http://example.com"));
    vj::UrlView const view(url.get());
    ASSERT(url, "url should not be nullptr");
    ASSERT_STR_EQ("http", view.scheme(), "scheme should be http");
    ASSERT_STR_EQ("example.com", view.host(), "host should match");
    ASSERT(view.port() == 80, "port should be 80");
    ASSERT_STR_EQ("/", view.path(), "path should be /");
}

static void test_url_parse_with_port(void) {
    VjUrl* url = vj_url_parse("http://example.com:8080/api");
    ASSERT(url != nullptr, "url should not be nullptr");
    ASSERT_STR_EQ("http", url->scheme, "scheme should be http");
    ASSERT_STR_EQ("example.com", url->host, "host should match");
    ASSERT(url->port == 8080, "port should be 8080");
    ASSERT_STR_EQ("/api", url->path, "path should match");
    vj_url_free(url);
}

static void test_url_parse_https(void) {
    VjUrl* url = vj_url_parse("https://secure.example.com/path");
    ASSERT(url != nullptr, "url should not be nullptr");
    ASSERT_STR_EQ("https", url->scheme, "scheme should be https");
    ASSERT_STR_EQ("secure.example.com", url->host, "host should match");
    ASSERT(url->port == 443, "port should be 443");
    ASSERT_STR_EQ("/path", url->path, "path should match");
    vj_url_free(url);
}

static void test_url_parse_query(void) {
    VjUrl* url = vj_url_parse("http://example.com/search?q=test&page=1");
    ASSERT(url != nullptr, "url should not be nullptr");
    ASSERT_STR_EQ("/search", url->path, "path should match");
    ASSERT_STR_EQ("q=test&page=1", url->query, "query should match");
    vj_url_free(url);
}

static void test_url_parse_fragment(void) {
    VjUrl* url = vj_url_parse("http://example.com/page#section");
    ASSERT(url != nullptr, "url should not be nullptr");
    ASSERT_STR_EQ("/page", url->path, "path should match");
    ASSERT_STR_EQ("section", url->fragment, "fragment should match");
    vj_url_free(url);
}

static void test_url_parse_full(void) {
    VjUrl* url = vj_url_parse("https://api.example.com:3000/v1/users?id=123#info");
    ASSERT(url != nullptr, "url should not be nullptr");
    ASSERT_STR_EQ("https", url->scheme, "scheme should be https");
    ASSERT_STR_EQ("api.example.com", url->host, "host should match");
    ASSERT(url->port == 3000, "port should be 3000");
    ASSERT_STR_EQ("/v1/users", url->path, "path should match");
    ASSERT_STR_EQ("id=123", url->query, "query should match");
    ASSERT_STR_EQ("info", url->fragment, "fragment should match");
    vj_url_free(url);
}

static void test_url_build(void) {
    char scheme[] = "http";
    char host[] = "example.com";
    char path[] = "/api/test";
    char query[] = "key=value";
    VjUrl const url = {.scheme = scheme,
                       .host = host,
                       .port = 8080,
                       .path = path,
                       .query = query,
                       .fragment = nullptr};

    char* built = vj_url_build(&url);
    ASSERT(built != nullptr, "built URL should not be nullptr");
    ASSERT_STR_EQ("http://example.com:8080/api/test?key=value", built, "built URL should match");
    free(built);
}

// ============================================================================
// Query String Tests
// ============================================================================

static void test_query_parse_simple(void) {
    VjQueryParams* params = vj_query_parse("a=1");
    ASSERT(params != nullptr, "params should not be nullptr");
    ASSERT(params->count == 1, "count should be 1");
    ASSERT_STR_EQ("1", vj_query_get(params, "a"), "value should match");
    vj_query_free(params);
}

static void test_query_parse_multiple(void) {
    VjQueryParams* params = vj_query_parse("a=1&b=2&c=3");
    ASSERT(params != nullptr, "params should not be nullptr");
    ASSERT(params->count == 3, "count should be 3");
    ASSERT_STR_EQ("1", vj_query_get(params, "a"), "a should be 1");
    ASSERT_STR_EQ("2", vj_query_get(params, "b"), "b should be 2");
    ASSERT_STR_EQ("3", vj_query_get(params, "c"), "c should be 3");
    vj_query_free(params);
}

static void test_query_parse_encoded(void) {
    VjQueryParams* params = vj_query_parse("name=John%20Doe&city=New+York");
    ASSERT(params != nullptr, "params should not be nullptr");
    ASSERT_STR_EQ("John Doe", vj_query_get(params, "name"), "name should decode");
    ASSERT_STR_EQ("New York", vj_query_get(params, "city"), "city should decode");
    vj_query_free(params);
}

static void test_query_set(void) {
    VjQueryParams* params = vj_query_parse("");
    ASSERT(params != nullptr, "params should not be nullptr");
    
    ASSERT(vj_query_set(params, "key", "value"), "set should succeed");
    ASSERT_STR_EQ("value", vj_query_get(params, "key"), "value should match");
    
    ASSERT(vj_query_set(params, "key", "new_value"), "update should succeed");
    ASSERT_STR_EQ("new_value", vj_query_get(params, "key"), "updated value should match");
    
    vj_query_free(params);
}

static void test_query_build(void) {
    VjQueryParams* params = vj_query_parse("");
    vj_query_set(params, "a", "1");
    vj_query_set(params, "b", "2");
    
    char* built = vj_query_build(params);
    ASSERT(built != nullptr, "built query should not be nullptr");
    // Order may vary due to prepending
    ASSERT(strstr(built, "a=1") != nullptr, "should contain a=1");
    ASSERT(strstr(built, "b=2") != nullptr, "should contain b=2");
    
    free(built);
    vj_query_free(params);
}

// ============================================================================
// HTTP Headers Tests
// ============================================================================

static void test_headers_create(void) {
    VjHttpHeaders* headers = vj_http_headers_new();
    ASSERT(headers != nullptr, "headers should not be nullptr");
    ASSERT(headers->count == 0, "count should be 0");
    vj_http_headers_free(headers);
}

static void test_headers_set_get(void) {
    VjHttpHeaders* headers = vj_http_headers_new();
    ASSERT(headers != nullptr, "headers should not be nullptr");
    
    ASSERT(vj_http_headers_set(headers, "Content-Type", "application/json"), "set should succeed");
    ASSERT_STR_EQ("application/json", vj_http_headers_get(headers, "Content-Type"), "value should match");
    
    // Case insensitive
    ASSERT_STR_EQ("application/json", vj_http_headers_get(headers, "content-type"), "lowercase should work");
    ASSERT_STR_EQ("application/json", vj_http_headers_get(headers, "CONTENT-TYPE"), "uppercase should work");
    
    vj_http_headers_free(headers);
}

static void test_headers_update(void) {
    VjHttpHeaders* headers = vj_http_headers_new();
    
    vj_http_headers_set(headers, "X-Custom", "value1");
    ASSERT_STR_EQ("value1", vj_http_headers_get(headers, "X-Custom"), "initial value");
    
    vj_http_headers_set(headers, "X-Custom", "value2");
    ASSERT_STR_EQ("value2", vj_http_headers_get(headers, "X-Custom"), "updated value");
    ASSERT(headers->count == 1, "count should still be 1");
    
    vj_http_headers_free(headers);
}

static void test_headers_remove(void) {
    VjHttpHeaders* headers = vj_http_headers_new();
    
    vj_http_headers_set(headers, "X-Remove", "value");
    ASSERT(vj_http_headers_has(headers, "X-Remove"), "header should exist");
    
    ASSERT(vj_http_headers_remove(headers, "X-Remove"), "remove should succeed");
    ASSERT(!vj_http_headers_has(headers, "X-Remove"), "header should be removed");
    ASSERT(headers->count == 0, "count should be 0");
    
    vj_http_headers_free(headers);
}

// ============================================================================
// HTTP Method Tests
// ============================================================================

static void test_http_method_name(void) {
    ASSERT_STR_EQ("GET", vj_http_method_name(VJ_HTTP_GET), "GET method name");
    ASSERT_STR_EQ("POST", vj_http_method_name(VJ_HTTP_POST), "POST method name");
    ASSERT_STR_EQ("PUT", vj_http_method_name(VJ_HTTP_PUT), "PUT method name");
    ASSERT_STR_EQ("DELETE", vj_http_method_name(VJ_HTTP_DELETE), "DELETE method name");
    ASSERT_STR_EQ("PATCH", vj_http_method_name(VJ_HTTP_PATCH), "PATCH method name");
}

static void test_http_method_parse(void) {
    ASSERT(vj_http_method_parse("GET") == VJ_HTTP_GET, "parse GET");
    ASSERT(vj_http_method_parse("POST") == VJ_HTTP_POST, "parse POST");
    ASSERT(vj_http_method_parse("PUT") == VJ_HTTP_PUT, "parse PUT");
    ASSERT(vj_http_method_parse("DELETE") == VJ_HTTP_DELETE, "parse DELETE");
    ASSERT(vj_http_method_parse("PATCH") == VJ_HTTP_PATCH, "parse PATCH");
}

static void test_http_status_text(void) {
    ASSERT_STR_EQ("OK", vj_http_status_text(200), "200 OK");
    ASSERT_STR_EQ("Created", vj_http_status_text(201), "201 Created");
    ASSERT_STR_EQ("Not Found", vj_http_status_text(404), "404 Not Found");
    ASSERT_STR_EQ("Internal Server Error", vj_http_status_text(500), "500 error");
}

// ============================================================================
// HTTP Request Tests
// ============================================================================

static void test_request_create(void) {
    vj::HttpRequestGuard req(vj_http_request_new(VJ_HTTP_GET, "http://example.com"));
    vj::HttpRequestView const view(req.get());
    ASSERT(req, "request should not be nullptr");
    ASSERT(view.method() == vj::HttpMethod::get, "method should be GET");
    ASSERT_STR_EQ("http://example.com", view.url(), "url should match");
    ASSERT(view.headers(), "headers should not be nullptr");
}

static void test_request_body(void) {
    vj::HttpRequestGuard req(vj_http_request_new(VJ_HTTP_POST, "http://example.com"));
    
    ASSERT(vj_http_request_set_body_string(req.get(), "{\"key\":\"value\"}"), "set body should succeed");
    vj::HttpRequestView const view(req.get());
    ASSERT_STR_EQ("{\"key\":\"value\"}", view.body(), "body should match");
    ASSERT(view.body_length() == 15, "body length should be 15");
}

// ============================================================================
// HTTP Response Tests
// ============================================================================

static void test_response_create(void) {
    VjHttpResponse* res = vj_http_response_new();
    ASSERT(res != nullptr, "response should not be nullptr");
    ASSERT(res->headers != nullptr, "headers should not be nullptr");
    vj_http_response_free(res);
}

// ============================================================================
// HTTP Server Tests
// ============================================================================

static void test_server_create(void) {
    VjHttpServer* server = vj_http_server_new();
    ASSERT(server != nullptr, "server should not be nullptr");
    vj_http_server_free(server);
}

static void test_handler(const VjServerRequest* req, VjServerResponse* res) {
    (void)req;
    vj_server_response_status(res, 200);
    vj_server_response_body(res, "Hello, World!");
}

static void test_server_route(void) {
    VjHttpServer* server = vj_http_server_new();
    
    ASSERT(vj_http_server_route(server, VJ_HTTP_GET, "/hello", test_handler), "route should succeed");
    
    vj_http_server_free(server);
}

static void test_server_process_simple(void) {
    VjHttpServer* server = vj_http_server_new();
    vj_http_server_route(server, VJ_HTTP_GET, "/hello", test_handler);
    
    char* response = vj_http_server_process(server, "GET /hello HTTP/1.1\r\n\r\n");
    ASSERT(response != nullptr, "response should not be nullptr");
    ASSERT(strstr(response, "200 OK") != nullptr, "should be 200 OK");
    ASSERT(strstr(response, "Hello, World!") != nullptr, "should contain body");
    
    free(response);
    vj_http_server_free(server);
}

static void test_server_process_not_found(void) {
    VjHttpServer* server = vj_http_server_new();
    
    char* response = vj_http_server_process(server, "GET /unknown HTTP/1.1\r\n\r\n");
    ASSERT(response != nullptr, "response should not be nullptr");
    ASSERT(strstr(response, "404") != nullptr, "should be 404");
    
    free(response);
    vj_http_server_free(server);
}

static void json_handler(const VjServerRequest* req, VjServerResponse* res) {
    (void)req;
    vj_server_response_status(res, 200);
    vj_server_response_json(res, "{\"status\":\"ok\"}");
}

static void test_server_process_json(void) {
    VjHttpServer* server = vj_http_server_new();
    vj_http_server_route(server, VJ_HTTP_GET, "/api/status", json_handler);
    
    char* response = vj_http_server_process(server, "GET /api/status HTTP/1.1\r\n\r\n");
    ASSERT(response != nullptr, "response should not be nullptr");
    ASSERT(strstr(response, "200 OK") != nullptr, "should be 200 OK");
    ASSERT(strstr(response, "application/json") != nullptr, "should have json content type");
    ASSERT(strstr(response, "{\"status\":\"ok\"}") != nullptr, "should contain json body");
    
    free(response);
    vj_http_server_free(server);
}

static void echo_handler(const VjServerRequest* req, VjServerResponse* res) {
    const char* name = vj_query_get(req->query, "name");
    char buf[256];
    snprintf(buf, sizeof(buf), "Hello, %s!", name ? name : "Guest");
    vj_server_response_body(res, buf);
}

static void test_server_process_query(void) {
    VjHttpServer* server = vj_http_server_new();
    vj_http_server_route(server, VJ_HTTP_GET, "/greet", echo_handler);
    
    char* response = vj_http_server_process(server, "GET /greet?name=Alice HTTP/1.1\r\n\r\n");
    ASSERT(response != nullptr, "response should not be nullptr");
    ASSERT(strstr(response, "Hello, Alice!") != nullptr, "should contain greeting");
    
    free(response);
    vj_http_server_free(server);
}

// ============================================================================
// Main
// ============================================================================

static void run_http_url_tests(void) {
    // URL Encoding/Decoding
    TEST_RUN(test_url_encode_simple);
    TEST_RUN(test_url_encode_spaces);
    TEST_RUN(test_url_encode_special);
    TEST_RUN(test_url_decode_simple);
    TEST_RUN(test_url_decode_percent);
    TEST_RUN(test_url_decode_plus);
    TEST_RUN(test_url_decode_special);
}

static void run_http_url_parse_tests(void) {
    // URL Parsing
    TEST_RUN(test_url_parse_simple);
    TEST_RUN(test_url_parse_with_port);
    TEST_RUN(test_url_parse_https);
    TEST_RUN(test_url_parse_query);
    TEST_RUN(test_url_parse_fragment);
    TEST_RUN(test_url_parse_full);
    TEST_RUN(test_url_build);
}

static void run_http_query_header_tests(void) {
    // Query String
    TEST_RUN(test_query_parse_simple);
    TEST_RUN(test_query_parse_multiple);
    TEST_RUN(test_query_parse_encoded);
    TEST_RUN(test_query_set);
    TEST_RUN(test_query_build);
}

static void run_http_header_tests(void) {
    // Headers
    TEST_RUN(test_headers_create);
    TEST_RUN(test_headers_set_get);
    TEST_RUN(test_headers_update);
    TEST_RUN(test_headers_remove);
}

static void run_http_request_tests(void) {
    // Methods
    TEST_RUN(test_http_method_name);
    TEST_RUN(test_http_method_parse);
    TEST_RUN(test_http_status_text);
    
    // Request
    TEST_RUN(test_request_create);
    TEST_RUN(test_request_body);

    // Response
    TEST_RUN(test_response_create);
}

static void run_http_server_tests(void) {
    // Server
    TEST_RUN(test_server_create);
    TEST_RUN(test_server_route);
    TEST_RUN(test_server_process_simple);
    TEST_RUN(test_server_process_not_found);
    TEST_RUN(test_server_process_json);
    TEST_RUN(test_server_process_query);
}

int main(void) {
    TEST_BEGIN();
    run_http_url_tests();
    run_http_url_parse_tests();
    run_http_query_header_tests();
    run_http_header_tests();
    run_http_request_tests();
    run_http_server_tests();
    
    TEST_END();
}
