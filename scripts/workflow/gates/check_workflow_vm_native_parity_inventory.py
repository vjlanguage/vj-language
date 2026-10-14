#!/usr/bin/env python3
"""Freeze the canonical source-owner denominator for WF6-M14.

This is an inventory gate, not an execution gate.  It prevents the focused
VM/native batches from being reported as the complete M14 denominator while
preserving the existing fixture-owner reconciliation contract.
"""

from __future__ import annotations

import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
WORKFLOW = ROOT / "tests" / "workflow"
LSP = ROOT / "tests" / "lsp" / "corpus"
RESOLUTIONS = ROOT / "docs" / "plan" / "vj-workflow-evidence-index-resolutions-2026-08-13.tsv"


def evidence_key(stem: str) -> str:
    value = stem
    changed = True
    while changed:
        changed = False
        for suffix in (
            "Invalid",
            "External",
            "Local",
            "DataSink",
            "Sinks",
            "Binding",
            "Argument",
        ):
            if value.endswith(suffix):
                value = value[: -len(suffix)]
                changed = True
    return value


def resolved_keys() -> set[str]:
    if not RESOLUTIONS.is_file():
        return set()
    return {
        line.split("\t", 1)[0]
        for line in RESOLUTIONS.read_text(encoding="utf-8").splitlines()
        if line.strip() and not line.startswith("#")
    }


def grouped(root: Path) -> dict[str, list[str]]:
    groups: dict[str, list[str]] = {}
    for path in sorted(root.glob("workflow*.vj")):
        groups.setdefault(evidence_key(path.stem), []).append(path.stem)
    return groups


def kind(stem: str) -> str:
    return "negative" if "Invalid" in stem else "positive"


def main() -> int:
    source = grouped(WORKFLOW)
    lsp = grouped(LSP)
    resolutions = resolved_keys()
    source_keys = set(source)
    lsp_keys = set(lsp)
    one_sided = (source_keys - lsp_keys) | (lsp_keys - source_keys)
    unresolved = sorted(one_sided - resolutions)
    failures: list[str] = []

    if not source:
        failures.append("workflow source fixture root is empty")
    if not lsp:
        failures.append("native-vjls fixture root is empty")
    if not RESOLUTIONS.is_file():
        failures.append(f"missing resolution table: {RESOLUTIONS.relative_to(ROOT)}")
    if unresolved:
        failures.append("unresolved owner groups: " + ", ".join(unresolved))

    positive = sum(1 for stems in source.values() if any(kind(stem) == "positive" for stem in stems))
    negative = sum(1 for stems in source.values() if any(kind(stem) == "negative" for stem in stems))
    direct = len(source_keys & lsp_keys)
    reconciled = len((source_keys ^ lsp_keys) & resolutions)

    if failures:
        print("workflow VM/native parity inventory: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1

    print("workflow VM/native parity inventory: PASS")
    print(f"m14_source_owner_groups={len(source_keys)}")
    print(f"m14_positive_owner_groups={positive}")
    print(f"m14_negative_owner_groups={negative}")
    print(f"m14_direct_lsp_owner_groups={direct}")
    print(f"m14_reconciled_one_sided_groups={reconciled}")
    print("m14_unresolved_owner_groups=0")
    print("execution_status=inventory_only; no VM/native fixture execution performed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
