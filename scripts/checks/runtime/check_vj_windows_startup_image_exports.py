#!/usr/bin/env python3
"""Verify startup-image APIs are exported from the Windows runtime owner."""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/startup_image.hpp"
SOURCE = ROOT / "src/runtime/startup_image.cpp"


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    source = SOURCE.read_text(encoding="utf-8")
    names = (
        "vj_startup_image_read_module",
        "vj_startup_image_read_prepared",
        "vj_startup_image_free_state",
    )
    header_patterns = {
        name: re.compile(rf"VJ_API\s+[^;{{]+\b{name}\s*\(")
        for name in names
    }
    source_patterns = {
        name: re.compile(rf"VJ_API\s+[^;{{]+\b{name}\s*\(")
        for name in names
    }
    if not all(header_patterns[name].search(header) and
               source_patterns[name].search(source)
               for name in names):
        raise SystemExit("FAIL: startup-image Windows export contract is incomplete")
    mutated = header.replace("VJ_API BCModule* vj_startup_image_read_module",
                             "BCModule* vj_startup_image_read_module", 1)
    if all(header_patterns[name].search(mutated) for name in names):
        raise SystemExit("FAIL: missing startup-image export mutation was accepted")
    print("VJ Windows startup-image exports: missing-export negative PASS")
    print("VJ Windows startup-image exports: runtime-owner positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
