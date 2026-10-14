#!/usr/bin/env python3
"""Verify the current C++20 ownership and release-driver contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CURRENT_DOCS = (
    ROOT / "docs" / "CONTRIBUTING.md",
    ROOT / "docs" / "api" / "cpp20-embedding.md",
)
BUILD_SOURCES = (
    ROOT / "build.zig",
    ROOT / "build" / "context.zig",
    ROOT / "build" / "options.zig",
    ROOT / "build" / "runtime.zig",
    ROOT / "build" / "release.zig",
)
INTEROP_SOURCES = (
    ROOT / "src" / "lexer" / "token_interop.cpp",
    ROOT / "src" / "lexer" / "lexer_interop.cpp",
    ROOT / "src" / "semantic" / "type_interop.cpp",
    ROOT / "src" / "utils" / "arena_interop.cpp",
    ROOT / "src" / "utils" / "buffer_interop.cpp",
    ROOT / "src" / "utils" / "debug_interop.cpp",
    ROOT / "src" / "utils" / "hashtable_interop.cpp",
    ROOT / "src" / "utils" / "vector_interop.cpp",
)


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="ignore")


def main() -> int:
    failures: list[str] = []
    for path in (*CURRENT_DOCS, *BUILD_SOURCES):
        if not path.is_file():
            failures.append(f"missing required contract source: {path.relative_to(ROOT)}")

    docs = "\n".join(read(path) for path in CURRENT_DOCS if path.is_file())
    build = "\n".join(read(path) for path in BUILD_SOURCES if path.is_file())

    required_docs = (
        "### C++20 implementation and public API",
        "Public C++20 API",
        "C++20 embedding",
        "public-cpp20-api-vs-abi-bridges",
        "C++20 headers in `include/vj/**/*.hpp` define the supported contract",
    )
    forbidden_docs = (
        "public ABI remains C",
        "| **Public C API** |",
        "stable C release contract",
        "public C API ownership",
    )
    for marker in required_docs:
        if marker not in docs:
            failures.append(f"missing current C++20 ownership marker: {marker}")
    for marker in forbidden_docs:
        if marker in docs:
            failures.append(f"retired ownership wording remains active: {marker}")

    required_build = (
        'default_canonical_release_cli_driver = "src/main.cpp"',
        "canonical_release_cli_driver",
        "install_aux_tools",
        "release_subpath",
        'b.step("install-vj-release"',
        "addCSourceFile(.{ .file = b.path(canonical_release_cli_driver)",
    )
    for marker in required_build:
        if marker not in build:
            failures.append(f"missing current build ownership marker: {marker}")

    for path in INTEROP_SOURCES:
        if not path.is_file():
            failures.append(f"missing documented interop owner: {path.relative_to(ROOT)}")
            continue
        text = read(path)
        if "Stage 9 ownership warning" not in text:
            failures.append(f"missing interop ownership warning: {path.relative_to(ROOT)}")

    if failures:
        print("status=FAILED")
        print("\n".join(failures))
        return 1
    print("status=OK")
    print("C++20 ownership registry, current build graph, and interop warnings are aligned")
    return 0


if __name__ == "__main__":
    sys.exit(main())
