#pragma once

#include <stdint.h>

namespace vj::runtime {

void fs_handle_cleanup_impl(void);
bool reflect_fs_handle_exists_impl(int64_t handle);

}  // namespace vj::runtime
