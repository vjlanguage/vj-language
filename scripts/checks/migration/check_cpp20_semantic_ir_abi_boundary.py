#!/usr/bin/env python3
"""Verify the semantic/IR C++ implementation and C ABI boundary split."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE_ROOTS = (ROOT / "src/semantic", ROOT / "src/ir")


def fail(message: str) -> None:
    print(f"FAIL: {message}")
    raise SystemExit(1)


def extern_blocks(text: str):
    for match in re.finditer(r'extern\s+"C"\s*\{', text):
        depth = 1
        index = match.end()
        while index < len(text) and depth:
            if text[index] == "{":
                depth += 1
            elif text[index] == "}":
                depth -= 1
            index += 1
        if depth:
            fail("unterminated extern C block")
        yield text[match.end() : index - 1]


def main() -> int:
    implementation_count = 0
    interop_count = 0
    for source_root in SOURCE_ROOTS:
        for path in sorted(source_root.glob("*.cpp")):
            text = path.read_text()
            is_interop = path.name.endswith("_interop.cpp")
            if is_interop:
                interop_count += 1
                continue
            implementation_count += 1
            for body in extern_blocks(text):
                meaningful = []
                for line in body.splitlines():
                    stripped = line.strip()
                    if not stripped or stripped.startswith("#"):
                        continue
                    if stripped.startswith(("//", "/*", "*", "*/")):
                        continue
                    meaningful.append(stripped)
                if meaningful:
                    fail(
                        f"non-interop implementation keeps executable code in extern C: "
                        f"{path.relative_to(ROOT)} ({meaningful[0]})"
                    )
            if "namespace vj::" not in text and "namespace vj {" not in text:
                fail(f"implementation has no C++ namespace boundary: {path.relative_to(ROOT)}")

    if implementation_count == 0 or interop_count == 0:
        fail("semantic/IR implementation and interop inventories are incomplete")

    for build_file in (ROOT / "build").rglob("*.zig"):
        build_text = build_file.read_text()
        if re.search(r'"src/(?:semantic|ir)/[^\"]+\.c"', build_text):
            fail(f"build target still lists semantic/IR C source: {build_file.relative_to(ROOT)}")

    print(
        "PASS: semantic/IR ABI boundary covers "
        f"{implementation_count} namespaced implementations and "
        f"{interop_count} isolated C facades"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
