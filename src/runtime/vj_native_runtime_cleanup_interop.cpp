/** @file vj_native_runtime_cleanup_interop.cpp */
#include "vj/runtime/vj_native_runtime_cleanup_impl.hpp"

extern "C" {
void vj_native_runtime_cleanup(void) {
    vj::runtime::native_runtime_cleanup_impl();
}
}
