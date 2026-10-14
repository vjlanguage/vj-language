#pragma once

#include <stddef.h>

namespace vj::runtime {

bool native_task_stack_allocate_impl(size_t guard_size, size_t stack_size,
                                     void** out_base, size_t* out_allocation_size,
                                     void** out_usable);
void native_task_stack_deallocate_impl(void* base, size_t allocation_size);

}  // namespace vj::runtime
