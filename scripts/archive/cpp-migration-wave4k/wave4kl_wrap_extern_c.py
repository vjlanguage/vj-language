#!/usr/bin/env python3
"""Wrap C API implementations in extern \"C\" for converted .cpp files."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"

SKIP_PARTS = {"vendor"}
SKIP_FILES = {
    "crypto.cpp",  # C++ namespace + mixed linkage
    "type_environment.cpp",
    "type_interner.cpp",
    "semantic.cpp",
    "arena.cpp",
    "buffer.cpp",
    "debug.cpp",
    "hashtable.cpp",
    "vector.cpp",
    "native_codegen.cpp",
    "ir_utils_interp.cpp",
}


def needs_wrap(text: str) -> bool:
    if not re.search(r'extern "C" \{\s*\n#include', text):
        return False
    if re.search(r'\nextern "C" \{\s*\n\n// =', text):
        return False
    if re.search(r'\nextern "C" \{\s*\n\nstatic', text):
        return False
    if re.search(r'\nextern "C" \{\s*\n\nvoid ', text):
        return False
    if re.search(r'\nextern "C" \{\s*\n\n[a-zA-Z_]', text):
        return False
    return True


def wrap_body(text: str) -> str:
    marker = "\n\n// =="
    idx = text.find(marker)
    if idx < 0:
        return text
    before = text[:idx]
    after = text[idx:]
    if "extern \"C\" {" in before and before.count('extern "C"') >= 1:
        return before + "\nextern \"C\" {\n" + after + "\n} // extern \"C\"\n"
    return text


def main() -> None:
    for path in sorted(SRC.rglob("*.cpp")):
        if SKIP_PARTS & set(path.parts):
            continue
        if path.name in SKIP_FILES:
            continue
        text = path.read_text()
        if not needs_wrap(text):
            continue
        new = wrap_body(text)
        if new != text:
            path.write_text(new)
            print(f"  wrapped {path.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
