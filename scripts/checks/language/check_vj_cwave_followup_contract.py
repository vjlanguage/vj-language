#!/usr/bin/env python3
"""Fail-closed gate for the unified C-class follow-up wave owner plan."""

from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-c-class-followup-2026-07-31.md"
TRIAGE = ROOT / "docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md"
AGENTS = ROOT / "AGENTS.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print(f"ERROR: missing {CONTRACT}")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    for phrase in (
        "VJLANG-CWAVE-001",
        "VJLANG-CWAVE-002",
        "VJLANG-CWAVE-003",
        "closeOnCancel",
        "library-first",
        "No new concurrency/syntax keywords",
        "VJLANG-CWAVE-001 is complete",
        "VJLANG-CWAVE-002 is complete",
        "VJLANG-CWAVE-003 is complete",
        "library-sufficient",
        "check_vj_std_args_parse.sh",
        "check_vj_std_task_close_on_cancel.sh",
        "check_vj_std_typed_for_in_library.sh",
        "VJLANG-CWAVE-001`…`003` are complete",
    ):
        if phrase not in text:
            errors.append(f"CWAVE plan missing: {phrase}")

    triage = TRIAGE.read_text(encoding="utf-8")
    if (
        "VJLANG-CWAVE-001`…`003" not in triage
        or "vj-language-c-class-followup-2026-07-31.md" not in triage
        or "All three are complete" not in triage
    ):
        errors.append("triage missing completed CWAVE pointer")

    agents = AGENTS.read_text(encoding="utf-8")
    if (
        "VJLANG-CWAVE-001`…`003" not in agents
        or "vj-language-c-class-followup-2026-07-31.md" not in agents
    ):
        errors.append("AGENTS.md missing completed CWAVE pointer")

    for rel in (
        "scripts/checks/language/stdlib/check_vj_std_typed_for_in_library.sh",
        "tests/misc/testStdTypedForInLibraryProof.vj",
        "tests/misc/testNativeAnyAsIntBinop.vj",
    ):
        if not (ROOT / rel).is_file():
            errors.append(f"missing evidence file: {rel}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ CWAVE: unified C-class follow-up plan complete")
    print("VJ CWAVE: triage/AGENTS pointers recorded")
    print("VJ CWAVE: syntax/async reserved outside this wave")
    return 0


if __name__ == "__main__":
    sys.exit(main())
