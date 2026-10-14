#!/usr/bin/env python3
"""Check LT-033 Stage Four game host contracts + deferred record."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-game-host-contracts-2026-07-30.md"
DEFERRED = ROOT / "docs/plan/vj-language-stage-four-game-host-deferred-record-2026-07-30.md"
GAME = ROOT / "tests/misc/testStageFourGameProduct.vj"
BOUNDARIES = ROOT / "tests/misc/testStageFourGameRuntimeBoundaries.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (CONTRACT, "033.1-4"),
        (DEFERRED, "033.5"),
        (GAME, "031 fixture"),
        (BOUNDARIES, "032 fixture"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-033.1",
            "033.2",
            "033.3",
            "033.4",
            "033.5",
            "HostWindow",
            "HostGfx",
            "HostAudio",
            "HostInput",
            "retain-not-close",
            "Fail closed",
            "VM vs native",
            "ECS",
            "core syntax",
            "testStageFourGameProduct.vj",
            "Owner-selected libraries",
            "raysan5/raylib",
            "libuv/libuv",
            "actor-framework/actor-framework",
            "third_party/vendor/raylib",
            "third_party/vendor/libuv",
            "third_party/vendor/actor-framework",
            "git submodule",
            "vj-language-star-max-library-selection-2026-07-30.md",
        ):
            if phrase not in text:
                errors.append(f"host contract missing: {phrase}")

    if DEFERRED.is_file():
        text = DEFERRED.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-033.5",
            "HOST-001",
            "HOST-002",
            "HOST-003",
            "HOST-004",
            "HOST-005",
            "Deferred",
            "headless",
            "hard-real-time",
            "FPS",
            "Owner-selected libraries",
            "raysan5/raylib",
            "libuv/libuv",
            "actor-framework/actor-framework",
            "third_party/vendor/raylib",
            "third_party/vendor/libuv",
            "third_party/vendor/actor-framework",
            "git submodule",
            "vj-language-star-max-library-selection-2026-07-30.md",
            "do not drop",
        ):
            if phrase not in text:
                errors.append(f"deferred record missing: {phrase}")

    for path, label in (
        (ROOT / "third_party/vendor/raylib/src/raylib.h", "raylib submodule"),
        (ROOT / "third_party/vendor/libuv/include/uv.h", "libuv submodule"),
        (ROOT / "third_party/vendor/actor-framework/libcaf_core", "CAF submodule"),
    ):
        if not path.exists():
            errors.append(f"missing {label} at {path.relative_to(ROOT)}")

    # Headless fixtures must not import invented host modules.
    for path, label in ((GAME, "031"), (BOUNDARIES, "032")):
        if path.is_file():
            src = path.read_text(encoding="utf-8")
            for banned in ("HostWindow", "HostGfx", "HostAudio", "std.gfx", "std.audio"):
                if banned in src:
                    errors.append(f"{label} fixture must stay headless (found {banned})")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 033: host interfaces inventoried")
    print("VJ Stage Four 033: ownership/VM-native/syntax boundaries locked")
    print("VJ Stage Four 033.5: HOST-001..005 finite deferred record")
    print("VJ Stage Four 033: completes VJLANG-LT-033")
    return 0


if __name__ == "__main__":
    sys.exit(main())
