#!/usr/bin/env python3
"""Lock the GA candidate-matrix binary child to one exact candidate owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"
PRODUCT_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical GA Candidate-Matrix Binary Presence Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the declared current-host candidate-matrix binaries still exist at the exact shipped release paths on the same candidate commit, the already-closed product candidate child `verify required binaries are present for the declared release matrix` remains explicit, and the GA launch gate records that same shipped-binary lane instead of leaving binary-presence evidence implied across separate product and launch-gate notes.",
    "The current GA candidate-matrix binary proof bundle is exactly:",
    "1. `make check-release-candidate-matrix-binaries`",
    "2. `docs/stages/stage9-product-release-todo.md` child `verify required binaries are present for the declared release matrix`",
    "Treat `Stage 9 Candidate Matrix Binary Presence`, `Release Target Inventory`, and the product candidate child `verify required binaries are present for the declared release matrix` as the downstream prerequisite owners for that same current-host shipped-binary lane. This aggregate lane closes only the exact GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`; it does not replace the earlier GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`, the separate launch-gate children `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-candidate-matrix-binaries` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-matrix-binaries` and keep the checked product candidate child aligned before the GA launch gate may claim that the declared current-host candidate-matrix binaries exist at their shipped release paths for the current candidate lane.",
    "Run `make check-release-ga-candidate-matrix-binaries` after editing Stage 9 release-governance docs, candidate binary-path wording, the product candidate matrix-binary child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate candidate-matrix binary evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-candidate-matrix-binaries` after editing Stage 9 release-governance docs, candidate binary-path wording, the product candidate matrix-binary child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate candidate-matrix binary evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-candidatematrix-binary-presence-proof` as the canonical owner for the Stage 9 GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`: keep `make check-release-candidate-matrix-binaries` green on the current candidate lane and keep the exact checked product child `verify required binaries are present for the declared release matrix` explicit before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-candidate-matrix-binaries:",
    "\t@$(MAKE) check-release-candidate-matrix-binaries",
    "\t@python3 scripts/checks/release/check_release_ga_candidate_matrix_binaries.py",
)

REQUIRED_GA_GATE_LINES = (
    "    - [x] declared current-host candidate-matrix binaries exist at their shipped release paths",
    "      - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again on the maintained `build.zig` release-wrapper lane and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-candidate-matrix-binaries` already kept the current `Darwin arm64` candidate-matrix binary paths green on the same candidate commit, and the exact product candidate child `verify required binaries are present for the declared release matrix` was already closed on that same shipped-binary lane.",
    "      - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the current launch-gate binary-presence evidence back to the already-green candidate matrix-binary owner, so `release build(s)` still left the shipped-path binary proof implied across separate product and release-governance notes.",
    "      - `docs/project/RELEASE.md` now adds `Canonical GA Candidate-Matrix Binary Presence Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-candidate-matrix-binaries`, and new focused checker `scripts/checks/release/check_release_ga_candidate_matrix_binaries.py` now keeps `make check-release-candidate-matrix-binaries` plus the exact checked product child `verify required binaries are present for the declared release matrix` aligned with this GA child so the launch gate cannot drift behind the maintained shipped-binary lane.",
    "      - Focused verification `make check-release-ga-candidate-matrix-binaries` passed on the current commit, which closes this child, closes the parent `release build(s)`, and leaves the next active child in document order as `package-manager smoke tests`.",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] verify required binaries are present for the declared release matrix",
    "`docs/project/RELEASE.md` now adds `Stage 9 Candidate Matrix Binary Presence`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-matrix-binaries`, and new focused checker `scripts/checks/release/check_release_candidate_matrix_binaries.py` now keeps the owner docs, the candidate build-matrix lane, and the actual current `zig-out/macos-aarch64/bin/vj` output aligned while keeping macOS x86_64 explicitly deferred.",
    "Focused verification `make check-release-candidate-matrix-binaries` passed on the current candidate commit, which closes the child `verify required binaries are present for the declared release matrix` and leaves the next active child in document order as `verify docs/changelog/version notes are bundled or linked as declared`.",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(GA_GATE_DOC.read_text(), REQUIRED_GA_GATE_LINES, failures, "GA gate line")
    require_lines(PRODUCT_DOC.read_text(), REQUIRED_PRODUCT_LINES, failures, "product line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 GA candidate-matrix binary evidence stays locked to the shipped-path candidate lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
