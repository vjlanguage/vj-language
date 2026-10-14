/** @file vj_native_iterator_interop.cpp */
#include "vj/runtime/vj_native_iterator_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_iterator_new_native(int64_t collection) {
    return vj::runtime::iterator_new_native_impl(collection);
}

int64_t vj_iterator_new_string_native(const VjNativeString* collection) {
    return vj::runtime::iterator_new_string_native_impl(collection);
}

bool vj_iterator_next_native(int64_t iterator, int64_t* out_value) {
    return vj::runtime::iterator_next_native_impl(iterator, out_value);
}

void vj_iterator_close_native(int64_t iterator) {
    vj::runtime::iterator_close_native_impl(iterator);
}
}
