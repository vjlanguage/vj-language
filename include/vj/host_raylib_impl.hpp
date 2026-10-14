#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::stdlib {

int64_t vj_host_create_window_cstr_impl(int64_t width, int64_t height, const char* title,
                                        int64_t hidden);
int64_t vj_host_create_window_impl(int64_t width, int64_t height, const VjNativeString* title,
                                   int64_t hidden);
bool vj_host_poll_events_impl(int64_t handle);
bool vj_host_begin_frame_impl(int64_t handle);
bool vj_host_clear_impl(int64_t handle, int64_t r, int64_t g, int64_t b, int64_t a);
bool vj_host_end_frame_impl(int64_t handle);
bool vj_host_close_impl(int64_t handle);
bool vj_host_is_window_impl(int64_t handle);
bool vj_host_poll_input_impl(int64_t handle);
bool vj_host_key_down_impl(int64_t handle, int64_t key);
int64_t vj_host_mouse_x_impl(int64_t handle);
int64_t vj_host_mouse_y_impl(int64_t handle);
int64_t vj_host_open_audio_impl(void);
bool vj_host_queue_tone_impl(int64_t handle, int64_t frequency_hz, int64_t duration_ms);
bool vj_host_close_audio_impl(int64_t handle);
bool vj_host_is_audio_impl(int64_t handle);

} // namespace vj::stdlib
