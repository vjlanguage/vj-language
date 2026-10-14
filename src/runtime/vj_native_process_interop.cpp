/** @file vj_native_process_interop.cpp */
#include "vj/runtime/vj_native_process_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeProcessHandle vj_process_spawn(const VjNativeString* program, int64_t args_array) {
    return vj::runtime::process_spawn_impl(program, args_array).value();
}

VjNativeProcessHandle vj_process_spawn_channel(const VjNativeString* program, int64_t args_array) {
    return vj::runtime::process_spawn_channel_impl(program, args_array).value();
}

int64_t vj_process_run(const VjNativeString* program, int64_t args_array) {
    return vj::runtime::process_run_impl(program, args_array).value();
}

int64_t vj_process_wait_for(VjNativeProcessHandle handle, int64_t timeout_ms) {
    return vj::runtime::process_wait_for_impl(vj::runtime::ProcessHandle{handle}, timeout_ms).value();
}

bool vj_process_channel_send(VjNativeProcessHandle handle, const VjNativeString* data) {
    return vj::runtime::process_channel_send_impl(vj::runtime::ProcessHandle{handle}, data);
}

int64_t vj_process_channel_receive(VjNativeProcessHandle handle, int64_t timeout_ms,
                                   int64_t max_bytes) {
    return vj::runtime::process_channel_receive_impl(
        vj::runtime::ProcessHandle{handle}, timeout_ms, max_bytes).value();
}

bool vj_process_channel_send_frame(VjNativeProcessHandle handle, const VjNativeString* data) {
    return vj::runtime::process_channel_send_frame_impl(vj::runtime::ProcessHandle{handle}, data);
}

int64_t vj_process_channel_receive_frame(VjNativeProcessHandle handle, int64_t timeout_ms,
                                         int64_t max_bytes) {
    return vj::runtime::process_channel_receive_frame_impl(
        vj::runtime::ProcessHandle{handle}, timeout_ms, max_bytes).value();
}

bool vj_process_has_channel(VjNativeProcessHandle handle) {
    return vj::runtime::process_has_channel_impl(vj::runtime::ProcessHandle{handle});
}

bool vj_process_close(VjNativeProcessHandle handle) {
    return vj::runtime::process_close_impl(vj::runtime::ProcessHandle{handle});
}

bool vj_process_terminate(VjNativeProcessHandle handle) {
    return vj::runtime::process_terminate_impl(vj::runtime::ProcessHandle{handle});
}

bool vj_process_kill(VjNativeProcessHandle handle) {
    return vj::runtime::process_kill_impl(vj::runtime::ProcessHandle{handle});
}

bool vj_process_is_process(VjNativeProcessHandle handle) {
    return vj::runtime::process_is_process_impl(vj::runtime::ProcessHandle{handle});
}

int64_t vj_process_exit(int64_t code) {
    return vj::runtime::process_exit_impl(code);
}
}
