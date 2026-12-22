#!/usr/bin/env python3
"""Run the user-facing VJLS/vjfmt capability closure gate.

The individual gates are intentionally kept small and reusable.  This owner
binds them to the published capability table so a green capability
advertisement, a partial parity run, or a formatter-only result cannot be
reported as the complete editor contract.
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

CORE_CAPABILITIES = (
    "diagnostics, synchronization, document symbols",
    "completion, hover, definition, references",
    "type definition, implementation, rename",
    "workspace symbol",
    "folding, semantic tokens, selection ranges",
    "signature help",
    "call hierarchy",
)

RICH_CAPABILITIES = (
    "document highlight",
    "document links",
    "linked editing",
    "inlay hints",
    "type hierarchy",
    "code lens",
    "completion resolve",
    "quick fix",
    "extract variable",
    "extract function",
    "source.organizeImports",
)

FORMAT_CAPABILITIES = (
    "document formatting",
    "vjls to vjfmt edit parity",
)


def run(label: str, command: list[str]) -> None:
    print(f"[capability-closure] {label}")
    process = subprocess.run(command, cwd=ROOT, text=True, check=False)
    if process.returncode != 0:
        raise SystemExit(
            f"vjls capability closure: FAIL ({label}, exit {process.returncode})"
        )


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit(
            "usage: check_vjls_capability_closure.py <vjls> <vjfmt>"
        )

    vjls, vjfmt = sys.argv[1:]
    ast_tool = Path(vjfmt).resolve().with_name("vj-ast")
    rich_source = (
        ROOT / "scripts" / "checks" / "editor" /
        "check_vjls_ts_native_rich_parity.py"
    ).read_text(encoding="utf-8")
    required_rich_markers = (
        "document highlight",
        "document links",
        "linked editing",
        "inlay hints",
        "type hierarchy preparation",
        "code lens",
        "completion resolve",
        "quick fix",
        "extract refactor",
        "organize imports",
    )
    missing_markers = [
        marker for marker in required_rich_markers if marker not in rich_source
    ]
    if missing_markers:
        raise SystemExit(
            "vjls capability closure: FAIL (rich parity matrix lost: "
            + ", ".join(missing_markers)
            + ")"
        )

    run(
        "native transport and editor request contract",
        ["python3", "scripts/tests/editor/test_vjls_stdio.py", vjls],
    )
    run(
        "native capability advertisement",
        ["python3", "scripts/checks/editor/check_vjls_capability_matrix.py", vjls],
    )
    run(
        "TS/native capability advertisement parity",
        [
            "python3",
            "scripts/checks/editor/check_vjls_ts_native_capability_parity.py",
            vjls,
        ],
    )
    run(
        "core TS/native parity",
        ["python3", "scripts/checks/editor/check_vjls_ts_native_core_parity.py", vjls],
    )
    run(
        "rich TS/native parity",
        ["python3", "scripts/checks/editor/check_vjls_ts_native_rich_parity.py", vjls],
    )
    run(
        "equal-score overload ambiguity parity",
        [
            "python3",
            "scripts/checks/editor/check_vjls_ts_native_equal_score_ambiguity_parity.py",
            vjls,
        ],
    )
    run(
        "re-export collision parity",
        [
            "python3",
            "scripts/checks/editor/check_vjls_ts_native_reexport_collision_parity.py",
            vjls,
        ],
    )
    run(
        "full tracked vjfmt source corpus",
        [
            "python3",
            "scripts/checks/language/check_vjfmt_source_corpus.py",
            str(ast_tool),
            vjfmt,
            "--all-tracked",
        ],
    )
    run(
        "vjfmt grammar ownership coverage",
        [
            "python3",
            "scripts/checks/language/check_vjfmt_grammar_coverage.py",
            str(ast_tool),
            vjfmt,
        ],
    )
    run(
        "vjfmt cross-family grammar combinations",
        [
            "python3",
            "scripts/checks/language/check_vjfmt_grammar_combinations.py",
            str(ast_tool),
            vjfmt,
        ],
    )
    run(
        "vjls/vjfmt formatting parity",
        ["python3", "scripts/checks/editor/check_vjls_formatter_parity.py", vjls, vjfmt],
    )

    print("vjls capability closure: PASS")
    print("  core: " + "; ".join(CORE_CAPABILITIES))
    print("  rich: " + "; ".join(RICH_CAPABILITIES))
    print("  format: " + "; ".join(FORMAT_CAPABILITIES))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
