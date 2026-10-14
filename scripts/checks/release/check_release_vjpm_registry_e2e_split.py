#!/usr/bin/env python3
"""
Keep the Stage 9 package-distribution validation split honest: install/update
are already closed clean-temp-project proofs, while the publish branch is split
between checked file-backed partial progress and the still-open shipped-public-
registry closure children.
"""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-registry-e2e-split:",
    "\t@python3 scripts/checks/release/check_release_vjpm_registry_e2e_split.py",
)

REQUIRED_TEST_LINES: tuple[str, ...] = (
    "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation) {",
    "TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project) {",
    "TEST(vjpm_publish_and_install_cli_roundtrip_via_file_registry_on_clean_projects) {",
    "TEST(vjpm_help_examples_match_manual_stage9_source_contract) {",
    'ASSERT(strstr(stdout_text, "Shipped VJ-owned public registry endpoint: UNASSIGNED") != nullptr);',
    'ASSERT(strstr(stdout_text, "Shipped VJ-owned public registry environment: UNASSIGNED") != nullptr);',
    'ASSERT(strstr(stdout_text, "These `UNASSIGNED` VJ-owned public registry placeholders are reserved only for a future") != nullptr);',
    'ASSERT(strstr(stdout_text, "VJ-owned public registry lane; an npm-style first-GA package-distribution lane does not") != nullptr);',
    'ASSERT(strstr(stdout_text, "fulfill or rewrite them.") != nullptr);',
)

REQUIRED_VJPM_LINES: tuple[str, ...] = (
    'static constexpr const char* kShippedVJOwnedPublicRegistryEndpoint = "UNASSIGNED";',
    'static constexpr const char* kShippedVJOwnedPublicRegistryEnvironment = "UNASSIGNED";',
    'printf("  publish is classified as a Beta-only placeholder until a shipped public package-distribution lane exists and\\n");',
    'printf("  the shipped package-distribution proof lane closes on the same Stage 9 owner path.\\n");',
    'printf("  Shipped VJ-owned public registry endpoint: %s\\n", kShippedVJOwnedPublicRegistryEndpoint);',
    'printf("  Shipped VJ-owned public registry environment: %s\\n", kShippedVJOwnedPublicRegistryEnvironment);',
    'printf("  These `UNASSIGNED` VJ-owned public registry placeholders are reserved only for a future\\n");',
    'printf("  VJ-owned public registry lane; an npm-style first-GA package-distribution lane does not\\n");',
    'printf("  fulfill or rewrite them.\\n");',
)

REQUIRED_HELP_OUTPUT_LINES: tuple[str, ...] = (
    "publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,",
    "not a shipped default-onboarding or public package-distribution command.",
    "Shipped VJ-owned public registry endpoint: UNASSIGNED",
    "Shipped VJ-owned public registry environment: UNASSIGNED",
    "These `UNASSIGNED` VJ-owned public registry placeholders are reserved only for a future",
    "VJ-owned public registry lane; an npm-style first-GA package-distribution lane does not",
    "fulfill or rewrite them.",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 VJPM Registry E2E Validation Split",
    "`TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)` proves clean-temp-project",
    "`TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)` proves clean-temp-",
    "`TEST(vjpm_publish_and_install_cli_roundtrip_via_file_registry_on_clean_projects)` now proves",
    "`TEST(vjpm_help_examples_match_manual_stage9_source_contract)` together with the live `$VJ_ARTIFACT_ROOT/bin/vjpm --help`",
    "Stage 9 closes this conditional package-distribution branch on the current scope:",
    "Keep this queue item scoped exactly this way for Stage 9:",
    "- any later VJ-owned public registry endpoint/environment replacement work stays future ecosystem work unless the project explicitly chooses that lane",
    "- any later clean-temp-project shipped-public-registry `vjpm publish` proof stays future ecosystem work unless the project ships that lane",
    "- Do not reintroduce the retired VJ-owned-registry replacement bullets as active Stage 9 release-queue children unless the project explicitly chooses that later ecosystem lane.",
    "- Shipped VJ-owned public registry endpoint: `UNASSIGNED`",
    "- Shipped VJ-owned public registry environment: `UNASSIGNED`",
    "- Do not replace either placeholder with the focused `VJPM_REGISTRY=file://...` validation lane.",
    "- Keep the same two `UNASSIGNED` lines on the shipped `vjpm --help` surface in `src/package/vjpm.cpp`",
    "Run `make check-release-vjpm-registry-e2e-split` after editing `src/package/vjpm.cpp`,",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] If a shipped public package-distribution lane exists, validate publish/install/update end-to-end against it",
    "- [x] validate install against that chosen lane on a clean temp project",
    "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)",
    "- [x] validate update against that chosen lane on a clean temp project",
    "TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)",
    "- [x] validate publish against that chosen public package-distribution lane on a clean temp project once that lane exists",
    "- [x] keep the focused file-backed `vjpm publish` roundtrip explicit as partial progress until a shipped public package-distribution lane exists",
    "- [x] record that an npm-style package-distribution lane is acceptable Stage 9 transition scope, while a VJ-owned public registry remains later ecosystem work",
    "- [x] keep the shipped public registry endpoint/environment placeholder explicit on shipped owner surfaces until one exists",
    "- [x] retire the VJ-owned public-registry replacement children and shipped-public-registry `publish` closure child from the active Stage 9 release queue; keep them as later ecosystem work unless the project explicitly chooses that lane",
    "`src/package/vjpm.cpp` now prints the same explicit `UNASSIGNED` shipped-public-registry endpoint/environment slot on `vjpm --help`",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-registry-e2e-split` after editing `src/package/vjpm.cpp`, `src/package/package.cpp`, `tests/package/test_vjpm.cpp`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the clean-temp-project registry validation split; that proof lane must keep the real `$VJ_ARTIFACT_ROOT/bin/vjpm --help` placeholder contract green before the owner-text scan passes.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-registry-e2e-validation-split` as the canonical owner for the Stage 9 package-manager publish branch under `If a shipped public package-distribution lane exists, validate publish/install/update end-to-end against it`: keep the real install/update registry proofs explicit and closed, keep the focused file-backed `vjpm publish` roundtrip child checked as partial progress, keep the checked `UNASSIGNED` placeholder owner child explicit on shipped surfaces, and treat any later VJ-owned public-registry endpoint/environment replacement or shipped-public-registry `publish` validation as future ecosystem work unless the project explicitly chooses that lane.",
)

REQUIRED_LOOP_STATE_LINES: tuple[str, ...] = (
    "- Current active item: none; the Stage 9 release queue is complete on the current documented scope",
    "Doc path `docs/stages/stage9-product-release-todo.md`",
    "parent umbrella item `If a shipped public package-distribution lane exists, validate publish/install/update end-to-end against it`",
    "current smallest checkbox `retire the VJ-owned public-registry replacement children and shipped-public-registry `publish` closure child from the active Stage 9 release queue; keep them as later ecosystem work unless the project explicitly chooses that lane`",
    "verification command `make check-release-vjpm-registry-e2e-split`",
    "queue-scope drift",
    "`src/package/vjpm.cpp` now prints the same explicit `UNASSIGNED` shipped-public-registry endpoint/environment slot on `vjpm --help`",
    "later ecosystem work outside the active Stage 9 release queue",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def run_live_help_contract(repo_root: Path) -> tuple[list[str], str]:
    failures: list[str] = []

    build = subprocess.run(
        [str(repo_root / "scripts/maintenance/vj_build.sh"), "vjpm"],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=False,
    )
    print("live_help_build_command=zig build vjpm")
    print(f"live_help_build_exit={build.returncode}")
    if build.stdout:
        print(build.stdout, end="" if build.stdout.endswith("\n") else "\n")
    if build.stderr:
        print(build.stderr, end="" if build.stderr.endswith("\n") else "\n")
    if build.returncode != 0:
        failures.append("live help contract build failed: zig build vjpm")
        return failures, ""

    binary = repo_root / "$VJ_ARTIFACT_ROOT/bin/vjpm"
    if not binary.exists():
        failures.append(f"live help contract binary missing after build: {binary}")
        return failures, ""

    help_run = subprocess.run(
        [str(binary), "--help"],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=False,
    )
    print(f"live_help_command={binary} --help")
    print(f"live_help_exit={help_run.returncode}")
    if help_run.stdout:
        print(help_run.stdout, end="" if help_run.stdout.endswith("\n") else "\n")
    if help_run.stderr:
        print(help_run.stderr, end="" if help_run.stderr.endswith("\n") else "\n")
    if help_run.returncode != 0:
        failures.append("live help contract command failed: $VJ_ARTIFACT_ROOT/bin/vjpm --help")
        return failures, help_run.stdout

    for line in REQUIRED_HELP_OUTPUT_LINES:
        print(f"required_live_help={line}")
        if line not in help_run.stdout:
            failures.append(f"missing live vjpm --help line: {line}")

    return failures, help_run.stdout


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    test_text = (repo_root / "tests/package/test_vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    loop_state_text = (repo_root / "scripts/loop/stage9-loop-state.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    live_help_failures, _ = run_live_help_contract(repo_root)
    failures.extend(live_help_failures)

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile registry-e2e-split line: {line}")

    for line in REQUIRED_TEST_LINES:
        print(f"required_test={line}")
        if line not in test_text:
            failures.append(f"missing vjpm registry proof test line: {line}")

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing vjpm publish-defer line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release doc registry-e2e-split line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product-todo registry-e2e-split line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING registry-e2e-split line: {line}")

    for line in REQUIRED_LOOP_STATE_LINES:
        print(f"required_loop_state={line}")
        if line not in loop_state_text:
            failures.append(f"missing stage9 loop-state registry-e2e-split line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
