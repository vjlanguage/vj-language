#!/usr/bin/env python3
"""Ensure current public documentation does not advertise the retired C API."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PUBLIC_DOCS = (
    ROOT / "README.md",
    ROOT / "docs" / "api",
    ROOT / "docs" / "features" / "module-system.md",
    ROOT / "docs" / "features" / "package-manager.md",
    ROOT / "docs" / "CONTRIBUTING.md",
    ROOT / "docs" / "guides" / "TESTING.md",
)
FORBIDDEN = (
    "clean C API",
    "### C API",
    "```c\n",
    "public ABI remains C",
    "Public C API",
    "stable C release contract",
    "public C API ownership",
    "C/C++20 dual-track",
)


def iter_docs(path: Path):
    if path.is_file():
        yield path
    else:
        yield from sorted(path.rglob("*.md"))


def main() -> int:
    failures: list[str] = []
    for root in PUBLIC_DOCS:
        for path in iter_docs(root):
            text = path.read_text(encoding="utf-8")
            for marker in FORBIDDEN:
                if marker in text:
                    failures.append(f"{path.relative_to(ROOT)}: found {marker!r}")
    if failures:
        print("FAIL: retired C API is advertised in current public documentation")
        print("\n".join(failures))
        return 1
    print("PASS: current public documentation advertises only the C++20 API")
    return 0


if __name__ == "__main__":
    sys.exit(main())
