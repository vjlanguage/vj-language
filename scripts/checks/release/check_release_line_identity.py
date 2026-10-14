#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 proof that changelog, binaries, and tag identity all
stay on one current release line.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Line Identity Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `changelog, binaries, and tag identity all point to the same release line`, the Stage 9 GA release child `current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line`, and the Stage 9 product child `keep one aggregate proof that tag, docs, binaries, and notes stay on one current release identity`.",
    "The canonical closure proof for that child is `make check-release-line-identity`.",
    "That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-candidate-branch-tag-procedure` together so the built CLI/tool binaries, the current `CHANGELOG.md` release heading, the published `vj-<version>-<target>` artifact identity, and the candidate/final tag lane all stay on one current `<release-identity>` instead of drifting into separate release lines.",
    "Run `make check-release-line-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing release-line identity wording so this launch-gate lane stays executable.",
    "Public release-governance docs may still point readers at the focused version and candidate-tag checks above, but this aggregate lane is the canonical closure proof for the launch-gate release-line identity child, the GA release child, and the product-queue aggregate current-release-identity child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-line-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing release-line identity wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-line-identity-proof` as the canonical owner for the Stage 9 launch-gate child `changelog, binaries, and tag identity all point to the same release line`, the Stage 9 GA release child `current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line`, and the Stage 9 product child `keep one aggregate proof that tag, docs, binaries, and notes stay on one current release identity`: keep the built binary version lane, the checked-in changelog/current-release mirrors, the published `vj-<version>-<target>` identity, and the candidate/final tag lane on one current `<release-identity>` instead of separate release stories.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] changelog, binaries, and tag identity all point to the same release line",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the built binary identity checks, changelog/version mirror checks, artifact naming checks, and candidate tag-lane checks were already green in isolation; the remaining blocker was that this release-line identity child still had no single executable closure lane tying those already-owned proofs together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Release-Line Identity Proof`, `docs/CONTRIBUTING.md` now routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-line-identity`, and new focused checker `scripts/checks/release/check_release_line_identity.py` now keeps `make check-release-version-consistency` and `make check-release-candidate-branch-tag-procedure` green together so built binaries, `CHANGELOG.md`, published `vj-<version>-<target>` naming, and the candidate/final tag lane all stay on one current release line. Focused verification `make check-release-line-identity` passed on the current commit, which closes this child checkbox and the parent `docs and versioning tell one consistent story`; the next active child in document order is `candidate procedure is documented`.",
    "  - [x] current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source/build release identity already remained aligned on `v1.0.0-beta.1`, while the maintained built-binary version lane, checked-in `CHANGELOG.md` / `VERSION` / `VERSION-NOTES.md` mirrors, published `vj-<version>-<target>` artifact identity, and candidate/final tag procedure were already green on the same release-owner surface.",
    "    - The remaining blocker was only stale GA release-lane ownership: this exact child under `Verify version strings, release notes, tag name, artifact names, and changelog entry all match` still had no explicit tie back to the already-maintained aggregate proof lane, so the GA queue kept the release-line identity lane open here even though `make check-release-line-identity` already kept version strings, release notes, tag naming, artifact naming, and changelog identity aligned on one maintained proof path.",
    "    - `docs/project/RELEASE.md` now treats `Canonical Release-Line Identity Proof` as the canonical owner for this exact GA release child too, `docs/CONTRIBUTING.md` routes contributor-facing release-line identity edits through that same owner, and `scripts/checks/release/check_release_line_identity.py` now requires this exact checked child to stay closed against the maintained `make check-release-line-identity` proof lane. Focused verification `make check-release-line-identity` passed on the current commit, which closes this child, closes the parent `Verify version strings, release notes, tag name, artifact names, and changelog entry all match`, and leaves the next active item in document order as `Define who can approve a public tag and what evidence they must review`.",
)

REQUIRED_EXIT_EVIDENCE_LINES: tuple[str, ...] = (
    "- [x] README, FAQ, stages, changelog, and versioning docs no longer contradict each other",
    "  - [x] changelog, binaries, and tag identity all point to the same release line",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained release-line identity owner lanes and ruled out because the built CLI/tool identity lane, checked-in `CHANGELOG.md` / `VERSION` / `VERSION-NOTES.md` mirrors, published `vj-<version>-<target>` artifact identity, and candidate branch/tag procedure were already green on the current source/build path.",
    "    - The remaining blocker was only stale GA exit-evidence ownership: this exit-evidence child still remained unchecked in this later launch-gate section even though the canonical owner `docs/project/RELEASE.md#canonical-release-line-identity-proof`, contributor guidance, `make check-release-line-identity`, and the earlier Stage 9 release-story closure lane already kept the same release-line identity contract closed on one maintained proof path.",
    "    - `docs/stages/stage9-ga-launch-gate.md` now marks this exact exit-evidence child and parent checked, and `scripts/checks/release/check_release_line_identity.py` now also requires that exact checked exit-evidence lane so the GA gate cannot drift open behind the maintained proof lane. Focused verification `make check-release-line-identity` passed on the current commit, which closes this child, closes the parent `README, FAQ, stages, changelog, and versioning docs no longer contradict each other`, and leaves the next active item in document order as `Define Beta, RC, and GA candidate branch/tag procedure`.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Ensure `--version`, release artifact names, changelog version, and release tag all match",
    "  - [x] keep one aggregate proof that tag, docs, binaries, and notes stay on one current release identity",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp`, `src/main.cpp`, and the built auxiliary-tool version lane and ruled out because the compiled/built binary identity checks, changelog/version mirror checks, published `vj-<version>-<target>` artifact naming checks, and candidate branch/tag identity checks were already green in isolation on the maintained release-governance surface.",
    "    - The remaining blocker was only stale product-queue ownership: this final-candidate umbrella still had no exact child checkbox or executable closure lane proving that tag, docs, binaries, and notes stay on one current release identity instead of inheriting that claim indirectly from the GA launch gate.",
    "    - `docs/project/RELEASE.md` now broadens `Canonical Release-Line Identity Proof` to own this product child too, `docs/CONTRIBUTING.md` now routes contributor-facing edits through that same owner, and the maintained aggregate checker `scripts/checks/release/check_release_line_identity.py` now requires this exact Stage 9 product child so `make check-release-line-identity` remains the single proof lane that keeps built binaries, checked-in release notes/docs, published artifact naming, and the candidate/final tag lane on one current release identity.",
    "    - Focused verification `make check-release-line-identity` passed on the current commit, which closes this child and the parent `release identity is consistent across tag, docs, binaries, and notes`, and leaves the next active child in document order as `GA tag is the final step, not the start of validation`.",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained release-line identity owner lanes and ruled out because the built CLI/tool identity lane, checked-in version/changelog/release-notes mirrors, published `vj-<version>-<target>` artifact identity, and candidate branch/tag procedure were already green on the current source/build path.",
    "  - The remaining blocker was only stale Stage 9 queue ownership: this earlier product parent still remained unchecked even though its written release-line-identity child and aggregate owner `make check-release-line-identity` were already green on the same maintained proof lane.",
    "  - `docs/stages/stage9-product-release-todo.md` now marks this parent checked, and `scripts/checks/release/check_release_line_identity.py` now also requires that exact checked parent so the earlier release-line-identity umbrella cannot drift open behind the maintained proof lane. Focused verification `make check-release-line-identity` passed on the current commit, which closes this parent and leaves the next focused-closable product item in document order as `Validate \\`--frozen\\` / reproducible install semantics in CI-like environments` while the shipped-public-registry child remains externally blocked.",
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
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-line-identity:",
        "\t@$(MAKE) check-release-version-consistency",
        "\t@$(MAKE) check-release-candidate-branch-tag-procedure",
        "\t@python3 scripts/checks/release/check_release_line_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-line-identity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release release-line-identity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-line-identity line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 release-line-identity line: {line}")

    for line in REQUIRED_EXIT_EVIDENCE_LINES:
        print(f"required_exit_evidence={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 exit-evidence release-line-identity line: {line}")

    forbidden_stage9_lines = (
        "- [ ] README, FAQ, stages, changelog, and versioning docs no longer contradict each other",
        "  - [ ] changelog, binaries, and tag identity all point to the same release line",
    )
    for line in forbidden_stage9_lines:
        print(f"forbidden_stage9={line}")
        if line in stage9_text:
            failures.append(f"forbidden stale open Stage 9 release-line-identity line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing product release-line-identity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
