#!/usr/bin/env python3
"""
Keep the Stage 9 flake-policy lane executable instead of leaving it as a
doc-only note split across Stage 9 queues.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-flake-policy:",
    "\t@python3 scripts/checks/release/check_release_flake_policy.py",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Add a documented flake policy: what counts as flake, who owns triage, and what blocks RC/GA",
    "Verification: `make check-release-flake-policy`",
)

REQUIRED_EXPRESS_LINES: tuple[str, ...] = (
    "- [x] Document the flake policy for Express: reproduction threshold, blocking severity, owner, and closure evidence",
    "- Flake policy for Express:",
    "  - Reproduction threshold:",
    "  - Blocking severity:",
    "  - Owner:",
    "  - Closure evidence:",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] Define one flake policy document section: what counts as flake, what blocks RC/GA, and what evidence closes the issue",
    "The canonical Express flake policy already lives in [stage9c-express-commercial-readiness.md](stage9c-express-commercial-readiness.md), so this GA gate now points at the same reproduction threshold, blocking severity, owner, and closure-evidence rules instead of maintaining a second policy variant.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    express_text = (repo_root / "docs/stages/stage9c-express-commercial-readiness.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile flake-policy line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing Stage 9 product flake-policy line: {line}")

    for line in REQUIRED_EXPRESS_LINES:
        print(f"required_express={line}")
        if line not in express_text:
            failures.append(f"missing Stage 9C flake-policy line: {line}")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing Stage 9 GA flake-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=Stage 9 flake-policy owner lane stays aligned across product queue, GA gate, and Stage 9C owner")
    return 0


if __name__ == "__main__":
    sys.exit(main())
