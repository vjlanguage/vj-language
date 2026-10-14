/** @file vj_native_interface_interop.cpp */
#include "vj/runtime/vj_native_interface_impl.hpp"

extern "C" {
int64_t vj_native_interface_call_values(void* interface_value, int64_t interface_id,
                                        int64_t method_index, int64_t arg_count,
                                        const int64_t* args) {
    return vj::runtime::native_interface_call_values_impl(interface_value, interface_id,
                                                           method_index, arg_count, args);
}
int64_t vj_native_interface_call_values_dynamic(void* interface_value, int64_t interface_id,
                                                int64_t method_index, int64_t arg_count,
                                                const int64_t* args) {
    return vj::runtime::native_interface_call_values_dynamic_impl(
        interface_value, interface_id, method_index, arg_count, args);
}
void* vj_native_interface_wrap(int64_t concrete, int64_t interface_id, int64_t method_count,
                               void* const* methods) {
    return vj::runtime::native_interface_wrap_impl(concrete, interface_id, method_count, methods);
}
}
