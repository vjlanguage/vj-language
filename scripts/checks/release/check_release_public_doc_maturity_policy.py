#!/usr/bin/env python3
"""
Lock the Stage 9 public-doc maturity proof lane to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public-Doc Maturity Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `maturity wording is consistent across README, FAQ, stage docs, Express docs, and changelog`.",
    "The canonical closure proof for that child is `make check-release-public-doc-maturity`.",
    "That aggregate lane must rerun `make check-release-readme-maturity`, `make check-release-faq-maturity`, `make check-release-stage-express-maturity`, and `make check-release-changelog-notes-maturity` together so README, FAQ, stage docs, Express docs, and changelog all stay on the same current Stage 9 maturity line.",
    "Run `make check-release-public-doc-maturity` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, or this section so the launch-gate public-doc maturity lane stays executable.",
    "Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the launch-gate maturity-contradiction child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-doc-maturity` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, or contributor-facing wording about the current public maturity model.",
    "- Treat `docs/project/RELEASE.md#canonical-public-doc-maturity-proof` as the canonical owner for the Stage 9 launch-gate public-doc maturity lane: README, FAQ, stage docs, Express docs, and changelog maturity wording must stay green together before that child is considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "  - [x] maturity wording is consistent across README, FAQ, stage docs, Express docs, and changelog",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the GA launch gate still lacked one aggregate proof lane tying README, FAQ, stage docs, Express docs, and changelog maturity wording back to the same Stage 9 owner.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Public-Doc Maturity Proof`, `Makefile` now exposes `make check-release-public-doc-maturity`, and that aggregate lane reruns `make check-release-readme-maturity`, `make check-release-faq-maturity`, `make check-release-stage-express-maturity`, and `make check-release-changelog-notes-maturity` together so the launch-gate child closes on one executable proof instead of four disconnected surface checks.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Reconcile README, FAQ, stage docs, and Express docs so they describe one maturity model",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again for this umbrella because the underlying README/FAQ/stage/Express maturity wording was already green on the focused per-surface lanes, so the remaining blocker was only that the Stage 9 product queue still left this parent item open without tying it back to the same aggregate owner that already closes the launch-gate maturity lane.",
    "  - `scripts/checks/release/check_release_public_doc_maturity_policy.py` now also requires this Stage 9 product item to stay closed against the same `Canonical Public-Doc Maturity Proof` owner in `docs/project/RELEASE.md`, and focused verification `make check-release-public-doc-maturity` passed on the current commit. This closes the parent checkbox `Reconcile README, FAQ, stage docs, and Express docs so they describe one maturity model`; the next active checkbox in document order is `Define canonical wording for Alpha, Beta, RC, and GA and use it everywhere`.",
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
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-public-doc-maturity-policy:",
        "\t@python3 scripts/checks/release/check_release_public_doc_maturity_policy.py",
        "check-release-public-doc-maturity:",
        "\t@$(MAKE) check-release-readme-maturity",
        "\t@$(MAKE) check-release-faq-maturity",
        "\t@$(MAKE) check-release-stage-express-maturity",
        "\t@$(MAKE) check-release-changelog-notes-maturity",
        "\t@python3 scripts/checks/release/check_release_public_doc_maturity_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-doc maturity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release public-doc maturity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing public-doc maturity line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing GA launch-gate public-doc maturity line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo public-doc maturity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
