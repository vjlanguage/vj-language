#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 product proof for auxiliary-tool install/discovery.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Install And Discovery Closure Lane",
    "Use this section as the single release-governance owner for the Stage 9 product parent `Decide where auxiliary tools (`vjc`, `vjbuild`, `vjpm`, `vjfmt`, `vjdoc`) are installed and how users discover them`.",
    "The canonical closure proof for that parent is `make check-release-aux-tools-install-discovery`.",
    "That aggregate lane must rerun `make check-release-aux-tools-public-install-contract` and `make check-release-aux-tools-default-location` together so the current Stage 9 auxiliary-tool install/discovery story keeps one maintained contract: no auxiliary tool is part of the public install surface, and every intentionally excluded auxiliary tool still installs only to `$VJ_ARTIFACT_ROOT/bin/` and is proven there by direct-path discovery on the maintainer lane instead of through shipped bundles, PATH assumptions, or public release claims.",
    "Treat `Auxiliary Tool Public Install Contract` and `Auxiliary Tool Default Install Location And Discovery` as downstream focused owners for the two child lanes. This aggregate lane closes only the exact Stage 9 product parent about where auxiliary tools are installed and how they are discovered.",
    "Run `make check-release-aux-tools-install-discovery` after editing these sections, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about auxiliary-tool install/discovery boundaries.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools-install-discovery` after editing auxiliary-tool install/discovery docs, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about the Stage 9 auxiliary-tool install/discovery boundary.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-install-and-discovery-closure-lane` as the canonical owner for the Stage 9 product parent `Decide where auxiliary tools (\\`vjc\\`, \\`vjbuild\\`, \\`vjpm\\`, \\`vjfmt\\`, \\`vjdoc\\`) are installed and how users discover them`: keep `make check-release-aux-tools-public-install-contract` and `make check-release-aux-tools-default-location` green together before treating that parent as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Decide where auxiliary tools (`vjc`, `vjbuild`, `vjpm`, `vjfmt`, `vjdoc`) are installed and how users discover them",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again and ruled out because the owned C++ build/install surfaces were already real on the maintained Stage 9 auxiliary-tool lane: `build.zig` still keeps the shipped release line on `install-vj-release` while `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` remain opt-in `-Dinstall_aux_tools=true` tool entrypoints, and the focused child lanes `make check-release-aux-tools-public-install-contract` plus `make check-release-aux-tools-default-location` were already green on the same source/build path.",
    "  - The remaining blocker was only stale parent closure shape: both written child checkboxes were already closed, but this product parent still lacked one aggregate proof lane forcing the public-install exclusion and the maintainer-only `$VJ_ARTIFACT_ROOT/bin/` direct-path discovery rule to stay executable together instead of being implied by separate child notes.",
    "  - `docs/project/RELEASE.md` now adds `Auxiliary Tool Install And Discovery Closure Lane`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-aux-tools-install-discovery`, and new focused checker `scripts/checks/release/check_release_aux_tools_install_discovery_policy.py` now keeps `make check-release-aux-tools-public-install-contract` and `make check-release-aux-tools-default-location` green together so this parent cannot drift behind the already-closed child lanes.",
    "  - Focused verification `make check-release-aux-tools-install-discovery` passed on the current commit, which closes this parent and leaves the next active child in document order as `document uninstall steps for each supported install mode`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-aux-tools-install-discovery:",
        "\t@$(MAKE) check-release-aux-tools-public-install-contract",
        "\t@$(MAKE) check-release-aux-tools-default-location",
        "\t@python3 scripts/checks/release/check_release_aux_tools_install_discovery_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile aux-tools-install-discovery line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release aux-tools-install-discovery line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing aux-tools-install-discovery line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 aux-tools-install-discovery line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
