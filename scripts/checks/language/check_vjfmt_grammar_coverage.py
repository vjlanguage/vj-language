#!/usr/bin/env python3
"""Check that every executable grammar rule reaches an owned formatter path.

The source-corpus gate proves behavior over maintained files.  This gate is a
structural companion: every grammar rule must be explicitly classified as a
direct AST owner or as a payload handled by one, and every owner must have a
formatter entry point.  A newly added rule therefore cannot silently bypass
formatter review.
"""

from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
GRAMMAR_HEADER = ROOT / "include/vj/vj_grammar.hpp"
AST_HEADER = ROOT / "include/vj/ast.hpp"
FORMATTER = ROOT / "src/format/formatter.cpp"


RULE_GROUPS: dict[str, set[str]] = {
    "program": {"RULE_PROGRAM"},
    "declaration": {
        "RULE_VAR_DECL", "RULE_VAR_DECL_NO_SEMI", "RULE_FUNC_DECL",
        "RULE_STRUCT_DECL", "RULE_ENUM_DECL", "RULE_TRAIT_DECL",
        "RULE_IMPL_DECL", "RULE_TYPE_ALIAS", "RULE_CONST_DECL",
        "RULE_IMPORT_DECL", "RULE_MODULE_DECL", "RULE_EXPORT_DECL",
        "RULE_MACRO_DECL",
    },
    "statement": {
        "RULE_STATEMENT", "RULE_IF_STMT", "RULE_WHILE_STMT", "RULE_FOR_STMT",
        "RULE_MATCH_STMT", "RULE_RETURN_STMT", "RULE_BREAK_STMT",
        "RULE_CONTINUE_STMT", "RULE_DEFER_STMT", "RULE_EXPR_STMT",
        "RULE_BLOCK", "RULE_COMPTIME_STMT", "RULE_TRY_STMT",
        "RULE_THROW_STMT", "RULE_EMPTY_STMT",
    },
    "expression": {
        "RULE_EXPR", "RULE_ASSIGN_EXPR", "RULE_LOGIC_OR", "RULE_LOGIC_AND",
        "RULE_EQUALITY", "RULE_COMPARISON", "RULE_BIT_OR", "RULE_BIT_XOR",
        "RULE_BIT_AND", "RULE_SHIFT", "RULE_ADDITIVE", "RULE_MULTIPLICATIVE",
        "RULE_UNARY", "RULE_POSTFIX", "RULE_PRIMARY", "RULE_LITERAL",
        "RULE_ARRAY_LITERAL", "RULE_TUPLE_LITERAL", "RULE_STRUCT_LITERAL",
        "RULE_OBJECT_LITERAL", "RULE_GROUPING_EXPR", "RULE_LAMBDA_EXPR",
        "RULE_INTERPOLATED_STRING", "RULE_MATCH_EXPR", "RULE_COMPTIME_EXPR",
        "RULE_MACRO_CALL",
    },
    "pattern": {
        "RULE_PATTERN", "RULE_PATTERN_PRIMARY", "RULE_TUPLE_PATTERN",
        "RULE_ARRAY_PATTERN", "RULE_STRUCT_PATTERN", "RULE_ENUM_PATTERN",
        "RULE_OR_PATTERN",
    },
    "type": {
        "RULE_TYPE", "RULE_TYPE_PRIMARY", "RULE_FUNC_TYPE", "RULE_ARRAY_TYPE",
        "RULE_POINTER_TYPE", "RULE_OPTIONAL_TYPE", "RULE_GENERIC_TYPE",
    },
    "payload": {
        "RULE_FOR_INIT", "RULE_MATCH_ARM", "RULE_PARAM_LIST", "RULE_PARAM",
        "RULE_GENERIC_PARAMS", "RULE_GENERIC_ARGS", "RULE_STRUCT_MEMBER",
        "RULE_STRUCT_FIELD", "RULE_ENUM_VARIANT", "RULE_TRAIT_ITEM",
        "RULE_IMPL_ITEM", "RULE_IDENTIFIER", "RULE_QUALIFIED_NAME",
        "RULE_VISIBILITY",
    },
}

OWNER_MARKERS = {
    "program": ("vj_formatter_format_ast_program",),
    "declaration": ("static void format_decl", "DECL_INTERFACE", "DECL_IMPL"),
    "statement": ("static void format_stmt", "STMT_TRY", "STMT_COMPTIME"),
    "expression": ("static void format_expr", "EXPR_MATCH", "EXPR_COMPTIME"),
    "pattern": ("static void format_pattern", "PATTERN_GUARD", "PATTERN_RANGE"),
    "type": ("static void format_type_expr", "AST_TYPE_APPLIED", "AST_TYPE_FUNCTION"),
    "payload": (
        "format_for_init",
        "ASTMatchArm",
        "param_count",
        "type_param_count",
        "field_count",
        "variant_count",
        "visibility.level",
    ),
}

WORKFLOW_CONTROL_MARKERS = {
    "AST_WORKFLOW_CONTROL_NONE",
    "AST_WORKFLOW_CONTROL_PARALLEL",
    "AST_WORKFLOW_CONTROL_JOIN",
    "AST_WORKFLOW_CONTROL_RETRY",
    "AST_WORKFLOW_CONTROL_TIMEOUT",
    "AST_WORKFLOW_CONTROL_CHOOSE",
    "AST_WORKFLOW_CONTROL_RACE",
    "AST_WORKFLOW_CONTROL_FOR_EACH",
    "AST_WORKFLOW_CONTROL_MAP",
    "AST_WORKFLOW_CONTROL_REDUCE",
    "AST_WORKFLOW_CONTROL_WAIT",
    "AST_WORKFLOW_CONTROL_COMPENSATE",
    "AST_WORKFLOW_CONTROL_ONCE",
    "AST_WORKFLOW_CONTROL_CANCEL",
    "AST_WORKFLOW_CONTROL_DELAY",
    "AST_WORKFLOW_CONTROL_TIMER",
    "AST_WORKFLOW_CONTROL_AWAIT_EVENT",
}


def enum_members(path: Path, enum_name: str, prefix: str) -> set[str]:
    text = path.read_text(encoding="utf-8")
    scoped_start = re.search(rf"\benum\s+class\s+{re.escape(enum_name)}\b", text)
    if scoped_start:
        opening = text.find("{", scoped_start.end())
        closing = text.find("};", opening)
        if opening < 0 or closing < 0:
            raise RuntimeError(f"cannot locate enum body for {enum_name} in {path}")
        body = text[opening + 1 : closing]
    else:
        end_marker = re.search(rf"\}}\s*{re.escape(enum_name)}\s*;", text)
        if not end_marker:
            raise RuntimeError(f"cannot locate {enum_name} in {path}")
        start = text.rfind("typedef enum", 0, end_marker.start())
        opening = text.find("{", start, end_marker.start())
        if start < 0 or opening < 0:
            raise RuntimeError(f"cannot locate enum body for {enum_name} in {path}")
        body = text[opening + 1 : end_marker.start()]
    return set(re.findall(rf"^\s*({re.escape(prefix)}[A-Z0-9_]+)\b", body, re.MULTILINE))

REPRESENTATIVE_FIXTURES = {
    "program": "tests/lsp/corpus/validModule.vj",
    "declaration": "tests/misc/testStructDeclarationNativeContract.vj",
    "statement": "tests/lsp/corpus/workflowControls.vj",
    "expression": "tests/misc/testExecutableOperatorMatrixContract.vj",
    "pattern": "tests/misc/testMatchNarrowingContract.vj",
    "type": "tests/misc/testGenericTypeCompositionContract.vj",
    "payload": "tests/misc/testGenericMultiArityClosureContract.vj",
}


def enum_rules() -> set[str]:
    text = GRAMMAR_HEADER.read_text(encoding="utf-8")
    body = text.split("} VJRuleID;", 1)[0]
    return set(re.findall(r"^\s*(RULE_[A-Z0-9_]+)\b", body, re.MULTILINE)) - {"RULE_COUNT"}


def run(command: list[str], cwd: Path = ROOT) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)


def check_fixture(vj: str, vjfmt: str, relative: str) -> str | None:
    source = ROOT / relative
    if not source.is_file():
        return f"missing representative fixture: {relative}"
    with tempfile.TemporaryDirectory(prefix="vjfmt-grammar-coverage-") as temp_dir:
        candidate = Path(temp_dir) / "fixture.vj"
        candidate.write_bytes(source.read_bytes())
        original = run([vj, "dump", "--ast-json", str(candidate)])
        if original.returncode != 0:
            return f"representative fixture does not parse: {relative}"
        formatted = run([vjfmt, str(candidate)])
        if formatted.returncode != 0:
            return f"representative fixture does not format: {relative}"
        first = candidate.read_bytes()
        after = run([vj, "dump", "--ast-json", str(candidate)])
        if after.returncode != 0 or after.stdout != original.stdout:
            return f"formatter changed representative AST: {relative}"
        second = run([vjfmt, str(candidate)])
        if second.returncode != 0 or candidate.read_bytes() != first:
            return f"representative fixture is not idempotent: {relative}"
    return None


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: check_vjfmt_grammar_coverage.py <vj> <vjfmt>")

    vj, vjfmt = sys.argv[1:]
    actual = enum_rules()
    classified = set().union(*RULE_GROUPS.values())
    failures: list[str] = []

    for rule in sorted(actual - classified):
        failures.append(f"unclassified grammar rule: {rule}")
    for rule in sorted(classified - actual):
        failures.append(f"stale formatter grammar mapping: {rule}")

    formatter_text = FORMATTER.read_text(encoding="utf-8")
    for group, markers in OWNER_MARKERS.items():
        for marker in markers:
            if marker not in formatter_text:
                failures.append(f"formatter owner missing for {group}: {marker}")
        fixture_failure = check_fixture(vj, vjfmt, REPRESENTATIVE_FIXTURES[group])
        if fixture_failure:
            failures.append(f"{group}: {fixture_failure}")

    workflow_controls = enum_members(AST_HEADER, "ASTWorkflowControlKind", "AST_WORKFLOW_CONTROL_")
    missing_workflow_controls = sorted(workflow_controls - WORKFLOW_CONTROL_MARKERS)
    stale_workflow_controls = sorted(WORKFLOW_CONTROL_MARKERS - workflow_controls)
    for control in missing_workflow_controls:
        failures.append(f"unclassified workflow control: {control}")
    for control in stale_workflow_controls:
        failures.append(f"stale workflow control mapping: {control}")
    for control in sorted(workflow_controls & WORKFLOW_CONTROL_MARKERS):
        if control not in formatter_text:
            failures.append(f"formatter owner missing for workflow control: {control}")

    if failures:
        print("vjfmt grammar coverage: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1

    print(
        "vjfmt grammar coverage: PASS "
        f"({len(actual)} grammar rules classified; "
        f"{len(RULE_GROUPS)} formatter owner paths and "
        f"{len(workflow_controls)} workflow controls verified)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
