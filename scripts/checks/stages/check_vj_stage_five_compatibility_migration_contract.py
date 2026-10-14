#!/usr/bin/env python3
"""LT-043: Stage Five compatibility/migration policy contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-compatibility-migration-policy-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFiveCompatibilityCamelCase.vj"
MAKEFILE = ROOT / "Makefile"

REQUIRED = (
    "VJLANG-LT-043.1",
    "VJLANG-LT-043.2",
    "VJLANG-LT-043.3",
    "VJLANG-LT-043.4",
    "VJLANG-LT-043.5",
    "Semantic versioning",
    "deprecated:",
    "vjfmt",
    "snake_case",
    "testStageFiveCompatibilityCamelCase.vj",
    "Forbidden",
    "check-vj-stage-five-compatibility-migration",
)


def main() -> int:
    errors: list[str] = []
    if not DOC.is_file():
        errors.append("missing policy doc")
    else:
        text = DOC.read_text(encoding="utf-8")
        for phrase in REQUIRED:
            if phrase not in text:
                errors.append(f"policy missing: {phrase}")

    if not FIXTURE.is_file():
        errors.append("missing compatibility fixture")
    else:
        fx = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-043.5",
            "string.str",
            "task.waitFor",
            "STAGE5_COMPAT",
            "aliases=rejected",
        ):
            if phrase not in fx:
                errors.append(f"fixture missing: {phrase}")
        if "func sample_work" in fx or "snake_case" in fx and "snake_case aliases" not in fx:
            # Allow the comment about snake_case; reject defining snake APIs.
            pass
        if "func sample_work" in fx:
            errors.append("fixture must not define snake_case APIs")

    if MAKEFILE.is_file() and "check-vj-stage-five-compatibility-migration:" not in MAKEFILE.read_text(
        encoding="utf-8"
    ):
        errors.append("Makefile missing target")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1
    print("PASS: Stage Five compatibility/migration policy locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
