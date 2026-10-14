/** @file vj_native_env.cpp */
#include "vj/runtime/vj_native_env_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstring>
#include <limits.h>
#include <unistd.h>

#include "vj/platform.hpp"

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

VjNativeString* fs_cwd_impl(void) {
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof(buf))) {
        return native_make_string_cstr_impl(buf);
    }
    return native_make_string_cstr_impl(".");
}

int64_t fs_chdir_impl(const VjNativeString* path) {
    if (!path) {
        return 0;
    }
    return chdir(path->chars) == 0 ? 1 : 0;
}

VjNativeString* getenv_impl(const VjNativeString* name) {
    if (!name || name->length == 0) {
        return native_make_string_impl("", 0);
    }
    const char* value = vj_platform_getenv(name->chars);
    if (!value) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_cstr_impl(value);
}

int64_t setenv_impl(const VjNativeString* name, const VjNativeString* value) {
    if (!name || name->length == 0 || !value) {
        return 0;
    }
    return vj_platform_setenv(name->chars, value->chars) ? 1 : 0;
}

int64_t environment_generation_impl(void) {
    return static_cast<int64_t>(vj_platform_environment_generation());
}

}  // namespace vj::runtime
