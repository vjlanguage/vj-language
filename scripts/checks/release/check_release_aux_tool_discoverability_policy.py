#!/usr/bin/env python3
"""
Close the Stage 9 aggregate auxiliary-tool discoverability acceptance lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-aux-tool-discoverability:",
    "\t@$(MAKE) check-release-aux-tools-public-install-contract",
    "\t@$(MAKE) check-release-aux-tools-stage9-disposition",
    "\t@$(MAKE) check-release-aux-tools-default-location",
    "\t@$(MAKE) check-release-aux-tools-install-lane",
    "\t@$(MAKE) check-release-vjc-tool-contract",
    "\t@$(MAKE) check-release-vjpm-tool-contract",
    "\t@$(MAKE) check-release-vjbuild-tool-contract",
    "\t@$(MAKE) check-release-vjfmt-tool-contract",
    "\t@$(MAKE) check-release-vjdoc-tool-contract",
    "\t@python3 scripts/checks/release/check_release_aux_tool_discoverability_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Discoverability Closure Lane",
    "At Stage 9, treat `auxiliary tool discoverability is documented` as closed only when one focused proof lane keeps the public auxiliary-tool install/discovery exclusion, the no-separate-artifact decision, the maintainer-only default install/discovery rule, the maintainer install/proof lane, and the dedicated `vjc` / `vjpm` / `vjbuild` / `vjfmt` / `vjdoc` proof commands green together.",
    "The aggregate auxiliary-tool discoverability lane is `make check-release-aux-tool-discoverability`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat auxiliary-tool discoverability as closed:",
    "- `make check-release-aux-tools-public-install-contract`",
    "- `make check-release-aux-tools-stage9-disposition`",
    "- `make check-release-aux-tools-default-location`",
    "- `make check-release-aux-tools-install-lane`",
    "- `make check-release-vjc-tool-contract`",
    "- `make check-release-vjpm-tool-contract`",
    "- `make check-release-vjbuild-tool-contract`",
    "- `make check-release-vjfmt-tool-contract`",
    "- `make check-release-vjdoc-tool-contract`",
    "Treat this section together with `Auxiliary Tool Public Install Contract`, `Auxiliary Tool Default Install Location And Discovery`, `Auxiliary Tool Maintainer Install And Proof Lane`, and `Auxiliary Tool Stage 9 Distribution Decision` as the canonical owner for the Stage 9 auxiliary-tool discoverability acceptance lane.",
    "Run `make check-release-aux-tool-discoverability` after editing auxiliary-tool install/discovery docs, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about dedicated tool discovery/proof so the Stage 9 auxiliary-tool discoverability lane stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tool-discoverability` after editing auxiliary-tool install/discovery docs, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about dedicated tool discovery/proof.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-discoverability-closure-lane` as the canonical owner for the Stage 9 auxiliary-tool discoverability acceptance lane: keep the public-install boundary, no-separate-artifact decision, maintainer `$VJ_ARTIFACT_ROOT/bin/` discovery rule, maintainer proof lane, and dedicated `vjc` / `vjpm` / `vjbuild` / `vjfmt` / `vjdoc` proof commands green together before treating auxiliary-tool discoverability as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] auxiliary tool discoverability is documented",
    "  - [x] the Stage 9 acceptance lane names the aggregate auxiliary-tool-discoverability owner for public-install exclusion, no-separate-artifact disposition, maintainer default location, maintainer proof lane, and dedicated tool proof commands",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile aux-tool discoverability line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release aux-tool discoverability line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing aux-tool discoverability line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 aux-tool discoverability line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
