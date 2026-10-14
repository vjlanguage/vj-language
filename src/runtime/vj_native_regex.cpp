/**
 * @file vj_native_regex.cpp
 * @brief Regex handle builtins for LLVM native executables (std.re).
 */

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"

#include <cstdint>
#include <cstring>

struct VjRegex;
struct VjNativeMatchGroup {
    const char* start;
    size_t length;
};

struct VjMatch {
    const char* start;
    size_t length;
    size_t group_count;
    VjNativeMatchGroup groups[10];
};

VjRegex* vj_regex_engine_compile(const char* pattern, uint32_t flags);
void vj_regex_engine_free(VjRegex* regex);
bool vj_regex_engine_test(const VjRegex* regex, const char* str);
bool vj_regex_engine_match(const VjRegex* regex, const char* str, VjMatch* match);
char* vj_regex_engine_replace(const VjRegex* regex, const char* str, const char* replacement);
char* vj_regex_engine_replace_all(const VjRegex* regex, const char* str, const char* replacement);

namespace vj::runtime {

namespace {

#define VJ_NATIVE_REGEX_HANDLE_MAX 1024
VjRegex* g_native_regex_handles[VJ_NATIVE_REGEX_HANDLE_MAX];

const char* native_regex_cstr(const VjNativeString* s) {
    return s ? vj_native_string_data(s) : "";
}

int64_t native_regex_len(const VjNativeString* s) {
    return s ? vj_native_string_length(s) : 0;
}

VjNativeString* native_regex_from_cstr(const char* text) {
    if (!text) {
        return vj_string_from_bytes("", 0);
    }
    return vj_string_from_bytes(text, (int64_t)strlen(text));
}

int64_t alloc_native_regex_handle(VjRegex* regex) {
    if (!regex) {
        return 0;
    }
    for (int64_t i = 1; i < VJ_NATIVE_REGEX_HANDLE_MAX; i++) {
        if (!g_native_regex_handles[i]) {
            g_native_regex_handles[i] = regex;
            return i;
        }
    }
    vj_regex_engine_free(regex);
    return 0;
}

VjRegex* unwrap_native_regex(int64_t handle) {
    if (handle <= 0 || handle >= VJ_NATIVE_REGEX_HANDLE_MAX) {
        return nullptr;
    }
    return g_native_regex_handles[handle];
}

int64_t native_regex_find_all_matches(VjRegex* regex, const char* str) {
    int64_t handle = vj_array_new();
    if (!handle || !regex || !str) {
        return handle;
    }

    size_t const len = strlen(str);
    size_t pos = 0;
    while (pos <= len) {
        VjMatch match;
        if (vj_regex_engine_match(regex, str + pos, &match) && match.length > 0) {
            VjNativeString const* boxed = vj_string_from_bytes(match.start, (int64_t)match.length);
            if (!boxed) {
                return handle;
            }
            handle = vj_array_push(handle, vj_box_string_value(boxed));
            pos += match.length;
        } else {
            pos++;
        }
    }

    return handle;
}

int64_t native_regex_split_matches(VjRegex* regex, const char* str) {
    int64_t handle = vj_array_new();
    if (!handle || !regex || !str) {
        return handle;
    }

    size_t const len = strlen(str);
    size_t last_end = 0;
    size_t pos = 0;
    while (pos <= len) {
        VjMatch match;
        if (vj_regex_engine_match(regex, str + pos, &match) && match.length > 0) {
            VjNativeString const* part =
                vj_string_from_bytes(str + last_end, (int64_t)(pos - last_end));
            if (!part) {
                return handle;
            }
            handle = vj_array_push(handle, vj_box_string_value(part));
            last_end = pos + match.length;
            pos = last_end;
        } else {
            pos++;
        }
    }

    if (last_end <= len) {
        VjNativeString const* tail =
            vj_string_from_bytes(str + last_end, (int64_t)(len - last_end));
        if (tail) {
            handle = vj_array_push(handle, vj_box_string_value(tail));
        }
    }

    return handle;
}

}  // namespace

int64_t regex_new_impl(const VjNativeString* pattern, int64_t flags) {
    if (!pattern || native_regex_len(pattern) <= 0) {
        return 0;
    }

    VjRegex* regex = vj_regex_engine_compile(native_regex_cstr(pattern), (uint32_t)(flags & 0xffffffffU));
    return alloc_native_regex_handle(regex);
}

bool regex_test_impl(int64_t handle, const VjNativeString* input) {
    VjRegex const* regex = unwrap_native_regex(handle);
    if (!regex || !input) {
        return false;
    }
    return vj_regex_engine_test(regex, native_regex_cstr(input));
}

bool regex_free_impl(int64_t handle) {
    if (handle <= 0 || handle >= VJ_NATIVE_REGEX_HANDLE_MAX) {
        return false;
    }

    VjRegex* regex = g_native_regex_handles[handle];
    if (!regex) {
        return false;
    }

    vj_regex_engine_free(regex);
    g_native_regex_handles[handle] = nullptr;
    return true;
}

VjNativeString* regex_match_impl(int64_t handle, const VjNativeString* input) {
    VjRegex const* regex = unwrap_native_regex(handle);
    if (!regex || !input) {
        return nullptr;
    }

    VjMatch match;
    if (!vj_regex_engine_match(regex, native_regex_cstr(input), &match)) {
        return nullptr;
    }

    return vj_string_from_bytes(match.start, (int64_t)match.length);
}

int64_t regex_find_all_impl(int64_t handle, const VjNativeString* input) {
    VjRegex* regex = unwrap_native_regex(handle);
    if (!regex || !input) {
        return 0;
    }

    return native_regex_find_all_matches(regex, native_regex_cstr(input));
}

VjNativeString* regex_replace_impl(int64_t handle, const VjNativeString* input,
                                   const VjNativeString* replacement) {
    VjRegex const* regex = unwrap_native_regex(handle);
    if (!regex || !input || !replacement) {
        return nullptr;
    }

    char* result = vj_regex_engine_replace(regex, native_regex_cstr(input),
                                           native_regex_cstr(replacement));
    if (!result) {
        return nullptr;
    }

    VjNativeString* out = native_regex_from_cstr(result);
    vj_heap_free(result);
    return out;
}

VjNativeString* regex_replace_all_impl(int64_t handle, const VjNativeString* input,
                                       const VjNativeString* replacement) {
    VjRegex const* regex = unwrap_native_regex(handle);
    if (!regex || !input || !replacement) {
        return nullptr;
    }

    char* result = vj_regex_engine_replace_all(regex, native_regex_cstr(input),
                                               native_regex_cstr(replacement));
    if (!result) {
        return nullptr;
    }

    VjNativeString* out = native_regex_from_cstr(result);
    vj_heap_free(result);
    return out;
}

int64_t regex_split_impl(int64_t handle, const VjNativeString* input) {
    VjRegex* regex = unwrap_native_regex(handle);
    if (!regex || !input) {
        return 0;
    }

    return native_regex_split_matches(regex, native_regex_cstr(input));
}

}  // namespace vj::runtime
