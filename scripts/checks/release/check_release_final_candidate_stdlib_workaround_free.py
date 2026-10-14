#!/usr/bin/env python3
"""
Keep the final-candidate GA-critical stdlib workaround-free lane explicit.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-final-candidate-stdlib-workaround-free:",
    "\t@python3 scripts/checks/release/check_release_final_candidate_stdlib_workaround_free.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate Critical Stdlib Workaround-Free Proof",
    "Use this block as the single release-governance owner for the Stage 9 product",
    "child `verify GA-critical stdlib flows are workaround-free`.",
    "The canonical closure proof for that child is",
    "`make check-release-final-candidate-stdlib-workaround-free`.",
    "- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`",
    "- `docs/express/KNOWN_ISSUES.md` must stay archival-only and must not teach an",
    "  active Express workaround path",
    "- `docs/stages/stage9c-express-commercial-readiness.md` remains the supported",
    "  public Express surface owner while this release-governance lane proves the",
    "  same workaround-free truth for the final-candidate queue",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-stdlib-workaround-free` after editing `docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`, `docs/stages/stage9c-express-commercial-readiness.md`, `docs/stages/stage9-product-release-todo.md`, or `docs/project/RELEASE.md` so the final-candidate GA-critical stdlib workaround-free proof stays tied to the current Express owner lanes.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] verify GA-critical stdlib flows are workaround-free",
    "`docs/project/RELEASE.md` now adds `Canonical Final-Candidate Critical Stdlib Workaround-Free Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-final-candidate-stdlib-workaround-free`, and new focused checker `scripts/checks/release/check_release_final_candidate_stdlib_workaround_free.py` now keeps the final-candidate queue, the archival known-issues boundary, the workaround inventory summary, and the supported Express owner lane aligned on one maintained proof path.",
)

REQUIRED_INVENTORY_LINES: tuple[str, ...] = (
    "No executable workaround code was found in `stdlib/express/**` or `tests/express/**` during this pass.",
    "Any temporarily retained workaround-shaped text in this inventory is outside the GA-supported Express contract until it is either removed or explicitly archived as historical-only context.",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.",
    "Current open Express product blockers live in `docs/stages/stage9c-express-commercial-readiness.md`, not in this archive log. No currently supported Express API requires a framework-local workaround for the historical bug classes listed below.",
)

REQUIRED_STAGE9C_LINES: tuple[str, ...] = (
    "- known compiler/runtime bugs are fixed at root cause, not hidden inside Express code",
    "- [x] request/response lifecycle semantics and release evidence are honest enough for a commercial support promise",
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
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    inventory_text = (repo_root / "docs/express/workaround-inventory.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    known_issues_text = (repo_root / "docs/express/KNOWN_ISSUES.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9c_text = (repo_root / "docs/stages/stage9c-express-commercial-readiness.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate stdlib workaround-free line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate stdlib workaround-free line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate stdlib workaround-free line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 product final-candidate stdlib workaround-free line: {line}")

    for line in REQUIRED_INVENTORY_LINES:
        print(f"required_inventory={line}")
        if line not in inventory_text:
            failures.append(f"missing workaround inventory final-candidate line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing known-issues archival boundary line: {line}")

    for line in REQUIRED_STAGE9C_LINES:
        print(f"required_stage9c={line}")
        if line not in stage9c_text:
            failures.append(f"missing Stage 9C supported-surface line: {line}")

    if "temporary workaround" in known_issues_text.lower():
        failures.append("docs/express/KNOWN_ISSUES.md still implies an active temporary workaround")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
