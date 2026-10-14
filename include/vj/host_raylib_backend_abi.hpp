#pragma once

#include <cstddef>
#include <cstdint>

#include "runtime/vj_native_runtime.hpp"

// The desktop host is optional.  Keep the VM-facing std.host ABI stable while
// allowing server-only hosts to avoid loading GUI and audio frameworks.
constexpr std::uint32_t VJ_HOST_RAYLIB_BACKEND_ABI_VERSION = 1;

struct VjHostRaylibBackendApi {
    std::uint32_t abi_version;
    std::size_t struct_size;
    std::int64_t (*create_window_cstr)(std::int64_t, std::int64_t, const char*, std::int64_t);
    std::int64_t (*create_window)(std::int64_t, std::int64_t, const VjNativeString*, std::int64_t);
    bool (*poll_events)(std::int64_t);
    bool (*begin_frame)(std::int64_t);
    bool (*clear)(std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t);
    bool (*end_frame)(std::int64_t);
    bool (*close)(std::int64_t);
    bool (*is_window)(std::int64_t);
    bool (*poll_input)(std::int64_t);
    bool (*key_down)(std::int64_t, std::int64_t);
    std::int64_t (*mouse_x)(std::int64_t);
    std::int64_t (*mouse_y)(std::int64_t);
    std::int64_t (*open_audio)();
    bool (*queue_tone)(std::int64_t, std::int64_t, std::int64_t);
    bool (*close_audio)(std::int64_t);
    bool (*is_audio)(std::int64_t);
};

extern "C" const VjHostRaylibBackendApi* vj_host_raylib_backend_get_api(std::uint32_t abi_version);
