#!/usr/bin/env python3
"""
Lock the Stage 9 no-product-owned-stdlib-workaround exit criterion to one exact
aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-no-product-owned-stdlib-workaround:",
    "\t@$(MAKE) check-release-workaround-scope",
    "\t@$(MAKE) check-release-final-candidate-stdlib-workaround-free",
    "\t@$(MAKE) check-release-final-candidate-retained-workaround-notes",
    "\t@python3 scripts/checks/release/check_release_no_product_owned_stdlib_workaround.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical No-Product-Owned Stdlib Workaround Proof",
    "Use this block as the single release-governance owner for the Stage 9 exit",
    "criterion `no product-owned stdlib workaround remains for GA-critical flows`.",
    "For Stage 9, this exit criterion is closed only when the current",
    "no-product-owned-stdlib-workaround lane keeps the GA workaround-scope boundary,",
    "the final-candidate workaround-free owner, and the final-candidate retained-",
    "workaround demotion/end-date owner green together on one maintained proof path",
    "instead of leaving that closure implied across separate launch-gate,",
    "final-candidate, or historical Express notes.",
    "The current no-product-owned-stdlib-workaround bundle is exactly:",
    "1. `make check-release-workaround-scope`",
    "2. `make check-release-final-candidate-stdlib-workaround-free`",
    "3. `make check-release-final-candidate-retained-workaround-notes`",
    "Treat `Canonical Workaround Scope Boundary`, `Canonical Final-Candidate Critical",
    "Stdlib Workaround-Free Proof`, and `Canonical Final-Candidate Retained",
    "Workaround Demotion Or End-Date Proof` as the downstream prerequisite owners for",
    "those three same-surface proofs. This aggregate lane closes only the exact",
    "Stage 9 exit criterion `no product-owned stdlib workaround remains for",
    "GA-critical flows`; it does not replace the separate supported-platform evidence",
    "lane, the module/IR closure lane, or the final GA tagging/review lanes.",
    "Treat `make check-release-no-product-owned-stdlib-workaround` as the focused",
    "combined proof for this exit criterion: it must rerun the three commands above",
    "on the same current release-governance lane before Stage 9 may claim that no",
    "product-owned stdlib workaround remains for GA-critical flows.",
    "Run `make check-release-no-product-owned-stdlib-workaround` after editing Stage",
    "9 workaround-removal docs, final-candidate workaround wording, Express",
    "workaround inventory/known-issues/troubleshooting boundaries, or contributor-",
    "facing guidance about workaround-free GA-critical stdlib flows so this exit",
    "criterion stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-no-product-owned-stdlib-workaround` after editing Stage 9 workaround-removal docs, final-candidate workaround wording, Express workaround inventory/known-issues/troubleshooting boundaries, or contributor-facing guidance about workaround-free GA-critical stdlib flows.",
    "- Treat `docs/project/RELEASE.md#canonical-no-product-owned-stdlib-workaround-proof` as the canonical owner for the Stage 9 exit criterion `no product-owned stdlib workaround remains for GA-critical flows`: keep `make check-release-workaround-scope`, `make check-release-final-candidate-stdlib-workaround-free`, and `make check-release-final-candidate-retained-workaround-notes` green together on the same release-governance lane before treating that exit criterion as closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] no product-owned stdlib workaround remains for GA-critical flows",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `stdlib/express/**`, `tests/express/**`, `docs/express/workaround-inventory.md`, and the maintained workaround-governance lanes and ruled out because the remaining gap was governance-only rather than another compiler/runtime defect: the Stage 9A workaround-scope lane already kept retained workaround-shaped text explicitly outside the GA-supported contract, the final-candidate workaround-free lane already kept executable Express/workaround code out of supported GA-critical stdlib flows, and the final-candidate retained-workaround lane already kept every remaining workaround-shaped doc row on an explicit demotion/end-date owner while GA is still withheld.",
    "  - The remaining blocker was only stale Stage 9 queue ownership: this exit criterion still had no single maintained proof lane tying those workaround-scope, workaround-free, and retained-workaround-note owners together, so the queue left `no product-owned stdlib workaround remains for GA-critical flows` implied across separate launch-gate and final-candidate notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical No-Product-Owned Stdlib Workaround Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-no-product-owned-stdlib-workaround`, and new focused checker `scripts/checks/release/check_release_no_product_owned_stdlib_workaround.py` now keeps `make check-release-workaround-scope`, `make check-release-final-candidate-stdlib-workaround-free`, and `make check-release-final-candidate-retained-workaround-notes` green together so this exit criterion cannot drift behind the already-maintained workaround-removal lanes.",
    "  - Focused verification `make check-release-no-product-owned-stdlib-workaround` passed on the current commit, which closes this exit criterion and leaves the next focused-closable unchecked Stage 9 item in document order as `module/IR compilation model is explicit, deterministic, and documented`.",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile no-product-owned-stdlib-workaround line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release no-product-owned-stdlib-workaround line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(
                f"missing contributing no-product-owned-stdlib-workaround line: {line}"
            )

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(f"missing product todo no-product-owned-stdlib-workaround line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
