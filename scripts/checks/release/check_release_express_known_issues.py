#!/usr/bin/env python3
"""
Lock the Stage 9 Express known-issues archival boundary to current fixed/unfixed reality.

This focused checker keeps docs/express/KNOWN_ISSUES.md aligned with the current
owner docs so historical bug notes do not masquerade as active product guidance.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] align Express known-issues docs with current fixed/unfixed reality",
    "`docs/express/KNOWN_ISSUES.md` now routes supported API guidance to `docs/express/vj-express-framework.md` plus `stdlib/express/README.md`, routes active open blockers to `docs/stages/stage9c-express-commercial-readiness.md`, and marks the middleware-error and `express/mod` aggregate-wrapper entries explicitly as historical fixed items so fixed/unfixed reality is not blurred.",
    "New focused checker `scripts/checks/release/check_release_express_known_issues.py` plus `Makefile` target `check-release-express-known-issues` now keep that archival-owner boundary executable while the next child in document order is `align cross-module fix claims with current remaining caveats`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-express-known-issues:",
    "\t@python3 scripts/checks/release/check_release_express_known_issues.py",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.",
    "Current open Express product blockers live in `docs/stages/stage9c-express-commercial-readiness.md`, not in this archive log. No currently supported Express API requires a framework-local workaround for the historical bug classes listed below.",
    "### 2. Cross-Module Struct Field Access Bug — **FIXED** (2026-06)",
    "### 4. Router Middleware Param-Order Caveat (historical, fixed)",
    "### 5. Middleware Error Raise Is Now Typed End-to-End (historical, fixed)",
    "### 6. `express/mod` Aggregate Wrapper Blocker Was Closed (historical, fixed)",
    "- focus remaining Stage 9C work on server lifecycle, response model completeness, and any remaining runtime/compiler bugs below Express",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    known_issues_text = (repo_root / "docs/express/KNOWN_ISSUES.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile express-known-issues line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 Express known-issues progress line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing KNOWN_ISSUES archival-boundary line: {line}")

    if "temporary workaround" in known_issues_text.lower():
        failures.append("docs/express/KNOWN_ISSUES.md still implies an active temporary workaround instead of historical archive context")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
