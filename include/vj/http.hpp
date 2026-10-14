/**
 * @file http.h
 * @brief HTTP client and server library for VJ Language
 * 
 * Provides a simple HTTP implementation supporting:
 * - HTTP client for making requests
 * - HTTP server for handling requests
 * - Common HTTP methods (GET, POST, PUT, DELETE, etc.)
 * - Request/response headers
 * - URL parsing
 * - Query string handling
 */

#ifndef VJ_HTTP_HPP
#define VJ_HTTP_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// HTTP Methods
// ============================================================================

enum VjHttpMethod {
    VJ_HTTP_GET,
    VJ_HTTP_POST,
    VJ_HTTP_PUT,
    VJ_HTTP_DELETE,
    VJ_HTTP_HEAD,
    VJ_HTTP_OPTIONS,
    VJ_HTTP_PATCH,
};

// ============================================================================
// HTTP Headers
// ============================================================================

struct VjHttpHeader {
    char* name;
    char* value;
    struct VjHttpHeader* next;
};

/**
 * @brief HTTP headers collection
 */
struct VjHttpHeaders {
    VjHttpHeader* first;
    size_t count;
};

/**
 * @brief Create a new headers collection
 */
VjHttpHeaders* vj_http_headers_new(void);

/**
 * @brief Free a headers collection
 */
void vj_http_headers_free(VjHttpHeaders* headers);

/**
 * @brief Set a header (replaces existing)
 */
bool vj_http_headers_set(VjHttpHeaders* headers, const char* name, const char* value);

/**
 * @brief Get a header value
 */
const char* vj_http_headers_get(const VjHttpHeaders* headers, const char* name);

/**
 * @brief Check if a header exists
 */
bool vj_http_headers_has(const VjHttpHeaders* headers, const char* name);

/**
 * @brief Remove a header
 */
bool vj_http_headers_remove(VjHttpHeaders* headers, const char* name);

// ============================================================================
// URL Parsing
// ============================================================================

/**
 * @brief Parsed URL components
 */
struct VjUrl {
    char* scheme;      // "http" or "https"
    char* host;        // "example.com"
    int port;          // 80, 443, or specified
    char* path;        // "/path/to/resource"
    char* query;       // "key=value&key2=value2"
    char* fragment;    // "section"
};

/**
 * @brief Parse a URL string
 */
VjUrl* vj_url_parse(const char* url);

/**
 * @brief Free a parsed URL
 */
void vj_url_free(VjUrl* url);

/**
 * @brief Build a URL string from components
 */
char* vj_url_build(const VjUrl* url);

// ============================================================================
// Query String
// ============================================================================

struct VjQueryParam {
    char* key;
    char* value;
    struct VjQueryParam* next;
};

struct VjQueryParams {
    VjQueryParam* first;
    size_t count;
};

/**
 * @brief Parse a query string
 */
VjQueryParams* vj_query_parse(const char* query);

/**
 * @brief Free query parameters
 */
void vj_query_free(VjQueryParams* params);

/**
 * @brief Get a query parameter value
 */
const char* vj_query_get(const VjQueryParams* params, const char* key);

/**
 * @brief Add/set a query parameter
 */
bool vj_query_set(VjQueryParams* params, const char* key, const char* value);

/**
 * @brief Build a query string
 */
char* vj_query_build(const VjQueryParams* params);

/**
 * @brief URL encode a string
 */
char* vj_url_encode(const char* str);

/**
 * @brief URL decode a string
 */
char* vj_url_decode(const char* str);

// ============================================================================
// HTTP Request
// ============================================================================

struct VjHttpRequest {
    VjHttpMethod method;
    char* url;
    VjHttpHeaders* headers;
    char* body;
    size_t body_len;
    int timeout_ms;  // Request timeout in milliseconds
};

/**
 * @brief Create a new HTTP request
 */
VjHttpRequest* vj_http_request_new(VjHttpMethod method, const char* url);

/**
 * @brief Free an HTTP request
 */
void vj_http_request_free(VjHttpRequest* request);

/**
 * @brief Set request body
 */
bool vj_http_request_set_body(VjHttpRequest* request, const char* body, size_t len);

/**
 * @brief Set request body as string
 */
bool vj_http_request_set_body_string(VjHttpRequest* request, const char* body);

// ============================================================================
// HTTP Response
// ============================================================================

struct VjHttpResponse {
    int status_code;
    char* status_text;
    VjHttpHeaders* headers;
    char* body;
    size_t body_len;
    char* error;
};

/**
 * @brief Create a new HTTP response
 */
VjHttpResponse* vj_http_response_new(void);

/**
 * @brief Free an HTTP response
 */
void vj_http_response_free(VjHttpResponse* response);

/**
 * @brief Get the response body as a string
 */
const char* vj_http_response_body_string(const VjHttpResponse* response);

// ============================================================================
// HTTP Server (Basic)
// ============================================================================

struct VjHttpServer;

/**
 * @brief Server request context
 */
struct VjServerRequest {
    VjHttpMethod method;
    char* path;
    VjQueryParams* query;
    VjHttpHeaders* headers;
    char* body;
    size_t body_len;
};

/**
 * @brief Server response builder
 */
struct VjServerResponse {
    int status_code;
    VjHttpHeaders* headers;
    char* body;
    size_t body_len;
};

/**
 * @brief Request handler function type
 */
using VjHttpHandler = void(const VjServerRequest* request, VjServerResponse* response);

/**
 * @brief Route definition
 */
struct VjHttpRoute {
    VjHttpMethod method;
    char* pattern;
    VjHttpHandler* handler;
    struct VjHttpRoute* next;
};

/**
 * @brief Create an HTTP server
 */
VjHttpServer* vj_http_server_new(void);

/**
 * @brief Free an HTTP server
 */
void vj_http_server_free(VjHttpServer* server);

/**
 * @brief Register a route handler
 */
bool vj_http_server_route(VjHttpServer* server, VjHttpMethod method, 
                          const char* pattern, VjHttpHandler* handler);

/**
 * @brief Start the server (blocking)
 * 
 * Note: This is a simplified implementation for testing.
 * A real implementation would use proper socket handling.
 */
bool vj_http_server_listen(VjHttpServer* server, const char* host, int port);

/**
 * @brief Stop the server
 */
void vj_http_server_stop(VjHttpServer* server);

/**
 * @brief Process a single request (for testing)
 * 
 * Takes raw request string, returns raw response string
 */
char* vj_http_server_process(VjHttpServer* server, const char* raw_request);

// ============================================================================
// Response Helpers
// ============================================================================

/**
 * @brief Set response status
 */
void vj_server_response_status(VjServerResponse* response, int code);

/**
 * @brief Set response header
 */
void vj_server_response_header(VjServerResponse* response, const char* name, const char* value);

/**
 * @brief Set response body
 */
void vj_server_response_body(VjServerResponse* response, const char* body);

/**
 * @brief Send JSON response
 */
void vj_server_response_json(VjServerResponse* response, const char* json);

/**
 * @brief Send HTML response
 */
void vj_server_response_html(VjServerResponse* response, const char* html);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get HTTP method name
 */
const char* vj_http_method_name(VjHttpMethod method);

/**
 * @brief Parse HTTP method from string
 */
VjHttpMethod vj_http_method_parse(const char* str);

/**
 * @brief Get default status text for a status code
 */
const char* vj_http_status_text(int code);


#endif // VJ_HTTP_H
