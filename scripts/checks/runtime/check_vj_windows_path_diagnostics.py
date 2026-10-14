#!/usr/bin/env python3
"""Verify Windows CLI diagnostics use narrow filesystem path text."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]


def main() -> int:
    launcher = (ROOT / "include/vj/vjapp_launcher.hpp").read_text(encoding="utf-8")
    selector = (ROOT / "include/vj/run_prepared_selector.hpp").read_text(encoding="utf-8")
    if "entry.c_str()" in launcher or "server.c_str())" in launcher:
        raise SystemExit("FAIL: filesystem path diagnostics still pass path::c_str()")
    if "const std::string image_text = image.string();" not in selector:
        raise SystemExit("FAIL: prepared image path does not establish narrow text")
    mutated = launcher.replace("entry.string().c_str()", "entry.c_str()", 1)
    if "entry.c_str()" not in mutated:
        raise SystemExit("FAIL: path diagnostic negative mutation did not apply")
    print("VJ Windows path diagnostics: wide-c_str negative PASS")
    print("VJ Windows path diagnostics: narrow-string positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
