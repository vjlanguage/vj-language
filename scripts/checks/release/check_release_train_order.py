#!/usr/bin/env python3
"""
Lock the canonical Stage 9 public release-train order.

This focused checker keeps the ordered Alpha -> Beta -> RC -> GA train tied to
one governance owner in docs/project/RELEASE.md instead of letting release docs
or contributor notes drift into alternate train names or sequencing.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Train Order",
    "Use this block as the single release-governance owner for the ordered Stage 9 public release train:",
    "1. `Alpha`",
    "2. `Beta`",
    "3. `RC`",
    "4. `GA`",
    "This order is strict for the current public line: promotion moves forward through `Alpha -> Beta -> RC -> GA`, and release-governance docs must not invent alternate top-level train names, skip a named stage, or present a different ordering as current policy.",
    "For the current Stage 9 line, public status still remains `Alpha / early Beta` until the release-owner docs, gate status, and archived evidence all change together.",
    "Public release-governance docs should either quote this ordered train directly or link back to this section as the canonical owner for Stage 9 release-train naming and promotion order.",
    "Run `make check-release-train-order` after editing this section or contributor-facing Stage 9 release-train wording so the canonical Alpha/Beta/RC/GA order stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-train-order` after editing Stage 9 release-governance docs or contributor-facing release-train wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-train-order` as the canonical owner for the ordered Stage 9 public release train: `Alpha -> Beta -> RC -> GA`, with the current line still constrained to `Alpha / early Beta` until the gate status and archived evidence change together.",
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

    required_make_lines = (
        "check-release-train-order:",
        "\t@python3 scripts/checks/release/check_release_train_order.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-train line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-train line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-train line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
