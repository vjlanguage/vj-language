#!/usr/bin/env python3
"""Verify one canonical owner mapping for every workflow source/LSP fixture."""

from __future__ import annotations

import sys
from collections import defaultdict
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
        for suffix in ("Invalid", "External", "Local", "DataSink", "Sinks", "Binding", "Argument"):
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
    groups: dict[str, list[str]] = defaultdict(list)
    for path in sorted(root.glob("workflow*.vj")):
        groups[evidence_key(path.stem)].append(path.stem)
    return groups


def main() -> int:
    source = grouped(WORKFLOW)
    lsp = grouped(LSP)
    resolutions = resolved_keys()
    source_keys = set(source)
    lsp_keys = set(lsp)
    owner_keys = source_keys | lsp_keys
    one_sided = (source_keys - lsp_keys) | (lsp_keys - source_keys)
    unresolved = sorted(one_sided - resolutions)
    failures: list[str] = []

    if not source or not lsp:
        failures.append("workflow source or native-vjls fixture root is empty")
    if unresolved:
        failures.append("unresolved one-sided owner groups: " + ", ".join(unresolved))
    if not RESOLUTIONS.is_file():
        failures.append(f"missing resolution table: {RESOLUTIONS.relative_to(ROOT)}")

    if failures:
        print("workflow fixture ownership: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1

    print(
        "workflow fixture ownership: PASS "
        f"({len(source)} source groups, {len(lsp)} LSP groups, "
        f"{len(owner_keys)} unique owners, {len(source_keys & lsp_keys)} direct, "
        f"{len(one_sided)} explicitly reconciled, 0 unresolved)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
