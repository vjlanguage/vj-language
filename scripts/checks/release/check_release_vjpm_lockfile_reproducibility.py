#!/usr/bin/env python3
"""Lock the Stage 9 vjpm lockfile/reproducibility acceptance lane to one owner."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] Validate package install behavior on a clean temp project with lockfile creation and re-install",
    "- [x] Validate `--frozen` / reproducible install semantics in CI-like environments",
    "- [x] lockfile/reproducibility behavior is verified",
    "- [x] aggregate owner maps first-install / re-install / frozen / CI-like reproducibility proofs plus schema/CLI compatibility owners to the Stage 9 lockfile/reproducibility claim",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Lockfile/Reproducibility Closure Lane",
    "Treat `make check-release-vjpm-lockfile-reproducibility` as the aggregate Stage 9 proof for",
    "`aggregate owner maps first-install / re-install / frozen / CI-like reproducibility proofs plus",
    "- `make check-release-vjpm-first-install-lockfile`",
    "- `make check-release-vjpm-reinstall-lockfile`",
    "- `make check-release-vjpm-frozen-contract`",
    "- `make check-release-vjpm-frozen-clean-env`",
    "- `make check-release-vjpm-manifest-lockfile-semver`",
    "- `make check-release-vjpm-cli-semver`",
    "This closure lane is intentionally narrower than the adjacent package-manager lifecycle and",
    "Run `make check-release-vjpm-lockfile-reproducibility` after editing `src/package/package.cpp`,",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-lockfile-reproducibility` after editing `src/package/package.cpp`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, `docs/project/RELEASE.md`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the Stage 9 package-manager lockfile/reproducibility acceptance lane.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-lockfilereproducibility-closure-lane` as the canonical owner for the Stage 9 package-manager acceptance child `aggregate owner maps first-install / re-install / frozen / CI-like reproducibility proofs plus schema/CLI compatibility owners to the Stage 9 lockfile/reproducibility claim`: keep the first-install, re-install, frozen, clean-environment, manifest/lockfile schema, and CLI compatibility owners green together before treating the aggregate lockfile/reproducibility acceptance lane as closed.",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-lockfile-reproducibility:",
    "\t@python3 scripts/checks/release/check_release_vjpm_lockfile_reproducibility.py",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release owner line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures,
                  "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm lockfile/reproducibility acceptance stays aligned across the Stage 9 owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
