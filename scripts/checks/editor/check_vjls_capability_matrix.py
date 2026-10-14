#!/usr/bin/env python3
"""Enforce the TypeScript/native VJLS capability parity contract."""

from __future__ import annotations

import json
import subprocess
import sys
from typing import Any


def frame(message: dict[str, Any]) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return b"Content-Length: " + str(len(payload)).encode("ascii") + b"\r\n\r\n" + payload


def read_frames(data: bytes) -> list[dict[str, Any]]:
    result: list[dict[str, Any]] = []
    while data:
        header, data = data.split(b"\r\n\r\n", 1)
        length = next(
            int(line.split(b":", 1)[1].strip())
            for line in header.split(b"\r\n")
            if line.lower().startswith(b"content-length:")
        )
        payload, data = data[:length], data[length:]
        result.append(json.loads(payload))
    return result


def capability_failures(capabilities: dict[str, Any]) -> list[str]:
    failures: list[str] = []

    required_true = {
        "textDocumentSync": "diagnostics/synchronization",
        "documentSymbolProvider": "document symbols",
        "completionProvider": "completion",
        "hoverProvider": "hover",
        "definitionProvider": "definition",
        "referencesProvider": "references",
        "typeDefinitionProvider": "type definition",
        "implementationProvider": "implementation",
        "renameProvider": "rename",
        "workspaceSymbolProvider": "workspace symbol",
        "foldingRangeProvider": "folding",
        "semanticTokensProvider": "semantic highlighting",
        "selectionRangeProvider": "selection ranges",
        "signatureHelpProvider": "signature help",
        "callHierarchyProvider": "call hierarchy",
        "documentHighlightProvider": "document highlight",
        "documentLinkProvider": "document links",
        "linkedEditingRangeProvider": "linked editing",
        "inlayHintProvider": "inlay hints",
        "typeHierarchyProvider": "type hierarchy",
        "codeLensProvider": "code lens",
        "documentFormattingProvider": "formatting",
    }
    for key, label in required_true.items():
        if not capabilities.get(key):
            failures.append(f"native capability missing: {label} ({key})")

    completion = capabilities.get("completionProvider")
    if not isinstance(completion, dict) or completion.get("resolveProvider") is not True:
        failures.append("native capability missing: completion resolve (completionProvider.resolveProvider)")

    code_actions = capabilities.get("codeActionProvider")
    required_code_action_kinds = {"quickfix", "refactor.extract", "source.organizeImports"}
    if not isinstance(code_actions, dict):
        failures.append("native capability missing: code actions (codeActionProvider)")
    else:
        advertised = set(code_actions.get("codeActionKinds", []))
        for kind in sorted(required_code_action_kinds - advertised):
            label = {
                "quickfix": "quick fix",
                "refactor.extract": "extract variable/function",
                "source.organizeImports": "source.organizeImports",
            }[kind]
            failures.append(f"native capability missing: {label} (codeActionKinds: {kind})")
    return failures


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_vjls_capability_matrix.py <vjls>")
    process = subprocess.run(
        [sys.argv[1], "--stdio"],
        input=b"".join(
            frame(message)
            for message in (
                {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
                {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
                {"jsonrpc": "2.0", "method": "exit"},
            )
        ),
        capture_output=True,
        check=False,
    )
    if process.returncode != 0:
        raise SystemExit(process.stderr.decode("utf-8", errors="replace"))
    if process.stderr:
        raise SystemExit(process.stderr.decode("utf-8", errors="replace"))
    responses = read_frames(process.stdout)
    initialize = next(response for response in responses if response.get("id") == 1)
    if "error" in initialize:
        raise SystemExit(f"initialize failed: {initialize['error']}")
    capabilities = initialize["result"]["capabilities"]
    failures = capability_failures(capabilities)
    if failures:
        print("vjls capability parity: FAIL", file=sys.stderr)
        print("\n".join(f"- {failure}" for failure in failures), file=sys.stderr)
        return 1
    print("vjls capability parity: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
