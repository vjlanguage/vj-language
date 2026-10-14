/**
 * @file host_raylib.cpp
 * @brief raylib HostWindow + HostGfx + HostInput + HostAudio (HOST-001..003).
 */

#include "stdlib/host_raylib.hpp"
#include "vj/host_raylib_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

#ifdef VJ_HAS_RAYLIB
#include <raylib.h>
#endif

namespace {

struct HostWindowRecord {
    int64_t handle = 0;
    bool closed = true;
    bool live = false;
};

#ifdef VJ_HAS_RAYLIB
struct HostAudioRecord {
    int64_t handle = 0;
    bool closed = true;
    bool live = false;
    Sound sound{};
    bool has_sound = false;
};
#endif

std::mutex g_host_mutex;
std::vector<HostWindowRecord> g_windows;
int64_t g_next_handle = 1;
int64_t g_active_handle = 0;

#ifdef VJ_HAS_RAYLIB
std::vector<HostAudioRecord> g_audio;
int64_t g_next_audio_handle = 1;
int64_t g_active_audio_handle = 0;
#endif

#ifdef VJ_HAS_RAYLIB

HostWindowRecord* find_locked(int64_t handle) {
    for (HostWindowRecord& record : g_windows) {
        if (record.handle == handle) return &record;
    }
    return nullptr;
}

HostWindowRecord* live_locked(int64_t handle) {
    HostWindowRecord* record = find_locked(handle);
    if (!record || record->closed || !record->live) return nullptr;
    return record;
}

HostAudioRecord* find_audio_locked(int64_t handle) {
    for (HostAudioRecord& record : g_audio) {
        if (record.handle == handle) return &record;
    }
    return nullptr;
}

HostAudioRecord* live_audio_locked(int64_t handle) {
    HostAudioRecord* record = find_audio_locked(handle);
    if (!record || record->closed || !record->live) return nullptr;
    return record;
}

void unload_audio_sound_locked(HostAudioRecord* record) {
    if (!record || !record->has_sound) return;
    StopSound(record->sound);
    UnloadSound(record->sound);
    record->sound = Sound{};
    record->has_sound = false;
}

#endif

}  // namespace

#define vj_host_create_window_cstr vj_host_create_window_cstr_impl
#define vj_host_create_window vj_host_create_window_impl
#define vj_host_poll_events vj_host_poll_events_impl
#define vj_host_begin_frame vj_host_begin_frame_impl
#define vj_host_clear vj_host_clear_impl
#define vj_host_end_frame vj_host_end_frame_impl
#define vj_host_close vj_host_close_impl
#define vj_host_is_window vj_host_is_window_impl
#define vj_host_poll_input vj_host_poll_input_impl
#define vj_host_key_down vj_host_key_down_impl
#define vj_host_mouse_x vj_host_mouse_x_impl
#define vj_host_mouse_y vj_host_mouse_y_impl
#define vj_host_open_audio vj_host_open_audio_impl
#define vj_host_queue_tone vj_host_queue_tone_impl
#define vj_host_close_audio vj_host_close_audio_impl
#define vj_host_is_audio vj_host_is_audio_impl

namespace vj::stdlib {

int64_t vj_host_create_window_cstr(int64_t width, int64_t height, const char* title,
                                   int64_t hidden) {
#ifndef VJ_HAS_RAYLIB
    (void)width;
    (void)height;
    (void)title;
    (void)hidden;
    return 0;
#else
    if (width <= 0 || height <= 0 || !title) return 0;

    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (g_active_handle != 0) {
        // raylib owns a single process window; refuse a second live surface.
        return 0;
    }

    if (hidden != 0) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
    }
    InitWindow(static_cast<int>(width), static_cast<int>(height), title);
    if (!IsWindowReady()) return 0;

    HostWindowRecord record;
    record.handle = g_next_handle++;
    if (record.handle == 0) record.handle = g_next_handle++;
    record.closed = false;
    record.live = true;
    g_windows.push_back(record);
    g_active_handle = record.handle;
    return record.handle;
#endif
}

int64_t vj_host_create_window(int64_t width, int64_t height, const VjNativeString* title,
                              int64_t hidden) {
    if (!title) return 0;
    return vj_host_create_window_cstr(width, height, title->chars, hidden);
}

bool vj_host_poll_events(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    HostWindowRecord const* record = live_locked(handle);
    if (!record) return false;
    // PollInputEvents is invoked inside WindowShouldClose/BeginDrawing on most
    // backends; expose an explicit poll that also reports close requests.
    if (WindowShouldClose()) {
        return false;
    }
    return true;
#endif
}

bool vj_host_begin_frame(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return false;
    BeginDrawing();
    return true;
#endif
}

bool vj_host_clear(int64_t handle, int64_t r, int64_t g, int64_t b, int64_t a) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    (void)r;
    (void)g;
    (void)b;
    (void)a;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return false;
    auto clamp = [](int64_t v) -> unsigned char {
        if (v < 0) return 0;
        if (v > 255) return 255;
        return static_cast<unsigned char>(v);
    };
    ClearBackground(Color{clamp(r), clamp(g), clamp(b), clamp(a)});
    return true;
#endif
}

bool vj_host_end_frame(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return false;
    EndDrawing();
    return true;
#endif
}

bool vj_host_close(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    HostWindowRecord* record = find_locked(handle);
    if (!record || record->closed) return false;
    if (record->live && g_active_handle == handle) {
        CloseWindow();
        g_active_handle = 0;
    }
    record->live = false;
    record->closed = true;
    return true;
#endif
}

bool vj_host_is_window(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    return live_locked(handle) != nullptr;
#endif
}

bool vj_host_poll_input(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return false;
    PollInputEvents();
    return true;
#endif
}

bool vj_host_key_down(int64_t handle, int64_t key) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    (void)key;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return false;
    if (key < 0 || key > 512) return false;
    return IsKeyDown(static_cast<int>(key));
#endif
}

int64_t vj_host_mouse_x(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return -1;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return -1;
    return GetMouseX();
#endif
}

int64_t vj_host_mouse_y(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return -1;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (!live_locked(handle)) return -1;
    return GetMouseY();
#endif
}

int64_t vj_host_open_audio(void) {
#ifndef VJ_HAS_RAYLIB
    return 0;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    if (g_active_audio_handle != 0) {
        // raylib owns one process audio device; refuse a second live device.
        return 0;
    }

    InitAudioDevice();
    if (!IsAudioDeviceReady()) return 0;
    // Keep automation silent while still exercising the real device path.
    SetMasterVolume(0.0F);

    HostAudioRecord record;
    record.handle = g_next_audio_handle++;
    if (record.handle == 0) record.handle = g_next_audio_handle++;
    record.closed = false;
    record.live = true;
    record.has_sound = false;
    g_audio.push_back(record);
    g_active_audio_handle = record.handle;
    return record.handle;
#endif
}

bool vj_host_queue_tone(int64_t handle, int64_t frequency_hz, int64_t duration_ms) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    (void)frequency_hz;
    (void)duration_ms;
    return false;
#else
    if (frequency_hz <= 0 || frequency_hz > 20000) return false;
    if (duration_ms <= 0 || duration_ms > 2000) return false;

    std::lock_guard<std::mutex> const lock(g_host_mutex);
    HostAudioRecord* record = live_audio_locked(handle);
    if (!record || !IsAudioDeviceReady()) return false;

    const int sample_rate = 44100;
    int frame_count = static_cast<int>((sample_rate * duration_ms) / 1000);
    frame_count = std::max(frame_count, 1);

    const int byte_count = frame_count * static_cast<int>(sizeof(short));
    auto* samples = static_cast<short*>(MemAlloc(static_cast<unsigned int>(byte_count)));
    if (!samples) return false;

    const double step = 2.0 * 3.14159265358979323846 * static_cast<double>(frequency_hz) /
                        static_cast<double>(sample_rate);
    double phase = 0.0;
    for (int i = 0; i < frame_count; ++i) {
        samples[i] = static_cast<short>(std::sin(phase) * 12000.0);
        phase += step;
    }

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(frame_count);
    wave.sampleRate = static_cast<unsigned int>(sample_rate);
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;

    Sound const sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    if (sound.frameCount == 0) return false;

    unload_audio_sound_locked(record);
    record->sound = sound;
    record->has_sound = true;
    PlaySound(record->sound);
    return true;
#endif
}

bool vj_host_close_audio(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    HostAudioRecord* record = find_audio_locked(handle);
    if (!record || record->closed) return false;
    unload_audio_sound_locked(record);
    if (record->live && g_active_audio_handle == handle) {
        CloseAudioDevice();
        g_active_audio_handle = 0;
    }
    record->live = false;
    record->closed = true;
    return true;
#endif
}

bool vj_host_is_audio(int64_t handle) {
#ifndef VJ_HAS_RAYLIB
    (void)handle;
    return false;
#else
    std::lock_guard<std::mutex> const lock(g_host_mutex);
    return live_audio_locked(handle) != nullptr;
#endif
}

} // namespace vj::stdlib

#undef vj_host_create_window_cstr
#undef vj_host_create_window
#undef vj_host_poll_events
#undef vj_host_begin_frame
#undef vj_host_clear
#undef vj_host_end_frame
#undef vj_host_close
#undef vj_host_is_window
#undef vj_host_poll_input
#undef vj_host_key_down
#undef vj_host_mouse_x
#undef vj_host_mouse_y
#undef vj_host_open_audio
#undef vj_host_queue_tone
#undef vj_host_close_audio
#undef vj_host_is_audio
