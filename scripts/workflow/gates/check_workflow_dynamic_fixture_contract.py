#!/usr/bin/env python3
"""Verify that dynamic workflow fixtures have one native-tooling corpus owner."""

from __future__ import annotations

import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
WORKFLOW = ROOT / "tests" / "workflow"
LSP = ROOT / "tests" / "lsp" / "corpus"
LSP_RUNNER = ROOT / "scripts" / "test_vjls_lsp_corpus.py"


def fail(message: str) -> None:
    print(f"workflow dynamic fixture contract: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def dynamic_names(root: Path) -> set[str]:
    return {
        path.name
        for path in root.glob("workflow*Dynamic*.vj")
        if path.is_file()
    }


def main() -> int:
    workflow_names = dynamic_names(WORKFLOW)
    lsp_names = dynamic_names(LSP)
    if workflow_names != lsp_names:
        fail(
            "dynamic workflow/LSP fixture sets differ: "
            f"workflow-only={sorted(workflow_names - lsp_names)}, "
            f"lsp-only={sorted(lsp_names - workflow_names)}"
        )
    if not workflow_names:
        fail("no dynamic workflow fixtures found")
    missing_tools = [path for path in (LSP_RUNNER,) if not path.is_file()]
    if missing_tools:
        fail("missing tooling owner: " + ", ".join(str(path) for path in missing_tools))

    print(f"workflow dynamic fixture contract: PASS ({len(workflow_names)} mapped fixtures)")
    print(
        "workflow dynamic fixture contract: PASS "
        "(semantic-invalid fixtures remain in the LSP corpus; formatter ownership "
        "is parser/round-trip based)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
