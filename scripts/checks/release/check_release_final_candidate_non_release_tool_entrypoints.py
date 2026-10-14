#!/usr/bin/env python3
"""
Lock the final-candidate non-release tool entrypoint boundary to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Historical Stage 9 Canonical Non-Release Tool Entrypoint Boundary Proof",
    "**Historical snapshot only.** This preserved Stage 9 driver-ownership proof",
    "does not define the current portable-release payload. The current bundle",
    "contains `vj`, `vjc`, `vjbuild`, `vjfmt`, and `vjdoc`; only `vjpm` and test-only",
    "Use this section as the single owner for the Stage 9 product child `verify documented non-release tool entrypoints are still intentionally outside the release-line exception list`.",
    "The canonical closure proof for that child is `make check-release-final-candidate-non-release-tool-entrypoints`.",
    "That aggregate lane must rerun `make check-release-aux-tools`, `make check-release-install-binary-inventory`, and `make check-release-aux-tools-stage9-disposition` so the documented non-release tool entrypoints, shipped-bundle exclusion, public-install boundary, and Stage 9 source/dev-only classification all stay on the same current final-candidate story instead of drifting into implied release-line exceptions.",
    "Documented non-release tool entrypoints are exactly `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, and `src/tools/test_runner.cpp`; they remain dedicated auxiliary/test entrypoints rather than shipped `vj` / `release-*` driver exceptions.",
    "Run `make check-release-final-candidate-non-release-tool-entrypoints` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `src/tools/test_runner.cpp`, `Makefile`, or contributor-facing wording about non-release tool entrypoints so this final-candidate boundary stays executable.",
    "This lane closes the documented non-release tool entrypoint boundary itself; the explicit zero-exception shipped release-line list above remains the separate closure proof for shipped `vj` / `release-*` behavior.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-candidate-non-release-tool-entrypoints` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `src/tools/test_runner.cpp`, `Makefile`, or contributor-facing wording about non-release tool entrypoints.",
    "- Treat `docs/project/RELEASE.md#historical-stage-9-canonical-non-release-tool-entrypoint-boundary-proof` as the historical owner for the Stage 9 product child `verify documented non-release tool entrypoints are still intentionally outside the release-line exception list`. It preserves release-driver ownership only: the current portable bundle ships `vjc`, `vjbuild`, `vjfmt`, and `vjdoc` alongside `vj`, while `vjpm` and test-only entrypoints remain outside the payload.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] verify documented non-release tool entrypoints are still intentionally outside the release-line exception list",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `src/main.cpp`, `build.zig`, and the dedicated tool entrypoint sources and ruled out because the shipped release line still resolves through `install-vj-release` to the canonical `src/main.cpp` driver while `build.zig` already keeps `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, and `src/tools/test_runner.cpp` on separate auxiliary/test-only lanes. The remaining blocker was governance-only rather than another compiler/runtime defect: those non-release tool entrypoints were already documented across the auxiliary-tool bundle/install lanes, but this exact final-candidate child still lacked one dedicated owner lane proving that the documented non-release entrypoints stay intentionally outside the shipped release-line exception list instead of being inferred from broader install/distribution notes.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Non-Release Tool Entrypoint Boundary Proof`, `docs/CONTRIBUTING.md` routes contributor-facing non-release tool entrypoint edits through that owner, `Makefile` now exposes `make check-release-final-candidate-non-release-tool-entrypoints`, and new focused checker `scripts/checks/release/check_release_final_candidate_non_release_tool_entrypoints.py` now keeps the documented auxiliary/test entrypoints, shipped-bundle exclusion, public-install boundary, and source/dev-only Stage 9 classification on one maintained proof lane. Focused verification `make check-release-final-candidate-non-release-tool-entrypoints` passed on the current commit, which closes this child, closes the parent `Verify canonical driver documentation points to `main.cpp` if that remains the release truth`, and leaves the next active child in document order as `verify GA-critical stdlib flows are workaround-free`.",
)

REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const canonical_release_cli_driver = "src/main.cpp";',
    'const standalone_compiler = "src/tools/vjc.cpp";',
    'const project_builder = "src/tools/vjbuild.cpp";',
    'const formatter = "src/tools/vjfmt.cpp";',
    'const package_manager = "src/package/vjpm.cpp";',
    'const docgen = "src/docgen/docgen_main.cpp";',
    'const test_runner = "src/tools/test_runner.cpp";',
)

COMMON_TOOL_WARNING_LINES: tuple[str, ...] = (
    "Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,",
    "not the canonical shipped release-line CLI. For `vj` or `release-*`",
    "behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;",
)

TOOL_ENTRYPOINTS: tuple[str, ...] = (
    "src/tools/vjc.cpp",
    "src/tools/vjbuild.cpp",
    "src/tools/vjfmt.cpp",
    "src/package/vjpm.cpp",
    "src/docgen/docgen_main.cpp",
    "src/tools/test_runner.cpp",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-final-candidate-non-release-tool-entrypoints:",
        "\t@$(MAKE) check-release-aux-tools",
        "\t@$(MAKE) check-release-install-binary-inventory",
        "\t@$(MAKE) check-release-aux-tools-stage9-disposition",
        "\t@python3 scripts/checks/release/check_release_final_candidate_non_release_tool_entrypoints.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile non-release tool entrypoint line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release non-release tool entrypoint line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing non-release tool entrypoint line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo non-release tool entrypoint line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig non-release tool entrypoint anchor: {line}")

    for rel_path in TOOL_ENTRYPOINTS:
        text = (repo_root / rel_path).read_text(encoding="utf-8", errors="ignore")
        print(f"required_tool_entrypoint={rel_path}")
        for line in COMMON_TOOL_WARNING_LINES:
            if line not in text:
                failures.append(f"missing tool-entrypoint warning line in {rel_path}: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
