#!/usr/bin/env python3
"""Move vj_alloc.hpp includes outside extern \"C\" blocks in C++ sources."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3] / "src"
INCLUDE_RE = re.compile(r'^\s*#include\s+[<"].*vj_alloc\.h[>"]\s*$', re.MULTILINE)


def fix_file(path: Path) -> bool:
    text = path.read_text()
    match = INCLUDE_RE.search(text)
    if not match:
        return False

    include_line = match.group(0)
    text_wo = text[: match.start()] + text[match.end() :]

    insert_pos = 0
    extern_match = re.search(r'extern\s+"C"\s*\{', text_wo)
    if extern_match:
        insert_pos = extern_match.start()
    else:
        last_inc = None
        for m in re.finditer(r'^#include\b.*$', text_wo, re.MULTILINE):
            last_inc = m
        if last_inc:
            insert_pos = last_inc.end()
            if insert_pos < len(text_wo) and text_wo[insert_pos] == "\n":
                insert_pos += 1
        else:
            for i, ch in enumerate(text_wo):
                if ch == "\n" and i > 0:
                    insert_pos = i + 1
                    break

    prefix = text_wo[:insert_pos]
    suffix = text_wo[insert_pos:]
    if not prefix.endswith("\n"):
        prefix += "\n"
    new_text = prefix + include_line + "\n" + suffix.lstrip("\n")
    if new_text == text:
        return False
    path.write_text(new_text)
    return True


def main() -> int:
    changed: list[str] = []
    for path in sorted(ROOT.rglob("*.cpp")):
        if "vendor" in path.parts:
            continue
        if fix_file(path):
            changed.append(str(path.relative_to(ROOT.parents[0])))
    print(f"Fixed {len(changed)} files")
    for item in changed:
        print(item)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
