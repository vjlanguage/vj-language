#!/usr/bin/env python3
"""
Lock the final-candidate README/stage-overview status parent to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate Status Docs Proof",
    "Use this section as the single owner for the Stage 9 product parent `Verify README and `docs/stages/README.md` are consistent with the final candidate status`.",
    "The canonical closure proof for that parent is `make check-release-final-candidate-status-docs`.",
    "That aggregate lane must rerun `make check-release-readme-final-candidate-maturity` and `make check-release-stage-readme-final-candidate-maturity` together so the top-level README and `docs/stages/README.md` keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same truth-source owner routing as the maintained final candidate status story.",
    "Run `make check-release-final-candidate-status-docs` after editing `README.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the final-candidate status-docs parent stays executable.",
    "Treat `Canonical README Final-Candidate Maturity Proof` and `Canonical Stage Overview Final-Candidate Maturity Proof` as downstream child owners of this parent lane rather than substitute closure on their own.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-status-docs` after editing `README.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the final candidate status shown in those two public entrypoints.",
    "- Treat `docs/project/RELEASE.md#canonical-final-candidate-status-docs-proof` as the canonical owner for the Stage 9 product parent `Verify README and `docs/stages/README.md` are consistent with the final candidate status`: both public entrypoints must keep the same prerelease identity, maturity boundary, release-train wording, and truth-source routing before that parent is considered closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Verify README and `docs/stages/README.md` are consistent with the final candidate status",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the shipped CLI release identity plus the canonical source-layer release tag still remained aligned on `v1.0.0-beta.1`, while the two focused child owner lanes for `README.md` and `docs/stages/README.md` were already green on the maintained release-governance surface. The remaining blocker was only stale Stage 9 parent closure shape: both written child checkboxes were already closed, but this parent still lacked one aggregate proof lane forcing those two public entrypoints to stay aligned together as the maintained final-candidate status surface.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Final-Candidate Status Docs Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-final-candidate-status-docs`, and new focused checker `scripts/checks/release/check_release_final_candidate_status_docs.py` now keeps `make check-release-readme-final-candidate-maturity` and `make check-release-stage-readme-final-candidate-maturity` green together so this parent cannot drift behind the already-closed child lanes.",
    "  - Focused verification `make check-release-final-candidate-status-docs` passed on the current commit, which closes this parent and leaves the next active child in document order as `verify canonical CLI driver docs point to `src/main.cpp``.",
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
        "check-release-final-candidate-status-docs:",
        "\t@$(MAKE) check-release-readme-final-candidate-maturity",
        "\t@$(MAKE) check-release-stage-readme-final-candidate-maturity",
        "\t@python3 scripts/checks/release/check_release_final_candidate_status_docs.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate status-docs line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate status-docs line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate status-docs line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo final-candidate status-docs line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
