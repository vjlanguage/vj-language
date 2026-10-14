#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 public release-maturity wording proof lane.

This keeps the product-queue closure for canonical Alpha/Beta/RC/GA wording
bound to one executable owner instead of leaving the parent checkbox open after
its focused child lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public Release-Maturity Wording Proof",
    "Use this section as the single owner for the Stage 9 product child `Define canonical wording for Alpha, Beta, RC, and GA and use it everywhere`.",
    "The canonical closure proof for that child is `make check-release-public-maturity-wording`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-doc-maturity`, and `make check-release-maturity-terms` together so the current public line, the canonical Alpha/Beta/RC/GA definitions, and the public docs that mention release maturity stay on one Stage 9 release-maturity contract.",
    "Run `make check-release-public-maturity-wording` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/VERSIONING.md`, `docs/project/RELEASE.md`, or this section so the product-queue public release-maturity wording lane stays executable.",
    "Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the product-queue release-maturity wording child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-maturity-wording` after editing Stage 9 public release-maturity wording, `docs/project/VERSIONING.md`, or contributor-facing Alpha/Beta/RC/GA wording.",
    "- Treat `docs/project/RELEASE.md#canonical-public-release-maturity-wording-proof` as the canonical owner for the Stage 9 product child `Define canonical wording for Alpha, Beta, RC, and GA and use it everywhere`: keep the current public release-state owner, the canonical Alpha/Beta/RC/GA definitions, and the public maturity-wording docs green together before that product child is considered closed.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-public-maturity-wording-policy:",
    "\t@python3 scripts/checks/release/check_release_public_maturity_wording_policy.py",
    "check-release-public-maturity-wording:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-public-doc-maturity",
    "\t@$(MAKE) check-release-maturity-terms",
    "\t@python3 scripts/checks/release/check_release_public_maturity_wording_policy.py",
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

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-maturity-wording line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing public release-maturity owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING public release-maturity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
