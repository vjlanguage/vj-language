#!/usr/bin/env python3
"""
Lock the shared current-prerelease maturity story across public entrypoints,
final-candidate status docs, and the Stage 9 queue docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-documentation-maturity-entrypoints-policy:",
    "\t@python3 scripts/checks/release/check_release_documentation_maturity_entrypoints.py",
    "check-release-documentation-maturity-entrypoints:",
    "\t@$(MAKE) check-release-readme-faq-stage-entrypoints",
    "\t@$(MAKE) check-release-final-candidate-status-docs",
    "\t@$(MAKE) check-release-stage-queue-release-story",
    "\t@python3 scripts/checks/release/check_release_documentation_maturity_entrypoints.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Documentation Maturity Entrypoint Proof",
    "Use this section as the single owner for the Stage 9 product child `public entrypoints, final-candidate status docs, and Stage 9 queue docs share one checker-backed current prerelease maturity story`.",
    "The canonical closure proof for that child is `make check-release-documentation-maturity-entrypoints`.",
    "That aggregate lane must rerun `make check-release-readme-faq-stage-entrypoints`, `make check-release-final-candidate-status-docs`, and `make check-release-stage-queue-release-story` together so the README/FAQ/stage-overview release-truth lane, the final-candidate README/stage-overview lane, and the Stage 9 queue release-state lane keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same truth-source routing on one maintained documentation-maturity lane instead of drifting apart through separate owner notes.",
    "Run `make check-release-documentation-maturity-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or this section so the current-prerelease documentation-maturity lane stays executable.",
    "This lane closes the shared current-prerelease entrypoint/queue story itself; the broader public maturity-wording lane for framework, changelog, and release-governance docs remains a separate Stage 9 child.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-documentation-maturity-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the shared current-prerelease documentation maturity story.",
    "- Treat `docs/project/RELEASE.md#canonical-documentation-maturity-entrypoint-proof` as the canonical owner for the Stage 9 product child `public entrypoints, final-candidate status docs, and Stage 9 queue docs share one checker-backed current prerelease maturity story`: the README/FAQ/stage-overview lane, the final-candidate README/stage-overview lane, and the Stage 9 queue release-state lane must keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same truth-source routing before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [ ] documentation consistently describes the same maturity level",
    "  - [x] public entrypoints, final-candidate status docs, and Stage 9 queue docs share one checker-backed current prerelease maturity story",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity already remained `v1.0.0-beta.1` on the shipped CLI lane, while the README/FAQ/stage-overview lane, the final-candidate README/stage-overview lane, and the Stage 9 queue release-state lane were already green in isolation on the maintained release-governance surface.",
    "    - The remaining blocker was only stale Stage 9 queue ownership: this exact documentation-maturity child still had no single maintained proof lane tying those three current-prerelease entrypoint/queue owners together, so the product queue still left the shared maturity story implied across separate proof lanes and prior closure notes.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Documentation Maturity Entrypoint Proof`, `docs/CONTRIBUTING.md` routes contributor-facing maturity-entrypoint edits through that owner, `Makefile` now exposes `make check-release-documentation-maturity-entrypoints`, and new focused checker `scripts/checks/release/check_release_documentation_maturity_entrypoints.py` now keeps `make check-release-readme-faq-stage-entrypoints`, `make check-release-final-candidate-status-docs`, and `make check-release-stage-queue-release-story` green together so this child cannot drift behind the already-maintained current-prerelease documentation lanes.",
    "    - Focused verification `make check-release-documentation-maturity-entrypoints` passed on the current commit, which closes this child and leaves the next active child in document order as `framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity`.",
    "  - [ ] framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile documentation-maturity-entrypoints line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release documentation-maturity-entrypoints line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing documentation-maturity-entrypoints line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo documentation-maturity-entrypoints line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
