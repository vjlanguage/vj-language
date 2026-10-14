#!/usr/bin/env python3
"""
Lock the final-candidate release-driver parent to one explicit aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-final-candidate-cli-driver-truth:",
    "\t@$(MAKE) check-release-final-candidate-cli-driver-docs",
    "\t@$(MAKE) check-release-final-candidate-cli-exceptions",
    "\t@$(MAKE) check-release-final-candidate-non-release-tool-entrypoints",
    "\t@python3 scripts/checks/release/check_release_final_candidate_cli_driver_truth.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final-Candidate CLI Driver Truth Proof",
    "Use this section as the single owner for the Stage 9 product parent `Verify canonical driver documentation points to `main.cpp` if that remains the release truth`.",
    "The canonical closure proof for that parent is `make check-release-final-candidate-cli-driver-truth`.",
    "That aggregate lane must rerun `make check-release-final-candidate-cli-driver-docs`, `make check-release-final-candidate-cli-exceptions`, and `make check-release-final-candidate-non-release-tool-entrypoints` together so the final-candidate release-driver story keeps the canonical `src/main.cpp` owner, the explicit zero-exception shipped release-line policy, and the documented auxiliary/test entrypoint boundary on one maintained proof lane instead of drifting into implied alternate release-line paths.",
    "Run `make check-release-final-candidate-cli-driver-truth` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, release-driver docs, release-driver exception wording, or documented non-release tool entrypoints so this final-candidate parent lane stays executable.",
    "Treat `Canonical Final-Candidate CLI Driver Documentation Proof`, `Canonical Final-Candidate CLI Exception Documentation Proof`, and `Canonical Non-Release Tool Entrypoint Boundary Proof` as downstream child owners of this parent lane rather than substitute closure on their own.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-cli-driver-truth` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, contributor-facing release-driver wording, release-driver exception wording, or documented non-release tool entrypoints.",
    "- Treat `docs/project/RELEASE.md#canonical-final-candidate-cli-driver-truth-proof` as the canonical owner for the Stage 9 product parent `Verify canonical driver documentation points to `main.cpp` if that remains the release truth`: keep `make check-release-final-candidate-cli-driver-docs`, `make check-release-final-candidate-cli-exceptions`, and `make check-release-final-candidate-non-release-tool-entrypoints` green together so the final-candidate release-line driver story stays anchored to `src/main.cpp`, keeps the shipped exception list explicit at `none`, and keeps documented auxiliary/test entrypoints outside the release-line exception list before that parent is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Verify canonical driver documentation points to `main.cpp` if that remains the release truth",
    "  - [x] verify canonical CLI driver docs point to `src/main.cpp`",
    "  - [x] verify the release-line CLI exception list is explicit and currently empty",
    "  - [x] verify documented non-release tool entrypoints are still intentionally outside the release-line exception list",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `src/main.cpp`, `include/vj/version.hpp`, and the maintained release-driver ownership lanes and ruled out because the canonical `src/main.cpp` child, the explicit zero-exception shipped release-line child, and the documented non-release tool entrypoint child were already green on the same final-candidate release-governance surface. The remaining blocker was only stale Stage 9 parent closure shape: all written child checkboxes were already closed, but this parent still lacked one aggregate proof lane forcing the maintained final-candidate driver story to keep `src/main.cpp` ownership, the explicit `none` exception list, and the auxiliary/test entrypoint boundary executable together instead of being implied by separate child notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Final-Candidate CLI Driver Truth Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-final-candidate-cli-driver-truth`, and new focused checker `scripts/checks/release/check_release_final_candidate_cli_driver_truth.py` now keeps `make check-release-final-candidate-cli-driver-docs`, `make check-release-final-candidate-cli-exceptions`, and `make check-release-final-candidate-non-release-tool-entrypoints` green together so this parent cannot drift behind the already-closed child lanes.",
    "  - Focused verification `make check-release-final-candidate-cli-driver-truth` passed on the current commit, which closes this parent and leaves the next active child in document order as `verify GA-critical stdlib flows are workaround-free`.",
    "- [ ] canonical driver and release execution path are unambiguous",
    "  - [x] the Stage 9 exit criterion names the aggregate owner for final-candidate release-line CLI driver truth",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `src/main.cpp`, `include/vj/version.hpp`, `build.zig`, and the maintained release-driver ownership lanes and ruled out because the canonical `src/main.cpp` release-line driver, the explicit zero-exception shipped CLI policy, and the documented non-release tool entrypoint boundary were already green together on the same final-candidate release-governance surface through `make check-release-final-candidate-cli-driver-truth`.",
    "    - The remaining blocker was only stale Stage 9 exit-criterion ownership: this broader product exit criterion still had no exact smallest child binding the maintained release-line CLI driver proof lane back into the final Stage 9 queue, so `canonical driver and release execution path are unambiguous` was still acting like an umbrella sentence instead of an executable child-backed closure lane.",
    "    - `scripts/checks/release/check_release_final_candidate_cli_driver_truth.py` now also requires this exact checked child so `make check-release-final-candidate-cli-driver-truth` closes the maintained release-line CLI driver-truth lane on the current Stage 9 exit criterion instead of only on the earlier final-candidate parent.",
    "    - Focused verification `make check-release-final-candidate-cli-driver-truth` passed on the current commit, which closes this child and leaves the next active child in document order as `the Stage 9 exit criterion names the aggregate owner for default script-run, dev-loop, benchmark, and deployment paths`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-candidate cli-driver-truth line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-candidate cli-driver-truth line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-candidate cli-driver-truth line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo final-candidate cli-driver-truth line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
