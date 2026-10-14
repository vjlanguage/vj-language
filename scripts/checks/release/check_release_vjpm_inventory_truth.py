#!/usr/bin/env python3
"""Lock the aggregate Stage 9 VJPM inventory parent to one executable proof lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "  - [x] inventory documented commands that exist but only have non-crash or smoke-level coverage",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first again in `src/package/vjpm.cpp` and ruled out because the maintained C++ package-manager lane already kept all three written child inventories real on the shipped CLI surface: the behavior-covered command inventory already matched the dispatch and dedicated tests, the help/version smoke-only inventory already matched the shipped help/doc-sync plus version-identity proofs, and the placeholder/absence inventory already matched the real not-shipped boundary. The remaining blocker was only stale parent closure shape: this Stage 9 parent still had no aggregate proof lane showing those three inventory owners stay aligned together instead of drifting independently.",
    "`docs/project/RELEASE.md` now adds `Stage 9 VJPM Inventory Truth Closure Lane`, `docs/CONTRIBUTING.md` routes contributor-facing inventory edits through that owner, `Makefile` now exposes `make check-release-vjpm-inventory-truth`, and new focused checker `scripts/checks/release/check_release_vjpm_inventory_truth.py` now keeps `make check-release-vjpm-command-coverage-inventory`, `make check-release-vjpm-smoke-coverage-inventory`, `make check-release-vjpm-alias-option-inventory`, and `make check-release-vjpm-placeholder-inventory` green together so the parent inventory stays executable instead of remaining a stale queue umbrella.",
    "Focused verification `make check-release-vjpm-inventory-truth` passed on the current commit, which closes this parent and leaves the next active child in document order as `add behavior assertions for \\`init\\``.",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Inventory Truth Closure Lane",
    "Use this section as the single release-governance owner for the Stage 9 package-manager parent",
    "`inventory documented commands that exist but only have non-crash or smoke-level coverage`.",
    "This parent is closed only when all of these adjacent inventory owners stay green together on the",
    "1. `make check-release-vjpm-command-coverage-inventory`",
    "2. `make check-release-vjpm-smoke-coverage-inventory`",
    "3. `make check-release-vjpm-alias-option-inventory`",
    "4. `make check-release-vjpm-placeholder-inventory`",
    "Run `make check-release-vjpm-inventory-truth` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-inventory-truth` after editing `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about how the documented `vjpm` command inventories stay aligned with the shipped Stage 9 CLI surface.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-inventory-truth-closure-lane` as the canonical owner for the Stage 9 package-manager parent `inventory documented commands that exist but only have non-crash or smoke-level coverage`: keep `make check-release-vjpm-command-coverage-inventory`, `make check-release-vjpm-smoke-coverage-inventory`, `make check-release-vjpm-alias-option-inventory`, and `make check-release-vjpm-placeholder-inventory` green together before treating that parent inventory lane as closed.",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-inventory-truth:",
    "\t@$(MAKE) check-release-vjpm-command-coverage-inventory",
    "\t@$(MAKE) check-release-vjpm-smoke-coverage-inventory",
    "\t@$(MAKE) check-release-vjpm-alias-option-inventory",
    "\t@$(MAKE) check-release-vjpm-placeholder-inventory",
    "\t@python3 scripts/checks/release/check_release_vjpm_inventory_truth.py",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 VJPM aggregate inventory proof is aligned with the maintained command inventories.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
