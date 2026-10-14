#!/usr/bin/env python3
"""
Keep the GA release-identity parent explicit once its two focused child lanes
are already closed on the maintained no-stress proof paths.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] Verify version strings, release notes, tag name, artifact names, and changelog entry all match",
    "  - [x] current public-doc release story keeps maturity, version, and release-status wording aligned across public docs",
    "  - [x] current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line",
    "  - Progress (2026-07-03): the earlier GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` remains an explicit no-stress stall, so this turn rotated to the next focused-closable GA parent in document order instead of spending another harness-only turn on repeat-run evidence that cannot close without an explicit stress request.",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source/build release identity already remained aligned on `v1.0.0-beta.1`, while the maintained public-doc release-story lane and release-line identity lane were already green on the same release-owner surface.",
    "  - The remaining blocker was only stale GA launch-gate ownership: this exact parent still remained unchecked even though both written child checkboxes were already closed on the maintained no-stress proof lanes `make check-release-public-doc-release-story` and `make check-release-line-identity`.",
    "  - `scripts/checks/release/check_release_ga_release_identity.py` now keeps this exact GA parent tied to those two maintained child proofs so the launch gate cannot drift open behind already-green owner lanes. Focused verification `python3 scripts/checks/release/check_release_ga_release_identity.py` passed after `make check-release-public-doc-release-story` and `make check-release-line-identity` on the current commit, which closes this parent and leaves the next active item in document order as `Define who can approve a public tag and what evidence they must review`.",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public-Doc Release Story Proof",
    "## Canonical Release-Line Identity Proof",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-doc-release-story` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the current public release story.",
    "- Run `make check-release-line-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing release-line identity wording.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA release-identity parent line: {line}")

    forbidden_ga_lines = (
        "- [ ] Verify version strings, release notes, tag name, artifact names, and changelog entry all match",
    )
    for line in forbidden_ga_lines:
        print(f"forbidden_ga={line}")
        if line in ga_text:
            failures.append(f"forbidden stale open GA release-identity parent line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release owner heading: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing owner line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
