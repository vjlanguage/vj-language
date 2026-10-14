#!/usr/bin/env python3
"""
Lock the README/FAQ/stage-overview release-truth lane to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical README / FAQ / Stage Overview Release-Truth Proof",
    "Use this section as the single owner for the Stage 9 product child `README.md`, `docs/guides/FAQ.md`, and `docs/stages/README.md` share one checker-backed current release-truth lane`.",
    "The canonical closure proof for that child is `make check-release-readme-faq-stage-entrypoints`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-readme-maturity`, `make check-release-faq-maturity`, `make check-release-stage-overview-maturity`, and `make check-release-doc-truth-source-status` together so the top-level README, the public FAQ, and the stage overview all keep one aligned Stage 9 release-status/maturity story and point back to the same canonical owner.",
    "Run `make check-release-readme-faq-stage-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the README/FAQ/stage-overview release-truth lane stays executable.",
    "Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for that Stage 9 product child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-readme-faq-stage-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the shared README/FAQ/stage-overview release story.",
    "- Treat `docs/project/RELEASE.md#canonical-readme--faq--stage-overview-release-truth-proof` as the canonical owner for the Stage 9 product child `README.md`, `docs/guides/FAQ.md`, and `docs/stages/README.md` share one checker-backed current release-truth lane`: those three public entrypoints must keep one aligned Stage 9 release-status/maturity story and route readers back to the same canonical owner before that child is considered closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] `README.md`, `docs/guides/FAQ.md`, and `docs/stages/README.md` share one checker-backed current release-truth lane",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining blocker was not another compiler/runtime defect but the Stage 9 product queue still had no focused owner lane for the narrower README/FAQ/stage-overview contradiction boundary; the nearest maintained proofs still depended on broader Express/changelog aggregate owners.",
    "  - `docs/project/RELEASE.md` now adds `Canonical README / FAQ / Stage Overview Release-Truth Proof`, `docs/CONTRIBUTING.md` routes contributor-facing entrypoint wording through that owner, `Makefile` now exposes `make check-release-readme-faq-stage-entrypoints`, and new focused checkers `scripts/checks/release/check_release_stage_overview_maturity.py` plus `scripts/checks/release/check_release_readme_faq_stage_entrypoints_policy.py` now keep the top-level README, the public FAQ, and the stage overview aligned on one Stage 9 release-status/maturity lane without depending on the broader Express/changelog release-story owners. Focused verification `make check-release-readme-faq-stage-entrypoints` passed on the current commit, which closes this child and leaves the next active child in document order as `stage queue docs that summarize current release status keep the same release-state and maturity boundary as those public entrypoints`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-readme-faq-stage-entrypoints-policy:",
        "\t@python3 scripts/checks/release/check_release_readme_faq_stage_entrypoints_policy.py",
        "check-release-readme-faq-stage-entrypoints:",
        "\t@$(MAKE) check-release-current-state",
        "\t@$(MAKE) check-release-readme-maturity",
        "\t@$(MAKE) check-release-faq-maturity",
        "\t@$(MAKE) check-release-stage-overview-maturity",
        "\t@$(MAKE) check-release-doc-truth-source-status",
        "\t@python3 scripts/checks/release/check_release_readme_faq_stage_entrypoints_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile README/FAQ/stage-entrypoint line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release README/FAQ/stage-entrypoint line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing README/FAQ/stage-entrypoint line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo README/FAQ/stage-entrypoint line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
