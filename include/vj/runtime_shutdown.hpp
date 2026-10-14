#pragma once

#include "vj/platform.hpp"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

VJ_API void vj_runtime_install_shutdown_handlers(void);
VJ_API bool vj_runtime_shutdown_requested(void);
VJ_API int vj_runtime_shutdown_signal(void);
VJ_API void vj_runtime_clear_shutdown_request(void);

// Returns a readable process-wide wakeup descriptor after SIGINT/SIGTERM on
// POSIX hosts, or -1 where the host does not provide a pollable descriptor.
// Consumers must treat readiness as a wakeup hint and re-check
// vj_runtime_shutdown_requested().
VJ_API int vj_runtime_shutdown_wakeup_fd(void);

#ifdef __cplusplus
}
#endif
