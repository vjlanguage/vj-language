#!/usr/bin/env python3
"""Reject project-owned C source/header residue in the maintained source tree."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SCAN_ROOTS = (ROOT / "src", ROOT / "include")
VENDOR_PARTS = {"vendor", "third_party"}


def is_allowlisted(path: Path) -> bool:
    relative = path.relative_to(ROOT).parts
    return any(part in VENDOR_PARTS for part in relative)


def main() -> int:
    residue = [
        path
        for scan_root in SCAN_ROOTS
        for path in scan_root.rglob("*")
        if path.is_file() and path.suffix in {".c", ".h"} and not is_allowlisted(path)
    ]
    print(f"SCANNED_ROOTS={len(SCAN_ROOTS)} PROJECT_C_H_RESIDUE={len(residue)}")
    for path in sorted(residue):
        print(f"RESIDUE: {path.relative_to(ROOT).as_posix()}")
    if residue:
        return 1
    print("PASS: no project-owned .c/.h residue under src/ or include/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
