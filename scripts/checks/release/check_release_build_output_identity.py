#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 GA proof that built outputs and checked-in release
identity mirrors stay on one current release line.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Build Output And Checked-In Release Identity Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `build outputs and checked-in release identity mirrors stay on the same current `v1.0.0-beta.1` line` under `Decide the actual version series and make docs/build outputs consistent`.",
    "The canonical closure proof for that child is `make check-release-build-output-identity`.",
    "That aggregate lane must rerun `make check-release-cli-version-identity`, `make check-release-aux-tool-version-identity`, and `make check-release-identity` together so the built `vj` CLI lane, the built auxiliary-tool lane, and the checked-in release-identity mirror lane all stay on one current `v1.0.0-beta.1` line instead of drifting across separate proofs.",
    "Run `make check-release-build-output-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or contributor-facing release-identity wording so this GA build-output/mirror lane stays executable.",
    "Treat `CLI Version Identity`, `Auxiliary Tool Version Identity`, and `Release Identity Consistency` as the focused downstream owners for the three child lanes. This aggregate lane closes only the exact Stage 9 GA child about keeping built outputs and checked-in release-identity mirrors on the same current line.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-build-output-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or contributor-facing release-identity wording.",
    "- Treat `docs/project/RELEASE.md#canonical-build-output-and-checked-in-release-identity-proof` as the canonical owner for the Stage 9 GA child `build outputs and checked-in release identity mirrors stay on the same current `v1.0.0-beta.1` line`: keep the built `vj` CLI lane, the built auxiliary-tool lane, and the checked-in release-identity mirror lane green together before that child is considered closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Decide the actual version series and make docs/build outputs consistent",
    "  - [x] build outputs and checked-in release identity mirrors stay on the same current `v1.0.0-beta.1` line",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` and ruled out because the built `vj` CLI lane, the built auxiliary-tool lane, and the checked-in release-identity mirror lane were already green on the current `v1.0.0-beta.1` source/build path; there was no live compiler/runtime drift to fix for this child.",
    "    - The remaining blocker was governance-only rather than another compiler/runtime defect: the focused built-output and checked-in-mirror owners already existed in isolation, but this exact GA launch-gate child still had no aggregate closure proof keeping those three current release-identity lanes on one maintained command.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Build Output And Checked-In Release Identity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-build-output-identity`, and new focused checker `scripts/checks/release/check_release_build_output_identity.py` now keeps `make check-release-cli-version-identity`, `make check-release-aux-tool-version-identity`, and `make check-release-identity` aligned on one maintained proof lane so the built outputs and checked-in mirrors stay on the same current `v1.0.0-beta.1` line.",
    "    - Focused verification `make check-release-build-output-identity` passed on the current commit, which closes this child, closes the parent `Decide the actual version series and make docs/build outputs consistent`, and leaves the next active item in document order as `Ensure the changelog is credible for public release consumption`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-build-output-identity:",
        "\t@$(MAKE) check-release-cli-version-identity",
        "\t@$(MAKE) check-release-aux-tool-version-identity",
        "\t@$(MAKE) check-release-identity",
        "\t@python3 scripts/checks/release/check_release_build_output_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile build-output-identity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release build-output-identity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing build-output-identity line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 build-output-identity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
