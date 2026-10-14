#!/usr/bin/env python3
"""Lock the Stage 9 vjpm behavior-test coverage inventory to real CLI evidence."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINE = "- [x] inventory documented commands that already have implementation plus behavior tests"

REQUIRED_RELEASE_LINES = [
    "## Implemented VJPM Commands With Behavior-Test Coverage",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`inventory documented commands that already have implementation plus behavior tests`.",
    "| `init` | `vjpm_init_cli_creates_manifest_with_defaults`, `vjpm_init_cli_long_yes_option_creates_manifest_with_defaults` |",
    "| `install` / `i` | `vjpm_install_cli_creates_lock_and_packages_dir`, `vjpm_install_cli_alias_creates_lock`, `vjpm_install_cli_first_install_records_expected_lockfile_state`, `vjpm_install_cli_reinstalls_locked_version_from_vj_lock`, `vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state`, `vjpm_install_cli_honors_registry_env_for_focused_validation`, `vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package`, `vjpm_install_cli_uses_staged_local_package_without_registry`, `vjpm_install_cli_runs_lifecycle_scripts_from_project_root`, `vjpm_install_cli_production_omits_dev_dependencies`, `vjpm_install_cli_rejects_non_file_registry_env`, `vjpm_install_frozen_cli_requires_existing_lockfile` |",
    "| `add` | `vjpm_add_cli_rewrites_manifest_and_installs_dependency`, `vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency`, `vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency` |",
    "| `remove` / `rm` | `vjpm_remove_cli_rewrites_manifest_dependencies`, `vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies` |",
    "| `update` | `vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project`, `vjpm_update_cli_reinstalls_specific_package_from_constraint` |",
    "| `list` / `ls` | `vjpm_list_cli_reports_installed_package_manifests`, `vjpm_list_cli_ls_alias_reports_installed_package_manifests` |",
    "| `run` | `vjpm_run_cli_executes_named_script_from_project_root` |",
    "| `outdated` | `vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest` |",
    "| `audit` | `vjpm_audit_cli_reports_clean_audit_state_for_installed_package` |",
    "| `cache clean` | `vjpm_cache_clean_cli_cleans_project_cache_directory` |",
    "Run `make check-release-vjpm-command-coverage-inventory` after editing",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "## Implemented Commands With Behavior-Test Coverage",
    "Use this inventory as the Stage 9 owner for documented `vjpm` commands that already have both",
    "| `run` | `vjpm_run_cli_executes_named_script_from_project_root` |",
    "| `outdated` | `vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest` |",
    "| `audit` | `vjpm_audit_cli_reports_clean_audit_state_for_installed_package` |",
    "| `cache clean` | `vjpm_cache_clean_cli_cleans_project_cache_directory` |",
    "Future Stage 9 queue items still decide which documented commands remain only smoke-covered and",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-command-coverage-inventory` after editing `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about which documented `vjpm` commands already have dedicated behavior-test coverage.",
    "- Treat `docs/project/RELEASE.md#implemented-vjpm-commands-with-behavior-test-coverage` as the canonical owner for the Stage 9 package-manager child `inventory documented commands that already have implementation plus behavior tests`: keep the documented command inventory aligned with the real CLI dispatch in `src/package/vjpm.cpp` and the dedicated behavior tests in `tests/package/test_vjpm.cpp`.",
]

REQUIRED_TEST_NAMES = [
    "TEST(vjpm_init_cli_creates_manifest_with_defaults)",
    "TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults)",
    "TEST(vjpm_install_cli_creates_lock_and_packages_dir)",
    "TEST(vjpm_install_cli_alias_creates_lock)",
    "TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)",
    "TEST(vjpm_install_cli_reinstalls_locked_version_from_vj_lock)",
    "TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)",
    "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)",
    "TEST(vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package)",
    "TEST(vjpm_install_cli_uses_staged_local_package_without_registry)",
    "TEST(vjpm_install_cli_runs_lifecycle_scripts_from_project_root)",
    "TEST(vjpm_install_cli_production_omits_dev_dependencies)",
    "TEST(vjpm_install_cli_rejects_non_file_registry_env)",
    "TEST(vjpm_install_frozen_cli_requires_existing_lockfile)",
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
    "TEST(vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest)",
    "TEST(vjpm_audit_cli_reports_clean_audit_state_for_installed_package)",
    "TEST(vjpm_cache_clean_cli_cleans_project_cache_directory)",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-command-coverage-inventory:",
    "\t@python3 scripts/checks/release/check_release_vjpm_command_coverage_inventory.py",
    "\t@$(MAKE) check-release-vjpm-support-tiers",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    package_doc_text = PACKAGE_DOC.read_text()
    release_doc_text = RELEASE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    stage9_text = STAGE9_DOC.read_text()
    test_text = TEST_VJPM.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    if REQUIRED_STAGE9_LINE not in stage9_text:
        failures.append(f"missing Stage 9 queue closure line: {REQUIRED_STAGE9_LINE}")

    require_lines(release_doc_text, REQUIRED_RELEASE_LINES, failures, "release inventory line")
    require_lines(package_doc_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc inventory line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing inventory line")
    require_lines(test_text, REQUIRED_TEST_NAMES, failures, "vjpm behavior test")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile inventory lane")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm behavior-test coverage inventory matches the documented Stage 9 command surface.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
