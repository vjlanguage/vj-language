#!/usr/bin/env python3
"""Wave 4i: fix build.zig preprocessor.cpp references."""
from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[3] / "build.zig"
text = BUILD.read_text()

text = re.sub(r'\s*"src/lexer/preprocessor\.c",\n', "\n", text)

# Inject preprocessor.cpp after addCSourceFiles blocks for lexer/bench tests.
targets = [
    "test_exe",
    "hello_test_exe",
    "hello_seq_test_exe",
    "test_lexer_comprehensive_exe",
    "testStringInterp_exe",
    "test_preprocessor_exe",
    "bench_hybrid_simple_exe",
    "bench_llstar_perf_exe",
]

for exe in targets:
    needle = f"    }});\n    addCompilerCoreLexer(b, {exe},"
    insert = (
        f"    }});\n"
        f"    {exe}.addCSourceFile(.{{ .file = b.path(\"src/lexer/preprocessor.cpp\"), .flags = cpp_flags }});\n"
        f"    addCompilerCoreLexer(b, {exe},"
    )
    if needle not in text:
        # test_preprocessor uses arena only not lexer first - check
        needle2 = f"    }});\n    addCompilerCoreLexer(b, {exe},"
        if needle2 in text and f'{exe}.addCSourceFile(.{{ .file = b.path("src/lexer/preprocessor.cpp")' not in text:
            text = text.replace(needle2, insert, 1)
        continue
    if f'{exe}.addCSourceFile(.{{ .file = b.path("src/lexer/preprocessor.cpp")' not in text:
        text = text.replace(needle, insert, 1)

# test_preprocessor: arena only path
needle = "    test_preprocessor_exe.addCSourceFiles(.{\n        .files = &.{\n            \"tests/lexer/test_preprocessor.c\",\n        },\n        .flags = getPlatformFlags(target.result),\n    });\n    addCompilerCoreLexer"
if needle in text:
    text = text.replace(
        needle,
        "    test_preprocessor_exe.addCSourceFiles(.{\n        .files = &.{\n            \"tests/lexer/test_preprocessor.c\",\n        },\n        .flags = getPlatformFlags(target.result),\n    });\n    test_preprocessor_exe.addCSourceFile(.{ .file = b.path(\"src/lexer/preprocessor.cpp\"), .flags = cpp_flags });\n    addCompilerCoreLexer",
        1,
    )

BUILD.write_text(text)
print("updated build.zig")
