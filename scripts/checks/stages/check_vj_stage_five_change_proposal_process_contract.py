#!/usr/bin/env python3
"""LT-042: Stage Five language change proposal process contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PROCESS = ROOT / "docs/plan/vj-language-change-proposal-process-2026-07-30.md"
TEMPLATE = ROOT / "docs/plan/vj-language-change-proposal-template-2026-07-30.md"
GATE = ROOT / "docs/plan/vj-language-foundation-change-gate-2026-07-29.md"
MAKEFILE = ROOT / "Makefile"

PROCESS_REQUIRED = (
    "VJLANG-LT-042.1",
    "VJLANG-LT-042.2",
    "VJLANG-LT-042.3",
    "VJLANG-LT-042.4",
    "VJLANG-LT-042.5",
    "Audit — process establishment",
    "required fields on every",
    "reproducing",
    "library/API",
    "VM / native",
    "formatter",
    "editor",
    "cross-module",
    "vj-language-foundation-change-gate-2026-07-29.md",
    "Forbidden",
    "check-vj-stage-five-change-proposal-process",
    "vj-language-prop-2026-07-31-async-await.md",
)

TEMPLATE_REQUIRED = (
    "042.1",
    "042.2",
    "042.3",
    "042.4",
    "042.5",
    "VJLANG-FOUNDATION-016",
    "Focused verification command",
)


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (PROCESS, "process"),
        (TEMPLATE, "template"),
        (GATE, "foundation change gate"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if PROCESS.is_file():
        text = PROCESS.read_text(encoding="utf-8")
        for phrase in PROCESS_REQUIRED:
            if phrase not in text:
                errors.append(f"process missing: {phrase}")

    if TEMPLATE.is_file():
        text = TEMPLATE.read_text(encoding="utf-8")
        for phrase in TEMPLATE_REQUIRED:
            if phrase not in text:
                errors.append(f"template missing: {phrase}")

    if GATE.is_file():
        gate = GATE.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-FOUNDATION-016",
            "reproducing fixture",
            "library/API",
            "VM and each supported native",
            "independently reviewable",
        ):
            if phrase not in gate:
                errors.append(f"gate missing: {phrase}")

    if MAKEFILE.is_file() and "check-vj-stage-five-change-proposal-process:" not in MAKEFILE.read_text(
        encoding="utf-8"
    ):
        errors.append("Makefile missing check-vj-stage-five-change-proposal-process")

    async_prop = ROOT / "docs/plan/vj-language-prop-2026-07-31-async-await.md"
    if not async_prop.is_file():
        errors.append("missing async/await proposal draft")
    else:
        prop = async_prop.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-PROP-2026-07-31-async-await",
            "042.1",
            "042.2",
            "042.3",
            "042.4",
            "042.5",
            "testAsyncAwaitLibraryPressure.vj",
            "accepted",
            "vj-language-async-await-contract-2026-07-31.md",
        ):
            if phrase not in prop:
                errors.append(f"async/await proposal missing: {phrase}")
        if "**Status:** draft" in prop and "accepted" not in prop.split("**Status:**", 1)[-1][:80]:
            errors.append("async/await proposal still draft")

    for rel in (
        "tests/misc/testAsyncAwaitOutsideAsync.vj",
        "tests/misc/testAsyncAwaitServerPipeline.vj",
        "tests/misc/testAsyncAwaitLibraryPressure.vj",
        "tests/misc/testAsyncAwaitNodejsSemantics.vj",
        "docs/plan/vj-language-async-await-contract-2026-07-31.md",
        "scripts/checks/language/concurrency/check_vj_async_await_vm_native.sh",
        "scripts/checks/language/concurrency/check_vj_async_await_nodejs_semantics.sh",
    ):
        if not (ROOT / rel).is_file():
            errors.append(f"missing fixture: {rel}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("PASS: Stage Five language change proposal process locked")
    print("PASS: completes VJLANG-LT-042")
    print("PASS: async/await proposal draft audited under 042")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
