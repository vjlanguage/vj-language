#!/usr/bin/env python3
"""Wave 4km: convert tests/**/*.c -> .cpp."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"

# Reuse wave4kl conversion helpers
sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import (  # noqa: E402
    HEADER_MAP,
    convert_file,
    fix_heap_assignments,
)


def convert_test_file(c_path: Path) -> None:
    cpp_path = c_path.with_suffix(".cpp")
    if cpp_path.exists():
        c_path.unlink()
        print(f"  deleted twin {c_path.relative_to(ROOT)}")
        return
    convert_file(c_path)


def main() -> None:
    targets = sorted(TESTS.rglob("*.c"))
    print(f"Converting {len(targets)} test files...")
    for c_path in targets:
        convert_test_file(c_path)
    print("Done")


if __name__ == "__main__":
    main()
