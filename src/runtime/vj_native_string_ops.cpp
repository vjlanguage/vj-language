/** @file vj_native_string_ops.cpp */
#include "vj/runtime/vj_native_string_ops_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#ifdef VJ_USE_UTF8PROC
#include "utf8proc.h"
#endif

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

namespace {

const char* find_bytes(const char* haystack, size_t haystack_length, const char* needle,
                       size_t needle_length) {
    if (!haystack || !needle) {
        return nullptr;
    }
    if (needle_length == 0) {
        return haystack;
    }
    if (needle_length > haystack_length) {
        return nullptr;
    }
    const size_t limit = haystack_length - needle_length;
    for (size_t index = 0; index <= limit; ++index) {
        if (std::memcmp(haystack + index, needle, needle_length) == 0) {
            return haystack + index;
        }
    }
    return nullptr;
}

#ifdef VJ_USE_UTF8PROC
utf8proc_int32_t utf8proc_to_upper_custom(utf8proc_int32_t codepoint, void* data) {
    (void)data;
    return utf8proc_toupper(codepoint);
}

utf8proc_int32_t utf8proc_to_lower_custom(utf8proc_int32_t codepoint, void* data) {
    (void)data;
    return utf8proc_tolower(codepoint);
}

VjNativeString* string_case_map_impl(const VjNativeString* string,
                                     utf8proc_custom_func custom_fn) {
    utf8proc_uint8_t* mapped = nullptr;
    const utf8proc_ssize_t mapped_length = utf8proc_map_custom(
        reinterpret_cast<const utf8proc_uint8_t*>(string->chars),
        static_cast<utf8proc_ssize_t>(string->length), &mapped,
        static_cast<utf8proc_option_t>(UTF8PROC_STABLE), custom_fn, nullptr);
    if (mapped_length < 0 || !mapped) {
        if (mapped) {
            std::free(mapped);
        }
        return native_make_string_cstr_impl("");
    }

    VjNativeString* result = native_make_string_impl(
        reinterpret_cast<const char*>(mapped), static_cast<size_t>(mapped_length));
    std::free(mapped);
    return result;
}
#endif

}  // namespace

VjNativeString* string_concat_impl(const VjNativeString* left, const VjNativeString* right) {
    size_t const left_length = left ? static_cast<size_t>(left->length) : 0;
    size_t const right_length = right ? static_cast<size_t>(right->length) : 0;
    VjNativeString* result = native_make_string_impl(nullptr, left_length + right_length);
    if (!result) {
        return nullptr;
    }
    if (left && left_length > 0) {
        std::memcpy(result->chars, left->chars, left_length);
    }
    if (right && right_length > 0) {
        std::memcpy(result->chars + left_length, right->chars, right_length);
    }
    return result;
}

VjNativeString* string_char_at_impl(const VjNativeString* string, int64_t index) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
    if (index < 0) {
        index += string->length;
    }
    if (index < 0 || index >= string->length) {
        return native_make_string_cstr_impl("");
    }
    return native_make_string_impl(string->chars + index, 1);
}

VjNativeString* string_substring_impl(const VjNativeString* string, int64_t start, int64_t end) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
    int64_t const length = string->length;
    start = std::max<int64_t>(start, 0);
    end = std::min(end, length);
    if (start >= end) {
        return native_make_string_cstr_impl("");
    }
    size_t const sub_length = static_cast<size_t>(end - start);
    return native_make_string_impl(string->chars + start, sub_length);
}

int64_t string_index_of_impl(const VjNativeString* haystack, const VjNativeString* needle) {
    if (!haystack || !needle) {
        return -1;
    }
    if (needle->length == 0) {
        return 0;
    }
    if (needle->length > haystack->length) {
        return -1;
    }
    size_t const limit = static_cast<size_t>(haystack->length - needle->length);
    for (size_t index = 0; index <= limit; ++index) {
        if (std::memcmp(haystack->chars + index, needle->chars,
                        static_cast<size_t>(needle->length)) == 0) {
            return static_cast<int64_t>(index);
        }
    }
    return -1;
}

VjNativeString* string_to_upper_impl(const VjNativeString* string) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
#ifdef VJ_USE_UTF8PROC
    return string_case_map_impl(string, utf8proc_to_upper_custom);
#else
    size_t const length = static_cast<size_t>(string->length);
    VjNativeString* result = native_make_string_impl(nullptr, length);
    if (!result) {
        return nullptr;
    }
    for (size_t index = 0; index < length; ++index) {
        result->chars[index] =
            static_cast<char>(std::toupper(static_cast<unsigned char>(string->chars[index])));
    }
    return result;
#endif
}

VjNativeString* string_to_lower_impl(const VjNativeString* string) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
#ifdef VJ_USE_UTF8PROC
    return string_case_map_impl(string, utf8proc_to_lower_custom);
#else
    size_t const length = static_cast<size_t>(string->length);
    VjNativeString* result = native_make_string_impl(nullptr, length);
    if (!result) {
        return nullptr;
    }
    for (size_t index = 0; index < length; ++index) {
        result->chars[index] =
            static_cast<char>(std::tolower(static_cast<unsigned char>(string->chars[index])));
    }
    return result;
#endif
}

VjNativeString* string_trim_impl(const VjNativeString* string) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
    size_t start = 0;
    size_t end = static_cast<size_t>(string->length);
    while (start < end && std::isspace(static_cast<unsigned char>(string->chars[start]))) {
        ++start;
    }
    while (end > start && std::isspace(static_cast<unsigned char>(string->chars[end - 1]))) {
        --end;
    }
    return native_make_string_impl(string->chars + start, end - start);
}

bool string_starts_with_impl(const VjNativeString* string, const VjNativeString* prefix) {
    if (!string || !prefix) {
        return false;
    }
    if (prefix->length > string->length) {
        return false;
    }
    return std::memcmp(string->chars, prefix->chars, static_cast<size_t>(prefix->length)) == 0;
}

bool string_ends_with_impl(const VjNativeString* string, const VjNativeString* suffix) {
    if (!string || !suffix) {
        return false;
    }
    if (suffix->length > string->length) {
        return false;
    }
    size_t const offset = static_cast<size_t>(string->length - suffix->length);
    return std::memcmp(string->chars + offset, suffix->chars,
                       static_cast<size_t>(suffix->length)) == 0;
}

bool string_contains_impl(const VjNativeString* haystack, const VjNativeString* needle) {
    if (!haystack || !needle) {
        return false;
    }
    if (needle->length == 0) {
        return true;
    }
    return find_bytes(haystack->chars, static_cast<size_t>(haystack->length), needle->chars,
                      static_cast<size_t>(needle->length)) != nullptr;
}

VjNativeString* string_replace_impl(const VjNativeString* string, const VjNativeString* old_sub,
                                    const VjNativeString* new_sub) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }
    if (!old_sub || old_sub->length == 0) {
        return native_clone_string_impl(string);
    }
    const char* new_chars = new_sub ? new_sub->chars : "";
    size_t const new_length = new_sub ? static_cast<size_t>(new_sub->length) : 0;
    size_t const old_length = static_cast<size_t>(old_sub->length);

    size_t count = 0;
    for (size_t index = 0; index + old_length <= static_cast<size_t>(string->length);) {
        if (std::memcmp(string->chars + index, old_sub->chars, old_length) == 0) {
            ++count;
            index += old_length;
        } else {
            ++index;
        }
    }
    if (count == 0) {
        return native_clone_string_impl(string);
    }

    size_t const result_length =
        static_cast<size_t>(string->length) + (count * (new_length - old_length));
    VjNativeString* result = native_make_string_impl(nullptr, result_length);
    if (!result) {
        return nullptr;
    }

    size_t source = 0;
    size_t destination = 0;
    while (source < static_cast<size_t>(string->length)) {
        if (source + old_length <= static_cast<size_t>(string->length) &&
            std::memcmp(string->chars + source, old_sub->chars, old_length) == 0) {
            if (new_length > 0) {
                std::memcpy(result->chars + destination, new_chars, new_length);
                destination += new_length;
            }
            source += old_length;
        } else {
            result->chars[destination++] = string->chars[source++];
        }
    }
    return result;
}

#ifdef VJ_USE_UTF8PROC
namespace {

utf8proc_option_t utf8proc_options(unsigned flags) {
    // utf8proc_option_t is a third-party bitmask enum; combinations are valid
    // although the vendor declaration lists only individual flag values.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    return static_cast<utf8proc_option_t>(flags);
}

}  // namespace
#endif

VjNativeString* string_normalize_impl(const VjNativeString* string, const VjNativeString* form) {
    if (!string) {
        return native_make_string_cstr_impl("");
    }

#ifdef VJ_USE_UTF8PROC
    utf8proc_uint8_t* normalized = nullptr;
    utf8proc_option_t options = utf8proc_options(UTF8PROC_STABLE | UTF8PROC_COMPOSE);
    if (form) {
        if (form->length == 3 && std::memcmp(form->chars, "NFD", 3) == 0) {
            options = utf8proc_options(UTF8PROC_STABLE | UTF8PROC_DECOMPOSE);
        } else if (form->length == 4 && std::memcmp(form->chars, "NFKC", 4) == 0) {
            options = utf8proc_options(UTF8PROC_STABLE | UTF8PROC_COMPOSE | UTF8PROC_COMPAT);
        } else if (form->length == 4 && std::memcmp(form->chars, "NFKD", 4) == 0) {
            options = utf8proc_options(UTF8PROC_STABLE | UTF8PROC_DECOMPOSE | UTF8PROC_COMPAT);
        }
    }

    const utf8proc_ssize_t normalized_length = utf8proc_map(
        reinterpret_cast<const utf8proc_uint8_t*>(string->chars),
        static_cast<utf8proc_ssize_t>(string->length),
        &normalized,
        options);

    if (normalized_length < 0 || !normalized) {
        return native_make_string_cstr_impl("");
    }

    VjNativeString* result = native_make_string_impl(
        reinterpret_cast<const char*>(normalized), static_cast<size_t>(normalized_length));
    std::free(normalized);
    return result;
#else
    (void)form;
    return native_clone_string_impl(string);
#endif
}

namespace {

int64_t box_owned_string(VjNativeString* value) {
    int64_t const boxed = vj_box_string_value(value);
    vj_heap_free(value);
    return boxed;
}

}  // namespace

int64_t string_split_impl(const VjNativeString* string, const VjNativeString* delimiter) {
    int64_t array = vj_array_new();
    if (!string || !delimiter) {
        return array;
    }

    if (delimiter->length == 0) {
        for (size_t index = 0; index < static_cast<size_t>(string->length); ++index) {
            VjNativeString* part = native_make_string_impl(string->chars + index, 1);
            if (!part) {
                return array;
            }
            array = vj_array_push(array, box_owned_string(part));
        }
        return array;
    }

    const char* cursor = string->chars;
    const char* end = string->chars + string->length;
    const char* found = nullptr;
    while ((found = find_bytes(cursor, static_cast<size_t>(end - cursor), delimiter->chars,
                               static_cast<size_t>(delimiter->length))) != nullptr) {
        VjNativeString* part = native_make_string_impl(cursor, static_cast<size_t>(found - cursor));
        if (!part) {
            return array;
        }
        array = vj_array_push(array, box_owned_string(part));
        cursor = found + delimiter->length;
    }

    VjNativeString* tail = native_make_string_impl(cursor, static_cast<size_t>(end - cursor));
    if (!tail) {
        return array;
    }
    return vj_array_push(array, box_owned_string(tail));
}

}  // namespace vj::runtime
