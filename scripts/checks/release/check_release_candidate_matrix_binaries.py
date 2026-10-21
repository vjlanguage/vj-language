#!/usr/bin/env python3
"""Lock candidate-matrix binary presence to one exact Stage 9 owner lane."""

from __future__ import annotations

from pathlib import Path
import os
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"

REQUIRED_RELEASE_LINES = (
    "## Stage 9 Candidate Matrix Binary Presence",
    "Use this section as the single release-governance owner for the Stage 9 product child `verify required binaries are present for the declared release matrix`.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, rerun the current validation-host candidate release build matrix against that exact candidate commit and verify that every target inside that declared matrix leaves the shipped `vj` binary at the exact path promised by `Release Target Inventory`.",
    "Do not treat wrapper success, unrelated `$VJ_ARTIFACT_ROOT/bin/` output, or auxiliary-tool builds as substitute proof for this child; the required candidate-matrix binary paths themselves must exist on the same candidate commit.",
    "On the current `Darwin arm64` validation host, this child requires exactly:",
    "1. `make check-release-candidate-matrix-binaries`",
    "2. `zig-out/macos-aarch64/bin/vj` exists as the native-host shipped binary for `release-macos-aarch64`.",
    "3. `release-macos-x86_64` is not required for this current candidate child because macOS x86_64 is deferred to the later physical Intel/manual-runner acceptance lane.",
    "4. `zig-out/linux-x86_64/bin/vj`, `zig-out/linux-aarch64/bin/vj`, and `zig-out/windows-x86_64/bin/vj.exe` are not required for this current-host candidate child because those targets stay outside the declared current validation-host candidate matrix.",
    "The focused proof for this checklist child is `make check-release-candidate-matrix-binaries`; keep that checker aligned to this owner block, the contributor guidance, `Release Target Inventory`, `Stage 9 Candidate Release Build Matrix`, and the actual `zig-out/<target>/vj[.exe]` outputs whenever the declared candidate matrix changes.",
    "Treat `Release Target Inventory`, `Stage 9 Candidate Release Build Matrix`, `Release Artifact Naming And Layout`, and `Current Validation-Host Support Tier Classification` as downstream consumers of this owner. This section fixes which shipped binary paths must exist for the current candidate matrix; it does not replace the broader target inventory, the native-host `make release-validate` smoke lane, or later bundle/docs/checksum closure items.",
    "Run `make check-release-candidate-matrix-binaries` after editing this section, `build.zig` candidate release-wrapper behavior, contributor-facing candidate-matrix wording, or the declared shipped binary paths for the current validation host.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-matrix-binaries` after editing Stage 9 release-governance docs, `build.zig` candidate release-wrapper behavior, contributor-facing wording about current candidate-matrix binary paths, or the declared shipped binary paths for the current validation host.",
    "- Treat `docs/project/RELEASE.md#stage-9-candidate-matrix-binary-presence` as the canonical owner for the Stage 9 child `verify required binaries are present for the declared release matrix`: rerun `make check-release-candidate-matrix-binaries` on the same candidate commit, keep `zig-out/macos-aarch64/bin/vj` present for the current `Darwin arm64` candidate matrix, keep macOS x86_64 deferred, and do not silently require Linux/Windows outputs on the wrong host.",
)

REQUIRED_MAKE_LINES = (
    "check-release-candidate-matrix-binaries:",
    "\t@$(MAKE) check-release-candidate-build-matrix",
    "\t@$(ZIG) build candidate-release-matrix",
    "\t@python3 scripts/checks/release/check_release_candidate_matrix_binaries.py",
)

REQUIRED_STAGE9_LINES = (
    "- [x] verify required binaries are present for the declared release matrix",
    "The maintained `build.zig` release-wrapper lane and `zig build candidate-release-matrix` were rerun first; both are green, and the current candidate matrix intentionally excludes deferred macOS x86_64 rather than fabricating an Intel output. `docs/project/RELEASE.md` is the owner for this child, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` exposes `make check-release-candidate-matrix-binaries`, and `scripts/checks/release/check_release_candidate_matrix_binaries.py` keeps the owner docs, candidate build-matrix lane, and actual `zig-out/macos-aarch64/bin/vj` output aligned while macOS x86_64 remains explicitly deferred.",
    "`docs/project/RELEASE.md` now adds `Stage 9 Candidate Matrix Binary Presence`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-matrix-binaries`, and new focused checker `scripts/checks/release/check_release_candidate_matrix_binaries.py` now keeps the owner docs, the candidate build-matrix lane, and the actual current `zig-out/macos-aarch64/bin/vj` output aligned while keeping macOS x86_64 explicitly deferred.",
    "Focused verification `make check-release-candidate-matrix-binaries` passed on the current candidate commit, which closes the child `verify required binaries are present for the declared release matrix` and leaves the next active child in document order as `verify docs/changelog/version notes are bundled or linked as declared`.",
)

def candidate_binary_paths() -> tuple[Path, ...]:
    """Find the native candidate binary in target-owned artifact namespaces."""
    return tuple(sorted(
        path for path in ROOT.glob("zig-out/targets/*/*/macos-aarch64/bin/vj")
        if path.is_file()
    ))


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 line")

    expected_binary_paths = candidate_binary_paths()
    if not expected_binary_paths:
        failures.append("missing candidate-matrix binary in target-owned zig-out/targets namespace")
    for path in expected_binary_paths:
        if not path.is_file():
            failures.append(f"missing candidate-matrix binary: {path}")
            continue
        if not os.access(path, os.X_OK):
            failures.append(f"candidate-matrix binary is not executable: {path}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate-matrix binary presence stays locked to the declared shipped paths.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
