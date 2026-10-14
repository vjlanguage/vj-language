#!/usr/bin/env python3
"""
Keep the current Stage 9 config parsing stdlib-heavy lane tied to one named config owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const test_config_parsing_stdlib_heavy_step = b.step(',
    '"test-config-parsing-stdlib-heavy",',
    'test_config_parsing_stdlib_heavy_step.dependOn(&run_test_vjpm.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "test-config-parsing-stdlib-heavy:",
    "\t@$(ZIG) build test-config-parsing-stdlib-heavy",
    "check-release-config-parsing-stdlib-heavy-lane:",
    "\t@$(ZIG) build test-config-parsing-stdlib-heavy",
    "\t@python3 scripts/checks/release/check_release_config_parsing_stdlib_heavy_lane.py",
)

REQUIRED_TEST_VJPM_LINES: tuple[str, ...] = (
    "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation) {",
    "TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project) {",
    "TEST(vjpm_install_cli_rejects_non_file_registry_env) {",
)

REQUIRED_VJPM_LINES: tuple[str, ...] = (
    '#define VJPM_REGISTRY_ENV "VJPM_REGISTRY"',
    'static const char* apply_registry_env(VJPackageManagerConfig* config,',
    '        return "Stage 9 only ships file-backed VJPM_REGISTRY=file://... sources; authenticated or remote registries are not supported yet";',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Config Parsing Stdlib-Heavy Lane",
    "Use this block as the single release-governance owner for the Stage 9 product child `config parsing stdlib-heavy repeat-run lane is named and current`.",
    "The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `src/package/vjpm.cpp` and ruled out because the maintained config-parsing workloads already existed on the current source/build path: `zig build test-vjpm` already executed the real `vjpm` registry/config parsing proofs in `tests/package/test_vjpm.cpp`, including `VJPM_REGISTRY=file://...` focused validation, registry refresh on update, and fail-closed rejection of non-file registry values on the same canonical C++ owner lane.",
    "The canonical closure proof for this child is `make check-release-config-parsing-stdlib-heavy-lane`.",
    "That focused proof must confirm `zig build test-config-parsing-stdlib-heavy` stays bound to `tests/package/test_vjpm.cpp`, with the maintained config-parsing proofs still covering `VJPM_REGISTRY=file://...` ingestion, clean-project registry refresh, and fail-closed non-file registry rejection on the real `vjpm` binary surface, without widening this turn into a stress/repeat-run execution lane or pretending the config watchpoint is only a docs note.",
    "Run `make check-release-config-parsing-stdlib-heavy-lane` after editing `build.zig`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 config parsing stdlib-heavy child, or this section so the named config parsing stdlib-heavy lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-config-parsing-stdlib-heavy-lane` after editing `build.zig`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 config parsing stdlib-heavy child, or contributor-facing wording about the current named config-parsing lane.",
    "- Treat `docs/project/RELEASE.md#canonical-config-parsing-stdlib-heavy-lane` as the canonical owner for the Stage 9 product child `config parsing stdlib-heavy repeat-run lane is named and current`: keep `zig build test-config-parsing-stdlib-heavy` bound to `tests/package/test_vjpm.cpp`, with `VJPM_REGISTRY=file://...` parsing, registry refresh, and fail-closed non-file registry rejection staying on the same maintained C++ owner lane instead of being reconstructed from broader package-manager acceptance notes or ad-hoc reruns.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] config parsing stdlib-heavy repeat-run lane is named and current",
    "Verification: `make check-release-config-parsing-stdlib-heavy-lane`",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    test_vjpm_text = (repo_root / "tests/package/test_vjpm.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig config parsing stdlib-heavy line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile config parsing stdlib-heavy line: {line}")

    for line in REQUIRED_TEST_VJPM_LINES:
        print(f"required_test_vjpm={line}")
        if line not in test_vjpm_text:
            failures.append(f"missing test_vjpm config parsing stdlib-heavy line: {line}")

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing src/package/vjpm.cpp config parsing line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release config parsing stdlib-heavy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing config parsing stdlib-heavy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 config parsing stdlib-heavy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
