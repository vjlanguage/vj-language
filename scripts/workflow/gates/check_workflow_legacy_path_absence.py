#!/usr/bin/env python3
"""Prove that the retired workflow helper-call path is absent.

This is a focused structural gate for WF6-M12.  Ordinary VJ helper calls are
valid workflow data-flow inputs and are deliberately not searched for here.
The forbidden surface is the retired ``workflow.<control>(...)`` namespace
controller and the implementation symbols that recognized it.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

# This is the complete controller surface removed by commit 9d1256384.  It is
# intentionally broader than the currently accepted native control list: old
# ``task``, ``condition``, ``forEach``, ``awaitEvent``, ``try``, and
# ``subWorkflow`` calls must not silently return as compatibility paths.
RETIRED_CONTROLS = (
    "task",
    "wait",
    "condition",
    "compensate",
    "forEach",
    "parallel",
    "awaitEvent",
    "retry",
    "timeout",
    "try",
    "cancel",
    "subWorkflow",
)

RETIRED_CALL = re.compile(
    r"(?<![_A-Za-z0-9])workflow\."
    r"(?:" + "|".join(RETIRED_CONTROLS) + r")\s*\("
)

# Names from the deleted namespace recognizer and its removed IR branch.
RETIRED_SYMBOLS = (
    "type_checker_is_workflow_namespace_call",
    "type_checker_check_workflow_namespace_call",
    "VJ_WORKFLOW_OPERATION_SUBWORKFLOW",
    "workflow_namespace_call",
)

IMPLEMENTATION_ROOTS = (
    ROOT / "src/parser",
    ROOT / "src/semantic",
    ROOT / "src/workflow",
    ROOT / "include/vj",
    ROOT / "scripts",
)
FIXTURE_ROOTS = (
    ROOT / "tests/workflow",
    ROOT / "tests/lsp/corpus",
    ROOT / "examples",
)

TEXT_SUFFIXES = {".cpp", ".h", ".hpp", ".py", ".sh", ".zig", ".vj", ".json"}

# These were deleted with the legacy source-document/subworkflow path.  Keep
# the list explicit so an accidental reintroduction fails immediately.
RETIRED_PATHS = (
    "tests/workflow/test_workflow_artifact.cpp",
    "tests/workflow/test_workflow_artifact_registry.cpp",
    "tests/workflow/test_workflow_sidecar.cpp",
    "tests/workflow/test_workflow_subworkflow_adapters.cpp",
    "tests/workflow/test_workflow_subworkflow_runtime.cpp",
    "tests/workflow/test_workflow_cli_entry.sh",
    "tests/workflow/test_workflow_native_cli.sh",
    "tests/workflow/workflowCliAwaitEvent.vj",
    "tests/workflow/workflowCliBranch.vj",
    "tests/workflow/workflowCliCancel.vj",
    "tests/workflow/workflowCliEntry.vj",
    "tests/workflow/workflowCliFailed.vj",
    "tests/workflow/workflowCliJoin.vj",
    "tests/workflow/workflowCliParallel.vj",
    "tests/workflow/workflowCliRetry.vj",
    "tests/workflow/workflowCliSuspended.vj",
    "tests/workflow/workflowCliTimeout.vj",
    "tests/workflow/workflowCliTry.vj",
    "include/vj/workflow_artifact_registry.h",
    "src/workflow/compiler/workflow_artifact_registry.cpp",
    "src/workflow/compiler/workflow_artifact_registry_runtime.cpp",
)


def files_under(roots: tuple[Path, ...]):
    for root in roots:
        if not root.exists():
            continue
        for path in sorted(root.rglob("*")):
            if path.is_file() and path.suffix in TEXT_SUFFIXES:
                yield path


def main() -> int:
    failures: list[str] = []
    call_hits = 0
    symbol_hits = 0

    for path in files_under(IMPLEMENTATION_ROOTS + FIXTURE_ROOTS):
        if path == Path(__file__).resolve():
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in RETIRED_CALL.finditer(text):
            failures.append(
                f"retired helper-call spelling at {path.relative_to(ROOT)}: "
                f"{match.group(0).strip()}"
            )
            call_hits += 1
        for symbol in RETIRED_SYMBOLS:
            if symbol in text:
                failures.append(f"retired recognizer symbol at {path.relative_to(ROOT)}: {symbol}")
                symbol_hits += 1

    for relative in RETIRED_PATHS:
        if (ROOT / relative).exists():
            failures.append(f"retired fixture/path exists: {relative}")

    if failures:
        print("workflow legacy path absence: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1

    print(
        "workflow legacy path absence: PASS "
        f"(0 retired call spellings, 0 recognizer symbols, "
        f"{len(RETIRED_PATHS)} retired paths absent)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
