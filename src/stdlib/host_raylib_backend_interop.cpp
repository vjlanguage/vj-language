#include "stdlib/host_raylib.hpp"
#include "vj/host_raylib_backend_abi.hpp"

namespace {

const VjHostRaylibBackendApi k_api = {
    VJ_HOST_RAYLIB_BACKEND_ABI_VERSION,
    sizeof(VjHostRaylibBackendApi),
    vj::stdlib::vj_host_create_window_cstr_impl,
    vj::stdlib::vj_host_create_window_impl,
    vj::stdlib::vj_host_poll_events_impl,
    vj::stdlib::vj_host_begin_frame_impl,
    vj::stdlib::vj_host_clear_impl,
    vj::stdlib::vj_host_end_frame_impl,
    vj::stdlib::vj_host_close_impl,
    vj::stdlib::vj_host_is_window_impl,
    vj::stdlib::vj_host_poll_input_impl,
    vj::stdlib::vj_host_key_down_impl,
    vj::stdlib::vj_host_mouse_x_impl,
    vj::stdlib::vj_host_mouse_y_impl,
    vj::stdlib::vj_host_open_audio_impl,
    vj::stdlib::vj_host_queue_tone_impl,
    vj::stdlib::vj_host_close_audio_impl,
    vj::stdlib::vj_host_is_audio_impl,
};

}  // namespace

extern "C" const VjHostRaylibBackendApi* vj_host_raylib_backend_get_api(std::uint32_t abi_version) {
    return abi_version == VJ_HOST_RAYLIB_BACKEND_ABI_VERSION ? &k_api : nullptr;
}
