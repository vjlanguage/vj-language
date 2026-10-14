#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjPendingRequest;
struct VjJsonValue;

namespace vj::net::json {

char* vj_backend_json_string_map_impl(const char* const* keys, const char* const* values,
                                      size_t count);
char* vj_backend_json_poll_event_impl(const char* type, int ev_type, int server_id,
                                      uint64_t conn_id, const char* method, const char* uri,
                                      const char* query, size_t body_len,
                                      const char* headers_json);
::VjJsonValue* vj_backend_json_poll_event_value_impl(const ::VjPendingRequest* request);

} // namespace vj::net::json
