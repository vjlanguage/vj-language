#!/usr/bin/env python3
"""Guard the VJ native-build boundary: runtime LLD only, Zig build-time only."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]

FORBIDDEN_RUNTIME_PATTERNS = (
    r"\bzig\s+(?:cc|c\+\+|build|version)\b",
    r"\.zig-cache",
    r"vj-toolchain",
)

RUNTIME_SOURCES = (
    ROOT / "src/codegen/native_codegen.cpp",
    ROOT / "src/codegen/native_linker.cpp",
    ROOT / "src/codegen/native_linker_lld.cpp",
)

REQUIRED_RELEASE_CONTRACT = (
    (ROOT / "scripts/build/release/stage_manifest.sh", "release_private_linker=(libexec/vj-linker/bin)"),
    (ROOT / "scripts/build/release/stage_linker.sh", "bundled LLD"),
    (ROOT / "scripts/checks/release/check_release_stage_dependency_closure.sh", "release stage must not contain a Zig executable"),
    (ROOT / "scripts/checks/release/check_release_stage_tool_smoke.sh", "release stage must not include a Zig toolchain"),
)


def fail(message: str) -> None:
    print(f"native-build toolchain contract failed: {message}", file=sys.stderr)
    raise SystemExit(1)


def main() -> None:
    for source in RUNTIME_SOURCES:
        text = source.read_text(encoding="utf-8")
        for pattern in FORBIDDEN_RUNTIME_PATTERNS:
            if re.search(pattern, text, flags=re.IGNORECASE):
                fail(f"forbidden runtime toolchain reference in {source.relative_to(ROOT)}: {pattern}")

    for path, required_text in REQUIRED_RELEASE_CONTRACT:
        if required_text not in path.read_text(encoding="utf-8"):
            fail(f"missing release contract in {path.relative_to(ROOT)}: {required_text}")

    print("native-build toolchain contract passed")


if __name__ == "__main__":
    main()
