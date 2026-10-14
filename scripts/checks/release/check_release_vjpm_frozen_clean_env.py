#!/usr/bin/env python3
"""Lock the Stage 9 clean-environment frozen-install proof to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
LOOP_STATE = ROOT / "scripts/loop/stage9-loop-state.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] validate it in a CI-like clean environment",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment)`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Frozen CI-Like Clean-Environment Proof",
    "`validate it in a CI-like clean environment`.",
    "- `$VJ_ARTIFACT_ROOT/bin/vjpm install` succeeds with only a minimal CI-like environment plus `VJPM_REGISTRY=file://...`",
    "- the follow-up `$VJ_ARTIFACT_ROOT/bin/vjpm install --frozen` succeeds in that same clean environment",
    "- the second clean-environment run keeps `vj.lock` text unchanged",
    "Run `make check-release-vjpm-frozen-clean-env` after editing",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "### CI-Like Clean-Environment Frozen Proof",
    "`TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment)` in",
    "- `$VJ_ARTIFACT_ROOT/bin/vjpm install` succeeds with only a minimal CI-like environment plus `VJPM_REGISTRY=file://...`",
    "- the follow-up `$VJ_ARTIFACT_ROOT/bin/vjpm install --frozen` succeeds in that same clean environment",
    "- the second clean-environment run keeps `vj.lock` text unchanged",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-frozen-clean-env` after editing `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the Stage 9 clean-environment frozen-install proof lane.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-frozen-ci-like-clean-environment-proof` as the canonical owner for the Stage 9 package-manager child `validate it in a CI-like clean environment`: keep the minimal-environment `vjpm install` plus `vjpm install --frozen` CLI proof aligned with the dedicated clean-environment runner in `tests/package/test_vjpm.cpp`.",
]

REQUIRED_LOOP_STATE_LINES = [
    "- Current active item: define semver rules for stdlib package API compatibility",
    "current smallest checkbox `validate it in a CI-like clean environment`",
    "verification command `zig build test-vjpm` and `make check-release-vjpm-frozen-clean-env`",
]

REQUIRED_TEST_LINES = [
    "static int run_vjpm_cli_status_in_dir_with_registry_min_env(",
    "env -i PATH=",
    "TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment)",
    'ASSERT(run_vjpm_cli_in_dir_with_registry_min_env(temp_dir, "install", registry_url,',
    'ASSERT(run_vjpm_cli_in_dir_with_registry_min_env(temp_dir, "install --frozen", registry_url,',
    'ASSERT(strstr(stdout_text, "Installed 1 packages.") != nullptr);',
    "ASSERT_STR_EQ(lock_before, lock_after);",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-frozen-clean-env:",
    "\t@python3 scripts/checks/release/check_release_vjpm_frozen_clean_env.py",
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
    require_lines(LOOP_STATE.read_text(), REQUIRED_LOOP_STATE_LINES, failures, "loop state line")
    require_lines(TEST_VJPM.read_text(), REQUIRED_TEST_LINES, failures, "CLI proof line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm clean-environment frozen-install proof stays aligned across the Stage 9 owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
