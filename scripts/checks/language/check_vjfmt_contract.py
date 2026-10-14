#!/usr/bin/env python3
"""Run the source-level vjfmt acceptance gate over the canonical VJ corpus."""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

# These are intentionally valid, maintained fixtures. Invalid fixtures and
# historical repros belong to parser/diagnostic gates, not formatter acceptance.
FIXTURES = (
    "tests/lsp/corpus/validModule.vj",
    "tests/lsp/corpus/workflowControls.vj",
    "tests/lsp/corpus/workflowComposition.vj",
    "tests/lsp/corpus/workflowChoose.vj",
    "tests/lsp/corpus/workflowChooseMutableObjectMember.vj",
    "tests/lsp/corpus/workflowRetrySource.vj",
    "tests/lsp/corpus/workflowRetryOnce.vj",
    "tests/lsp/corpus/workflowDynamicAggregateEqualityWithActivityLocal.vj",
    "tests/lsp/corpus/workflowDynamicAggregateInequality.vj",
    "tests/lsp/corpus/workflowDynamicAggregateInequalityWithActivityLocal.vj",
    "tests/lsp/corpus/workflowDynamicAggregateTernaryWithActivityLocal.vj",
    "tests/lsp/corpus/workflowDynamicNullableGenericResult.vj",
    "tests/lsp/corpus/workflowNullableGenericSchemaResult.vj",
    "tests/lsp/corpus/workflowFloatAdditionOutput.vj",
    "tests/lsp/corpus/workflowSchemaResultWithMixedAdditionOutput.vj",
    "tests/lsp/corpus/workflowSchemaResultWithMixedSubtractionOutput.vj",
    "tests/lsp/corpus/workflowSchemaResultWithMixedMultiplicationOutput.vj",
    "tests/lsp/corpus/workflowSchemaResultWithMixedDivisionOutput.vj",
    "tests/lsp/corpus/workflowSchemaResultWithMixedModuloOutput.vj",
    "tests/lsp/corpus/workflowMutableQuadrupleDynamicObjectKeyAssignment.vj",
    "tests/lsp/corpus/workflowFloatSubtractionOutput.vj",
    "tests/lsp/corpus/workflowFloatMultiplicationOutput.vj",
    "tests/lsp/corpus/workflowFloatDivisionOutput.vj",
    "tests/lsp/corpus/workflowFloatModuloOutput.vj",
    "tests/lsp/corpus/workflowTrySuspension.vj",
    "tests/misc/testArrayLiteralCompositionContract.vj",
    "tests/misc/testExplicitGenericCallClosureContract.vj",
    "tests/misc/testComptimeClosureValueContract.vj",
    "tests/misc/testNestedModuleContract.vj",
    "tests/misc/testIncrementDecrementContract.vj",
    "tests/bugs/testTupleLiteral.vj",
    "tests/misc/testObjectLiteralCompositionContract.vj",
    "tests/misc/testMatchOrLoweringContract.vj",
    "tests/misc/testMatchGuardLoweringContract.vj",
    "tests/misc/testTryCatch.vj",
    "tests/misc/testTypedCatchComposedTypeExprContract.vj",
    "tests/misc/testGenericTypeCompositionContract.vj",
    "tests/misc/testFunctionTypeCompositionContract.vj",
    "tests/bugs/testArrayDestructuringAssignment.vj",
    "tests/misc/testLambdaExpressionNativeContract.vj",
    "tests/misc/testComptimeExpressionContract.vj",
    "tests/misc/testEnumVariantGrammarContract.vj",
    "tests/misc/testInterface.vj",
    "tests/misc/testStructDeclarationNativeContract.vj",
    "tests/misc/testInterfaceDeclarationNativeContract.vj",
    "tests/misc/testImportBindingContract.vj",
    "tests/misc/testGenericFunctionDefaultContract.vj",
    "tests/misc/testGenericMultiArityClosureContract.vj",
    "tests/misc/testGenericHeterogeneousClosureContract.vj",
    "tests/misc/testObjectLiteralSpreadContract.vj",
    "tests/misc/testArrayLiteralSpreadContract.vj",
    "tests/misc/testTryCatchAnyValueContract.vj",
    "tests/misc/testTypedCatchChainContract.vj",
    "tests/misc/testMatchNarrowingContract.vj",
    "tests/misc/testMatchRangeLoweringContract.vj",
    "tests/misc/testOperatorOverloadContract.vj",
    "tests/misc/testFunctionTypeCallbackNativeContract.vj",
    "tests/misc/testMacroDeclarationNativeContract.vj",
    "tests/misc/testLanguageMacroHygieneContract.vj",
    "tests/misc/testMacroCallExpressionNativeContract.vj",
    "tests/misc/testDeferControlFlowContract.vj",
    "tests/misc/testDeferStatementNativeContract.vj",
    "tests/misc/testForStatementNativeContract.vj",
    "tests/misc/testForLoopContract.vj",
    "tests/misc/testRangePatternNativeContract.vj",
    "tests/misc/testGuardPatternNativeContract.vj",
    "tests/misc/testExplicitGenericCallContract.vj",
    "tests/misc/testComposedObjectLiteralContract.vj",
    "tests/misc/testComptimeGenericAggregateContract.vj",
    "tests/lsp/corpus/structMembers.vj",
    "tests/lsp/corpus/nestedScopes.vj",
    "tests/lsp/corpus/importedModule.vj",
    "tests/parser/fixtures/task042FormatterRoundtrip.vj",
    "tests/misc/testEmptyStatementNativeContract.vj",
    "tests/misc/testCanonicalDestructuringAssignmentContract.vj",
    "tests/misc/testFormatterDestructuringComments.vj",
    "tests/misc/testFormatterGrammarCompositionAudit.vj",
    "tests/misc/testFormatterMatchStatementRoundtrip.vj",
    "tests/misc/testTopLevelEmptyForParserContract.vj",
    "tests/misc/testPromiseThenCatchFinally.vj",
    "tests/misc/testAsyncAwaitNodejsSemantics.vj",
    "tests/misc/testAsyncAwaitControlFlow.vj",
    "tests/misc/testNamedTypePatternContract.vj",
    "tests/misc/testNamedTypePatternUnionContract.vj",
    "tests/misc/testGenericEnumVariantMatchContract.vj",
    "tests/misc/testNestedGenericEnumPatternContract.vj",
    "tests/misc/testReexportedGenericAliasImplNativeContract.vj",
    "tests/bugs/testLiteralContract.vj",
    "tests/lsp/corpus/matchPatternInlay.vj",
)


def fail(message: str, details: str = "") -> None:
    print(f"vjfmt contract: FAIL: {message}", file=sys.stderr)
    if details:
        print(details, file=sys.stderr)
    raise SystemExit(1)


def run(command: list[str], *, cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: check_vjfmt_contract.py <vj> <vjfmt>")

    vj, vjfmt = sys.argv[1:]
    missing = [fixture for fixture in FIXTURES if not (ROOT / fixture).is_file()]
    if missing:
        fail("canonical fixture is missing", "\n".join(missing))

    with tempfile.TemporaryDirectory(prefix="vjfmt-contract-") as temp_dir:
        temp_root = Path(temp_dir)
        for index, fixture in enumerate(FIXTURES, start=1):
            source = ROOT / fixture
            candidate = temp_root / f"fixture-{index}.vj"
            shutil.copyfile(source, candidate)

            original_ast = run([vj, "dump", "--ast-json", str(candidate)], cwd=ROOT)
            if original_ast.returncode != 0:
                fail(f"source fixture does not parse for {fixture}", original_ast.stderr)

            formatted = run([vjfmt, str(candidate)], cwd=ROOT)
            if formatted.returncode != 0:
                fail(f"formatting failed for {fixture}", formatted.stderr)

            output = candidate.read_text(encoding="utf-8")
            if "/* unsupported " in output:
                fail(f"formatter emitted an unsupported node for {fixture}")
            if re.search(r"\bfor\s*\([^\n)]*\n", output):
                fail(f"formatter split a C-style for header across lines for {fixture}")

            check = run([vjfmt, "--check", str(candidate)], cwd=ROOT)
            if check.returncode != 0:
                fail(f"formatter is not idempotent after one pass for {fixture}", check.stderr)

            parsed = run([vj, "dump", "--ast", str(candidate)], cwd=ROOT)
            if parsed.returncode != 0:
                fail(f"formatted output does not parse for {fixture}", parsed.stderr)

            formatted_ast = run([vj, "dump", "--ast-json", str(candidate)], cwd=ROOT)
            if formatted_ast.returncode != 0:
                fail(f"formatted output has no AST JSON for {fixture}", formatted_ast.stderr)
            if formatted_ast.stdout != original_ast.stdout:
                fail(f"formatter changed the AST for {fixture}")

            first_pass = output
            second = run([vjfmt, str(candidate)], cwd=ROOT)
            if second.returncode != 0:
                fail(f"second formatting pass failed for {fixture}", second.stderr)
            if candidate.read_text(encoding="utf-8") != first_pass:
                fail(f"formatter is not stable after two passes for {fixture}")

    print(f"vjfmt contract: PASS ({len(FIXTURES)} canonical fixtures)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
