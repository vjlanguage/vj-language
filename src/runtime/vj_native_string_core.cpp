/** @file vj_native_string_core.cpp */
#include "vj/runtime/vj_native_string_core_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/runtime/vj_native_l5_budget_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstring>
#include <cstdlib>
#include <cstdio>

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

VjNativeString* native_make_string_impl(const char* data, size_t length) {
    if (!l5_native_allocation_permitted_impl()) return nullptr;
    VjNativeString* string = static_cast<VjNativeString*>(
        vj_heap_alloc(sizeof(VjNativeString) + length + 1));
    if (!string) return nullptr;
    string->length = static_cast<int64_t>(length);
    if (length > 0 && data) {
        std::memcpy(string->chars, data, length);
    }
    string->chars[length] = '\0';
    return string;
}

VjNativeString* native_make_string_cstr_impl(const char* cstr) {
    if (!cstr) return native_make_string_impl("", 0);
    return native_make_string_impl(cstr, std::strlen(cstr));
}

VjNativeString* native_clone_string_impl(const VjNativeString* string) {
    if (!string) return native_make_string_impl("", 0);
    return native_make_string_impl(string->chars, static_cast<size_t>(string->length));
}

VjNativeString* string_from_bytes_impl(const char* data, int64_t length) {
    if (!data || length <= 0) {
        return native_make_string_cstr_impl("");
    }
    return native_make_string_impl(data, static_cast<size_t>(length));
}

const char* native_string_data_impl(const VjNativeString* string) {
    return string ? string->chars : "";
}

int64_t native_string_length_impl(const VjNativeString* string) {
    return string ? string->length : 0;
}

bool string_equals_impl(const VjNativeString* left, const VjNativeString* right) {
    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] string.eq left=%p len=%lld text=%s right=%p len=%lld text=%s\n",
                     static_cast<const void*>(left), left ? static_cast<long long>(left->length) : -1LL,
                     left ? left->chars : "<null>", static_cast<const void*>(right),
                     right ? static_cast<long long>(right->length) : -1LL,
                     right ? right->chars : "<null>");
    }
    if (left == right) {
        return true;
    }
    if (!left || !right) {
        return false;
    }
    if (left->length != right->length) {
        return false;
    }
    return std::memcmp(left->chars, right->chars, static_cast<size_t>(left->length)) == 0;
}

}  // namespace vj::runtime
