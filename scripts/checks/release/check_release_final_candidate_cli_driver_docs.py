#!/usr/bin/env python3
"""
Lock the final-candidate CLI driver documentation lane to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate CLI Driver Documentation Proof",
    "Use this section as the single owner for the Stage 9 product child `verify canonical CLI driver docs point to `src/main.cpp``.",
    "The canonical closure proof for that child is `make check-release-final-candidate-cli-driver-docs`.",
    "That aggregate lane must rerun `make check-release-target-drivers` so the maintained release-driver docs, the shipped `release-*` wrapper graph, and the canonical `src/main.cpp` ownership claim all stay on the same current final-candidate story instead of drifting into auxiliary-tool mains, deleted legacy driver paths, or undocumented alternate release-line entrypoints.",
    "Run `make check-release-final-candidate-cli-driver-docs` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or release-driver docs so the final-candidate CLI driver lane stays executable.",
    "Release-driver docs may still point readers at the more focused build-matrix and ownership sections below, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-cli-driver-docs` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or contributor-facing release-driver wording about the canonical shipped CLI entry.",
    "- Treat `docs/project/RELEASE.md#canonical-final-candidate-cli-driver-documentation-proof` as the canonical owner for the Stage 9 product child `verify canonical CLI driver docs point to `src/main.cpp``: release-facing driver docs must keep the shipped `vj` / `release-*` line on `src/main.cpp`, keep `install-vj-release` as the owning wrapper path, and avoid implying auxiliary-tool mains or deleted legacy driver paths are alternate release-line entrypoints before that child is considered closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] verify canonical CLI driver docs point to `src/main.cpp`",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `src/main.cpp`, `include/vj/version.hpp`, and the `build.zig` release wrapper graph and ruled out because the shipped release-line CLI already remained anchored to the canonical `src/main.cpp` owner through `install-vj-release`; the remaining blocker was governance-only rather than another compiler/runtime defect: `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` already described the canonical release driver correctly, but this exact Stage 9 child still lacked one focused owner lane tying those maintained driver docs back to the final-candidate release truth.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Final-Candidate CLI Driver Documentation Proof`, `docs/CONTRIBUTING.md` routes contributor-facing release-driver edits through that owner, `Makefile` now exposes `make check-release-final-candidate-cli-driver-docs`, and new focused checker `scripts/checks/release/check_release_final_candidate_cli_driver_docs.py` now keeps the maintained release-driver docs tied to `make check-release-target-drivers` so this child cannot drift behind the canonical `src/main.cpp` release-line owner. Focused verification `make check-release-final-candidate-cli-driver-docs` passed on the current commit, which closes this child and leaves the next active child in document order as `verify the release-line CLI exception list is explicit and currently empty`.",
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
        "check-release-final-candidate-cli-driver-docs:",
        "\t@$(MAKE) check-release-target-drivers",
        "\t@python3 scripts/checks/release/check_release_final_candidate_cli_driver_docs.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate CLI driver line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate CLI driver line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate CLI driver line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo final-candidate CLI driver line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
