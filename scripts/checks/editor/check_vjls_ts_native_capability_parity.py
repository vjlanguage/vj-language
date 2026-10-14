#!/usr/bin/env python3
"""Compare the advertised TS and native VJLS capability matrix.

Response parity is checked separately.  This gate owns the initialize
contract so a provider cannot be added to one backend, advertised only by one
backend, or silently lose a required provider shape.
"""

from __future__ import annotations

import sys
from pathlib import Path
from typing import Any

from check_vjls_ts_native_rich_parity import ROOT, run_server


REQUIRED_PROVIDERS = {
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
    "codeActionProvider": "code actions",
    "documentFormattingProvider": "formatting",
}

# The TypeScript compatibility server intentionally delegates formatting to
# the extension's separately configured vjfmt process.  It therefore does
# not advertise textDocument/formatting itself; the native server owns that
# LSP method in-process.  This is an ownership split, not a parity gap.
EXTENSION_DELEGATED_PROVIDERS = {"documentFormattingProvider": "vjfmt"}

REQUIRED_CODE_ACTION_KINDS = {
    "quickfix": "quick fix",
    "refactor.extract": "extract variable/function",
    "source.organizeImports": "source.organizeImports",
}


def result(responses: dict[int, dict[str, Any]]) -> dict[str, Any]:
    response = responses.get(1)
    if response is None:
        raise AssertionError("initialize response is missing")
    if "error" in response:
        raise AssertionError(f"initialize failed: {response['error']}")
    value = response.get("result", {}).get("capabilities")
    if not isinstance(value, dict):
        raise AssertionError(f"initialize capabilities are not an object: {value!r}")
    return value


def advertised(capabilities: dict[str, Any], key: str) -> bool:
    value = capabilities.get(key)
    if isinstance(value, dict):
        return bool(value)
    return value is True or (key == "textDocumentSync" and value not in (None, False, 0))


def check_provider_parity(
    native: dict[str, Any], typescript: dict[str, Any]
) -> list[str]:
    failures: list[str] = []
    for key, label in REQUIRED_PROVIDERS.items():
        native_has = advertised(native, key)
        typescript_has = advertised(typescript, key)
        if not native_has:
            failures.append(f"native capability missing: {label} ({key})")
        if key not in EXTENSION_DELEGATED_PROVIDERS and not typescript_has:
            failures.append(f"typescript capability missing: {label} ({key})")
        if key not in EXTENSION_DELEGATED_PROVIDERS and native_has != typescript_has:
            failures.append(
                f"TS/native capability mismatch: {key} "
                f"(native={native_has}, typescript={typescript_has})"
            )

    for key, label in REQUIRED_CODE_ACTION_KINDS.items():
        native_actions = native.get("codeActionProvider", {})
        typescript_actions = typescript.get("codeActionProvider", {})
        native_kinds = set(native_actions.get("codeActionKinds", [])) if isinstance(native_actions, dict) else set()
        typescript_kinds = set(typescript_actions.get("codeActionKinds", [])) if isinstance(typescript_actions, dict) else set()
        if key not in native_kinds:
            failures.append(f"native capability missing: {label} (codeActionKinds: {key})")
        if key not in typescript_kinds:
            failures.append(f"typescript capability missing: {label} (codeActionKinds: {key})")
        if (key in native_kinds) != (key in typescript_kinds):
            failures.append(f"TS/native code-action mismatch: {key}")

    native_completion = native.get("completionProvider", {})
    typescript_completion = typescript.get("completionProvider", {})
    if not isinstance(native_completion, dict) or native_completion.get("resolveProvider") is not True:
        failures.append("native capability missing: completion resolve")
    if not isinstance(typescript_completion, dict) or typescript_completion.get("resolveProvider") is not True:
        failures.append("typescript capability missing: completion resolve")
    return failures


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_vjls_ts_native_capability_parity.py <vjls>")

    messages = [
        {
            "jsonrpc": "2.0",
            "id": 1,
            "method": "initialize",
            "params": {
                "rootUri": Path(ROOT / "tests/lsp/corpus").as_uri(),
                "capabilities": {},
            },
        },
        {"jsonrpc": "2.0", "method": "initialized", "params": {}},
        {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    native = result(run_server([sys.argv[1], "--stdio"], ROOT, messages))
    typescript = result(
        run_server(["node", "server/dist/server.js", "--stdio"], ROOT / "vscode-vj", messages)
    )
    failures = check_provider_parity(native, typescript)
    extension_source = (ROOT / "vscode-vj/src/extension.ts").read_text(encoding="utf-8")
    server_source = (ROOT / "vscode-vj/server/src/server.ts").read_text(encoding="utf-8")
    for marker, source, owner in (
        ("format.vjfmtPath", extension_source, "extension configuration"),
        ("connection.onDocumentFormatting", server_source, "TS server"),
        ("formatTextWithVjfmt", server_source, "TS server"),
        ("resolveVjfmtPath", server_source, "TS server"),
    ):
        if marker not in source:
            failures.append(f"formatting delegation missing from {owner}: {marker}")
    if failures:
        print("vjls TS/native capability parity: FAIL", file=sys.stderr)
        for failure in failures:
            print(f"- {failure}", file=sys.stderr)
        return 1
    print(
        "vjls TS/native capability parity: PASS "
        "(22 shared providers; TS formatting delegated to configured vjfmt; "
        "3 code-action kinds)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
