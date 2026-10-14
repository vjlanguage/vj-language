/** @file vj_native_runtime_obs.cpp */
#include "vj/runtime/vj_native_runtime_obs_impl.hpp"
#include "vj/runtime/vj_native_runtime_obs_runtime_impl.hpp"

namespace vj::runtime {

size_t runtime_live_async_roots_impl(void) {
    return native_runtime_live_async_roots_impl();
}

size_t runtime_live_returned_roots_impl(void) {
    return native_runtime_live_returned_roots_impl();
}

size_t runtime_live_async_errors_impl(void) {
    return native_runtime_live_async_errors_impl();
}

size_t runtime_live_interfaces_impl(void) {
    return native_runtime_live_interfaces_impl();
}

size_t runtime_live_dynamic_arrays_impl(void) {
    return native_runtime_live_dynamic_arrays_impl();
}

size_t runtime_live_dynamic_objects_impl(void) {
    return native_runtime_live_dynamic_objects_impl();
}

size_t runtime_live_boxed_objects_impl(void) {
    return native_runtime_live_boxed_objects_impl();
}

size_t runtime_live_iterators_impl(void) {
    return native_runtime_live_iterators_impl();
}

size_t runtime_live_task_handles_impl(void) {
    return native_runtime_live_task_handles_impl();
}

int64_t box_any_value_bits_impl(int64_t bits) {
    return native_box_any_value_bits_impl(bits);
}

}  // namespace vj::runtime
