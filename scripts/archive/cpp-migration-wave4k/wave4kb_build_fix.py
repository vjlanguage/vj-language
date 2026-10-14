#!/usr/bin/env python3
"""Wave 4kb: point build.zig VM core sources at .cpp twins."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

REPLACEMENTS = [
    ('"src/vm/stack.c"', '"src/vm/stack.cpp"'),
    ('"src/vm/value.c"', '"src/vm/value.cpp"'),
    ('"src/vm/shape.c"', '"src/vm/shape.cpp"'),
    ('"src/vm/callframe.c"', '"src/vm/callframe.cpp"'),
]


def main() -> None:
    text = BUILD.read_text()
    for old, new in REPLACEMENTS:
        count = text.count(old)
        if count:
            text = text.replace(old, new)
            print(f"  {old} -> {new} ({count}x)")
    BUILD.write_text(text)
    print("Done")


if __name__ == "__main__":
    main()
