/**
 * @file http.cpp
 * @brief HTTP client and server implementation
 * 
 * This is a simplified HTTP implementation for basic use cases.
 * For production use, consider using libcurl or similar.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/http_impl.hpp"
#include "vj/http.hpp"

#include <cstdlib>
#include <cerrno>

#include <cstring>
#include <cstdio>
#include <cctype>
#include <strings.h> // NOLINT(misc-include-cleaner): POSIX strncasecmp declaration.

#define vj_http_headers_new vj_http_headers_new_impl
#define vj_http_headers_free vj_http_headers_free_impl
#define vj_http_headers_set vj_http_headers_set_impl
#define vj_http_headers_get vj_http_headers_get_impl
#define vj_http_headers_has vj_http_headers_has_impl
#define vj_http_headers_remove vj_http_headers_remove_impl
#define vj_url_parse vj_url_parse_impl
#define vj_url_free vj_url_free_impl
#define vj_url_build vj_url_build_impl
#define vj_url_encode vj_url_encode_impl
#define vj_url_decode vj_url_decode_impl
#define vj_query_parse vj_query_parse_impl
#define vj_query_free vj_query_free_impl
#define vj_query_get vj_query_get_impl
#define vj_query_set vj_query_set_impl
#define vj_query_build vj_query_build_impl
#define vj_http_request_new vj_http_request_new_impl
#define vj_http_request_free vj_http_request_free_impl
#define vj_http_request_set_body vj_http_request_set_body_impl
#define vj_http_request_set_body_string vj_http_request_set_body_string_impl
#define vj_http_response_new vj_http_response_new_impl
#define vj_http_response_free vj_http_response_free_impl
#define vj_http_response_body_string vj_http_response_body_string_impl
#define vj_http_server_new vj_http_server_new_impl
#define vj_http_server_free vj_http_server_free_impl
#define vj_http_server_route vj_http_server_route_impl
#define vj_http_server_listen vj_http_server_listen_impl
#define vj_http_server_stop vj_http_server_stop_impl
#define vj_http_server_process vj_http_server_process_impl
#define vj_server_response_status vj_server_response_status_impl
#define vj_server_response_header vj_server_response_header_impl
#define vj_server_response_body vj_server_response_body_impl
#define vj_server_response_json vj_server_response_json_impl
#define vj_server_response_html vj_server_response_html_impl
#define vj_http_method_name vj_http_method_name_impl
#define vj_http_method_parse vj_http_method_parse_impl
#define vj_http_status_text vj_http_status_text_impl

struct VjHttpServer {
    VjHttpRoute* routes;
    bool running;
    int port;
};

namespace vj::stdlib {


// ============================================================================
// String Builder (internal)
// ============================================================================

struct StringBuilder {
    char* data;
    size_t len;
    size_t capacity;
};

static StringBuilder* sb_new(void) {
    StringBuilder* sb = static_cast<StringBuilder*>(vj_heap_alloc(sizeof(StringBuilder)));
    if (!sb) return nullptr;
    sb->capacity = 256;
    sb->data = static_cast<decltype(sb->data)>(vj_heap_alloc(sb->capacity));
    if (!sb->data) {
        vj_heap_free(sb);
        return nullptr;
    }
    sb->len = 0;
    sb->data[0] = '\0';
    return sb;
}


static char* sb_take(StringBuilder* sb) {
    char* data = sb->data;
    vj_heap_free(sb);
    return data;
}

static bool sb_grow(StringBuilder* sb, size_t needed) {
    if (sb->len + needed < sb->capacity) return true;
    size_t new_cap = sb->capacity * 2;
    while (new_cap < sb->len + needed + 1) {
        new_cap *= 2;
    }
    char* new_data = static_cast<char*>(vj_heap_realloc(sb->data, new_cap));
    if (!new_data) return false;
    sb->data = new_data;
    sb->capacity = new_cap;
    return true;
}

static bool sb_append(StringBuilder* sb, const char* str) {
    size_t const len = strlen(str);
    if (!sb_grow(sb, len)) return false;
    memcpy(sb->data + sb->len, str, len + 1);
    sb->len += len;
    return true;
}

static bool sb_append_char(StringBuilder* sb, char c) {
    if (!sb_grow(sb, 1)) return false;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
    return true;
}

static bool sb_append_n(StringBuilder* sb, const char* str, size_t n) {
    if (!sb_grow(sb, n)) return false;
    memcpy(sb->data + sb->len, str, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return true;
}

// ============================================================================
// HTTP Headers
// ============================================================================

VjHttpHeaders* vj_http_headers_new(void) {
    VjHttpHeaders* headers = static_cast<VjHttpHeaders*>(vj_heap_calloc(1, sizeof(VjHttpHeaders)));
    return headers;
}

void vj_http_headers_free(VjHttpHeaders* headers) {
    if (!headers) return;
    
    VjHttpHeader* h = headers->first;
    while (h) {
        VjHttpHeader* next = h->next;
        vj_heap_free(h->name);
        vj_heap_free(h->value);
        vj_heap_free(h);
        h = next;
    }
    vj_heap_free(headers);
}

static int strcasecmp_local(const char* a, const char* b) {
    while (*a && *b) {
        int const diff = tolower((unsigned char)*a) - tolower((unsigned char)*b);
        if (diff != 0) return diff;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

bool vj_http_headers_set(VjHttpHeaders* headers, const char* name, const char* value) {
    if (!headers || !name || !value) return false;
    
    // Check for existing
    VjHttpHeader* h = headers->first;
    while (h) {
        if (strcasecmp_local(h->name, name) == 0) {
            vj_heap_free(h->value);
            h->value = vj_heap_strdup(value);
            return h->value != nullptr;
        }
        h = h->next;
    }
    
    // Add new
    VjHttpHeader* new_header = static_cast<VjHttpHeader*>(vj_heap_alloc(sizeof(VjHttpHeader)));
    if (!new_header) return false;
    
    new_header->name = vj_heap_strdup(name);
    new_header->value = vj_heap_strdup(value);
    
    if (!new_header->name || !new_header->value) {
        vj_heap_free(new_header->name);
        vj_heap_free(new_header->value);
        vj_heap_free(new_header);
        return false;
    }
    
    new_header->next = headers->first;
    headers->first = new_header;
    headers->count++;
    return true;
}

const char* vj_http_headers_get(const VjHttpHeaders* headers, const char* name) {
    if (!headers || !name) return nullptr;

    VjHttpHeader const* h = headers->first;
    while (h) {
        if (strcasecmp_local(h->name, name) == 0) {
            return h->value;
        }
        h = h->next;
    }
    return nullptr;
}

bool vj_http_headers_has(const VjHttpHeaders* headers, const char* name) {
    return vj_http_headers_get(headers, name) != nullptr;
}

bool vj_http_headers_remove(VjHttpHeaders* headers, const char* name) {
    if (!headers || !name) return false;
    
    VjHttpHeader** pp = &headers->first;
    while (*pp) {
        if (strcasecmp_local((*pp)->name, name) == 0) {
            VjHttpHeader* to_remove = *pp;
            *pp = to_remove->next;
            vj_heap_free(to_remove->name);
            vj_heap_free(to_remove->value);
            vj_heap_free(to_remove);
            headers->count--;
            return true;
        }
        pp = &(*pp)->next;
    }
    return false;
}

// ============================================================================
// URL Encoding/Decoding
// ============================================================================

static bool is_unreserved(char c) {
    return (isalnum((unsigned char)c) != 0) || c == '-' || c == '_' || c == '.' || c == '~';
}

char* vj_url_encode(const char* str) {
    if (!str) return nullptr;
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    while (*str) {
        if (is_unreserved(*str)) {
            sb_append_char(sb, *str);
        } else {
            char hex[4];
            snprintf(hex, sizeof(hex), "%%%02X", (unsigned char)*str);
            sb_append(sb, hex);
        }
        str++;
    }
    
    return sb_take(sb);
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

char* vj_url_decode(const char* str) {
    if (!str) return nullptr;
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    while (*str) {
        if (*str == '%' && str[1] && str[2]) {
            int const h1 = hex_digit(str[1]);
            int const h2 = hex_digit(str[2]);
            if (h1 >= 0 && h2 >= 0) {
                sb_append_char(sb, (char)((h1 << 4) | h2));
                str += 3;
                continue;
            }
        }
        if (*str == '+') {
            sb_append_char(sb, ' ');
        } else {
            sb_append_char(sb, *str);
        }
        str++;
    }
    
    return sb_take(sb);
}

// ============================================================================
// URL Parsing
// ============================================================================

VjUrl* vj_url_parse(const char* url) {
    if (!url) return nullptr;
    
    VjUrl* parsed = static_cast<VjUrl*>(vj_heap_calloc(1, sizeof(VjUrl)));
    if (!parsed) return nullptr;
    
    const char* p = url;
    
    // Parse scheme
    const char* scheme_end = strstr(p, "://");
    if (scheme_end) {
        size_t const scheme_len = scheme_end - p;
        parsed->scheme = static_cast<decltype(parsed->scheme)>(vj_heap_alloc(scheme_len + 1));
        if (!parsed->scheme) {
            vj_url_free(parsed);
            return nullptr;
        }
        memcpy(parsed->scheme, p, scheme_len);
        parsed->scheme[scheme_len] = '\0';
        p = scheme_end + 3;
    } else {
        parsed->scheme = vj_heap_strdup("http");
    }
    
    // Parse host and port
    const char* path_start = strchr(p, '/');
    const char* query_start = strchr(p, '?');
    const char* fragment_start = strchr(p, '#');
    
    const char* host_end = path_start;
    if (!host_end || (query_start && query_start < host_end)) host_end = query_start;
    if (!host_end || (fragment_start && fragment_start < host_end)) host_end = fragment_start;
    if (!host_end) host_end = p + strlen(p);

    size_t const host_len = host_end - p;
    char* host_port = static_cast<char*>(vj_heap_alloc(host_len + 1));
    if (!host_port) {
        vj_url_free(parsed);
        return nullptr;
    }
    memcpy(host_port, p, host_len);
    host_port[host_len] = '\0';
    
    // Check for port
    char* colon = strchr(host_port, ':');
    if (colon) {
        *colon = '\0';
        parsed->host = vj_heap_strdup(host_port);
        char* port_end = nullptr;
        errno = 0;
        long const port = std::strtol(colon + 1, &port_end, 10);
        if (colon[1] == '\0' || *port_end != '\0' || errno == ERANGE || port < 1 ||
            port > 65535) {
            vj_heap_free(host_port);
            vj_url_free(parsed);
            return nullptr;
        }
        parsed->port = static_cast<int>(port);
    } else {
        parsed->host = vj_heap_strdup(host_port);
        parsed->port = (parsed->scheme && strcmp(parsed->scheme, "https") == 0) ? 443 : 80;
    }
    vj_heap_free(host_port);
    
    p = host_end;
    
    // Parse path
    if (path_start && path_start == p) {
        const char* path_end = query_start ? query_start : fragment_start;
        if (!path_end) path_end = p + strlen(p);

        size_t const path_len = path_end - p;
        parsed->path = static_cast<decltype(parsed->path)>(vj_heap_alloc(path_len + 1));
        if (parsed->path) {
            memcpy(parsed->path, p, path_len);
            parsed->path[path_len] = '\0';
        }
        p = path_end;
    } else {
        parsed->path = vj_heap_strdup("/");
    }
    
    // Parse query
    if (query_start && *p == '?') {
        p++;
        const char* query_end = fragment_start ? fragment_start : p + strlen(p);
        size_t const query_len = query_end - p;
        parsed->query = static_cast<decltype(parsed->query)>(vj_heap_alloc(query_len + 1));
        if (parsed->query) {
            memcpy(parsed->query, p, query_len);
            parsed->query[query_len] = '\0';
        }
        p = query_end;
    }
    
    // Parse fragment
    if (fragment_start && *p == '#') {
        p++;
        parsed->fragment = vj_heap_strdup(p);
    }
    
    return parsed;
}

void vj_url_free(VjUrl* url) {
    if (!url) return;
    vj_heap_free(url->scheme);
    vj_heap_free(url->host);
    vj_heap_free(url->path);
    vj_heap_free(url->query);
    vj_heap_free(url->fragment);
    vj_heap_free(url);
}

char* vj_url_build(const VjUrl* url) {
    if (!url) return nullptr;
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    if (url->scheme) {
        sb_append(sb, url->scheme);
        sb_append(sb, "://");
    }
    
    if (url->host) {
        sb_append(sb, url->host);
        if ((strcmp(url->scheme ? url->scheme : "http", "http") == 0 && url->port != 80) ||
            (strcmp(url->scheme ? url->scheme : "http", "https") == 0 && url->port != 443)) {
            char port_str[16];
            snprintf(port_str, sizeof(port_str), ":%d", url->port);
            sb_append(sb, port_str);
        }
    }
    
    if (url->path) {
        sb_append(sb, url->path);
    } else {
        sb_append(sb, "/");
    }
    
    if (url->query) {
        sb_append_char(sb, '?');
        sb_append(sb, url->query);
    }
    
    if (url->fragment) {
        sb_append_char(sb, '#');
        sb_append(sb, url->fragment);
    }
    
    return sb_take(sb);
}

// ============================================================================
// Query String
// ============================================================================

VjQueryParams* vj_query_parse(const char* query) {
    VjQueryParams* params = static_cast<VjQueryParams*>(vj_heap_calloc(1, sizeof(VjQueryParams)));
    if (!params || !query) return params;
    
    const char* p = query;
    
    while (*p) {
        // Skip leading &
        while (*p == '&') p++;
        if (!*p) break;
        
        // Find key end
        const char* eq = strchr(p, '=');
        const char* amp = strchr(p, '&');
        
        const char* key_end = eq;
        if (!key_end || (amp && amp < key_end)) key_end = amp;
        if (!key_end) key_end = p + strlen(p);

        size_t const key_len = key_end - p;
        char* key_encoded = static_cast<char*>(vj_heap_alloc(key_len + 1));
        if (!key_encoded) break;
        memcpy(key_encoded, p, key_len);
        key_encoded[key_len] = '\0';
        
        char* key = vj_url_decode(key_encoded);
        vj_heap_free(key_encoded);
        
        char* value = nullptr;
        
        if (eq && (!amp || eq < amp)) {
            p = eq + 1;
            const char* value_end = amp ? amp : p + strlen(p);
            size_t const value_len = value_end - p;
            char* value_encoded = static_cast<char*>(vj_heap_alloc(value_len + 1));
            if (value_encoded) {
                memcpy(value_encoded, p, value_len);
                value_encoded[value_len] = '\0';
                value = vj_url_decode(value_encoded);
                vj_heap_free(value_encoded);
            }
            p = value_end;
        } else {
            value = vj_heap_strdup("");
            p = key_end;
        }
        
        // Add param
        VjQueryParam* param = static_cast<VjQueryParam*>(vj_heap_alloc(sizeof(VjQueryParam)));
        if (param) {
            param->key = key;
            param->value = value;
            param->next = params->first;
            params->first = param;
            params->count++;
        } else {
            vj_heap_free(key);
            vj_heap_free(value);
        }
    }
    
    return params;
}

void vj_query_free(VjQueryParams* params) {
    if (!params) return;
    
    VjQueryParam* p = params->first;
    while (p) {
        VjQueryParam* next = p->next;
        vj_heap_free(p->key);
        vj_heap_free(p->value);
        vj_heap_free(p);
        p = next;
    }
    vj_heap_free(params);
}

const char* vj_query_get(const VjQueryParams* params, const char* key) {
    if (!params || !key) return nullptr;

    VjQueryParam const* p = params->first;
    while (p) {
        if (strcmp(p->key, key) == 0) {
            return p->value;
        }
        p = p->next;
    }
    return nullptr;
}

bool vj_query_set(VjQueryParams* params, const char* key, const char* value) {
    if (!params || !key || !value) return false;
    
    // Check existing
    VjQueryParam* p = params->first;
    while (p) {
        if (strcmp(p->key, key) == 0) {
            vj_heap_free(p->value);
            p->value = vj_heap_strdup(value);
            return p->value != nullptr;
        }
        p = p->next;
    }
    
    // Add new
    VjQueryParam* param = static_cast<VjQueryParam*>(vj_heap_alloc(sizeof(VjQueryParam)));
    if (!param) return false;
    
    param->key = vj_heap_strdup(key);
    param->value = vj_heap_strdup(value);
    
    if (!param->key || !param->value) {
        vj_heap_free(param->key);
        vj_heap_free(param->value);
        vj_heap_free(param);
        return false;
    }
    
    param->next = params->first;
    params->first = param;
    params->count++;
    return true;
}

char* vj_query_build(const VjQueryParams* params) {
    if (!params || !params->first) return vj_heap_strdup("");
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    bool first = true;
    VjQueryParam const* p = params->first;
    while (p) {
        if (!first) sb_append_char(sb, '&');
        
        char* key_enc = vj_url_encode(p->key);
        char* val_enc = vj_url_encode(p->value);
        
        if (key_enc) sb_append(sb, key_enc);
        sb_append_char(sb, '=');
        if (val_enc) sb_append(sb, val_enc);
        
        vj_heap_free(key_enc);
        vj_heap_free(val_enc);
        
        first = false;
        p = p->next;
    }
    
    return sb_take(sb);
}

// ============================================================================
// HTTP Method Utilities
// ============================================================================

const char* vj_http_method_name(VjHttpMethod method) {
    switch (method) {
        case VJ_HTTP_GET: return "GET";
        case VJ_HTTP_POST: return "POST";
        case VJ_HTTP_PUT: return "PUT";
        case VJ_HTTP_DELETE: return "DELETE";
        case VJ_HTTP_HEAD: return "HEAD";
        case VJ_HTTP_OPTIONS: return "OPTIONS";
        case VJ_HTTP_PATCH: return "PATCH";
        default: return "GET";
    }
}

VjHttpMethod vj_http_method_parse(const char* str) {
    if (!str) return VJ_HTTP_GET;
    if (strcmp(str, "GET") == 0) return VJ_HTTP_GET;
    if (strcmp(str, "POST") == 0) return VJ_HTTP_POST;
    if (strcmp(str, "PUT") == 0) return VJ_HTTP_PUT;
    if (strcmp(str, "DELETE") == 0) return VJ_HTTP_DELETE;
    if (strcmp(str, "HEAD") == 0) return VJ_HTTP_HEAD;
    if (strcmp(str, "OPTIONS") == 0) return VJ_HTTP_OPTIONS;
    if (strcmp(str, "PATCH") == 0) return VJ_HTTP_PATCH;
    return VJ_HTTP_GET;
}

const char* vj_http_status_text(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 500: return "Internal Server Error";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        default: return "Unknown";
    }
}

// ============================================================================
// HTTP Request
// ============================================================================

VjHttpRequest* vj_http_request_new(VjHttpMethod method, const char* url) {
    if (!url) return nullptr;
    
    VjHttpRequest* request = static_cast<VjHttpRequest*>(vj_heap_calloc(1, sizeof(VjHttpRequest)));
    if (!request) return nullptr;
    
    request->method = method;
    request->url = vj_heap_strdup(url);
    request->headers = vj_http_headers_new();
    request->timeout_ms = 30000;  // 30 second default
    
    if (!request->url || !request->headers) {
        vj_http_request_free(request);
        return nullptr;
    }
    
    return request;
}

void vj_http_request_free(VjHttpRequest* request) {
    if (!request) return;
    vj_heap_free(request->url);
    vj_http_headers_free(request->headers);
    vj_heap_free(request->body);
    vj_heap_free(request);
}

bool vj_http_request_set_body(VjHttpRequest* request, const char* body, size_t len) {
    if (!request) return false;
    
    vj_heap_free(request->body);
    if (!body || len == 0) {
        request->body = nullptr;
        request->body_len = 0;
        return true;
    }
    
    request->body = static_cast<decltype(request->body)>(vj_heap_alloc(len + 1));
    if (!request->body) return false;
    
    memcpy(request->body, body, len);
    request->body[len] = '\0';
    request->body_len = len;
    return true;
}

bool vj_http_request_set_body_string(VjHttpRequest* request, const char* body) {
    if (!body) return vj_http_request_set_body(request, nullptr, 0);
    return vj_http_request_set_body(request, body, strlen(body));
}

// ============================================================================
// HTTP Response
// ============================================================================

VjHttpResponse* vj_http_response_new(void) {
    VjHttpResponse* response = static_cast<VjHttpResponse*>(vj_heap_calloc(1, sizeof(VjHttpResponse)));
    if (!response) return nullptr;
    
    response->headers = vj_http_headers_new();
    if (!response->headers) {
        vj_heap_free(response);
        return nullptr;
    }
    
    return response;
}

void vj_http_response_free(VjHttpResponse* response) {
    if (!response) return;
    vj_heap_free(response->status_text);
    vj_http_headers_free(response->headers);
    vj_heap_free(response->body);
    vj_heap_free(response->error);
    vj_heap_free(response);
}

const char* vj_http_response_body_string(const VjHttpResponse* response) {
    return response ? response->body : nullptr;
}

// ============================================================================
// HTTP Server
// ============================================================================

VjHttpServer* vj_http_server_new(void) {
    return static_cast<VjHttpServer*>(vj_heap_calloc(1, sizeof(VjHttpServer)));
}

void vj_http_server_free(VjHttpServer* server) {
    if (!server) return;
    
    VjHttpRoute* route = server->routes;
    while (route) {
        VjHttpRoute* next = route->next;
        vj_heap_free(route->pattern);
        vj_heap_free(route);
        route = next;
    }
    
    vj_heap_free(server);
}

bool vj_http_server_route(VjHttpServer* server, VjHttpMethod method, 
                          const char* pattern, VjHttpHandler* handler) {
    if (!server || !pattern || !handler) return false;
    
    VjHttpRoute* route = static_cast<VjHttpRoute*>(vj_heap_alloc(sizeof(VjHttpRoute)));
    if (!route) return false;
    
    route->method = method;
    route->pattern = vj_heap_strdup(pattern);
    route->handler = handler;
    route->next = server->routes;
    
    if (!route->pattern) {
        vj_heap_free(route);
        return false;
    }
    
    server->routes = route;
    return true;
}

bool vj_http_server_listen(VjHttpServer* server, const char* host, int port) {
    if (!server) return false;
    
    (void)host;
    server->port = port;
    server->running = true;
    
    // Note: A real implementation would create a socket and accept connections
    // This is just a placeholder
    
    return false;  // Not implemented
}

void vj_http_server_stop(VjHttpServer* server) {
    if (server) server->running = false;
}

// Parse a raw HTTP request
static bool parse_request_line(const char* line, VjHttpMethod* method, char** path) {
    // GET /path HTTP/1.1
    const char* space1 = strchr(line, ' ');
    if (!space1) return false;

    size_t const method_len = space1 - line;
    char* method_str = static_cast<char*>(vj_heap_alloc(method_len + 1));
    if (!method_str) return false;
    memcpy(method_str, line, method_len);
    method_str[method_len] = '\0';
    *method = vj_http_method_parse(method_str);
    vj_heap_free(method_str);
    
    const char* path_start = space1 + 1;
    const char* space2 = strchr(path_start, ' ');
    if (!space2) return false;

    size_t const path_len = space2 - path_start;
    *path = static_cast<char*>(vj_heap_alloc(path_len + 1));
    if (!*path) return false;
    memcpy(*path, path_start, path_len);
    (*path)[path_len] = '\0';
    
    return true;
}

static size_t parse_content_length_header(const char* headers_start, const char* headers_end) {
    if (!headers_start || !headers_end || headers_start >= headers_end) {
        return 0;
    }
    const char* p = headers_start;
    while (p < headers_end) {
        const char* line_end = static_cast<const char*>(memchr(p, '\n', static_cast<size_t>(headers_end - p)));
        if (!line_end) {
            line_end = headers_end;
        }

        const char* effective_end = line_end;
        if (effective_end > p && *(effective_end - 1) == '\r') {
            effective_end -= 1;
        }

        const char* colon = static_cast<const char*>(memchr(p, ':', static_cast<size_t>(effective_end - p)));
        if (colon) {
            const char* key_start = p;
            const char* key_end = colon;
            while (key_start < key_end && isspace(static_cast<unsigned char>(*key_start))) {
                key_start++;
            }
            while (key_end > key_start && isspace(static_cast<unsigned char>(*(key_end - 1)))) {
                key_end--;
            }

            if (key_end > key_start) {
                const char* value_start = colon + 1;
                while (value_start < effective_end && isspace(static_cast<unsigned char>(*value_start))) {
                    value_start++;
                }
                const char* value_end = effective_end;
                while (value_end > value_start && isspace(static_cast<unsigned char>(*(value_end - 1)))) {
                    value_end--;
                }
                const size_t key_len = static_cast<size_t>(key_end - key_start);
                if (value_start < value_end && key_len == sizeof("content-length") - 1 &&
                    strncasecmp(key_start, "content-length", key_len) == 0) { // NOLINT(misc-include-cleaner): POSIX API.
                    char len_buf[32] = {0};
                    size_t copy_len = static_cast<size_t>(value_end - value_start);
                    if (copy_len >= sizeof(len_buf)) {
                        copy_len = sizeof(len_buf) - 1;
                    }
                    memcpy(len_buf, value_start, copy_len);
                    len_buf[copy_len] = '\0';
                    return static_cast<size_t>(strtoull(len_buf, nullptr, 10));
                }
            }
        }

        if (line_end == headers_end) {
            break;
        }
        p = line_end + 1;
    }
    return 0;
}

char* vj_http_server_process(VjHttpServer* server, const char* raw_request) {
    if (!server || !raw_request) return nullptr;
    
    // Parse request
    VjServerRequest request = {};
    VjServerResponse response = {};
    response.headers = vj_http_headers_new();
    response.status_code = 200;
    
    // Find end of first line
    const char* line_end = strstr(raw_request, "\r\n");
    if (!line_end) line_end = strchr(raw_request, '\n');
    if (!line_end) {
        vj_http_headers_free(response.headers);
        return vj_heap_strdup("HTTP/1.1 400 Bad Request\r\n\r\n");
    }

    size_t const line_len = line_end - raw_request;
    char* first_line = static_cast<char*>(vj_heap_alloc(line_len + 1));
    if (!first_line) {
        vj_http_headers_free(response.headers);
        return nullptr;
    }
    memcpy(first_line, raw_request, line_len);
    first_line[line_len] = '\0';
    
    char* full_path = nullptr;
    if (!parse_request_line(first_line, &request.method, &full_path)) {
        vj_heap_free(first_line);
        vj_http_headers_free(response.headers);
        return vj_heap_strdup("HTTP/1.1 400 Bad Request\r\n\r\n");
    }
    vj_heap_free(first_line);
    
    // Split path and query
    char* query_start = strchr(full_path, '?');
    if (query_start) {
        *query_start = '\0';
        request.query = vj_query_parse(query_start + 1);
        request.path = full_path;
    } else {
        request.path = full_path;
        request.query = vj_query_parse("");
    }
    
    // Parse headers (simplified)
    request.headers = vj_http_headers_new();
    
    // Find body (after \r\n\r\n)
    const char* body_start = strstr(raw_request, "\r\n\r\n");
    if (body_start) {
        body_start += 4;
        if (*body_start) {
            const char* headers_start = (line_end[0] == '\r' && line_end[1] == '\n') ? line_end + 2 : line_end + 1;
            const char* headers_end = body_start - 4;
            size_t const declared_body_len =
                parse_content_length_header(headers_start, headers_end);
            request.body = (char*)body_start;
            request.body_len = declared_body_len > 0 ? declared_body_len : strlen(body_start);
        }
    }

    if (body_start && !*body_start) {
        request.body = (char*)body_start;
        request.body_len = 0;
    }
    
    // Find matching route
    VjHttpRoute const* route = server->routes;
    bool found = false;
    while (route) {
        if (route->method == request.method && strcmp(route->pattern, request.path) == 0) {
            route->handler(&request, &response);
            found = true;
            break;
        }
        route = route->next;
    }
    
    if (!found) {
        response.status_code = 404;
        response.body = vj_heap_strdup("Not Found");
        response.body_len = 9;
    }
    
    // Build response
    StringBuilder* sb = sb_new();
    
    char status_line[64];
    snprintf(status_line, sizeof(status_line), "HTTP/1.1 %d %s\r\n",
             response.status_code, vj_http_status_text(response.status_code));
    sb_append(sb, status_line);
    
    // Add headers
    VjHttpHeader const* h = response.headers->first;
    while (h) {
        sb_append(sb, h->name);
        sb_append(sb, ": ");
        sb_append(sb, h->value);
        sb_append(sb, "\r\n");
        h = h->next;
    }
    
    // Content-Length
    if (response.body_len > 0) {
        char cl[32];
        snprintf(cl, sizeof(cl), "Content-Length: %zu\r\n", response.body_len);
        sb_append(sb, cl);
    }
    
    sb_append(sb, "\r\n");
    
    if (response.body) {
        sb_append_n(sb, response.body, response.body_len);
    }
    
    // Cleanup
    vj_heap_free(request.path);
    vj_query_free(request.query);
    vj_http_headers_free(request.headers);
    vj_http_headers_free(response.headers);
    if (found) vj_heap_free(response.body);  // Only free if we didn't set it ourselves
    
    return sb_take(sb);
}

// ============================================================================
// Response Helpers
// ============================================================================

void vj_server_response_status(VjServerResponse* response, int code) {
    if (response) response->status_code = code;
}

void vj_server_response_header(VjServerResponse* response, const char* name, const char* value) {
    if (response && response->headers) {
        vj_http_headers_set(response->headers, name, value);
    }
}

void vj_server_response_body(VjServerResponse* response, const char* body) {
    if (!response) return;
    vj_heap_free(response->body);
    response->body = body ? vj_heap_strdup(body) : nullptr;
    response->body_len = body ? strlen(body) : 0;
}

void vj_server_response_json(VjServerResponse* response, const char* json) {
    vj_server_response_header(response, "Content-Type", "application/json");
    vj_server_response_body(response, json);
}

void vj_server_response_html(VjServerResponse* response, const char* html) {
    vj_server_response_header(response, "Content-Type", "text/html");
    vj_server_response_body(response, html);
}

} // namespace vj::stdlib

#undef vj_http_headers_new
#undef vj_http_headers_free
#undef vj_http_headers_set
#undef vj_http_headers_get
#undef vj_http_headers_has
#undef vj_http_headers_remove
#undef vj_url_parse
#undef vj_url_free
#undef vj_url_build
#undef vj_url_encode
#undef vj_url_decode
#undef vj_query_parse
#undef vj_query_free
#undef vj_query_get
#undef vj_query_set
#undef vj_query_build
#undef vj_http_request_new
#undef vj_http_request_free
#undef vj_http_request_set_body
#undef vj_http_request_set_body_string
#undef vj_http_response_new
#undef vj_http_response_free
#undef vj_http_response_body_string
#undef vj_http_server_new
#undef vj_http_server_free
#undef vj_http_server_route
#undef vj_http_server_listen
#undef vj_http_server_stop
#undef vj_http_server_process
#undef vj_server_response_status
#undef vj_server_response_header
#undef vj_server_response_body
#undef vj_server_response_json
#undef vj_server_response_html
#undef vj_http_method_name
#undef vj_http_method_parse
#undef vj_http_status_text
