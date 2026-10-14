#!/usr/bin/env python3
"""Lock the Stage 9 vjpm alias/option gap inventory to the real CLI surface."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] inventory documented aliases and option variants that exist but still lack dedicated behavior assertions",
    "- [x] inventory documented commands that are still placeholders or absent",
    "- [x] add behavior assertions for `init`",
    "- [x] add behavior assertions for `install`",
    "- [x] add behavior assertions for `add` / `remove`",
]

REQUIRED_RELEASE_LINES = [
    "## Documented VJPM Aliases/Option Variants Still Lacking Dedicated Behavior Assertions",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`inventory documented aliases and option variants that exist but still lack dedicated behavior assertions`.",
    "The currently documented variants that already do have dedicated behavior assertions and are",
    "therefore not part of this gap inventory are `i`, `ls`, `-D`, `--dev`, `rm`, `-y`, `--yes`, `--production`, and `--frozen`.",
    "There are currently no remaining documented `vjpm` aliases/options that exist on the shipped",
    "Run `make check-release-vjpm-alias-option-inventory` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "## Documented Aliases/Option Variants Still Lacking Dedicated Behavior Assertions",
    "Use this inventory as the Stage 9 owner for documented `vjpm` aliases/options that already exist",
    "therefore not part of this gap inventory are `i`, `ls`, `-D`, `--dev`, `rm`, `-y`, `--yes`, `--production`, and `--frozen`.",
    "There are currently no remaining documented `vjpm` aliases/options that lack dedicated behavior",
    "Keep future Stage 9 queue work focused on newly documented aliases/options only if the shipped",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-alias-option-inventory` after editing `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about which documented `vjpm` aliases/options still lack dedicated behavior assertions.",
    "- Treat `docs/project/RELEASE.md#documented-vjpm-aliasesoption-variants-still-lacking-dedicated-behavior-assertions` as the canonical owner for the Stage 9 package-manager child `inventory documented aliases and option variants that exist but still lack dedicated behavior assertions`: keep that gap inventory aligned with the shipped CLI dispatch in `src/package/vjpm.cpp` and the current variant-adjacent proof owners in `tests/package/test_vjpm.cpp`.",
]

REQUIRED_TEST_NAMES = [
    "TEST(vjpm_init_cli_creates_manifest_with_defaults)",
    "TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults)",
    "TEST(vjpm_install_cli_alias_creates_lock)",
    "TEST(vjpm_install_cli_production_omits_dev_dependencies)",
    "TEST(vjpm_install_frozen_cli_requires_existing_lockfile)",
    "TEST(vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency)",
    "TEST(vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency)",
    "TEST(vjpm_remove_cli_rewrites_manifest_dependencies)",
    "TEST(vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies)",
    "TEST(vjpm_list_cli_reports_installed_package_manifests)",
    "TEST(vjpm_list_cli_ls_alias_reports_installed_package_manifests)",
]

REQUIRED_SOURCE_LINES = [
    'printf("  -D, --dev         Add as dev dependency (with \'add\')\\n");',
    'printf("  --production      Only install production dependencies\\n");',
    'printf("  --frozen          Require existing vj.lock and do not rewrite it\\n");',
    'printf("  -y, --yes         Skip prompts (use defaults)\\n");',
    'if (strcmp(argv[i], "-y") == 0 || strcmp(argv[i], "--yes") == 0) {',
    'if (strcmp(argv[i], "-D") == 0 || strcmp(argv[i], "--dev") == 0) {',
    'if (strcmp(argv[i], "--production") == 0) {',
    'else if (strcmp(command, "remove") == 0 || strcmp(command, "rm") == 0) {',
    'else if (strcmp(command, "list") == 0 || strcmp(command, "ls") == 0) {',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-alias-option-inventory:",
    "\t@python3 scripts/checks/release/check_release_vjpm_alias_option_inventory.py",
    "\t@$(MAKE) check-release-vjpm-command-surface",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    package_text = PACKAGE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    test_text = TEST_VJPM.read_text()
    source_text = VJPM_CPP.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release inventory line")
    require_lines(package_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc inventory line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing inventory line")
    require_lines(test_text, REQUIRED_TEST_NAMES, failures, "vjpm adjacent behavior test")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source dispatch line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile inventory lane")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm alias/option gap inventory matches the documented Stage 9 proof owners.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
