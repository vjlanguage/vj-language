/** @file vj_native_process_args.cpp */
#include "vj/runtime/vj_native_process_args_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/process_args.hpp"

#include <cstring>

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

namespace {

int64_t box_owned_string(VjNativeString* value) {
    int64_t const boxed = vj_box_string_value(value);
    vj_heap_free(value);
    return boxed;
}

}  // namespace

int64_t args_snapshot_impl(void) {
    vj_process_args_ensure_os();
    size_t const count = vj_process_args_count();
    int64_t result = vj_array_new();
    if (!result) {
        return 0;
    }
    for (size_t i = 0; i < count; ++i) {
        const char* text = vj_process_args_at(i);
        if (!text) {
            text = "";
        }
        VjNativeString* boxed = native_make_string_impl(text, std::strlen(text));
        if (!boxed) {
            return 0;
        }
        result = vj_array_push(result, box_owned_string(boxed));
    }
    return result;
}

}  // namespace vj::runtime
