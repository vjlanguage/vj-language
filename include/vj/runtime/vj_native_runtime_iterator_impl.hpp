#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t native_iterator_new_native_impl(int64_t collection);
int64_t native_iterator_new_string_native_impl(const VjNativeString* collection);
bool native_iterator_next_native_impl(int64_t iterator, int64_t* out_value);
void native_iterator_close_native_impl(int64_t iterator);

}  // namespace vj::runtime
