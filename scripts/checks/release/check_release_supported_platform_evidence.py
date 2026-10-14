#!/usr/bin/env python3
"""
Lock the Stage 9 supported-platform sanitizer/release/smoke evidence lane to
one exact aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-supported-platform-evidence:",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@$(MAKE) check-release-vjpm-candidate-smoke",
    "\t@$(MAKE) check-release-candidate-build-matrix",
    "\t@$(MAKE) release-validate",
    "\t@python3 scripts/checks/release/check_release_supported_platform_evidence.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Supported-Platform Sanitizer/Release/Smoke Evidence Proof",
    "Use this block as the single release-governance owner for the Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`.",
    "For Stage 9, this exit criterion is closed only when the current supported-platform evidence lane keeps sanitizer coverage, candidate smoke coverage, supported release-matrix coverage, and native-host release validation green together on one maintained proof path instead of leaving that evidence implied across separate gate items or older candidate notes.",
    "The current supported-platform evidence bundle is exactly:",
    "1. `make check-release-candidate-test-build-gates`",
    "2. `make check-release-vjpm-candidate-smoke`",
    "3. `make check-release-candidate-build-matrix`",
    "4. `make release-validate`",
    "Treat `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, and `Canonical Release Validation Entry Point` as the downstream prerequisite owners for those four same-candidate proofs. This aggregate lane closes only the exact Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`; it does not replace the separate no-stress-stalled retry/repeat-run lane, the workaround-free stdlib lane, or the final GA tagging/review lanes.",
    "Treat `make check-release-supported-platform-evidence` as the focused combined proof for this exit criterion: it must rerun the four commands above on the same candidate lane before Stage 9 may claim that supported-platform sanitizer/release/smoke evidence exists.",
    "Run `make check-release-supported-platform-evidence` after editing Stage 9 release-governance docs, candidate gate wording, candidate smoke wording, candidate build-matrix wording, native-host release-validation wording, or contributor-facing guidance about supported-platform evidence so this exit criterion stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-supported-platform-evidence` after editing Stage 9 release-governance docs, candidate gate wording, candidate smoke wording, candidate build-matrix wording, native-host release-validation wording, or contributor-facing guidance about supported-platform sanitizer/release/smoke evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-supported-platform-sanitizerreleasesmoke-evidence-proof` as the canonical owner for the Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`: keep `make check-release-candidate-test-build-gates`, `make check-release-vjpm-candidate-smoke`, `make check-release-candidate-build-matrix`, and `make release-validate` green together on the same candidate lane before treating that exit criterion as closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] sanitizer, release, and smoke-test evidence exists for supported platforms",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `include/vj/version.hpp`, and the maintained release-validation/build-matrix lanes and ruled out because the remaining gap was governance-only rather than another compiler/runtime defect: the candidate test/build rerun bundle already kept `zig build test`, `zig build test-w15-backend`, and `zig build test -Dasan=true -Dubsan=true` green together, the dedicated `vjpm` candidate smoke lane was already green, the supported candidate build matrix already stayed on the current validation-host release wrappers, and the native-host `make release-validate` lane already owned the shipped-bundle smoke proof on the same candidate identity.",
    "  - The remaining blocker was only stale Stage 9 queue ownership: this exit criterion still had no single maintained proof lane tying those supported-platform sanitizer, release, and smoke owners together, so the queue left the evidence implied across separate candidate-gate, smoke, build-matrix, and release-validation notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Supported-Platform Sanitizer/Release/Smoke Evidence Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-supported-platform-evidence`, and new focused checker `scripts/checks/release/check_release_supported_platform_evidence.py` now keeps `make check-release-candidate-test-build-gates`, `make check-release-vjpm-candidate-smoke`, `make check-release-candidate-build-matrix`, and `make release-validate` green together so this exit criterion cannot drift behind the already-maintained supported-platform evidence lanes.",
    "  - Focused verification `make check-release-supported-platform-evidence` passed on the current commit, which closes this exit criterion and leaves the next focused-closable unchecked Stage 9 item in document order as `no product-owned stdlib workaround remains for GA-critical flows`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile supported-platform-evidence line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release supported-platform-evidence line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(f"missing contributing supported-platform-evidence line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(f"missing product todo supported-platform-evidence line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
