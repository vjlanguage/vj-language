#!/usr/bin/env python3
"""
Lock public release-train naming to the canonical Stage 9 owner.

This focused checker keeps the main public doc surfaces aligned to the ordered
Alpha -> Beta -> RC -> GA train in docs/project/RELEASE.md instead of leaving
README/FAQ/VERSIONING wording to drift independently.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-train-naming:",
    "\t@python3 scripts/checks/release/check_release_public_train_naming.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Train Order",
    "Use this block as the single release-governance owner for the ordered Stage 9 public release train:",
    "1. `Alpha`",
    "2. `Beta`",
    "3. `RC`",
    "4. `GA`",
    "This order is strict for the current public line: promotion moves forward through `Alpha -> Beta -> RC -> GA`, and release-governance docs must not invent alternate top-level train names, skip a named stage, or present a different ordering as current policy.",
    "For the current Stage 9 line, public status still remains `Alpha / early Beta` until the release-owner docs, gate status, and archived evidence all change together.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "- Stage 9 release-train naming follows **Alpha -> Beta -> RC -> GA**. Treat [docs/project/RELEASE.md#canonical-release-train-order](docs/project/RELEASE.md#canonical-release-train-order) as the canonical owner for promotion order and train naming.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "Stage 9 release-train naming follows `Alpha -> Beta -> RC -> GA`. Treat [docs/project/RELEASE.md#canonical-release-train-order](../project/RELEASE.md#canonical-release-train-order) as the canonical owner for promotion order and train naming.",
)

REQUIRED_VERSIONING_LINES: tuple[str, ...] = (
    "Treat [docs/project/RELEASE.md#canonical-release-train-order](RELEASE.md#canonical-release-train-order) as the canonical owner for the ordered Stage 9 public release train: `Alpha -> Beta -> RC -> GA`.",
    "For the current Stage 9 line, prerelease labels move forward through that same train and the public line remains `Alpha / early Beta` until the release-owner docs, gate status, and archived evidence change together.",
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
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    versioning_text = (repo_root / "docs/project/VERSIONING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public release-train line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-train owner line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README release-train line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ release-train line: {line}")

    for line in REQUIRED_VERSIONING_LINES:
        print(f"required_versioning={line}")
        if line not in versioning_text:
            failures.append(f"missing VERSIONING release-train line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
