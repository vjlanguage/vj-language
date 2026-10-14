#!/usr/bin/env python3
"""Verify codegen implementations keep the C ABI in interop facades."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
CODEGEN = ROOT / "src/codegen"


def fail(message: str) -> None:
    print(f"FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    implementations = 0
    facades = 0
    for path in sorted(CODEGEN.glob("*.cpp")):
        text = path.read_text()
        if path.name.endswith("_interop.cpp"):
            facades += 1
            continue
        implementations += 1
        for match in re.finditer(r'extern\s+"C"\s*\{', text):
            depth = 1
            index = match.end()
            while index < len(text) and depth:
                depth += (text[index] == "{") - (text[index] == "}")
                index += 1
            if depth:
                fail(f"unterminated extern C block: {path.relative_to(ROOT)}")
            body = text[match.end() : index - 1]
            meaningful = [
                line.strip()
                for line in body.splitlines()
                if line.strip()
                and not line.strip().startswith(("#", "//", "/*", "*", "*/"))
            ]
            if meaningful:
                fail(
                    "codegen implementation keeps executable code in extern C: "
                    f"{path.relative_to(ROOT)} ({meaningful[0]})"
                )
    if not implementations or not facades:
        fail("codegen implementation/facade inventory is incomplete")
    print(
        "PASS: codegen ABI boundary covers "
        f"{implementations} C++ implementations and {facades} isolated C facades"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
