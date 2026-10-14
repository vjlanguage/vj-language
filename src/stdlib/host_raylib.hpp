/**
 * @file host_raylib.h
 * @brief Shared raylib HostWindow/HostGfx/HostInput/HostAudio ownership (HOST-001..003).
 *
 * Selected host backend: raysan5/raylib (Phase A). SDL remains deferred.
 * Owner library set also includes libuv and CAF for later tracks — see
 * docs/plan/vj-language-star-max-library-selection-2026-07-30.md.
 */

#ifndef VJ_HOST_RAYLIB_H
#define VJ_HOST_RAYLIB_H

#include <cstdint>

struct VjNativeString;

extern "C" {

/** Create a host window (+ gfx surface). Returns 0 on failure. */
int64_t vj_host_create_window(int64_t width, int64_t height, const struct VjNativeString* title,
                              int64_t hidden);

/** Poll OS events. Returns true while the window remains open. */
bool vj_host_poll_events(int64_t handle);

bool vj_host_begin_frame(int64_t handle);
bool vj_host_clear(int64_t handle, int64_t r, int64_t g, int64_t b, int64_t a);
bool vj_host_end_frame(int64_t handle);

/** Close window once; second close fails closed (returns false). */
bool vj_host_close(int64_t handle);

bool vj_host_is_window(int64_t handle);

/** HostInput (HOST-002): poll + snapshot queries on the live window. */
bool vj_host_poll_input(int64_t handle);
bool vj_host_key_down(int64_t handle, int64_t key);
int64_t vj_host_mouse_x(int64_t handle);
int64_t vj_host_mouse_y(int64_t handle);

/** HostAudio (HOST-003): open device, queue a short tone, close once. */
int64_t vj_host_open_audio(void);
bool vj_host_queue_tone(int64_t handle, int64_t frequency_hz, int64_t duration_ms);
bool vj_host_close_audio(int64_t handle);
bool vj_host_is_audio(int64_t handle);

/** Core entry used by the VM path (title is a C string). */
int64_t vj_host_create_window_cstr(int64_t width, int64_t height, const char* title,
                                   int64_t hidden);

}

// Internal implementation seam used by the optional desktop backend.  The
// public C functions above remain the only VM/native ABI.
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
int64_t vj_host_open_audio_impl();
bool vj_host_queue_tone_impl(int64_t handle, int64_t frequency_hz, int64_t duration_ms);
bool vj_host_close_audio_impl(int64_t handle);
bool vj_host_is_audio_impl(int64_t handle);
}  // namespace vj::stdlib

#endif /* VJ_HOST_RAYLIB_H */
