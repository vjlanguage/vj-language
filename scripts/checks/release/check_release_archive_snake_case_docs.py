#!/usr/bin/env python3
"""
Lock the archive/reference historical snake_case VJ snippet inventory.

This focused Stage 9 checker keeps one explicit owner table for archived docs
that intentionally preserve pre-GA VJ snake_case snippets, along with the
count/classification contract for each file.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import re
import sys


@dataclass(frozen=True)
class InventoryRow:
    snippet_count: int
    classification: str
    contract: str
    follow_up: str


EXPECTED_ROWS: dict[str, InventoryRow] = {
    "docs/completed/bytecode-linker-implementation.md": InventoryRow(
        snippet_count=1,
        classification="`historical implementation archive`",
        contract="completed linker write-up keeps one archived pre-GA VJ helper-name snippet; not current language naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/implementation/exception-handling-ir-implementation.md": InventoryRow(
        snippet_count=1,
        classification="`historical implementation archive`",
        contract="completed exception-handling design note keeps one archived pre-GA VJ helper-name snippet; not current GA API guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/implementation/exception-standard-library.md": InventoryRow(
        snippet_count=10,
        classification="`historical implementation archive`",
        contract="completed exception-stdlib design note preserves archived pre-GA helper naming in VJ snippets; not current public stdlib contract",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/lambda-completion-analysis.md": InventoryRow(
        snippet_count=1,
        classification="`historical implementation archive`",
        contract="completed lambda analysis keeps one archived pre-GA VJ helper-name snippet; not current language naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/phase-g-performance-implementation-plan.md": InventoryRow(
        snippet_count=12,
        classification="`historical phase plan`",
        contract="archived performance/TLS plan preserves pre-GA VJ API naming in plan snippets; not current supported net/express naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/phase-g1-radix-router-completion-summary.md": InventoryRow(
        snippet_count=5,
        classification="`historical phase summary`",
        contract="archived radix-router summary preserves pre-GA router/app helper names in VJ snippets; not current public router contract",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/phase-g1-radix-router-final.md": InventoryRow(
        snippet_count=4,
        classification="`historical phase summary`",
        contract="archived radix-router final note preserves pre-GA router/object helper names in VJ snippets; not current GA naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/phase-g1-radix-router-implementation.md": InventoryRow(
        snippet_count=7,
        classification="`historical phase summary`",
        contract="archived radix-router implementation write-up preserves pre-GA router helper names in VJ snippets; not current public router contract",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/phase-g3-tls-completion-summary.md": InventoryRow(
        snippet_count=5,
        classification="`historical phase summary`",
        contract="archived TLS completion summary preserves pre-GA transport/helper names in VJ snippets; not current supported TLS naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
    "docs/completed/vm-null-to-nan-bug-investigation.md": InventoryRow(
        snippet_count=3,
        classification="`historical bug investigation`",
        contract="archived VM bug investigation preserves pre-GA regression snippets for root-cause context; not current language naming guidance",
        follow_up="keep archived until the doc is retired or relabeled more explicitly",
    ),
}

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Archive/Reference Historical snake_case VJ Snippet Inventory",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `archive/reference docs that intentionally preserve historical snake_case VJ snippets are inventoried and classified`.",
    "The `VJ Language C++ source-layer root cause` was checked first and ruled out at the detection layer for this child: the blocker was not another compiler/runtime/linter gap, but the absence of one explicit release-owned table for archive/reference docs that intentionally preserve historical VJ `snake_case` snippets after the current GA naming scope moved to camelCase-first.",
    "This inventory is intentionally limited to archive/reference docs that contain fenced `vj` snippets with `snake_case` callable identifiers. It is not an exemption for current GA docs/examples/tutorials, which must still stay camelCase-first under `Canonical GA Naming Scope`.",
    "Run `make check-release-archive-snake-case-docs` after editing this section, any listed archive/reference doc, or contributor-facing historical-naming guidance so the downstream archive/reference naming inventory stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-archive-snake-case-docs` after editing the archive/reference historical snake_case VJ snippet inventory, any listed archive/reference doc, or contributor-facing historical-naming guidance.",
    "- Treat `docs/project/RELEASE.md#archive-reference-historical-snake_case-vj-snippet-inventory` as the canonical owner for archive/reference docs that intentionally preserve historical VJ `snake_case` snippets: those docs are historical context only and must not be used as current GA naming guidance.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "    - [x] archive/reference docs that intentionally preserve historical snake_case VJ snippets are inventoried and classified",
    "      - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime/linter gap, but the lack of one release-owned table classifying which archive/reference docs intentionally keep historical VJ `snake_case` snippets after the current GA naming scope moved to camelCase-first. `docs/project/RELEASE.md` now adds `Archive/Reference Historical snake_case VJ Snippet Inventory`, `docs/CONTRIBUTING.md` now routes contributors back to that owner, `Makefile` now exposes `make check-release-archive-snake-case-docs`, and new focused checker `scripts/checks/release/check_release_archive_snake_case_docs.py` now locks the exact archived-doc file list plus per-file snippet counts/classifications. Focused verification `make check-release-archive-snake-case-docs` passed on the current commit, which closes this child checkbox; the next active child in document order is `archive/reference docs with historical snake_case VJ snippets are explicitly labeled historical-only at their owning entrypoints`.",
)

VJ_FENCE_RE = re.compile(r"```vj\n(.*?)```", re.S)
SNAKE_CASE_CALL_RE = re.compile(r"\b([A-Za-z][A-Za-z0-9]*_[A-Za-z0-9_]+)\s*(?=\()")


def collect_vj_snippet_names(text: str) -> list[str]:
    names: set[str] = set()
    for block in VJ_FENCE_RE.findall(text):
        names.update(SNAKE_CASE_CALL_RE.findall(block))
    return sorted(names)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    launch_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-archive-snake-case-docs:",
        "\t@python3 scripts/checks/release/check_release_archive_snake_case_docs.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile archive-snake-case-docs line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release archive-snake-case-docs line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing archive-snake-case-docs line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in launch_gate_text:
            failures.append(f"missing Stage 9 archive-snake-case-docs line: {line}")

    for rel_path, row in EXPECTED_ROWS.items():
        file_path = repo_root / rel_path
        if not file_path.is_file():
            failures.append(f"missing archive/reference inventory file: {rel_path}")
            continue
        names = collect_vj_snippet_names(file_path.read_text(encoding="utf-8", errors="ignore"))
        print(f"inventory_file={rel_path}")
        print(f"snippet_count={len(names)}")
        print(f"snippet_names={','.join(names)}")
        if len(names) != row.snippet_count:
            failures.append(
                f"historical snippet count drift in {rel_path}: expected {row.snippet_count}, found {len(names)}"
            )
        expected_row = (
            f"| `{rel_path}` | {row.snippet_count} | {row.classification} | "
            f"{row.contract} | {row.follow_up} |"
        )
        if expected_row not in release_text:
            failures.append(f"missing release archive inventory row: {expected_row}")
        if expected_row not in contributing_text:
            failures.append(f"missing contributing archive inventory row: {expected_row}")

    for rel_path in sorted(Path("docs/completed").rglob("*.md")):
        names = collect_vj_snippet_names((repo_root / rel_path).read_text(encoding="utf-8", errors="ignore"))
        if names and rel_path.as_posix() not in EXPECTED_ROWS:
            failures.append(
                "unexpected archive/reference doc with historical snake_case VJ snippets outside inventory: "
                f"{rel_path.as_posix()}"
            )

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print(f"inventory_files={len(EXPECTED_ROWS)}")
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
