#!/usr/bin/env python3
"""
Lock the Stage 9 aggregate public-doc release-story lane to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public-Doc Release Story Proof",
    "Use this section as the single owner for the Stage 9 product acceptance child `public docs agree on current version maturity`, the Stage 9 GA launch-gate child `maturity, version, and release-status wording agree across all public-facing docs`, the Stage 9 GA release child `current public-doc release story keeps maturity, version, and release-status wording aligned across public docs`, and the Stage 9 GA exit-evidence child `public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity`.",
    "The canonical closure proof for that child is `make check-release-public-doc-release-story`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-doc-maturity`, and `make check-release-version-consistency` together so public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity.",
    "Run `make check-release-public-doc-release-story` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, or this section so the launch-gate public-doc release-story lane stays executable.",
    "Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the product acceptance child, the GA launch-gate summary child, the GA release child, and the GA exit-evidence child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-doc-release-story` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the current public release story.",
    "- Treat `docs/project/RELEASE.md#canonical-public-doc-release-story-proof` as the canonical owner for the Stage 9 product public-doc version-maturity lane, the Stage 9 launch-gate public-doc release-story lane, the Stage 9 GA release child `current public-doc release story keeps maturity, version, and release-status wording aligned across public docs`, and the Stage 9 GA exit-evidence child `public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity`: public-facing docs must keep current release-status wording, maturity-model wording, and current release identity aligned before any of those children are considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "  - [x] current public-doc release story keeps maturity, version, and release-status wording aligned across public docs",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source/build release identity already remained aligned on `v1.0.0-beta.1`, while the maintained current-state lane, public-doc maturity lane, and version-consistency lane were already green on the same release-owner surface. The remaining blocker was stale GA release-lane ownership only: this exact child under `Verify version strings, release notes, tag name, artifact names, and changelog entry all match` still had no explicit tie back to the already-maintained aggregate proof lane, so the GA queue kept the public release-story wording open here even though `make check-release-public-doc-release-story` already kept the current release-status sentence, shared maturity model, and current release identity aligned across the public docs. `docs/project/RELEASE.md` now treats `Canonical Public-Doc Release Story Proof` as the canonical owner for this exact GA release child too, `docs/CONTRIBUTING.md` routes contributor-facing public release-story edits through that same owner, and `scripts/checks/release/check_release_public_doc_release_story_policy.py` now requires this exact checked child to stay closed against the maintained `make check-release-public-doc-release-story` proof lane. Focused verification `make check-release-public-doc-release-story` passed on the current commit, which closes this child and leaves the next active child in document order as `current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line`.",
    "  - [x] public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source/build release identity already remained aligned on `v1.0.0-beta.1`, while the maintained current-state lane, public-doc maturity lane, and version-consistency lane were already green on the same release-owner surface. The remaining blocker was stale GA exit-evidence ownership only: this umbrella still had no exact smallest child checkbox tied to the already-maintained aggregate proof lane, so the launch gate kept the README/FAQ/stage/changelog/versioning story open as an unsplit summary item even though `make check-release-public-doc-release-story` already kept the public release-status sentence, maturity model, and current release identity aligned. The GA gate is now split into executable child checkboxes, `docs/project/RELEASE.md` now treats `Canonical Public-Doc Release Story Proof` as the canonical owner for this exact GA exit-evidence child too, `docs/CONTRIBUTING.md` routes contributor-facing public release-story edits through that same owner, and `scripts/checks/release/check_release_public_doc_release_story_policy.py` now requires this exact GA child to stay closed against the maintained `make check-release-public-doc-release-story` proof lane. Focused verification `make check-release-public-doc-release-story` passed on the current commit, which closes this child and leaves the next active child in document order as `changelog, binaries, and tag identity all point to the same release line`.",
    "  - [x] maturity, version, and release-status wording agree across all public-facing docs",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the underlying README/FAQ/stage/Express/changelog/version checks were already green; the remaining blocker was that this still-open summary child had no single executable closure lane tying public release-state wording, maturity-model wording, and current release identity together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Public-Doc Release Story Proof`, `Makefile` now exposes `make check-release-public-doc-release-story`, and that aggregate lane reruns `make check-release-current-state`, `make check-release-public-doc-maturity`, and `make check-release-version-consistency` together so public-facing docs close on one maintained proof instead of scattered release-wording checks. Focused verification `make check-release-public-doc-release-story` passed on the current commit, which closes this child checkbox; the next active child in document order is `changelog, binaries, and tag identity all point to the same release line`.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] public docs agree on current version maturity",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again because the underlying README/FAQ/stage/Express/changelog/version checks were already green; the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the maintained aggregate proof lane `make check-release-public-doc-release-story` already kept current release-state wording, maturity-model wording, and release identity aligned across public docs, but this exact product acceptance item was not yet wired to that owner.",
    "  - `docs/project/RELEASE.md` now makes `Canonical Public-Doc Release Story Proof` the explicit owner for this product acceptance item as well as the GA launch-gate summary child, `docs/CONTRIBUTING.md` routes contributor-facing release-story edits through that same owner, and `scripts/checks/release/check_release_public_doc_release_story_policy.py` now requires this Stage 9 product acceptance line to stay closed against `make check-release-public-doc-release-story`. Focused verification `make check-release-public-doc-release-story` passed on the current commit, which closes this acceptance item and leaves the next active checkbox in document order as `FAQ, README, and stage docs no longer contradict each other`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-public-doc-release-story-policy:",
        "\t@python3 scripts/checks/release/check_release_public_doc_release_story_policy.py",
        "check-release-public-doc-release-story:",
        "\t@$(MAKE) check-release-current-state",
        "\t@$(MAKE) check-release-public-doc-maturity",
        "\t@$(MAKE) check-release-version-consistency",
        "\t@python3 scripts/checks/release/check_release_public_doc_release_story_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-doc release-story line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release public-doc release-story line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing public-doc release-story line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing GA launch-gate public-doc release-story line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo public-doc release-story line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
