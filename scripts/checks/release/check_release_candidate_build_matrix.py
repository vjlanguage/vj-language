#!/usr/bin/env python3
"""Lock the Stage 9 candidate release build matrix to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
BUILD_SOURCES = (
    ROOT / "build/release.zig",
)
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"

REQUIRED_RELEASE_LINES = (
    "## Stage 9 Candidate Release Build Matrix",
    "Use this section as the single release-governance owner for the Stage 9 candidate child `rerun declared release build matrix on the candidate`.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, rerun the current validation-host candidate release build matrix against that exact candidate commit and keep the recorded output attached to the same candidate identity instead of inferring release-matrix proof from `release-all`, unrelated cross-target failures, or earlier host runs.",
    "On the current `Darwin arm64` validation host, the declared candidate release build matrix is exactly:",
    "1. `make check-release-candidate-build-matrix`",
    "2. `zig build candidate-release-matrix`",
    "3. Inside that owner lane, `release-macos-aarch64` is the only current Darwin arm64 candidate target; `release-macos-x86_64` is deferred to the later physical Intel/manual-runner acceptance lane and is not part of the current candidate matrix.",
    "4. `release-linux-x86_64`, `release-linux-aarch64`, `release-linux-musl-x86_64`, `release-linux-musl-aarch64`, and `release-windows-x86_64` stay outside this current-host candidate matrix because `Current Validation-Host Support Tier Classification` marks them `unsupported` on `Darwin arm64` until matching host or external toolchain evidence exists.",
    "Do not silently widen this owner back to `release-all`; that aggregate wrapper remains the full shipped target inventory, while this candidate child only reruns the current validation-host candidate matrix for the active maintainer machine.",
    "The focused proof for this checklist child is `make check-release-candidate-build-matrix`; keep that checker aligned to this owner block, the contributor guidance, the pre-tag command sequence, the release procedure build step, and the `build.zig` `candidate-release-matrix` step whenever the current validation-host candidate matrix changes.",
    "Treat `Release Verification Ownership`, `Current Validation-Host Support Tier Classification`, `Canonical Release Validation Entry Point`, and `Release Host Prerequisites` as downstream consumers of this owner. This section fixes which release-wrapper commands count as the current candidate build-matrix rerun on this host; it does not replace the separate native-host `make release-validate` smoke/runtime lane or the broader public GA target inventory.",
    "Run `make check-release-candidate-build-matrix` after editing this section, the release-procedure build-matrix command block, contributor-facing candidate-matrix wording, or the `build.zig` candidate release-wrapper graph.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-build-matrix` after editing Stage 9 release-governance docs, the release-procedure build-matrix command block, contributor-facing wording about which release wrappers count as current candidate-matrix proof, or the `build.zig` `candidate-release-matrix` step.",
    "- Treat `docs/project/RELEASE.md#stage-9-candidate-release-build-matrix` as the canonical owner for the Stage 9 child `rerun declared release build matrix on the candidate`: rerun `make check-release-candidate-build-matrix` plus `zig build candidate-release-matrix` on the same candidate commit, keep that lane limited to candidate targets on the current host OS family, keep macOS x86_64 deferred to physical Intel/manual-runner acceptance, and do not silently fall back to `release-all` or claim unsupported cross-target evidence on the wrong host.",
)

REQUIRED_MAKE_LINES = (
    "release-candidate-matrix:",
    '\t@$(ZIG) build candidate-release-matrix',
    "check-release-candidate-build-matrix:",
    "\t@python3 scripts/checks/release/check_release_candidate_build_matrix.py",
)

REQUIRED_BUILD_LINES = (
    'const candidate_release_matrix_step = b.step(\n        "candidate-release-matrix",',
    "const same_host_os_family = context.base.target.result.os.tag == ct.os;",
    "const candidate_target_enabled = ct.candidate and same_host_os_family and\n                !(ct.os == .macos and ct.arch == .x86_64);",
    "if (candidate_target_enabled) {",
    "candidate_release_matrix_step.dependOn(&release_cmd.step);",
)

REQUIRED_STAGE9_LINES = (
    "- [x] rerun declared release build matrix on the candidate",
    "`build.zig` now adds a dedicated host-aware `candidate-release-matrix` step that reruns only the current validation-host candidate matrix, keeps `release-macos-aarch64` as the native-host packaging lane, excludes deferred `release-macos-x86_64`, and leaves Linux/Windows outside the current-host candidate owner.",
    "`docs/project/RELEASE.md` now adds `Stage 9 Candidate Release Build Matrix`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-build-matrix`, and new focused checker `scripts/checks/release/check_release_candidate_build_matrix.py` keeps the owner docs, pre-tag command sequence, release procedure build step, and `build.zig` candidate-matrix step aligned.",
    "`build.zig` now derives `candidate_target_enabled` from the host OS family and explicitly excludes deferred macOS x86_64 from the current candidate matrix while leaving `release-all` as the four-target production wrapper.",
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
    release_build_text = "\n".join(path.read_text() for path in BUILD_SOURCES)
    require_lines(release_build_text, REQUIRED_BUILD_LINES, failures, "release build line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate release build matrix stays locked to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
