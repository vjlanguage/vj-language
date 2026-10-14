#include "stdlib/host_raylib.hpp"

#include "vj/host_raylib_impl.hpp"

extern "C" {

int64_t vj_host_create_window_cstr(int64_t width, int64_t height, const char* title,
                                   int64_t hidden) {
    return vj::stdlib::vj_host_create_window_cstr_impl(width, height, title, hidden);
}

int64_t vj_host_create_window(int64_t width, int64_t height, const VjNativeString* title,
                              int64_t hidden) {
    return vj::stdlib::vj_host_create_window_impl(width, height, title, hidden);
}

bool vj_host_poll_events(int64_t handle) {
    return vj::stdlib::vj_host_poll_events_impl(handle);
}

bool vj_host_begin_frame(int64_t handle) {
    return vj::stdlib::vj_host_begin_frame_impl(handle);
}

bool vj_host_clear(int64_t handle, int64_t r, int64_t g, int64_t b, int64_t a) {
    return vj::stdlib::vj_host_clear_impl(handle, r, g, b, a);
}

bool vj_host_end_frame(int64_t handle) {
    return vj::stdlib::vj_host_end_frame_impl(handle);
}

bool vj_host_close(int64_t handle) {
    return vj::stdlib::vj_host_close_impl(handle);
}

bool vj_host_is_window(int64_t handle) {
    return vj::stdlib::vj_host_is_window_impl(handle);
}

bool vj_host_poll_input(int64_t handle) {
    return vj::stdlib::vj_host_poll_input_impl(handle);
}

bool vj_host_key_down(int64_t handle, int64_t key) {
    return vj::stdlib::vj_host_key_down_impl(handle, key);
}

int64_t vj_host_mouse_x(int64_t handle) {
    return vj::stdlib::vj_host_mouse_x_impl(handle);
}

int64_t vj_host_mouse_y(int64_t handle) {
    return vj::stdlib::vj_host_mouse_y_impl(handle);
}

int64_t vj_host_open_audio(void) {
    return vj::stdlib::vj_host_open_audio_impl();
}

bool vj_host_queue_tone(int64_t handle, int64_t frequency_hz, int64_t duration_ms) {
    return vj::stdlib::vj_host_queue_tone_impl(handle, frequency_hz, duration_ms);
}

bool vj_host_close_audio(int64_t handle) {
    return vj::stdlib::vj_host_close_audio_impl(handle);
}

bool vj_host_is_audio(int64_t handle) {
    return vj::stdlib::vj_host_is_audio_impl(handle);
}

}
