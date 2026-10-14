#!/usr/bin/env python3
"""
Keep the final-candidate retained workaround demotion/end-date lane explicit.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-final-candidate-retained-workaround-notes:",
    "\t@python3 scripts/checks/release/check_release_final_candidate_retained_workaround_notes.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate Retained Workaround Demotion Or End-Date Proof",
    "Use this block as the single release-governance owner for the Stage 9 product",
    "child `if GA is still withheld, verify any remaining workaround has an explicit temporary end date or demotion note`.",
    "The canonical closure proof for that child is",
    "`make check-release-final-candidate-retained-workaround-notes`.",
    "- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`",
    "- every retained workaround-shaped row in `docs/express/workaround-inventory.md` must carry an explicit demotion note or explicit removal condition while GA is still withheld",
    "- `docs/express/KNOWN_ISSUES.md` must stay archival-only and `docs/express/troubleshooting.md` must stay support-only until their workaround-era wording is removed or fully reclassified out of the GA contract",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-retained-workaround-notes` after editing `docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`, `docs/express/troubleshooting.md`, `docs/stages/stage9-product-release-todo.md`, or `docs/project/RELEASE.md` so any retained workaround-shaped final-candidate residue keeps an explicit demotion note or removal condition while GA is still withheld.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] if GA is still withheld, verify any remaining workaround has an explicit temporary end date or demotion note",
    "`docs/project/RELEASE.md` now adds `Canonical Final-Candidate Retained Workaround Demotion Or End-Date Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-final-candidate-retained-workaround-notes`, `docs/express/workaround-inventory.md` now records an explicit GA-withheld demotion/removal note for every retained row, and new focused checker `scripts/checks/release/check_release_final_candidate_retained_workaround_notes.py` now keeps the final-candidate queue, the archival/support-only doc boundary, and the retained-row demotion/removal notes aligned on one maintained proof path.",
)

REQUIRED_INVENTORY_LINES: tuple[str, ...] = (
    "While the public line is still below GA, every retained workaround-shaped row below must carry an explicit demotion note or explicit removal condition instead of being left as implied future cleanup.",
    "| File | Symptom | Original bug class | Owning root-cause lane | Current owner | Current GA-withheld demotion or removal note |",
    "Demoted to archive/reference-only now; remove any remaining workaround-era prose during the next Express doc-history cleanup rather than treating it as GA guidance.",
    "Demoted to support-only guidance now; remove or fully reclassify the workaround-era wording before any GA support promise points readers here as canonical API behavior.",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.",
    "Current open Express product blockers live in `docs/stages/stage9c-express-commercial-readiness.md`, not in this archive log. No currently supported Express API requires a framework-local workaround for the historical bug classes listed below.",
)

REQUIRED_TROUBLESHOOTING_SNIPPETS: tuple[str, ...] = (
    "support-only",
    "compatibility",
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
    troubleshooting_text = (repo_root / "docs/express/troubleshooting.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile retained-workaround-notes line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release retained-workaround-notes line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing retained-workaround-notes line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 product retained-workaround-notes line: {line}")

    for line in REQUIRED_INVENTORY_LINES:
        print(f"required_inventory={line}")
        if line not in inventory_text:
            failures.append(f"missing workaround inventory retained-note line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing known-issues archival boundary line: {line}")

    for snippet in REQUIRED_TROUBLESHOOTING_SNIPPETS:
        print(f"required_troubleshooting={snippet}")
        if snippet not in troubleshooting_text.lower():
            failures.append(f"docs/express/troubleshooting.md missing expected support-only retained-workaround signal: {snippet}")

    if "temporary workaround" in known_issues_text.lower():
        failures.append("docs/express/KNOWN_ISSUES.md still implies an active temporary workaround")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
