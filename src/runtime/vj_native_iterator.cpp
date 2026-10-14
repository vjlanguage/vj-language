/** @file vj_native_iterator.cpp */
#include "vj/runtime/vj_native_iterator_impl.hpp"
#include "vj/runtime/vj_native_runtime_iterator_impl.hpp"

namespace vj::runtime {

int64_t iterator_new_native_impl(int64_t collection) {
    return native_iterator_new_native_impl(collection);
}

int64_t iterator_new_string_native_impl(const VjNativeString* collection) {
    return native_iterator_new_string_native_impl(collection);
}

bool iterator_next_native_impl(int64_t iterator, int64_t* out_value) {
    return native_iterator_next_native_impl(iterator, out_value);
}

void iterator_close_native_impl(int64_t iterator) {
    native_iterator_close_native_impl(iterator);
}

}  // namespace vj::runtime
