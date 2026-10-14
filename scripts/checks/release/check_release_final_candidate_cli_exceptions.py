#!/usr/bin/env python3
"""
Lock the final-candidate release-line CLI exception lane to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate CLI Exception Documentation Proof",
    "Use this section as the single owner for the Stage 9 product child `verify the release-line CLI exception list is explicit and currently empty`.",
    "The canonical closure proof for that child is `make check-release-final-candidate-cli-exceptions`.",
    "That aggregate lane must rerun `make check-dual-track-ownership` so the maintained release-driver docs, the zero-exception release-line policy, and the canonical `src/main.cpp` ownership claim all stay on the same current final-candidate story instead of drifting into implied alternate release-line entrypoints or undocumented shipped exceptions.",
    "The current release-line CLI exception list is explicitly `none`; any future shipped exception would need to be recorded here intentionally before the child can remain closed.",
    "Run `make check-release-final-candidate-cli-exceptions` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or release-driver exception wording so the final-candidate CLI exception lane stays executable.",
    "This lane only closes the explicit zero-exception list itself; documented auxiliary tool mains staying outside that list remain a separate Stage 9 child.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-cli-exceptions` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or contributor-facing release-driver exception wording about shipped release-line entrypoints.",
    "- Treat `docs/project/RELEASE.md#canonical-final-candidate-cli-exception-documentation-proof` as the canonical owner for the Stage 9 product child `verify the release-line CLI exception list is explicit and currently empty`: release-facing driver docs must keep the current shipped release-line CLI exception list explicit, keep that list at `none` unless an intentional shipped exception is approved and recorded, and avoid implying undocumented alternate release-line entrypoints before that child is considered closed.",
    "Current release-line CLI exceptions: none. `src/main.cpp` owns every shipped `vj` / `release-*` artifact, while `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, and `src/tools/test_runner.cpp` remain opt-in auxiliary tool mains outside the release-line exception list.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] verify the release-line CLI exception list is explicit and currently empty",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `src/main.cpp`, `build.zig`, and the maintained release-driver ownership lane and ruled out because the shipped release line still resolves through `install-vj-release` to the canonical `src/main.cpp` driver with no legitimate shipped bypass path; the remaining blocker was governance-only rather than another compiler/runtime defect: `docs/CONTRIBUTING.md` already stated `Current release-line CLI exceptions: none.`, but this exact final-candidate child still lacked one dedicated owner lane proving that the exception list stays explicit instead of being implied by broader dual-track ownership notes.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Final-Candidate CLI Exception Documentation Proof`, `docs/CONTRIBUTING.md` routes contributor-facing release-driver exception edits through that owner, `Makefile` now exposes `make check-release-final-candidate-cli-exceptions`, and new focused checker `scripts/checks/release/check_release_final_candidate_cli_exceptions.py` now keeps the maintained zero-exception release-line wording tied to `make check-dual-track-ownership` so this child cannot drift behind the canonical `src/main.cpp` release truth. Focused verification `make check-release-final-candidate-cli-exceptions` passed on the current commit, which closes this child and leaves the next active child in document order as `verify documented non-release tool entrypoints are still intentionally outside the release-line exception list`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-final-candidate-cli-exceptions:",
        "\t@$(MAKE) check-dual-track-ownership",
        "\t@python3 scripts/checks/release/check_release_final_candidate_cli_exceptions.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate CLI exception line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate CLI exception line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate CLI exception line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo final-candidate CLI exception line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
