#pragma once

#include "vj/runtime_shutdown.hpp"
#include "vj/utils/platform_impl.hpp"

namespace vj::runtime {

struct ProcessShutdownControl {
    bool (*requested)();
    int (*wakeup_fd)();
};

inline ProcessShutdownControl process_shutdown_control() {
    // A CLI may link the standalone runtime while its VM lives in the shared
    // application runtime. Both the flag consumer and the libuv wakeup must
    // observe the executable's signal-handler state, not separate DSO copies.
    auto const requested = reinterpret_cast<decltype(ProcessShutdownControl::requested)>(
        vj::utils::vj_dylib_default_sym_impl("vj_runtime_shutdown_requested"));
    auto const wakeup_fd = reinterpret_cast<decltype(ProcessShutdownControl::wakeup_fd)>(
        vj::utils::vj_dylib_default_sym_impl("vj_runtime_shutdown_wakeup_fd"));
    if (requested && wakeup_fd) return {requested, wakeup_fd};
    return {vj_runtime_shutdown_requested, vj_runtime_shutdown_wakeup_fd};
}

} // namespace vj::runtime
