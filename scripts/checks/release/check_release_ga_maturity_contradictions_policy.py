#!/usr/bin/env python3
"""
Keep the GA launch-gate maturity/version contradiction parent on one owner lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Maturity-Contradiction Parent Proof",
    "Use this section as the single owner for when the Stage 9 GA launch-gate parent `Remove or fix all maturity contradictions across README, FAQ, and stage docs` is actually closed.",
    "1. `make check-release-public-doc-maturity`",
    "2. `make check-release-version-consistency`",
    "Treat `make check-release-ga-maturity-contradictions` as the focused combined proof for this parent: it must rerun the public-doc maturity lane and the release-identity/version-consistency lane together before the launch gate may claim that the maturity/version contradiction parent is closed.",
    "Run `make check-release-ga-maturity-contradictions` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage9-ga-launch-gate.md`, or this section so the launch-gate maturity/version contradiction parent stays executable instead of depending on separate child checks only.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-maturity-contradictions` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, or `docs/stages/stage9-ga-launch-gate.md` for the launch-gate maturity/version contradiction parent.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-maturitycontradiction-parent-proof` as the canonical owner for when the Stage 9 GA launch-gate parent `Remove or fix all maturity contradictions across README, FAQ, and stage docs` is actually closed: keep `make check-release-public-doc-maturity` and `make check-release-version-consistency` green together on `make check-release-ga-maturity-contradictions` before that parent is considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] Remove or fix all maturity contradictions across README, FAQ, and stage docs",
    "  - [x] maturity wording is consistent across README, FAQ, stage docs, Express docs, and changelog",
    "  - [x] version identity is consistent across docs, binaries, release notes, and tags",
    "    - `docs/project/RELEASE.md` now adds `Canonical GA Maturity-Contradiction Parent Proof`, `docs/CONTRIBUTING.md` routes contributor-facing launch-gate maturity/version contradiction edits through that owner, `Makefile` now exposes `make check-release-ga-maturity-contradictions`, and `scripts/checks/release/check_release_ga_maturity_contradictions_policy.py` now keeps the two exact child proofs aligned on one maintained closure lane. Focused verification `make check-release-ga-maturity-contradictions` passed on the current commit, which closes this parent and leaves the next active item in document order as `Keep one authoritative release-readiness doc and mark historical docs as archive/reference where needed`.",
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

    failures: list[str] = []

    required_make_lines = (
        "check-release-ga-maturity-contradictions-policy:",
        "\t@python3 scripts/checks/release/check_release_ga_maturity_contradictions_policy.py",
        "check-release-ga-maturity-contradictions:",
        "\t@$(MAKE) check-release-public-doc-maturity",
        "\t@$(MAKE) check-release-version-consistency",
        "\t@python3 scripts/checks/release/check_release_ga_maturity_contradictions_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile GA maturity-contradiction line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release GA maturity-contradiction line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing GA maturity-contradiction line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing GA launch-gate maturity-contradiction line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
