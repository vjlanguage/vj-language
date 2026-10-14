#!/usr/bin/env python3
"""One-shot converter: src/stdlib/string_lib.c -> string_lib.cpp (Day 58 migration)."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
src = (ROOT / "src/stdlib/string_lib.c").read_text()

header = '''/**
 * @file string_lib.cpp
 * @brief String manipulation functions (C++20 migration, Day 58)
 *
 * Production build still uses string_lib.c until Week 12 validation completes.
 * Gate: zig build test-cpp20-runtime -Dcpp20_runtime=true
 */

extern "C" {
#include "vj/string_lib.hpp"
#include "vj/value.hpp"
#include "vj/memory.hpp"
}

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifdef VJ_USE_UTF8PROC
extern "C" {
#include "utf8proc.h"
}
#endif

namespace vj::str {

inline std::string_view cstr_view(const char* s) {
    return s ? std::string_view{s} : std::string_view{};
}

inline bool starts_with(std::string_view str, std::string_view prefix) {
    return str.size() >= prefix.size() && str.substr(0, prefix.size()) == prefix;
}

inline bool ends_with(std::string_view str, std::string_view suffix) {
    return str.size() >= suffix.size()
        && str.substr(str.size() - suffix.size()) == suffix;
}

} // namespace vj::str

'''

prefix = "// ============================================================================\n// String Functions Implementation"
if prefix not in src:
    raise SystemExit("unexpected string_lib.c layout")

body = src.split(prefix, 1)[1]
body = body.replace(
    '/**\n * @file string_lib.c\n'
    ' * @brief String manipulation functions implementation\n'
    ' */\n\n'
    '#include "vj/string_lib.hpp"\n'
    '#include "vj/value.hpp"\n'
    '#include "vj/memory.hpp"\n'
    '#include <stdlib.h>\n'
    '#include <string.h>\n'
    '#include <ctype.h>\n'
    '#include <stdio.h>\n\n'
    '#ifdef VJ_USE_UTF8PROC\n'
    '#include "utf8proc.h"\n'
    '#endif\n\n',
    "",
    1,
)

old_starts = """VjValue vj_string_startsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const char* str = vj_as_cstring(args[0]);
    const char* prefix = vj_as_cstring(args[1]);
    size_t prefix_len = strlen(prefix);

    return vj_bool_value(strncmp(str, prefix, prefix_len) == 0);
}"""

new_starts = """VjValue vj_string_startsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const std::string_view str = vj::str::cstr_view(vj_as_cstring(args[0]));
    const std::string_view prefix = vj::str::cstr_view(vj_as_cstring(args[1]));
    return vj_bool_value(vj::str::starts_with(str, prefix));
}"""

old_ends = """VjValue vj_string_endsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const char* str = vj_as_cstring(args[0]);
    const char* suffix = vj_as_cstring(args[1]);
    size_t str_len = strlen(str);
    size_t suffix_len = strlen(suffix);

    if (suffix_len > str_len) return vj_bool_value(false);

    return vj_bool_value(strcmp(str + str_len - suffix_len, suffix) == 0);
}"""

new_ends = """VjValue vj_string_endsWith(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }

    const std::string_view str = vj::str::cstr_view(vj_as_cstring(args[0]));
    const std::string_view suffix = vj::str::cstr_view(vj_as_cstring(args[1]));
    return vj_bool_value(vj::str::ends_with(str, suffix));
}"""

for old, new, name in [
    (old_starts, new_starts, "startsWith"),
    (old_ends, new_ends, "endsWith"),
]:
    if old not in body:
        raise SystemExit(f"vj_string_{name} block not found")
    body = body.replace(old, new)

body = re.sub(r"\bNULL\b", "nullptr", body)

out = header + prefix + body
(ROOT / "src/stdlib/string_lib.cpp").write_text(out)
print(f"wrote src/stdlib/string_lib.cpp ({len(out.splitlines())} lines)")
