/** @file vj_native_task_platform.cpp */
#include "vj/runtime/vj_native_task_platform_impl.hpp"

#include <limits>

#ifndef _WIN32
#include <sys/mman.h>
#endif

namespace vj::runtime {

bool native_task_stack_allocate_impl(size_t guard_size, size_t stack_size,
                                     void** out_base, size_t* out_allocation_size,
                                     void** out_usable) {
    if (!out_base || !out_allocation_size || !out_usable || guard_size == 0 || stack_size == 0 ||
        guard_size > std::numeric_limits<size_t>::max() - stack_size) {
        return false;
    }
    *out_base = nullptr;
    *out_allocation_size = 0;
    *out_usable = nullptr;
#ifdef _WIN32
    return false;
#else
    size_t const total = guard_size + stack_size;
    void* const memory = mmap(nullptr, total, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) return false;
    if (mprotect(memory, guard_size, PROT_NONE) != 0) {
        munmap(memory, total);
        return false;
    }
    *out_base = memory;
    *out_allocation_size = total;
    *out_usable = static_cast<char*>(memory) + guard_size;
    return true;
#endif
}

void native_task_stack_deallocate_impl(void* base, size_t allocation_size) {
#ifndef _WIN32
    if (base && allocation_size != 0) munmap(base, allocation_size);
#else
    (void)base;
    (void)allocation_size;
#endif
}

}  // namespace vj::runtime
