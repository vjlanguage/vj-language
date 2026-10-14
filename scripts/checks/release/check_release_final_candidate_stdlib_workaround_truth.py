#!/usr/bin/env python3
"""
Keep the final-candidate stdlib workaround truth parent executable.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-final-candidate-stdlib-workaround-truth:",
    "\t@$(MAKE) check-release-final-candidate-stdlib-workaround-free",
    "\t@$(MAKE) check-release-final-candidate-retained-workaround-notes",
    "\t@python3 scripts/checks/release/check_release_final_candidate_stdlib_workaround_truth.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate Stdlib Workaround Truth Proof",
    "Use this block as the single release-governance owner for the Stage 9 product",
    "parent `Verify critical stdlib flows are workaround-free or carry explicit temporary end dates if GA is still withheld`.",
    "The canonical closure proof for that parent is",
    "`make check-release-final-candidate-stdlib-workaround-truth`.",
    "That aggregate lane must rerun `make check-release-final-candidate-stdlib-workaround-free`",
    "and `make check-release-final-candidate-retained-workaround-notes` together so",
    "the final-candidate queue keeps both the workaround-free GA-critical stdlib",
    "boundary and the below-GA retained-workaround demotion/removal boundary",
    "executable on one maintained proof lane.",
    "Treat `Canonical Final-Candidate Critical Stdlib Workaround-Free Proof` and",
    "`Canonical Final-Candidate Retained Workaround Demotion Or End-Date Proof` as",
    "the focused child owners for the no-executable-workaround lane and the",
    "retained-doc-residue lane. This aggregate lane closes only the exact Stage 9",
    "final-candidate parent about workaround-free critical stdlib flows while GA is",
    "still withheld.",
    "Run `make check-release-final-candidate-stdlib-workaround-truth` after editing",
    "`docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`,",
    "`docs/express/troubleshooting.md`,",
    "`docs/stages/stage9c-express-commercial-readiness.md`,",
    "`docs/stages/stage9-product-release-todo.md`, `docs/CONTRIBUTING.md`, or this",
    "section so that parent stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-stdlib-workaround-truth` after editing `docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`, `docs/express/troubleshooting.md`, `docs/stages/stage9c-express-commercial-readiness.md`, `docs/stages/stage9-product-release-todo.md`, or `docs/project/RELEASE.md` so the final-candidate critical-stdlib workaround-truth parent stays tied to one maintained proof lane.",
    "- Treat `docs/project/RELEASE.md#canonical-final-candidate-stdlib-workaround-truth-proof` as the canonical owner for the Stage 9 product parent `Verify critical stdlib flows are workaround-free or carry explicit temporary end dates if GA is still withheld`: keep `make check-release-final-candidate-stdlib-workaround-free` and `make check-release-final-candidate-retained-workaround-notes` green together before that parent is considered closed.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] Verify critical stdlib flows are workaround-free or carry explicit temporary end dates if GA is still withheld",
    "`docs/project/RELEASE.md` now adds `Canonical Final-Candidate Stdlib Workaround Truth Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-final-candidate-stdlib-workaround-truth`, and new focused checker `scripts/checks/release/check_release_final_candidate_stdlib_workaround_truth.py` now keeps `make check-release-final-candidate-stdlib-workaround-free` and `make check-release-final-candidate-retained-workaround-notes` green together so this parent cannot drift behind the already-closed child lanes.",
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

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate stdlib workaround-truth line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate stdlib workaround-truth line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate stdlib workaround-truth line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 product final-candidate stdlib workaround-truth line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
