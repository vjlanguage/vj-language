#pragma once

#include "vj/value.hpp"

namespace vj::vm {

VjIterator* vj_iterator_new_impl(VjValue collection);
bool vj_iterator_next_impl(VjIterator* iter, VjValue* out_value);
VjValue vj_iterator_unpack_impl(VjValue value, size_t index);
void vj_iterator_close_impl(VjIterator* iter);

} // namespace vj::vm
