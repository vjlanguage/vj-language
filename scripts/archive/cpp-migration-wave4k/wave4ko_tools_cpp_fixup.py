#!/usr/bin/env python3
"""Wave 4ko: C++ fixups for converted tool .cpp files."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"

sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import fix_heap_assignments  # noqa: E402
from wave4kl_extern_c_fix import fix_file as wrap_vj_includes  # noqa: E402
from wave4km_test_cpp_fixup3 import fix_static_cast_parens  # noqa: E402


def fix_read_file_malloc(text: str) -> str:
    old = """    char* buffer = (char*)malloc(size + 1);
    if (!buffer) {
        fprintf(stderr, "Error: Could not allocate memory\\n");
        fclose(file);
        return NULL;
    }"""
    new = """    char* buffer = static_cast<char*>(malloc(static_cast<size_t>(size) + 1));
    if (!buffer) {
        fprintf(stderr, "Error: Could not allocate memory\\n");
        fclose(file);
        return nullptr;
    }"""
    return text.replace(old, new)


def fix_null_returns(text: str) -> str:
    return re.sub(r"\breturn NULL;", "return nullptr;", text)


def process(path: Path) -> None:
    orig = path.read_text()
    text = orig
    text = fix_heap_assignments(text)
    text = fix_null_returns(text)
    text = fix_static_cast_parens(text)
    if path.name == "parser_debug_demo.cpp":
        text = fix_read_file_malloc(text)
    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")
    wrap_vj_includes(path)


def main() -> None:
    for path in sorted(TOOLS.glob("*.cpp")):
        process(path)


if __name__ == "__main__":
    main()
