#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct VjPendingRequest;
using VjBackendRequestCallback = void (*)(void*, VjPendingRequest*);

namespace vj::net::libuv_http {

int listen_impl(const char* url);
int server_poll_impl(int server_id, int timeout_ms, VjPendingRequest* output);
void set_owner_checkpoint_impl(VjNetLibuvHttpOwnerCheckpoint callback, void* opaque);
bool server_set_request_callback_impl(
    int server_id, VjBackendRequestCallback callback, void* opaque);
bool server_reply_request_impl(
    VjPendingRequest* request, int status, const char* headers,
    const char* body, size_t body_size, const char* content_type);
bool server_reply_impl(
    int server_id, std::uint64_t connection, int status, const char* headers,
    const char* body, size_t body_size, const char* content_type);
bool server_reply_owned_impl(
    int server_id, std::uint64_t connection, int status, const char* headers,
    std::string&& body, const char* content_type);
bool server_reply_owned_raw_impl(
    int server_id, std::uint64_t connection, int status,
    const char* headers, size_t headers_size, std::string&& body);
char* get_header_impl(int server_id, std::uint64_t connection, const char* key);
bool server_stop_impl(int server_id);
char* last_error_impl(void);
void set_last_error_impl(const char* message);
bool has_active_servers_impl(void);
int poll_active_servers_impl(int timeout_ms);
void stop_all_servers_impl(void);
char* url_encode_impl(const char* value);
char* url_decode_impl(const char* value);

} // namespace vj::net::libuv_http
