#!/usr/bin/env python3
"""Exercise cross-family VJ grammar combinations through the real formatter.

The source-corpus gate proves each maintained file independently.  This gate
deliberately merges orthogonal, maintained fixtures into one translation unit
so nested declarations, expressions, patterns, types, modules, macros, and
workflow/control-flow nodes share a single AST.  It is a finite regression
matrix, not a claim that an infinite grammar product has been exhaustively
enumerated.
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

COMBINATIONS = {
    "declarations-types-patterns": (
        "tests/misc/testFormatterGrammarCompositionAudit.vj",
        "tests/misc/testGenericTypeCompositionContract.vj",
        "tests/misc/testMatchNarrowingContract.vj",
    ),
    "workflow-async-exceptions": (
        "tests/lsp/corpus/workflowComposition.vj",
        "tests/misc/testAsyncAwaitControlFlow.vj",
        "tests/misc/testTryCatch.vj",
        "tests/misc/testDeferControlFlowContract.vj",
    ),
    "generic-enum-patterns": (
        "tests/misc/testNestedGenericEnumPatternContract.vj",
        "tests/misc/testGenericEnumVariantMatchContract.vj",
        "tests/misc/testRangePatternNativeContract.vj",
        "tests/misc/testGuardPatternNativeContract.vj",
    ),
    "modules-imports-expressions": (
        "tests/misc/testFormatterGrammarCompositionAudit.vj",
        "tests/misc/testImportBindingContract.vj",
        "tests/misc/testObjectLiteralSpreadContract.vj",
        "tests/misc/testArrayLiteralSpreadContract.vj",
        "tests/misc/testExplicitGenericCallClosureContract.vj",
    ),
    "interfaces-impl-functions": (
        "tests/misc/testInterfaceDeclarationNativeContract.vj",
        "tests/misc/testStructDeclarationNativeContract.vj",
        "tests/misc/testFunctionTypeCompositionContract.vj",
        "tests/misc/testLambdaExpressionNativeContract.vj",
    ),
}


def fail(message: str) -> None:
    print(f"vjfmt grammar combinations: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def run(command: list[str]) -> subprocess.CompletedProcess[str]:
    try:
        return subprocess.run(
            command,
            cwd=ROOT,
            text=True,
            capture_output=True,
            timeout=30,
            check=False,
        )
    except subprocess.TimeoutExpired:
        fail(f"command timed out: {' '.join(command)}")


def comments(source: str) -> list[str]:
    """Extract lexical comments without treating comment-like literals as comments."""

    result: list[str] = []
    index = 0
    while index < len(source):
        character = source[index]
        if character in {'"', "'", "`"}:
            quote = character
            index += 1
            while index < len(source):
                if source[index] == "\\":
                    index += 2
                    continue
                if source[index] == quote:
                    index += 1
                    break
                index += 1
            continue
        if source.startswith("//", index):
            end = source.find("\n", index)
            end = len(source) if end < 0 else end
            result.append(source[index:end])
            index = end
            continue
        if source.startswith("/*", index):
            end = source.find("*/", index + 2)
            if end < 0:
                fail("unterminated block comment in combination fixture")
            end += 2
            result.append(source[index:end])
            index = end
            continue
        index += 1
    return result


def check_combination(name: str, fixtures: tuple[str, ...], vj: str, vjfmt: str) -> None:
    missing = [fixture for fixture in fixtures if not (ROOT / fixture).is_file()]
    if missing:
        fail(f"{name}: missing fixture(s): {', '.join(missing)}")

    source = "\n\n".join((ROOT / fixture).read_text(encoding="utf-8") for fixture in fixtures)
    with tempfile.TemporaryDirectory(prefix=f"vjfmt-combination-{name}-") as temp_dir:
        candidate = Path(temp_dir) / f"{name}.vj"
        candidate.write_text(source, encoding="utf-8")
        before_comments = comments(source)
        before_ast = run([vj, "dump", "--ast-json", str(candidate)])
        if before_ast.returncode != 0:
            fail(f"{name}: merged source does not parse\n{before_ast.stderr}")

        formatted = run([vjfmt, str(candidate)])
        if formatted.returncode != 0:
            fail(f"{name}: formatting failed\n{formatted.stderr}")
        output = candidate.read_text(encoding="utf-8")
        if "/* unsupported " in output:
            fail(f"{name}: formatter emitted an unsupported node")
        if comments(output) != before_comments:
            fail(f"{name}: formatter changed the lexical comment sequence")

        after_ast = run([vj, "dump", "--ast-json", str(candidate)])
        if after_ast.returncode != 0:
            fail(f"{name}: formatted source does not parse\n{after_ast.stderr}")
        if after_ast.stdout != before_ast.stdout:
            fail(f"{name}: formatter changed the AST")

        first_pass = output
        second = run([vjfmt, str(candidate)])
        if second.returncode != 0 or candidate.read_text(encoding="utf-8") != first_pass:
            fail(f"{name}: formatter is not idempotent")

        checked = run([vjfmt, "--check", str(candidate)])
        if checked.returncode != 0:
            fail(f"{name}: formatted output fails --check\n{checked.stderr}")


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: check_vjfmt_grammar_combinations.py <vj> <vjfmt>")
    vj, vjfmt = sys.argv[1:]
    for name, fixtures in COMBINATIONS.items():
        check_combination(name, fixtures, vj, vjfmt)
    fixture_count = sum(len(fixtures) for fixtures in COMBINATIONS.values())
    print(
        "vjfmt grammar combinations: PASS "
        f"({len(COMBINATIONS)} merged AST cases, {fixture_count} fixture uses)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
