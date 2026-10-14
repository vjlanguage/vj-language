#!/usr/bin/env python3
"""
Lock the remaining non-GA snake_case VJ source inventory to one owner table.

This focused Stage 9 checker keeps the post-launch-scope residue explicit:
which remaining `.vj` files still export snake_case names, how many exports
remain in each file, and what non-GA classification keeps them out of the
camelCase-first launch contract.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import re
import sys


@dataclass(frozen=True)
class InventoryRow:
    export_count: int
    classification: str
    contract: str
    follow_up: str


EXPECTED_ROWS: dict[str, InventoryRow] = {
    "tests/bugs/funcArrayCrossModuleLib.vj": InventoryRow(
        export_count=3,
        classification="`regression helper module`",
        contract="test-only imported helper for focused bug coverage; not a product API surface",
        follow_up="keep test-only until renamed or removed with the owning regression",
    ),
    "tests/bugs/structSizes.vj": InventoryRow(
        export_count=3,
        classification="`regression helper module`",
        contract="test-only imported helper for focused bug coverage; not a product API surface",
        follow_up="keep test-only until renamed or removed with the owning regression",
    ),
    "tests/bugs/callHandlerImportedExportHelperLib.vj": InventoryRow(
        export_count=1,
        classification="`regression helper module`",
        contract="test-only imported helper for focused bug coverage; not a product API surface",
        follow_up="keep test-only until renamed or removed with the owning regression",
    ),
    "tests/bugs/testCallHandlerPrivateFunctionGate.vj": InventoryRow(
        export_count=1,
        classification="`regression helper module`",
        contract="test-only imported helper for focused bug coverage; not a product API surface",
        follow_up="keep test-only until renamed or removed with the owning regression",
    ),
    "tests/express/responseHeadersCrossModuleHelper.vj": InventoryRow(
        export_count=3,
        classification="`regression helper module`",
        contract="test-only imported helper for Express regression coverage; not a product API surface",
        follow_up="keep test-only until renamed or removed with the owning regression",
    ),
}

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Remaining Non-GA snake_case VJ Source Inventory",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `remaining `snake_case`-dominant public surfaces are inventoried and classified` after the launch-scope camelCase gate and stdlib compatibility-tail collapse inventory are already green.",
    "The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the detection layer: `scripts/checks/language/check_vj_camelcase.py` already exposes the remaining non-launch `.vj` files that still export `snake_case`, so the blocker here is release-owner inventory/classification drift rather than a missing compiler/runtime/linter scan path.",
    "This inventory is intentionally limited to remaining non-GA `.vj` source files with exported `snake_case` names. Archive/reference docs that preserve historical snippets stay on the next downstream naming child until they receive their own explicit inventory/classification owner.",
    "Run `make check-release-remaining-snake-case-inventory` after editing this section, any remaining non-GA `.vj` snake_case export surface listed below, or contributor-facing naming-classification guidance so the downstream inventory/classification lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-remaining-snake-case-inventory` after editing the remaining non-GA snake_case VJ source inventory, any listed non-GA `.vj` export surface, or contributor-facing naming-classification guidance.",
    "- Treat `docs/project/RELEASE.md#remaining-non-ga-snake_case-vj-source-inventory` as the canonical owner for the current non-GA `.vj` snake_case residue: every listed file is outside the launch GA naming scope, must stay explicitly classified by path, and must not be presented as a first-class public VJ naming surface while it still exports snake_case names.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] launch-scope stdlib compatibility-tail inventory is empty and locked to zero",
    "  - [x] remaining non-GA VJ source files with snake_case exports are inventoried and classified",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the existing naming scan already exposed the real remaining non-launch `.vj` residue: the blocker was not another compiler/runtime/linter detection bug, but the lack of one release-owned table classifying which still-snake_case exported files are demo-only helpers, internal fixture modules, or regression-only imported helpers. `docs/project/RELEASE.md` now adds `Remaining Non-GA snake_case VJ Source Inventory`, `docs/CONTRIBUTING.md` now routes contributors back to that owner, `Makefile` now exposes `make check-release-remaining-snake-case-inventory`, and new focused checker `scripts/checks/release/check_release_remaining_snake_case_inventory.py` now locks the exact remaining file list plus per-file classification/counts. Focused verification `make check-release-remaining-snake-case-inventory` passed on the current commit, which closes this child checkbox; the next active child in document order is `archive/reference docs that intentionally preserve historical snake_case VJ snippets are inventoried and classified`.",
)

SNAKE_CASE_EXPORT_RE = re.compile(
    r"^export func ([a-z0-9]+(?:_[a-z0-9]+)+)\(",
    re.MULTILINE,
)


def collect_exports(text: str) -> list[str]:
    return SNAKE_CASE_EXPORT_RE.findall(text)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []
    seen_files: list[str] = []
    total_exports = 0

    for line in (
        "check-release-remaining-snake-case-inventory:",
        "\t@python3 scripts/checks/release/check_release_remaining_snake_case_inventory.py",
    ):
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release inventory line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing inventory line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing stage9 inventory line: {line}")

    for rel_path, row in EXPECTED_ROWS.items():
        file_path = repo_root / rel_path
        if not file_path.is_file():
            failures.append(f"missing inventory file: {rel_path}")
            continue
        exports = collect_exports(file_path.read_text(encoding="utf-8", errors="ignore"))
        seen_files.append(rel_path)
        total_exports += len(exports)
        print(f"inventory_file={rel_path}")
        print(f"export_count={len(exports)}")
        print(f"classification={row.classification}")
        print(f"export_names={','.join(exports)}")
        if len(exports) != row.export_count:
            failures.append(
                f"snake_case export count drift in {rel_path}: expected {row.export_count}, found {len(exports)}"
            )
        expected_row = (
            f"| `{rel_path}` | {row.export_count} | {row.classification} | "
            f"{row.contract} | {row.follow_up} |"
        )
        if expected_row not in release_text:
            failures.append(f"missing release inventory row: {expected_row}")
        if expected_row not in contributing_text:
            failures.append(f"missing contributing inventory row: {expected_row}")

    for root_name in ("examples", "stdlib", "tests"):
        for file_path in sorted((repo_root / root_name).rglob("*.vj")):
            rel_path = file_path.relative_to(repo_root).as_posix()
            exports = collect_exports(file_path.read_text(encoding="utf-8", errors="ignore"))
            if not exports:
                continue
            if rel_path.startswith("stdlib/std/") or rel_path.startswith("stdlib/express/"):
                continue
            if rel_path not in EXPECTED_ROWS:
                failures.append(
                    "unexpected remaining non-GA snake_case export surface outside inventory: "
                    f"{rel_path}"
                )

    print(f"inventory_files={len(seen_files)}")
    print(f"inventory_total_exports={total_exports}")

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
