#!/usr/bin/env python3
"""Machine-check the documented VJ introspection security boundary."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]


def main() -> int:
    errors = []
    review = ROOT / "docs/security/vj-language-introspection-security-review.md"
    plan = ROOT / "docs/plan/vj-language-introspection-contract-2026-08-05.md"
    api = ROOT / "docs/reference/api-reference.md"
    reflect = ROOT / "engine/vj/cpp/std/reflect.vj"
    fixture = ROOT / "tests/misc/testReflectVisibilityBoundary.vj"
    for path in (review, plan, api, reflect, fixture):
        if not path.is_file():
            errors.append(f"missing security surface: {path.relative_to(ROOT)}")

    if review.is_file():
        text = review.read_text(encoding="utf-8")
        for phrase in (
            "rejected on\n  malformed, stale, or newer schema input",
            "never opens paths, follows symlinks, evaluates source",
            "full-profile-only profiler boundary",
            "no raw pointer or function-pointer operation is public",
            "check_vj_introspection_security.py",
        ):
            if phrase not in text:
                errors.append(f"security review missing: {phrase}")
    if plan.is_file():
        text = plan.read_text(encoding="utf-8")
        for phrase in (
            "Source-level overload grouping is closed",
            "functionCallCount",
            "The remaining expression boundary is\ndeliberate",
            "section 15",
        ):
            if phrase not in text:
                errors.append(f"introspection contract missing: {phrase}")
    if api.is_file():
        text = api.read_text(encoding="utf-8")
        for phrase in ("functionCallCount", "functionTotalTimeNs", "full` metadata profile"):
            if phrase not in text:
                errors.append(f"API reference missing: {phrase}")
    if reflect.is_file():
        text = reflect.read_text(encoding="utf-8")
        for phrase in ("functionCallCount", "functionTotalTimeNs"):
            if phrase not in text:
                errors.append(f"std.reflect missing: {phrase}")
    if fixture.is_file() and "authorizedFieldGet" not in fixture.read_text(encoding="utf-8"):
        errors.append("visibility negative/authorized fixture missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1
    print("VJ introspection security: fail-closed metadata, visibility, source, and profile boundaries recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
