#!/usr/bin/env python3
"""Lock the Stage 9 frozen-install contract to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
PACKAGE_CPP = ROOT / "src/package/package.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] define the expected `--frozen` behavior contract",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock)`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Frozen Lockfile Contract",
    "`define the expected `--frozen` behavior contract`.",
    "- `vjpm install --frozen` requires an existing `vj.lock`",
    "- every direct dependency that the current install mode would install must already have a matching",
    "- if `vj.json` drifts outside that locked direct dependency set, `install --frozen` fails closed",
    "- a failed frozen install leaves both `vj.lock` text and the installed package graph unchanged",
    "Run `make check-release-vjpm-frozen-contract` after editing",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "### Frozen Lockfile Contract",
    "`TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock)` in",
    "- `vjpm install --frozen` still requires an existing `vj.lock`",
    "- every direct dependency that the current install mode would install must already have a matching",
    "- if `vj.json` drifts outside that locked direct dependency set, `install --frozen` fails closed",
    "- a failed frozen install leaves both `vj.lock` text and the installed package graph unchanged",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-frozen-contract` after editing `src/package/package.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the Stage 9 `--frozen` contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-frozen-lockfile-contract` as the canonical owner for the Stage 9 package-manager child `define the expected `--frozen` behavior contract`: keep the fail-closed manifest-vs-lock rule aligned with the real `vjpm install --frozen` CLI proof in `tests/package/test_vjpm.cpp` and the lock-aware install semantics owned by `src/package/package.cpp`.",
]

REQUIRED_TEST_LINES = [
    "TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock)",
    'create_registry_package(registry_dir, "extra-pkg", "2.0.0");',
    'ASSERT(run_vjpm_cli_status_in_dir_with_registry(temp_dir, "install --frozen", registry_url,',
    "ASSERT_STR_EQ(lock_before, lock_after);",
    "ASSERT(!file_exists(extra_manifest_path));",
]

REQUIRED_SOURCE_LINES = [
    "static bool validate_frozen_manifest_against_lockfile(VJPackageManager* pm) {",
    'return set_frozen_lockfile_error(pm, dependency_kind, dep, "missing direct lock entry");',
    '"locked version no longer satisfies vj.json"',
    "if (pm->config.frozen_lockfile && !validate_frozen_manifest_against_lockfile(pm)) {",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-frozen-contract:",
    "\t@python3 scripts/checks/release/check_release_vjpm_frozen_contract.py",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release owner line")
    require_lines(PACKAGE_DOC.read_text(), REQUIRED_PACKAGE_DOC_LINES, failures, "package doc line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures,
                  "contributing line")
    require_lines(TEST_VJPM.read_text(), REQUIRED_TEST_LINES, failures, "CLI proof line")
    require_lines(PACKAGE_CPP.read_text(), REQUIRED_SOURCE_LINES, failures, "package source line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm frozen-install contract stays aligned across the Stage 9 owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
