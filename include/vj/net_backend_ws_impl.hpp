#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjPendingRequest;

namespace vj::net::ws {

bool vj_backend_ws_send_impl(int server_id, uint64_t connection_id, const char* message);
int vj_backend_listen_ws_impl(const char* url);
int vj_backend_ws_server_poll_impl(int server_id, int timeout_ms, VjPendingRequest* request);
bool vj_backend_ws_server_stop_impl(int server_id);
char* vj_backend_ws_last_error_impl(void);
bool vj_backend_has_active_ws_servers_impl(void);
void vj_backend_stop_all_ws_servers_impl(void);

} // namespace vj::net::ws
