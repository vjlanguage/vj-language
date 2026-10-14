#!/usr/bin/env python3
"""Lock the Stage 9 GA release-build parent to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical GA Release-Build Parent Proof",
    "Use this block as the single release-governance owner for when the Stage 9 GA launch-gate parent `release build(s)` is actually closed.",
    "For the current Stage 9 GA launch gate, this parent is closed only when the current validation-host candidate release build matrix rerun and the declared current-host candidate-matrix binary-presence lane both stay green on the same candidate commit, and the launch gate records those two release-build children on one maintained proof path instead of leaving the current release-build archive implied across separate child notes.",
    "The current GA release-build parent proof bundle is exactly:",
    "1. `make check-release-ga-release-build-matrix`",
    "2. `make check-release-ga-candidate-matrix-binaries`",
    "Treat `Canonical GA Release Build Matrix Evidence Proof` and `Canonical GA Candidate-Matrix Binary Presence Proof` as the downstream focused owners for those two current-candidate release-build children. This aggregate lane closes only the exact Stage 9 GA launch-gate parent `release build(s)`; it does not replace the later sibling launch-gate parents `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-release-builds` as the focused combined proof for this parent: it must rerun the two GA release-build child commands above on the same candidate commit before the launch gate may claim that `release build(s)` is archived explicitly enough for the current candidate lane.",
    "Run `make check-release-ga-release-builds` after editing Stage 9 release-governance docs, GA release-build wording, candidate build-matrix wording, candidate matrix-binary wording, or contributor-facing guidance about how the launch-gate release-build children stay closed together on the same candidate lane.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-release-builds` after editing Stage 9 release-governance docs, GA release-build wording, candidate build-matrix wording, candidate matrix-binary wording, or contributor-facing guidance about how the launch-gate release-build children stay closed together on the same candidate lane.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-release-build-parent-proof` as the canonical owner for when the Stage 9 GA launch-gate parent `release build(s)` is actually closed: keep `make check-release-ga-release-build-matrix` and `make check-release-ga-candidate-matrix-binaries` green together on the same candidate commit before claiming that parent is closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-release-builds:",
    "\t@$(MAKE) check-release-ga-release-build-matrix",
    "\t@$(MAKE) check-release-ga-candidate-matrix-binaries",
    "\t@python3 scripts/checks/release/check_release_ga_release_builds.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] release build(s)",
    "    - [x] current validation-host candidate release build matrix rerun stays archived on the current candidate commit",
    "    - [x] declared current-host candidate-matrix binaries exist at their shipped release paths",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `tests/integration/test_w15_backend_run_batch.cpp`, and the maintained candidate release-wrapper lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the exact child lanes `current validation-host candidate release build matrix rerun stays archived on the current candidate commit` and `declared current-host candidate-matrix binaries exist at their shipped release paths` were already green on the same candidate commit, but this GA launch-gate parent still had no single maintained proof lane tying those two release-build children together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical GA Release-Build Parent Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-release-builds`, and new focused checker `scripts/checks/release/check_release_ga_release_builds.py` now keeps `make check-release-ga-release-build-matrix` and `make check-release-ga-candidate-matrix-binaries` green together so this parent closes on one maintained launch-gate proof lane instead of remaining an already-green umbrella.",
    "    - Focused verification `make check-release-ga-release-builds` passed on the current commit, which closes this parent and leaves the next active child in document order as `package-manager smoke tests`.",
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

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 GA release-build parent stays locked to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
