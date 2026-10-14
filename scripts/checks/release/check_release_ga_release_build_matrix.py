#!/usr/bin/env python3
"""Lock the GA release-build matrix child to one exact candidate owner lane."""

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
    "## Canonical GA Release Build Matrix Evidence Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the current validation-host candidate release build matrix rerun stays green on the same candidate commit, the already-closed product candidate child `rerun declared release build matrix on the candidate` remains explicit, and the GA launch gate records that same release-wrapper lane instead of leaving release-build evidence implied across separate candidate and launch-gate notes.",
    "The current GA release-build-matrix proof bundle is exactly:",
    "1. `make check-release-candidate-build-matrix`",
    "2. `zig build candidate-release-matrix`",
    "3. `docs/stages/stage9-product-release-todo.md` child `rerun declared release build matrix on the candidate`",
    "Treat `Stage 9 Candidate Release Build Matrix`, the `build.zig` `candidate-release-matrix` step, and the product candidate child `rerun declared release build matrix on the candidate` as the downstream prerequisite owners for that same candidate release-wrapper lane. This aggregate lane closes only the exact GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`; it does not replace the later GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`, the separate launch-gate children `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-release-build-matrix` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-build-matrix`, rerun `zig build candidate-release-matrix`, and keep the checked product candidate child aligned before the GA launch gate may claim that release-build matrix evidence is archived for the current candidate lane.",
    "Run `make check-release-ga-release-build-matrix` after editing Stage 9 release-governance docs, candidate build-matrix wording, the product candidate release-build child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate release-build evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-release-build-matrix` after editing Stage 9 release-governance docs, candidate build-matrix wording, the product candidate release-build child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate release-build evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-release-build-matrix-evidence-proof` as the canonical owner for the Stage 9 GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`: keep `make check-release-candidate-build-matrix`, `zig build candidate-release-matrix`, and the exact checked product child `rerun declared release build matrix on the candidate` aligned on the same candidate lane before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-release-build-matrix:",
    "\t@$(MAKE) check-release-candidate-build-matrix",
    "\t@$(VJ_BUILD) candidate-release-matrix",
    "\t@python3 scripts/checks/release/check_release_ga_release_build_matrix.py",
)

REQUIRED_GA_GATE_LINES = (
    "    - [x] current validation-host candidate release build matrix rerun stays archived on the current candidate commit",
    "      - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `tests/integration/test_w15_backend_run_batch.cpp`, and the maintained candidate release-wrapper lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the exact product candidate child `rerun declared release build matrix on the candidate` was already closed on the same maintained source/build path, `make check-release-candidate-build-matrix` already kept the candidate-matrix owner lane aligned to the current validation host, and `zig build candidate-release-matrix` already reran the declared `Darwin arm64` release-wrapper matrix on the current candidate commit.",
    "      - `docs/stages/stage9-ga-launch-gate.md` now splits `release build(s)` into exact child checkboxes, `docs/project/RELEASE.md` now adds `Canonical GA Release Build Matrix Evidence Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-release-build-matrix`, and new focused checker `scripts/checks/release/check_release_ga_release_build_matrix.py` now keeps `make check-release-candidate-build-matrix`, `zig build candidate-release-matrix`, and the exact checked product child `rerun declared release build matrix on the candidate` aligned with this GA child so the launch gate cannot drift behind the maintained candidate release-wrapper lane.",
    "      - Focused verification `make check-release-ga-release-build-matrix` passed on the current commit, which closes this child and leaves the next active child in document order as `declared current-host candidate-matrix binaries exist at their shipped release paths`.",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] rerun declared release build matrix on the candidate",
    "`build.zig` now adds a dedicated host-aware `candidate-release-matrix` step that reruns only the current validation-host candidate matrix, keeps `release-macos-aarch64` as the native-host packaging lane, excludes deferred `release-macos-x86_64`, and leaves Linux/Windows outside the current-host candidate owner.",
    "Focused verification `make check-release-candidate-build-matrix` and `zig build candidate-release-matrix` are the required current evidence for this child; the child must not be treated as current without observed output.",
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

    print("Stage 9 GA release-build matrix evidence stays locked to the candidate release-wrapper lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
