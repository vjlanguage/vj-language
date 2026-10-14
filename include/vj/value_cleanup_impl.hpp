#pragma once

#include "vj/value.hpp"

namespace vj::vm {

void vj_free_object_impl(VjObj* obj);
void vj_free_all_objects_impl();

} // namespace vj::vm
