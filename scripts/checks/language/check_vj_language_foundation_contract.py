#!/usr/bin/env python3
"""Check the canonical VJ language foundation contract and its task closure."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
TASKS = ROOT / "docs/plan/vj-language-foundation-tasklist-2026-07-29.md"
CONTRACT = ROOT / "docs/plan/vj-language-foundation-contract-2026-07-29.md"

REQUIRED_DOCS = [
    "vj-language-charter-2026-07-29.md",
    "vj-language-core-surface-2026-07-29.md",
    "vj-language-complexity-budget-2026-07-29.json",
    "vj-language-value-type-boundary-2026-07-29.json",
    "vj-language-dynamic-boundary-tax-2026-07-29.json",
    "vj-language-type-composition-contract-2026-07-29.json",
    "vj-language-collection-foundation-audit-2026-07-29.md",
    "vj-language-error-resource-contract-2026-07-29.md",
    "vj-language-module-package-ffi-contract-2026-07-29.md",
    "vj-language-vm-native-parity-matrix-2026-07-29.md",
    "vj-language-concurrency-foundation-2026-07-29.md",
    "vj-language-gc-realtime-contract-2026-07-29.md",
    "vj-language-tooling-foundation-2026-07-29.md",
    "vj-language-product-validation-2026-07-29.md",
    "vj-language-foundation-change-gate-2026-07-29.md",
]


def main() -> int:
    failures = []
    task_text = TASKS.read_text()
    contract_text = CONTRACT.read_text() if CONTRACT.exists() else ""

    for number in range(1, 17):
        task_id = f"VJLANG-FOUNDATION-{number:03d}"
        if not re.search(rf"- \[x\] \*\*{task_id}\*\*", task_text):
            failures.append(f"{task_id} is not closed")

    for relative in REQUIRED_DOCS:
        if not (ROOT / "docs/plan" / relative).exists():
            failures.append(f"missing foundation evidence: {relative}")

    if "simple, gradual, general-purpose" not in contract_text:
        failures.append("canonical contract is missing the VJ design identity")
    if "Concurrent programming support (async/await)" in (ROOT / "README.md").read_text():
        failures.append("README still teaches async/await as a VJ source feature")
    if "currently strips all comments" in (ROOT / "docs/guides/vjfmt.md").read_text():
        failures.append("formatter guide still contains stale comment-stripping claim")

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1
    print("VJ language foundation contract: 16/16 tasks, evidence, and deferred-feature checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
