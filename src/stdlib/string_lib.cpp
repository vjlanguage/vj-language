/**
 * @file string_lib.cpp
 * @brief String manipulation functions backed by length-aware VjString bytes
 * @note Public C symbols are emitted only by string_lib_interop.cpp.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/string_lib.hpp"
#include "vj/value.hpp"
#include "vj/memory.hpp"
#include "vj/string_lib_impl.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifdef VJ_USE_UTF8PROC
#include "utf8proc.h"
#endif

namespace vj::str {

static inline std::string_view string_view_of(const VjString* s) {
    return s ? std::string_view{s->chars, s->length} : std::string_view{};
}

static inline bool starts_with(std::string_view str, std::string_view prefix) {
    return str.size() >= prefix.size() && str.substr(0, prefix.size()) == prefix;
}

static inline bool ends_with(std::string_view str, std::string_view suffix) {
    return str.size() >= suffix.size() && str.substr(str.size() - suffix.size()) == suffix;
}

static inline VjValue value_from_bytes(const char* bytes, size_t len) {
    return vj_value_string(vj_string_new(bytes, len));
}

static inline const char* find_bytes(const char* haystack, size_t haystack_len, const char* needle,
                                     size_t needle_len) {
    if (!haystack || !needle) {
        return nullptr;
    }
    if (needle_len == 0) {
        return haystack;
    }
    if (needle_len > haystack_len) {
        return nullptr;
    }

    const size_t limit = haystack_len - needle_len;
    for (size_t i = 0; i <= limit; ++i) {
        if (std::memcmp(haystack + i, needle, needle_len) == 0) {
            return haystack + i;
        }
    }
    return nullptr;
}

}  // namespace vj::str
#define vj_string_length vj_string_length_impl
#define vj_string_upper vj_string_upper_impl
#define vj_string_lower vj_string_lower_impl
#define vj_string_normalize vj_string_normalize_impl
#define vj_string_trim vj_string_trim_impl
#define vj_string_split vj_string_split_impl
#define vj_string_join vj_string_join_impl
#define vj_string_substring vj_string_substring_impl
#define vj_string_indexOf vj_string_indexOf_impl
#define vj_string_contains vj_string_contains_impl
#define vj_string_startsWith vj_string_startsWith_impl
#define vj_string_endsWith vj_string_endsWith_impl
#define vj_string_replace vj_string_replace_impl
#define vj_string_repeat vj_string_repeat_impl
#define vj_string_reverse vj_string_reverse_impl
#define vj_string_charAt vj_string_charAt_impl
#define vj_string_format vj_string_format_impl

namespace vj::stdlib {


// ============================================================================
// String Functions Implementation
// ============================================================================

#ifdef VJ_USE_UTF8PROC
static utf8proc_int32_t utf8proc_to_upper_custom(utf8proc_int32_t codepoint, void* data) {
    (void)data;
    return utf8proc_toupper(codepoint);
}

static utf8proc_int32_t utf8proc_to_lower_custom(utf8proc_int32_t codepoint, void* data) {
    (void)data;
    return utf8proc_tolower(codepoint);
}

static VjValue utf8proc_map_case(VjString* src, utf8proc_custom_func custom_fn) {
    utf8proc_uint8_t* mapped = nullptr;
    const utf8proc_ssize_t mapped_len = utf8proc_map_custom(
        reinterpret_cast<const utf8proc_uint8_t*>(src->chars),
        static_cast<utf8proc_ssize_t>(src->length),
        &mapped,
        static_cast<utf8proc_option_t>(UTF8PROC_STABLE),
        custom_fn,
        nullptr);

    if (mapped_len < 0 || !mapped) {
        if (mapped)
            vj_heap_free(mapped);
        return vj::str::value_from_bytes("", 0);
    }

    VjValue val = vj::str::value_from_bytes(reinterpret_cast<const char*>(mapped),
                                            static_cast<size_t>(mapped_len));
    vj_heap_free(mapped);
    return val;
}

static VjValue utf8proc_normalize(VjString* src, std::string_view form) {
    utf8proc_uint8_t* normalized = nullptr;
    utf8proc_option_t options = UTF8PROC_STABLE | UTF8PROC_COMPOSE;

    if (form == "NFD") {
        options = UTF8PROC_STABLE | UTF8PROC_DECOMPOSE;
    } else if (form == "NFKC") {
        options = UTF8PROC_STABLE | UTF8PROC_COMPOSE | UTF8PROC_COMPAT;
    } else if (form == "NFKD") {
        options = UTF8PROC_STABLE | UTF8PROC_DECOMPOSE | UTF8PROC_COMPAT;
    }

    const utf8proc_ssize_t normalized_len = utf8proc_map(
        reinterpret_cast<const utf8proc_uint8_t*>(src->chars),
        static_cast<utf8proc_ssize_t>(src->length),
        &normalized,
        options);

    if (normalized_len < 0 || !normalized)
        return vj_null_value();

    VjValue val = vj::str::value_from_bytes(reinterpret_cast<const char*>(normalized),
                                            static_cast<size_t>(normalized_len));
    vj_heap_free(normalized);
    return val;
}
#endif

VjValue vj_string_length(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_int_value(0);
    }

    return vj_int_value((int64_t)vj_as_string(args[0])->length);
}

VjValue vj_string_upper(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    VjString const* src = vj_as_string(args[0]);

#ifdef VJ_USE_UTF8PROC
    return utf8proc_map_case(src, utf8proc_to_upper_custom);
#else
    size_t const len = src->length;
    char* result = (char*)vj_heap_alloc(len + 1);
    if (!result) {
        return vj_null_value();
    }

    for (size_t i = 0; i < len; i++) {
        result[i] = (char)toupper((unsigned char)src->chars[i]);
    }
    result[len] = '\0';

    VjValue val = vj::str::value_from_bytes(result, len);
    vj_free(result, 0);
    return val;
#endif
}

VjValue vj_string_lower(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    VjString const* src = vj_as_string(args[0]);

#ifdef VJ_USE_UTF8PROC
    return utf8proc_map_case(src, utf8proc_to_lower_custom);
#else
    size_t const len = src->length;
    char* result = (char*)vj_heap_alloc(len + 1);
    if (!result) {
        return vj_null_value();
    }

    for (size_t i = 0; i < len; i++) {
        result[i] = (char)tolower((unsigned char)src->chars[i]);
    }
    result[len] = '\0';

    VjValue val = vj::str::value_from_bytes(result, len);
    vj_free(result, 0);
    return val;
#endif
}

VjValue vj_string_normalize(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    std::string_view form = "NFC";
    if (arg_count >= 2 && vj_is_string(args[1])) {
        form = vj::str::string_view_of(vj_as_string(args[1]));
    }

#ifdef VJ_USE_UTF8PROC
    VjString* src = vj_as_string(args[0]);
    return utf8proc_normalize(src, form);
#else
    (void)form;
    return args[0];
#endif
}

VjValue vj_string_trim(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    VjString* src = vj_as_string(args[0]);
    size_t const len = src->length;

    // Find start
    size_t start = 0;
    while (start < len && isspace((unsigned char)src->chars[start])) {
        start++;
    }

    // Find end
    size_t end = len;
    while (end > start && isspace((unsigned char)src->chars[end - 1])) {
        end--;
    }

    size_t const new_len = end - start;
    char* result = (char*)vj_heap_alloc(new_len + 1);
    if (!result) {
        return vj_null_value();
    }

    memcpy(result, src->chars + start, new_len);
    result[new_len] = '\0';

    VjValue val = vj::str::value_from_bytes(result, new_len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_split(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_null_value();
    }

    VjString* str = vj_as_string(args[0]);
    const char* delim_chars = " ";
    size_t delim_len = 1;
    if (arg_count >= 2 && vj_is_string(args[1])) {
        VjString* delim = vj_as_string(args[1]);
        delim_chars = delim->chars;
        delim_len = delim->length;
    }

    // Create result array
    VjArray* result = vj_array_new(8);
    if (!result) {
        return vj_null_value();
    }

    // Handle empty delimiter - split into characters
    if (delim_len == 0) {
        for (size_t i = 0; i < str->length; i++) {
            vj_array_push(result, vj::str::value_from_bytes(str->chars + i, 1));
        }
        return vj_value_array(result);
    }

    // Split by delimiter
    const char* start = str->chars;
    const char* str_end = str->chars + str->length;
    const char* found;

    while ((found = vj::str::find_bytes(start, static_cast<size_t>(str_end - start),
                                        delim_chars, delim_len)) != nullptr) {
        size_t const part_len = (size_t)(found - start);
        vj_array_push(result, vj::str::value_from_bytes(start, part_len));
        start = found + delim_len;
    }

    // Add remaining part
    vj_array_push(result, vj::str::value_from_bytes(start, static_cast<size_t>(str_end - start)));

    return vj_value_array(result);
}

VjValue vj_string_join(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_string_value("");
    }

    VjArray* arr = vj_as_array(args[0]);
    const char* sep = "";
    size_t sep_len = 0;
    if (arg_count >= 2 && vj_is_string(args[1])) {
        VjString* sep_str = vj_as_string(args[1]);
        sep = sep_str->chars;
        sep_len = sep_str->length;
    }

    if (arr->count == 0) {
        return vj_string_value("");
    }

    // Calculate total length needed
    size_t total_len = 0;
    for (size_t i = 0; i < arr->count; i++) {
        VjValue const elem = vj_array_get(arr, i);
        if (vj_is_string(elem)) {
            total_len += vj_as_string(elem)->length;
        }
        if (i > 0) {
            total_len += sep_len;
        }
    }

    // Build result string
    char* result = (char*)vj_heap_alloc(total_len + 1);
    if (!result) {
        return vj_null_value();
    }

    char* ptr = result;
    for (size_t i = 0; i < arr->count; i++) {
        if (i > 0 && sep_len > 0) {
            memcpy(ptr, sep, sep_len);
            ptr += sep_len;
        }
        VjValue const elem = vj_array_get(arr, i);
        if (vj_is_string(elem)) {
            VjString* s = vj_as_string(elem);
            size_t const s_len = s->length;
            memcpy(ptr, s->chars, s_len);
            ptr += s_len;
        }
    }
    *ptr = '\0';

    VjValue val = vj::str::value_from_bytes(result, total_len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_substring(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_int(args[1])) {
        return vj_string_value("");
    }

    VjString* src = vj_as_string(args[0]);
    size_t const len = src->length;
    int64_t start = vj_as_int(args[1]);
    int64_t end = (arg_count >= 3 && vj_is_int(args[2])) ? vj_as_int(args[2]) : (int64_t)len;

    // Clamp bounds
    start = std::max<int64_t>(start, 0);
    end = std::min(end, (int64_t)len);
    if (start >= end) {
        return vj_string_value("");
    }

    size_t const new_len = (size_t)(end - start);
    char* result = (char*)vj_heap_alloc(new_len + 1);
    if (!result) {
        return vj_null_value();
    }

    memcpy(result, src->chars + start, new_len);
    result[new_len] = '\0';

    VjValue val = vj::str::value_from_bytes(result, new_len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_indexOf(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_int_value(-1);
    }

    VjString* haystack = vj_as_string(args[0]);
    VjString* needle = vj_as_string(args[1]);
    const char* found = vj::str::find_bytes(haystack->chars, haystack->length,
                                            needle->chars, needle->length);
    if (!found) {
        return vj_int_value(-1);
    }

    return vj_int_value((int64_t)(found - haystack->chars));
}

VjValue vj_string_contains(VjVM* vm, VjValue* args, int arg_count) {
    VjValue const index = vj_string_indexOf(vm, args, arg_count);
    return vj_bool_value(vj_as_int(index) >= 0);
}

VjValue vj_string_startsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const std::string_view str = vj::str::string_view_of(vj_as_string(args[0]));
    const std::string_view prefix = vj::str::string_view_of(vj_as_string(args[1]));
    return vj_bool_value(vj::str::starts_with(str, prefix));
}

VjValue vj_string_endsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const std::string_view str = vj::str::string_view_of(vj_as_string(args[0]));
    const std::string_view suffix = vj::str::string_view_of(vj_as_string(args[1]));
    return vj_bool_value(vj::str::ends_with(str, suffix));
}

VjValue vj_string_replace(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 3 || !vj_is_string(args[0]) || !vj_is_string(args[1]) ||
        !vj_is_string(args[2])) {
        return arg_count >= 1 && vj_is_string(args[0]) ? args[0] : vj_string_value("");
    }

    VjString* str = vj_as_string(args[0]);
    VjString* search = vj_as_string(args[1]);
    VjString* replace = vj_as_string(args[2]);

    size_t const str_len = str->length;
    size_t const search_len = search->length;
    size_t const replace_len = replace->length;

    // Handle empty search string
    if (search_len == 0) {
        return args[0];
    }

    // Count occurrences to calculate result size
    size_t count = 0;
    const char* pos = str->chars;
    const char* str_end = str->chars + str->length;
    while ((pos = vj::str::find_bytes(pos, static_cast<size_t>(str_end - pos),
                                      search->chars, search_len)) != nullptr) {
        count++;
        pos += search_len;
    }

    if (count == 0) {
        return args[0];  // No matches, return original
    }

    // Calculate new length
    size_t const new_len = str_len + (count * (replace_len - search_len));
    char* result = (char*)vj_heap_alloc(new_len + 1);
    if (!result) {
        return vj_null_value();
    }

    // Build result
    char* dst = result;
    const char* src = str->chars;
    const char* found;

    while ((found = vj::str::find_bytes(src, static_cast<size_t>(str_end - src),
                                        search->chars, search_len)) != nullptr) {
        // Copy part before match
        size_t const prefix_len = (size_t)(found - src);
        memcpy(dst, src, prefix_len);
        dst += prefix_len;

        // Copy replacement
        memcpy(dst, replace->chars, replace_len);
        dst += replace_len;

        src = found + search_len;
    }

    // Copy remaining
    size_t const remaining_len = static_cast<size_t>(str_end - src);
    memcpy(dst, src, remaining_len);
    dst += remaining_len;
    *dst = '\0';

    VjValue val = vj::str::value_from_bytes(result, new_len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_repeat(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_int(args[1])) {
        return vj_string_value("");
    }

    VjString* src = vj_as_string(args[0]);
    int64_t const count = vj_as_int(args[1]);

    if (count <= 0) {
        return vj_string_value("");
    }

    size_t const len = src->length;
    size_t const new_len = len * (size_t)count;

    char* result = (char*)vj_heap_alloc(new_len + 1);
    if (!result) {
        return vj_null_value();
    }

    char* ptr = result;
    for (int64_t i = 0; i < count; i++) {
        memcpy(ptr, src->chars, len);
        ptr += len;
    }
    *ptr = '\0';

    VjValue val = vj::str::value_from_bytes(result, new_len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_reverse(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    VjString const* src = vj_as_string(args[0]);
    size_t const len = src->length;

    char* result = (char*)vj_heap_alloc(len + 1);
    if (!result) {
        return vj_null_value();
    }

    for (size_t i = 0; i < len; i++) {
        result[i] = src->chars[len - 1 - i];
    }
    result[len] = '\0';

    VjValue val = vj::str::value_from_bytes(result, len);
    vj_free(result, 0);
    return val;
}

VjValue vj_string_charAt(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_int(args[1])) {
        return vj_string_value("");
    }

    VjString* src = vj_as_string(args[0]);
    int64_t const index = vj_as_int(args[1]);
    size_t const len = src->length;

    if (index < 0 || (size_t)index >= len) {
        return vj_string_value("");
    }

    return vj::str::value_from_bytes(src->chars + index, 1);
}

VjValue vj_string_format(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_string_value("");
    }

    VjString const* fmt = vj_as_string(args[0]);
    size_t const fmt_len = fmt->length;

    // Estimate result size (format string + extra for substitutions)
    size_t buf_size = fmt_len + 256;
    char* result = (char*)vj_heap_alloc(buf_size);
    if (!result) {
        return vj_null_value();
    }

    char* dst = result;
    char const* dst_end = result + buf_size - 1;
    int arg_idx = 1;  // Start from first format argument

    for (size_t i = 0; i < fmt_len && dst < dst_end; i++) {
        if (fmt->chars[i] == '{' && i + 1 < fmt_len && fmt->chars[i + 1] == '}') {
            // {} placeholder - substitute next argument
            if (arg_idx < arg_count) {
                VjValue const arg = args[arg_idx++];
                const char* str_val = nullptr;
                size_t val_len = 0;
                char num_buf[64];

                if (vj_is_string(arg)) {
                    VjString* str_arg = vj_as_string(arg);
                    str_val = str_arg->chars;
                    val_len = str_arg->length;
                } else if (vj_is_int(arg)) {
                    snprintf(num_buf, sizeof(num_buf), "%lld", (long long)vj_as_int(arg));
                    str_val = num_buf;
                    val_len = strlen(str_val);
                } else if (vj_is_number(arg)) {
                    snprintf(num_buf, sizeof(num_buf), "%g", vj_as_number(arg));
                    str_val = num_buf;
                    val_len = strlen(str_val);
                } else if (vj_is_bool(arg)) {
                    str_val = vj_as_bool(arg) ? "true" : "false";
                    val_len = strlen(str_val);
                } else if (vj_is_null(arg)) {
                    str_val = "null";
                    val_len = 4;
                } else {
                    str_val = "[object]";
                    val_len = 8;
                }

                // Grow buffer if needed
                size_t const used = (size_t)(dst - result);
                if (used + val_len >= buf_size - 1) {
                    buf_size = (buf_size * 2) + val_len;
                    char* new_result = (char*)vj_realloc(result, 0, buf_size);
                    if (!new_result) {
                        vj_free(result, 0);
                        return vj_null_value();
                    }
                    result = new_result;
                    dst = result + used;
                    dst_end = result + buf_size - 1;
                }

                memcpy(dst, str_val, val_len);
                dst += val_len;
            }
            i++;  // Skip the closing }
        } else if (fmt->chars[i] == '{' && i + 1 < fmt_len && fmt->chars[i + 1] == '{') {
            // {{ -> literal {
            *dst++ = '{';
            i++;
        } else if (fmt->chars[i] == '}' && i + 1 < fmt_len && fmt->chars[i + 1] == '}') {
            // }} -> literal }
            *dst++ = '}';
            i++;
        } else {
            *dst++ = fmt->chars[i];
        }
    }
    *dst = '\0';

    VjValue val = vj::str::value_from_bytes(result, static_cast<size_t>(dst - result));
    vj_free(result, 0);
    return val;
}

} // namespace vj::stdlib

#undef vj_string_length
#undef vj_string_upper
#undef vj_string_lower
#undef vj_string_normalize
#undef vj_string_trim
#undef vj_string_split
#undef vj_string_join
#undef vj_string_substring
#undef vj_string_indexOf
#undef vj_string_contains
#undef vj_string_startsWith
#undef vj_string_endsWith
#undef vj_string_replace
#undef vj_string_repeat
#undef vj_string_reverse
#undef vj_string_charAt
#undef vj_string_format
