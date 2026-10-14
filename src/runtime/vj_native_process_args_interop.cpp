/** @file vj_native_process_args_interop.cpp */
#include "vj/runtime/vj_native_process_args_impl.hpp"

extern "C" {
int64_t vj_args_snapshot(void) {
    return vj::runtime::args_snapshot_impl();
}
}
