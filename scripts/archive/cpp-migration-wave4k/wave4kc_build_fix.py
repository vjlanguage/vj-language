#!/usr/bin/env python3
"""Wave 4kc: point build.zig at VM .cpp twins (not inside helper const arrays)."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

REPLACEMENTS = [
    ('"src/vm/deopt.c"', '"src/vm/deopt.cpp"'),
    ('"src/vm/osr.c"', '"src/vm/osr.cpp"'),
    ('"src/vm/speculation.c"', '"src/vm/speculation.cpp"'),
    ('"src/vm/jit.c"', '"src/vm/jit.cpp"'),
    ('"src/vm/tier_manager.c"', '"src/vm/tier_manager.cpp"'),
    ('"src/vm/jit_optimized.c"', '"src/vm/jit_optimized.cpp"'),
    ('"src/vm/fast_interp.c"', '"src/vm/fast_interp.cpp"'),
    ('"src/vm/compile_opt.c"', '"src/vm/compile_opt.cpp"'),
    ('"src/vm/vm.c"', '"src/vm/vm.cpp"'),
    ('"src/vm/interpreter.c"', '"src/vm/interpreter.cpp"'),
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
