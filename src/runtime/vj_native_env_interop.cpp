/** @file vj_native_env_interop.cpp */
#include "vj/runtime/vj_native_env_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_fs_cwd(void) {
    return vj::runtime::fs_cwd_impl();
}

int64_t vj_fs_chdir(const VjNativeString* path) {
    return vj::runtime::fs_chdir_impl(path);
}

VjNativeString* vj_getenv(const VjNativeString* name) {
    return vj::runtime::getenv_impl(name);
}

int64_t vj_setenv(const VjNativeString* name, const VjNativeString* value) {
    return vj::runtime::setenv_impl(name, value);
}

int64_t vj_env_generation(void) {
    return vj::runtime::environment_generation_impl();
}
}
