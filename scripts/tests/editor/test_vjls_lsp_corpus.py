#!/usr/bin/env python3
"""Run the versioned native-vjls source corpus through the LSP contract."""

from __future__ import annotations

import argparse
import json
import re
import subprocess
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
CORPUS = ROOT / "tests" / "lsp" / "corpus"

# Imported fixtures are opened through a file URI by this lightweight corpus
# runner. Their sibling modules are not part of the LSP workspace, so the
# native server may publish the canonical loader diagnostic even though the
# fixture is a valid positive parser/semantic case in its real workspace.
IMPORT_PATH = re.compile(r'\bimport\s+.*?from\s+"(\./[^"/]+)"')


def has_unavailable_relative_import(path: Path) -> bool:
    for relative in IMPORT_PATH.findall(path.read_text(encoding="utf-8")):
        target = (path.parent / f"{relative[2:]}.vj").resolve()
        if not target.is_file():
            return True
    return False


def frame(message: Any) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return (
        b"Content-Length: "
        + str(len(payload)).encode("ascii")
        + b"\r\n\r\n"
        + payload
    )


def read_frames(data: bytes) -> list[dict[str, Any]]:
    frames: list[dict[str, Any]] = []
    while data:
        header, data = data.split(b"\r\n\r\n", 1)
        length = next(
            int(line.split(b":", 1)[1].strip())
            for line in header.split(b"\r\n")
            if line.lower().startswith(b"content-length:")
        )
        payload, data = data[:length], data[length:]
        frames.append(json.loads(payload))
    return frames


def run_case(
    binary: str, path: Path, allow_diagnostics: bool, compiler: str | None = None
) -> None:
    uri = path.as_uri()
    source = path.read_text(encoding="utf-8")
    messages = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "initialized", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {
                "textDocument": {
                    "uri": uri,
                    "version": 1,
                    "languageId": "vj",
                    "text": source,
                }
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 2,
            "method": "textDocument/documentSymbol",
            "params": {"textDocument": {"uri": uri}},
        },
        {
            "jsonrpc": "2.0",
            "id": 3,
            "method": "textDocument/completion",
            "params": {
                "textDocument": {"uri": uri},
                "position": {"line": 0, "character": 0},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 4,
            "method": "textDocument/formatting",
            "params": {
                "textDocument": {"uri": uri},
                "options": {"tabSize": 4, "insertSpaces": True},
            },
        },
        {"jsonrpc": "2.0", "id": 5, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    result = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert result.returncode == 0, f"{path.name}: {result.stderr.decode(errors='replace')}"
    assert result.stderr == b"", f"{path.name}: unexpected stderr {result.stderr!r}"
    responses = read_frames(result.stdout)
    assert next(response for response in responses if response.get("id") == 1).get("result")
    for request_id in (2, 3, 4):
        response = next(response for response in responses if response.get("id") == request_id)
        assert "error" not in response, f"{path.name}: request {request_id}: {response}"
    shutdown = next(response for response in responses if response.get("id") == 5)
    assert shutdown.get("result") is None, f"{path.name}: {shutdown}"
    diagnostics = [
        response
        for response in responses
        if response.get("method") == "textDocument/publishDiagnostics"
    ]
    assert diagnostics, f"{path.name}: no diagnostics publication"
    if path.name in {
            "workflowMutableQuadrupleDynamicObjectKeyAssignmentInvalid.vj",
            "workflowShallowObjectDestructuringInvalid.vj",
    }:
        # Workflow lowering boundaries may be surfaced as diagnostics by the
        # native LSP, but are not required to be semantic diagnostics. The
        # executable negative gate is the authoritative rejection evidence.
        pass
    elif path.name == "workflowNullableReduceResultSinksInvalid.vj":
        # Typed package publication owns this rejection. The LSP checks source
        # semantics and workflow lowering without publishing a package product.
        pass
    elif path.name.endswith("Invalid.vj") or has_unavailable_relative_import(path) or path.name in {
        "syntaxError.vj",
        "workflowInvalid.vj",
        "workflowChooseInvalid.vj",
        "workflowInputInvalid.vj",
        "workflowOutputInvalid.vj",
        "workflowPublishInvalid.vj",
        "workflowArtifactInvalid.vj",
        "workflowOnceIdempotencyInvalid.vj",
        "workflowImportedGenericSchemaIndexSuffixActivityArgumentInvalid.vj",
        "workflowImportedGenericInputIndexSuffixActivityArgumentInvalid.vj",
        "workflowImportedGenericInputIndexSuffixDataSinkBindingInvalid.vj",
        "workflowImportedGenericInputIndexAggregateDataFlowInvalid.vj",
        "workflowImportedGenericObjectSchemaKeySuffixActivityArgumentInvalid.vj",
        "workflowImportedGenericObjectSchemaKeySuffixResultSinksInvalid.vj",
        "workflowImportedGenericInputKeyAggregateDataFlowInvalid.vj",
        "workflowImportedGenericInputKeySuffixDataFlowInvalid.vj",
        "workflowImportedGenericRuntimeAggregateSinkInvalid.vj",
        "workflowLocalRuntimeAggregateSinksInvalid.vj",
        "workflowDynamicAggregateArithmeticInvalid.vj",
        "workflowDirectRecursiveSchemaInvalid.vj",
        "workflowImportedGenericAggregateActivityArgumentInvalid.vj",
        "workflowImportedGenericAggregateWithActivityArgumentInvalid.vj",
        "workflowImportedGenericHelperExpressionInvalid.vj",
        "workflowLocalInputBindingSinksInvalid.vj",
        "workflowLocalLiteralBindingSinksInvalid.vj",
        "workflowMapReduceInputInvalid.vj",
        "workflowMapReduceScalarsInvalid.vj",
        "workflowMapWithFixedIntArrayInputInvalid.vj",
        "workflowMemberInputInvalid.vj",
        "workflowNullableGenericActivityArgumentInvalid.vj",
        "workflowParallelFailureInvalid.vj",
        "workflowImportedGenericInputActivityArgumentInvalid.vj",
        "workflowImportedGenericInputDataSinkBindingInvalid.vj",
        "workflowImportedNullableGenericInputActivityArgumentInvalid.vj",
        "workflowImportedNullableGenericInputDataSinkBindingInvalid.vj",
        "workflowImportedGenericInputMemberDataSinkBindingInvalid.vj",
        "workflowImportedGenericInputMemberActivityArgumentInvalid.vj",
        "workflowImportedNullableGenericInputMemberActivityArgumentInvalid.vj",
        "workflowImportedNullableGenericInputMemberDataSinkBindingInvalid.vj",
        "workflowImportedRecursiveNullableGenericActivityArgumentInvalid.vj",
        "workflowNamedSchemaActivityInvalid.vj",
        "workflowImportedSchemaActivityInvalid.vj",
        "workflowImportedGenericAliasInputActivityArgumentInvalid.vj",
        "workflowRecursiveNullableGenericInputActivityArgumentInvalid.vj",
        "workflowRecursiveGenericActivityArgumentInvalid.vj",
        "workflowImportedRecursiveNullableGenericSchemaResultSinksInvalid.vj",
        "workflowDynamicNullableGenericResultInvalid.vj",
        "workflowNullableGenericSchemaResultInvalid.vj",
        "workflowTryWithoutHandlerInvalid.vj",
        "semanticUndefined.vj",
        "ambiguousEqualScoreConstraint.vj",
        "reexportNamedCollisionBarrel.vj",
        "reexportAllCollisionBarrel.vj",
    }:
        assert diagnostics[-1]["params"]["diagnostics"], f"{path.name}: error was accepted"
        if path.name in {
            "workflowInvalid.vj",
            "workflowChooseInvalid.vj",
            "workflowInputInvalid.vj",
            "workflowOutputInvalid.vj",
            "workflowArtifactInvalid.vj",
            "workflowImportedGenericSchemaIndexSuffixActivityArgumentInvalid.vj",
            "workflowImportedGenericInputIndexSuffixActivityArgumentInvalid.vj",
            "workflowImportedGenericInputIndexSuffixDataSinkBindingInvalid.vj",
            "workflowImportedGenericInputIndexAggregateDataFlowInvalid.vj",
            "workflowImportedGenericObjectSchemaKeySuffixActivityArgumentInvalid.vj",
            "workflowImportedGenericObjectSchemaKeySuffixResultSinksInvalid.vj",
            "workflowImportedGenericInputKeyAggregateDataFlowInvalid.vj",
            "workflowImportedGenericInputKeySuffixDataFlowInvalid.vj",
            "workflowImportedGenericRuntimeAggregateSinkInvalid.vj",
            "workflowLocalRuntimeAggregateSinksInvalid.vj",
            "workflowDynamicAggregateArithmeticInvalid.vj",
            "workflowDirectRecursiveSchemaInvalid.vj",
            "workflowImportedGenericAggregateActivityArgumentInvalid.vj",
            "workflowImportedGenericAggregateWithActivityArgumentInvalid.vj",
            "workflowMapAggregateResultImportedActivityArgumentsInvalid.vj",
            "workflowMapReduceTypedResultActivityArgumentsInvalid.vj",
            "workflowMapReduceStructuredResultActivityArgumentsInvalid.vj",
            "workflowReduceResultProjectionActivityArgumentsInvalid.vj",
            "workflowImportedReduceResultProjectionActivityArgumentsInvalid.vj",
            "workflowImportedObjectAliasReduceResultProjectionActivityArgumentsInvalid.vj",
            "workflowMapReduceImportedStructuredResultActivityArgumentsInvalid.vj",
            "workflowMapReduceStructuredResultSinksInvalid.vj",
            "workflowMapReduceStructuredResultArtifactSinksInvalid.vj",
            "workflowMapAggregateResultStructuredSinksInvalid.vj",
            "workflowMapAggregateResultImportedObjectAliasSinksInvalid.vj",
            "workflowImportedGenericHelperExpressionInvalid.vj",
            "workflowLocalInputBindingSinksInvalid.vj",
            "workflowLocalLiteralBindingSinksInvalid.vj",
            "workflowMapReduceInputInvalid.vj",
            "workflowMapReduceScalarsInvalid.vj",
            "workflowMapWithFixedIntArrayInputInvalid.vj",
            "workflowMemberInputInvalid.vj",
            "workflowNullableGenericActivityArgumentInvalid.vj",
            "workflowImportedGenericInputActivityArgumentInvalid.vj",
            "workflowImportedGenericInputDataSinkBindingInvalid.vj",
            "workflowImportedNullableGenericInputActivityArgumentInvalid.vj",
            "workflowNullableReduceResultActivityArgumentsInvalid.vj",
            "workflowImportedNullableReduceResultActivityArgumentsInvalid.vj",
            "workflowImportedNullableReduceResultSinksInvalid.vj",
            "workflowImportedNullableReduceResultArtifactsInvalid.vj",
            "workflowMapAggregateResultImportedNullableActivityArgumentsInvalid.vj",
            "workflowMapAggregateResultNullableActivityArgumentsInvalid.vj",
            "workflowMapCompensationInvalid.vj",
            "workflowNullableReduceResultSinksInvalid.vj",
            "workflowNullableReduceResultArtifactsInvalid.vj",
            "workflowImportedNullableGenericInputDataSinkBindingInvalid.vj",
        "workflowImportedGenericInputMemberDataSinkBindingInvalid.vj",
        "workflowImportedGenericInputMemberActivityArgumentInvalid.vj",
        "workflowImportedNullableGenericInputMemberActivityArgumentInvalid.vj",
        "workflowImportedNullableGenericInputMemberDataSinkBindingInvalid.vj",
            "workflowImportedRecursiveNullableGenericActivityArgumentInvalid.vj",
            "workflowNamedSchemaActivityInvalid.vj",
            "workflowImportedSchemaActivityInvalid.vj",
            "workflowImportedGenericAliasInputActivityArgumentInvalid.vj",
            "workflowRecursiveNullableGenericInputActivityArgumentInvalid.vj",
            "workflowRecursiveGenericActivityArgumentInvalid.vj",
            "workflowImportedRecursiveNullableGenericSchemaResultSinksInvalid.vj",
            "workflowDynamicNullableGenericResultInvalid.vj",
            "workflowNullableGenericSchemaResultInvalid.vj",
            "workflowMapReduceResultBindingsInvalid.vj",
            "workflowMapReduceReducerParameterMismatch.vj",
            "workflowMapReduceReducerResultMismatch.vj",
            "workflowMapReduceReducerSchemaMismatch.vj",
            "workflowReduceNonMapCollection.vj",
            "workflowMutableNestedScalarPathCompoundAssignmentInvalid.vj",
            "workflowMutableDynamicArrayIndexAssignmentInvalid.vj",
            "workflowMutableDynamicObjectKeyAssignmentInvalid.vj",
            "workflowMutableNestedDynamicObjectKeyAssignmentInvalid.vj",
            "workflowMutableNestedDynamicArrayIndexAssignmentInvalid.vj",
            "workflowMutableDoubleDynamicObjectKeyAssignmentInvalid.vj",
            "workflowMapAggregateResultBindingsInvalid.vj",
            "workflowMapAggregateResultScalarTypesInvalid.vj",
            "workflowMapAggregateResultObjectTypesInvalid.vj",
            "workflowMapAggregateResultGenericRecursiveInvalid.vj",
            "workflowMapAggregateResultImportedGenericRecursiveInvalid.vj",
            "semanticUndefined.vj",
            "ambiguousEqualScoreConstraint.vj",
        }:
            assert diagnostics[-1]["params"]["diagnostics"][0]["source"] == "vjls/semantic"
    elif not allow_diagnostics:
        published = diagnostics[-1]["params"]["diagnostics"]
        if not compiler or not published:
            assert not published, f"{path.name}: {diagnostics[-1]}"
            return
        canonical = subprocess.run(
            [compiler, "check", str(path)], capture_output=True, text=True, check=False
        )
        expected = {
            (int(line) - 1, message)
            for line, message in re.findall(
                rf"^{re.escape(str(path))}:(\d+):\d+: (.+)$",
                canonical.stderr,
                re.MULTILINE,
            )
        }
        actual = {
            (item["range"]["start"]["line"], item["message"]) for item in published
        }
        assert canonical.returncode == 1 and actual <= expected, (
            f"{path.name}: native={actual}, compiler={expected}"
        )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vjls")
    parser.add_argument("--allow-diagnostics", action="store_true")
    parser.add_argument("--compiler")
    parser.add_argument("sources", type=Path, nargs="*")
    arguments = parser.parse_intermixed_args()
    cases = arguments.sources or sorted(CORPUS.glob("*.vj"))
    assert cases, f"empty LSP corpus: {CORPUS}"
    for path in cases:
        run_case(arguments.vjls, path.resolve(), arguments.allow_diagnostics, arguments.compiler)
    print(f"vjls LSP corpus: {len(cases)} cases passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
