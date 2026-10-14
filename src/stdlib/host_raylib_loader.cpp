#include "vj/host_raylib_backend_abi.hpp"
#include "runtime/optional_backend_integrity.hpp"
#include "runtime/runtime_layout.hpp"
#include "vj/platform.hpp"

#include <mutex>
#include <string>

namespace {

struct BackendState {
    std::mutex mutex;
    VjDylib library = nullptr;
    const VjHostRaylibBackendApi* api = nullptr;
};

const char* backend_name() {
#ifdef VJ_OS_WINDOWS
    return "vj_host_raylib_backend.dll";
#elif defined(VJ_OS_MACOS)
    return "libvj_host_raylib_backend.dylib";
#else
    return "libvj_host_raylib_backend.so";
#endif
}

const VjHostRaylibBackendApi* backend() {
    static BackendState state;
    std::lock_guard lock(state.mutex);
    if (state.api) return state.api;
    char path[4096] = {};
    if (!vj_runtime_resolve_library_path(VjRuntimeLibraryLocation::OptionalBackend, backend_name(),
                                         path, sizeof(path))) {
        return nullptr;
    }
    std::string error;
    if (!vj_verify_optional_backend_integrity(path, backend_name(), &error)) return nullptr;
    VjDylib library = vj_dylib_open(path);
    if (!library) return nullptr;
    using GetApi = const VjHostRaylibBackendApi* (*)(std::uint32_t);
    const auto get_api = reinterpret_cast<GetApi>(
        vj_dylib_sym(library, "vj_host_raylib_backend_get_api"));
    const VjHostRaylibBackendApi* api = get_api
        ? get_api(VJ_HOST_RAYLIB_BACKEND_ABI_VERSION)
        : nullptr;
    if (!api || api->abi_version != VJ_HOST_RAYLIB_BACKEND_ABI_VERSION ||
        api->struct_size != sizeof(VjHostRaylibBackendApi) || !api->create_window_cstr ||
        !api->create_window || !api->poll_events || !api->begin_frame || !api->clear ||
        !api->end_frame || !api->close || !api->is_window || !api->poll_input ||
        !api->key_down || !api->mouse_x || !api->mouse_y || !api->open_audio ||
        !api->queue_tone || !api->close_audio || !api->is_audio) {
        vj_dylib_close(library);
        return nullptr;
    }
    state.library = library;
    state.api = api;
    return api;
}

}  // namespace

extern "C" {

int64_t vj_host_create_window_cstr(int64_t w, int64_t h, const char* title, int64_t hidden) { auto* a = backend(); return a ? a->create_window_cstr(w, h, title, hidden) : 0; }
int64_t vj_host_create_window(int64_t w, int64_t h, const VjNativeString* title, int64_t hidden) { auto* a = backend(); return a ? a->create_window(w, h, title, hidden) : 0; }
bool vj_host_poll_events(int64_t v) { auto* a = backend(); return a && a->poll_events(v); }
bool vj_host_begin_frame(int64_t v) { auto* a = backend(); return a && a->begin_frame(v); }
bool vj_host_clear(int64_t v, int64_t r, int64_t g, int64_t b, int64_t alpha) { auto* a = backend(); return a && a->clear(v, r, g, b, alpha); }
bool vj_host_end_frame(int64_t v) { auto* a = backend(); return a && a->end_frame(v); }
bool vj_host_close(int64_t v) { auto* a = backend(); return a && a->close(v); }
bool vj_host_is_window(int64_t v) { auto* a = backend(); return a && a->is_window(v); }
bool vj_host_poll_input(int64_t v) { auto* a = backend(); return a && a->poll_input(v); }
bool vj_host_key_down(int64_t v, int64_t key) { auto* a = backend(); return a && a->key_down(v, key); }
int64_t vj_host_mouse_x(int64_t v) { auto* a = backend(); return a ? a->mouse_x(v) : -1; }
int64_t vj_host_mouse_y(int64_t v) { auto* a = backend(); return a ? a->mouse_y(v) : -1; }
int64_t vj_host_open_audio() { auto* a = backend(); return a ? a->open_audio() : 0; }
bool vj_host_queue_tone(int64_t v, int64_t hz, int64_t ms) { auto* a = backend(); return a && a->queue_tone(v, hz, ms); }
bool vj_host_close_audio(int64_t v) { auto* a = backend(); return a && a->close_audio(v); }
bool vj_host_is_audio(int64_t v) { auto* a = backend(); return a && a->is_audio(v); }

}
