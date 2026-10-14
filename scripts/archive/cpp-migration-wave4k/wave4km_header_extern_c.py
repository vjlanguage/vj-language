#!/usr/bin/env python3
"""Add extern \"C\" guards to vj headers missing them."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEADERS = [
    "include/vj/algebraic.hpp",
    "include/vj/backend.hpp",
    "include/vj/compile_opt.h",
    "include/vj/const_prop.hpp",
    "include/vj/db.hpp",
    "include/vj/db_sqlite.hpp",
    "include/vj/http.hpp",
    "include/vj/json.hpp",
    "include/vj/native_codegen.hpp",
    "include/vj/opt_pass.hpp",
    "include/vj/sandbox.hpp",
    "include/vj/secure_random.hpp",
    "include/vj/str_compress.hpp",
    "include/vj/xml.hpp",
]

OPEN = "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n"
CLOSE = "\n#ifdef __cplusplus\n}\n#endif\n\n"


def add_guard(path: Path) -> None:
    text = path.read_text()
    if "__cplusplus" in text:
        return
    m = re.search(r"\n#endif.*\Z", text)
    if not m:
        print(f"  skip (no endif): {path}")
        return
    insert = 0
    for i, ln in enumerate(text.splitlines(keepends=True)):
        if ln.startswith("#include"):
            insert = sum(len(x) for x in text.splitlines(keepends=True)[:i])
            break
    text = text[:insert] + OPEN + text[insert:]
    m = re.search(r"\n#endif.*\Z", text)
    text = text[: m.start()] + CLOSE + text[m.start() :]
    path.write_text(text)
    print(f"  guarded {path.relative_to(ROOT)}")


def main() -> None:
    for rel in HEADERS:
        add_guard(ROOT / rel)


if __name__ == "__main__":
    main()
