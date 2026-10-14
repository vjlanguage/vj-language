#pragma once

#include "vj/value.hpp"

namespace vj::vm {

VjJsonObject* vj_json_wrap_value_impl(VjJsonValue* json);
VjJsonObject* vj_json_wrap_deferred_value_impl();
VjFileObject* vj_file_wrap_handle_impl(VjFile* file);
VjDirObject* vj_dir_wrap_handle_impl(VjDir* dir);
VjTaskObject* vj_task_wrap_future_impl(VjFuture* future);
VjCancellationTokenObject* vj_cancellation_token_wrap_future_impl(VjFuture* future);
bool vj_cancellation_token_schedule_timer_impl(VjCancellationTokenObject* token,
                                                int64_t delay_ms);
void vj_cancellation_token_dispose_timer_impl(VjCancellationTokenObject* token);
VjProcessObject* vj_process_wrap_pid_impl(int64_t pid);
VjBytes* vj_bytes_new_impl(const uint8_t* data, size_t length);
VjSocketObject* vj_socket_wrap_impl(VjSocketKind kind, int fd, const char* host, int port);

} // namespace vj::vm
