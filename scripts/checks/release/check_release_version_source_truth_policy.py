#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 version-source ownership proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-version-source-truth:",
    "\t@$(MAKE) check-release-version-sources",
    "\t@$(MAKE) check-release-version-sync",
    "\t@python3 scripts/checks/release/check_release_version_source_truth_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Version Source Truth Proof",
    "Use this section as the single release-governance owner for the Stage 9 product parent `Ensure version values are updated from one canonical source or one audited set of sources`.",
    "The canonical closure proof for that parent is `make check-release-version-source-truth`.",
    "That aggregate lane must rerun `make check-release-version-sources` and `make check-release-version-sync` together so the canonical source-set rule and the downstream sync chain stay green on the same current release identity instead of being treated as two unrelated governance notes.",
    "Treat `Canonical Version Source Set` and `Canonical Version Sync Flow` as the focused downstream owners for the child lanes. This aggregate lane closes only the exact Stage 9 product parent about current version-source ownership and propagation.",
    "Run `make check-release-version-source-truth` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, release-procedure branch/tag/archive wording, or contributor-facing claims about current version-source ownership and sync.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-version-source-truth` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, release-procedure branch/tag/archive wording, or contributor-facing claims about current version-source ownership and sync.",
    "- Treat `docs/project/RELEASE.md#canonical-version-source-truth-proof` as the canonical owner for the Stage 9 product parent `Ensure version values are updated from one canonical source or one audited set of sources`: keep the canonical version-source set lane and the canonical version-sync lane green together before that parent is considered closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Ensure version values are updated from one canonical source or one audited set of sources",
    "  - [x] identify the canonical version source or audited version-source set",
    "  - [x] define how docs/binaries/tags/changelog sync to that source",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained release-governance version lane and ruled out because both focused child lanes were already green on the current source/build path: `make check-release-version-sources` already kept `include/vj/version.hpp` as the canonical compiled source over the audited mirrors, and `make check-release-version-sync` already kept the built CLI plus checked-in branch/tag/archive naming rules aligned to that same release identity.",
    "  - The remaining blocker was only stale Stage 9 queue ownership: this parent still lacked one aggregate proof lane forcing current version-source ownership and downstream version-sync propagation to stay green together instead of inheriting closure indirectly from separate child notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Version Source Truth Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-version-source-truth`, and new focused checker `scripts/checks/release/check_release_version_source_truth_policy.py` now keeps `make check-release-version-sources` and `make check-release-version-sync` green together so the current release identity keeps one maintained source-of-truth lane.",
    "  - Focused verification `make check-release-version-source-truth` passed on the current commit, which closes this parent and leaves the next active item in document order as `Define tagging authority and evidence requirements for release approval`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile version-source-truth line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release version-source-truth line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing version-source-truth line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 version-source-truth line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
