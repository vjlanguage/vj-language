/** @file vj_native_runtime_obs_interop.cpp */
#include "vj/runtime/vj_native_runtime_obs_impl.hpp"

extern "C" {
size_t vj_native_runtime_live_async_roots(void) {
    return vj::runtime::runtime_live_async_roots_impl();
}

size_t vj_native_runtime_live_returned_roots(void) {
    return vj::runtime::runtime_live_returned_roots_impl();
}

size_t vj_native_runtime_live_async_errors(void) {
    return vj::runtime::runtime_live_async_errors_impl();
}

size_t vj_native_runtime_live_interfaces(void) {
    return vj::runtime::runtime_live_interfaces_impl();
}

size_t vj_native_runtime_live_dynamic_arrays(void) {
    return vj::runtime::runtime_live_dynamic_arrays_impl();
}

size_t vj_native_runtime_live_dynamic_objects(void) {
    return vj::runtime::runtime_live_dynamic_objects_impl();
}

size_t vj_native_runtime_live_boxed_objects(void) {
    return vj::runtime::runtime_live_boxed_objects_impl();
}

size_t vj_native_runtime_live_iterators(void) {
    return vj::runtime::runtime_live_iterators_impl();
}

size_t vj_native_runtime_live_task_handles(void) {
    return vj::runtime::runtime_live_task_handles_impl();
}

int64_t vj_box_any_value_bits(int64_t bits) {
    return vj::runtime::box_any_value_bits_impl(bits);
}
}
