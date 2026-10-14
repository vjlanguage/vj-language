#!/usr/bin/env python3
"""Wave 4kn: C++ fixups for converted benchmark .cpp files."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BENCH = ROOT / "benchmarks"

sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import fix_heap_assignments  # noqa: E402
from wave4kl_extern_c_fix import fix_file as wrap_vj_includes  # noqa: E402
from wave4km_test_cpp_fixup3 import (  # noqa: E402
    fix_static_cast_parens,
    fix_void_fn_assignments,
    fix_void_var_assignments,
)


def process(path: Path) -> None:
    orig = path.read_text()
    text = orig
    text = fix_heap_assignments(text)
    text = fix_void_fn_assignments(text)
    text = fix_void_var_assignments(text)
    text = fix_static_cast_parens(text)
    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")
    wrap_vj_includes(path)


def main() -> None:
    for path in sorted(BENCH.glob("*.cpp")):
        if path.parent.name == "cpp":
            continue
        process(path)


if __name__ == "__main__":
    main()
