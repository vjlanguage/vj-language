#!/usr/bin/env python3
"""Lock the Stage 9 vjpm core lifecycle acceptance lane to real CLI proofs."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] Expand `test_vjpm.c` from non-crash coverage into behavior validation for init/install/add/remove/update/list/run",
    "- [x] core package lifecycle is tested end-to-end",
    "- [x] aggregate owner maps dedicated real-binary `init` / `install` / `add` / `remove` / `update` / `list` / `run` proofs to the Stage 9 lifecycle claim",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Core Lifecycle End-To-End Proof",
    "Use this section as the single release-governance owner for the Stage 9 package-manager acceptance",
    "- `init`: `TEST(vjpm_init_cli_creates_manifest_with_defaults)` and",
    "- `install`: `TEST(vjpm_install_cli_creates_lock_and_packages_dir)`,",
    "- `add`: `TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency)`,",
    "- `remove`: `TEST(vjpm_remove_cli_rewrites_manifest_dependencies)` and",
    "- `update`: `TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)` and",
    "- `list`: `TEST(vjpm_list_cli_reports_installed_package_manifests)` and",
    "- `run`: `TEST(vjpm_run_cli_executes_named_script_from_project_root)`",
    "Run `make check-release-vjpm-core-lifecycle` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-core-lifecycle` after editing `src/package/vjpm.cpp`, `src/package/package.cpp`, `tests/package/test_vjpm.cpp`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the Stage 9 package-manager core lifecycle claim.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-core-lifecycle-end-to-end-proof` as the canonical owner for the Stage 9 package-manager acceptance child `aggregate owner maps dedicated real-binary `init` / `install` / `add` / `remove` / `update` / `list` / `run` proofs to the Stage 9 lifecycle claim`: keep the aggregate lifecycle claim aligned with the dedicated real-binary proof set in `tests/package/test_vjpm.cpp`.",
]

REQUIRED_TESTS = [
    "TEST(vjpm_init_cli_creates_manifest_with_defaults)",
    "TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults)",
    "TEST(vjpm_install_cli_creates_lock_and_packages_dir)",
    "TEST(vjpm_install_cli_alias_creates_lock)",
    "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)",
    "TEST(vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package)",
    "TEST(vjpm_install_cli_uses_staged_local_package_without_registry)",
    "TEST(vjpm_install_cli_runs_lifecycle_scripts_from_project_root)",
    "TEST(vjpm_install_cli_production_omits_dev_dependencies)",
    "TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency)",
    "TEST(vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency)",
    "TEST(vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency)",
    "TEST(vjpm_remove_cli_rewrites_manifest_dependencies)",
    "TEST(vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies)",
    "TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)",
    "TEST(vjpm_update_cli_reinstalls_specific_package_from_constraint)",
    "TEST(vjpm_list_cli_reports_installed_package_manifests)",
    "TEST(vjpm_list_cli_ls_alias_reports_installed_package_manifests)",
    "TEST(vjpm_run_cli_executes_named_script_from_project_root)",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-core-lifecycle:",
    "\t@python3 scripts/checks/release/check_release_vjpm_core_lifecycle.py",
    "\t@$(ZIG) build test-vjpm",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    release_text = RELEASE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    stage9_text = STAGE9_DOC.read_text()
    test_text = TEST_VJPM.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 lifecycle line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release lifecycle line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing lifecycle line")
    require_lines(test_text, REQUIRED_TESTS, failures, "lifecycle proof test")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile lifecycle line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm core lifecycle acceptance stays aligned with the real CLI proof set.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
