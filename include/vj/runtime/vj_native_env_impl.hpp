#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* fs_cwd_impl(void);
int64_t fs_chdir_impl(const VjNativeString* path);
VjNativeString* getenv_impl(const VjNativeString* name);
int64_t setenv_impl(const VjNativeString* name, const VjNativeString* value);
int64_t environment_generation_impl(void);

}  // namespace vj::runtime
