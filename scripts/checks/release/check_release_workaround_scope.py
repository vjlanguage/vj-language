#!/usr/bin/env python3
"""
Keep any retained workaround-shaped release text explicitly outside the
supported GA contract.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-workaround-scope:",
    "\t@python3 scripts/checks/release/check_release_workaround_scope.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Workaround Scope Boundary",
    "Use this block as the single release-governance owner for the Stage 9 GA",
    "launch-gate child `any temporarily retained workaround is explicitly outside GA scope`.",
    "The canonical closure proof for that child is `make check-release-workaround-scope`.",
    "- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`",
    "- any retained workaround-shaped wording must be documented as archival or support-only context, not as GA implementation guidance",
    "- `docs/express/KNOWN_ISSUES.md` and `docs/express/workaround-inventory.md` must keep routing supported API guidance back to the current Express owner docs instead of teaching workaround paths",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-workaround-scope` after editing `docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`, `docs/express/troubleshooting.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, or `docs/project/RELEASE.md` so retained workaround-shaped text stays explicitly outside the GA-supported contract.",
)

REQUIRED_INVENTORY_LINES: tuple[str, ...] = (
    "No executable workaround code was found in `stdlib/express/**` or `tests/express/**` during this pass.",
    "Any temporarily retained workaround-shaped text in this inventory is outside the GA-supported Express contract until it is either removed or explicitly archived as historical-only context.",
    "- explicitly retained as archival history outside the GA-supported contract, with a removal condition.",
    "Do not use this file as an implementation guide. It is a tracking artifact only.",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.",
    "Current open Express product blockers live in `docs/stages/stage9c-express-commercial-readiness.md`, not in this archive log. No currently supported Express API requires a framework-local workaround for the historical bug classes listed below.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    inventory_text = (repo_root / "docs/express/workaround-inventory.md").read_text(encoding="utf-8", errors="ignore")
    known_issues_text = (repo_root / "docs/express/KNOWN_ISSUES.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile workaround-scope line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release workaround-scope line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing workaround-scope line: {line}")

    for line in REQUIRED_INVENTORY_LINES:
        print(f"required_inventory={line}")
        if line not in inventory_text:
            failures.append(f"missing workaround inventory line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing known-issues archival boundary line: {line}")

    if "temporary workaround" in known_issues_text.lower():
        failures.append("docs/express/KNOWN_ISSUES.md still implies an active temporary workaround instead of archival-only context")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
