#!/usr/bin/env python3
"""Verify the accepted native workflow control ownership chain.

This is deliberately a structural gate, not a corpus substitute.  The gate
keeps the accepted contextual heads aligned with the single LL(*) parser,
workflow AST, formatter, native lowering, and Workflow IR.  Planned heads are
not included: listing a word in the grammar's contextual-head inventory does
not make it an implemented control.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
PARSER = ROOT / "src/parser/llstar_parser.cpp"
AST = ROOT / "include/vj/ast.hpp"
FORMATTER = ROOT / "src/format/formatter.cpp"
LOWERER = ROOT / "src/workflow/compiler/workflow_compiler.cpp"
IR = ROOT / "include/vj/workflow.hpp"
SPEC = ROOT / "docs/design/vj-workflow-language-grammar-specification-2026-08-07.md"


# These are the controls that currently have a native AST owner. The list is
# intentionally separate from the larger contextual-head proposal in the
# grammar specification; only controls with a real parser, formatter,
# lowering, and Workflow IR owner belong here.
CONTROLS = {
    "parallel": {
        "ast": "AST_WORKFLOW_CONTROL_PARALLEL",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_PARALLEL",
        "lower": "lower_native_branching",
        "ir": "VJ_WORKFLOW_OPERATION_PARALLEL",
    },
    "join": {
        "ast": "AST_WORKFLOW_CONTROL_JOIN",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_JOIN",
        "lower": "lower_native_branching",
        "ir": "VJ_WORKFLOW_OPERATION_JOIN",
    },
    "retry": {
        "ast": "AST_WORKFLOW_CONTROL_RETRY",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_RETRY",
        "lower": "lower_native_retry",
        "ir": "VJ_WORKFLOW_OPERATION_RETRY",
    },
    "timeout": {
        "ast": "AST_WORKFLOW_CONTROL_TIMEOUT",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_TIMEOUT",
        "lower": "lower_native_timeout",
        "ir": "VJ_WORKFLOW_OPERATION_TIMEOUT",
    },
    "wait": {
        "ast": "AST_WORKFLOW_CONTROL_WAIT",
        "parser": "llstar_starts_workflow_wait",
        "formatter": "AST_WORKFLOW_CONTROL_WAIT",
        "lower": "lower_native_wait",
        "ir": "VJ_WORKFLOW_OPERATION_WAIT",
    },
    "cancel": {
        "ast": "AST_WORKFLOW_CONTROL_CANCEL",
        "parser": "llstar_starts_workflow_cancel",
        "formatter": "AST_WORKFLOW_CONTROL_CANCEL",
        "lower": "lower_native_cancel",
        "ir": "VJ_WORKFLOW_OPERATION_CANCEL",
    },
    "choose": {
        "ast": "AST_WORKFLOW_CONTROL_CHOOSE",
        "parser": "llstar_starts_workflow_choose",
        "formatter": "AST_WORKFLOW_CONTROL_CHOOSE",
        "lower": "lower_native_choose",
        "ir": "VJ_WORKFLOW_OPERATION_CHOOSE",
    },
    "race": {
        "ast": "AST_WORKFLOW_CONTROL_RACE",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_RACE",
        "lower": "lower_native_branching",
        "ir": "VJ_WORKFLOW_OPERATION_RACE",
    },
    "foreach": {
        "ast": "AST_WORKFLOW_CONTROL_FOR_EACH",
        "parser": "llstar_starts_workflow_fanout",
        "formatter": "AST_WORKFLOW_CONTROL_FOR_EACH",
        "lower": "lower_native_for_each",
        "ir": "VJ_WORKFLOW_OPERATION_FOR_EACH",
    },
    "parallelFor": {
        "ast": "AST_WORKFLOW_CONTROL_FOR_EACH",
        "parser": "llstar_starts_workflow_fanout",
        "formatter": "AST_WORKFLOW_CONTROL_FOR_EACH",
        "lower": "lower_native_for_each",
        "ir": "VJ_WORKFLOW_OPERATION_FOR_EACH",
    },
    "map": {
        "ast": "AST_WORKFLOW_CONTROL_MAP",
        "parser": "llstar_starts_workflow_fanout",
        "formatter": "AST_WORKFLOW_CONTROL_MAP",
        "lower": "lower_native_map",
        "ir": "VJ_WORKFLOW_OPERATION_MAP",
    },
    "reduce": {
        "ast": "AST_WORKFLOW_CONTROL_REDUCE",
        "parser": "llstar_starts_workflow_reduce",
        "formatter": "AST_WORKFLOW_CONTROL_REDUCE",
        "lower": "lower_native_reduce",
        "ir": "VJ_WORKFLOW_OPERATION_REDUCE",
    },
    "compensate": {
        "ast": "AST_WORKFLOW_CONTROL_COMPENSATE",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_COMPENSATE",
        "lower": "lower_native_compensation",
        # Compensation is represented as a child block owned by the effect;
        # it intentionally has no standalone Workflow IR operation kind.
        "ir": None,
    },
    "once": {
        "ast": "AST_WORKFLOW_CONTROL_ONCE",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_ONCE",
        "lower": "lower_native_once",
        "ir": "VJ_WORKFLOW_OPERATION_ONCE",
    },
    "delay": {
        "ast": "AST_WORKFLOW_CONTROL_DELAY",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_DELAY",
        "lower": "lower_native_delay_timer",
        "ir": "VJ_WORKFLOW_OPERATION_DELAY",
    },
    "timer": {
        "ast": "AST_WORKFLOW_CONTROL_TIMER",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_TIMER",
        "lower": "lower_native_delay_timer",
        "ir": "VJ_WORKFLOW_OPERATION_TIMER",
    },
    "awaitEvent": {
        "ast": "AST_WORKFLOW_CONTROL_AWAIT_EVENT",
        "parser": "llstar_starts_workflow_control",
        "formatter": "AST_WORKFLOW_CONTROL_AWAIT_EVENT",
        "lower": "lower_native_await_event",
        "ir": "VJ_WORKFLOW_OPERATION_AWAIT_EVENT",
    },
}


def enum_members(text: str) -> set[str]:
    match = re.search(
        r"enum\s+class\s+ASTWorkflowControlKind\s*:\s*[^{}]+\{(?P<body>.*?)\}",
        text,
        re.S,
    )
    if not match:
        match = re.search(
            r"typedef\s+enum\s*\{(?P<body>.*?)\}\s*ASTWorkflowControlKind\s*;",
            text,
            re.S,
        )
    if not match:
        raise RuntimeError("ASTWorkflowControlKind was not found")
    return set(re.findall(r"\b(AST_WORKFLOW_CONTROL_[A-Z0-9_]+)\b", match.group("body")))


def main() -> int:
    parser = PARSER.read_text(encoding="utf-8")
    ast = AST.read_text(encoding="utf-8")
    formatter = FORMATTER.read_text(encoding="utf-8")
    lowerer = LOWERER.read_text(encoding="utf-8")
    ir = IR.read_text(encoding="utf-8")
    spec = SPEC.read_text(encoding="utf-8")
    failures: list[str] = []

    expected_ast = {entry["ast"] for entry in CONTROLS.values()}
    actual_ast = enum_members(ast) - {"AST_WORKFLOW_CONTROL_NONE"}
    for marker in sorted(expected_ast - actual_ast):
        failures.append(f"AST owner missing: {marker}")
    for marker in sorted(actual_ast - expected_ast):
        failures.append(f"unmapped AST workflow control: {marker}")

    dispatcher = parser[parser.find("static ASTNode* llstar_parse_statement_rule_direct") :]
    for name, entry in CONTROLS.items():
        for label, source, marker in (
            ("parser", parser, entry["parser"]),
            ("formatter", formatter, entry["formatter"]),
            ("lowering", lowerer, entry["lower"]),
        ):
            if marker not in source:
                failures.append(f"{name}: {label} owner missing: {marker}")
        if entry["parser"] not in dispatcher:
            failures.append(f"{name}: parser dispatcher does not call {entry['parser']}")
        if entry["ast"] not in formatter:
            failures.append(f"{name}: formatter does not branch on {entry['ast']}")
        if entry["ast"] not in lowerer:
            failures.append(f"{name}: native lowering does not inspect {entry['ast']}")
        if entry["ir"] is not None and entry["ir"] not in ir:
            failures.append(f"{name}: Workflow IR kind missing: {entry['ir']}")
        if name not in spec:
            failures.append(f"{name}: absent from canonical grammar specification")

    # The compiler/parser path must not contain the retired helper-call
    # spelling. Internal C++ symbols such as workflow_control remain valid;
    # only the old member-call form is forbidden here.
    retired = re.compile(r"\bworkflow\.(?:parallel|join|retry|timeout|wait|choose|race|foreach|parallelFor|map|reduce|compensate|once|cancel)\b")
    for path, source in ((PARSER, parser), (LOWERER, lowerer)):
        if retired.search(source):
            failures.append(f"retired helper-call spelling found in {path.relative_to(ROOT)}")

    if failures:
        print("workflow native grammar inventory: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1

    print(
        "workflow native grammar inventory: PASS "
        f"({len(CONTROLS)} accepted heads, {len(expected_ast)} AST owners, "
        "single LL(*) dispatcher, native lowering, and Workflow IR ownership verified)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
