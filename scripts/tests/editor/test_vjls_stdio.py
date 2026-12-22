#!/usr/bin/env python3
"""Phase-A stdio contract test for the native VJ language server."""

from __future__ import annotations

import json
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]


def workflow_ir_abi_version() -> int:
    header = (ROOT / "include/vj/workflow.hpp").read_text(encoding="utf-8")
    match = re.search(r"#define VJ_WORKFLOW_IR_ABI_VERSION (\d+)u", header)
    if match is None:
        raise AssertionError("missing VJ_WORKFLOW_IR_ABI_VERSION")
    return int(match.group(1))


def frame(message: Any) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return b"Content-Length: " + str(len(payload)).encode("ascii") + b"\r\n\r\n" + payload


def read_frames(data: bytes) -> list[dict[str, Any]]:
    frames: list[dict[str, Any]] = []
    while data:
        header, data = data.split(b"\r\n\r\n", 1)
        length = None
        for line in header.split(b"\r\n"):
            if line.lower().startswith(b"content-length:"):
                length = int(line.split(b":", 1)[1].strip())
                break
        if length is None:
            raise AssertionError("LSP response is missing Content-Length")
        payload, data = data[:length], data[length:]
        frames.append(json.loads(payload))
    return frames


def read_stream_frame(stream: Any) -> dict[str, Any]:
    headers = []
    while True:
        line = stream.readline()
        if not line:
            raise AssertionError("language server closed before completing a frame")
        if line == b"\r\n":
            break
        headers.append(line)
    length = next(
        int(line.split(b":", 1)[1].strip())
        for line in headers
        if line.lower().startswith(b"content-length:")
    )
    return json.loads(stream.read(length))


def apply_text_edits(source: str, edits: list[dict[str, Any]]) -> str:
    line_offsets = [0]
    for index, character in enumerate(source):
        if character == "\n":
            line_offsets.append(index + 1)

    def offset(position: dict[str, int]) -> int:
        return line_offsets[position["line"]] + position["character"]

    spans = [
        (offset(edit["range"]["start"]), offset(edit["range"]["end"]), edit["newText"])
        for edit in edits
    ]
    result = source
    for start, end, new_text in sorted(spans, reverse=True):
        result = result[:start] + new_text + result[end:]
    return result


def assert_vj_source_parses(vjls: str, source: str) -> None:
    uri = "file:///tmp/vjls-refactor-result.vj"
    messages = [
        {"id": 1, "method": "initialize", "params": {}},
        {"method": "textDocument/didOpen", "params": {"textDocument": {
            "uri": uri, "version": 1, "languageId": "vj", "text": source,
        }}},
        {"id": 2, "method": "shutdown"},
        {"method": "exit"},
    ]
    parsed = subprocess.run([vjls, "--stdio"],
                            input=b"".join(frame({"jsonrpc": "2.0", **m}) for m in messages),
                            capture_output=True, check=True)
    diagnostics = next(response["params"]["diagnostics"] for response in read_frames(parsed.stdout)
                       if response.get("method") == "textDocument/publishDiagnostics")
    assert not [item for item in diagnostics if item["source"] == "vjls/llstar"], diagnostics


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_vjls_stdio.py <vjls>")
    binary = sys.argv[1]

    version = subprocess.run([binary, "--version"], capture_output=True, text=True, check=False)
    assert version.returncode == 0, version.stderr
    assert version.stdout.startswith("vjls "), version.stdout

    self_check = subprocess.run([binary, "--self-check"], capture_output=True, text=True, check=False)
    assert self_check.returncode == 0, self_check.stderr
    assert "LL(*) parser bridge available" in self_check.stdout, self_check.stdout

    messages = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"rootUri": None}},
        {"jsonrpc": "2.0", "method": "initialized", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {
                "textDocument": {
                    "uri": "file:///tmp/vjls-dependency.vj",
                    "version": 1,
                    "languageId": "vj",
                    "text": "export let value=42;\nexport func shared() { return 42; }\nfunc caller() { return shared(); }\nfunc unused() { return 1; }\n",
                }
            },
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {
                "textDocument": {
                    "uri": "file:///tmp/vjls-phase-a.vj",
                    "version": 1,
                    "languageId": "vj",
                    "text": "import { value } from \"./vjls-dependency\";\nlet other=value;\nfunc helper() {\n    let other=1;\n    return other;\n}\nlet computed = value + 1;\n",
                }
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 3,
            "method": "textDocument/documentSymbol",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 4,
            "method": "textDocument/completion",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 6},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 5,
            "method": "textDocument/hover",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 6},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 6,
            "method": "workspace/symbol",
            "params": {"query": "val"},
        },
        {
            "jsonrpc": "2.0",
            "id": 7,
            "method": "textDocument/formatting",
                "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}, "options": {"tabSize": 4, "insertSpaces": True}},
        },
        {
            "jsonrpc": "2.0",
            "id": 8,
            "method": "textDocument/definition",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 9,
            "method": "textDocument/references",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 12},
                "context": {"includeDeclaration": True},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 10,
            "method": "textDocument/foldingRange",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 11,
            "method": "textDocument/semanticTokens/full",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 12,
            "method": "textDocument/definition",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 4, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 13,
            "method": "textDocument/references",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 4, "character": 12},
                "context": {"includeDeclaration": True},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 14,
            "method": "textDocument/rename",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 12},
                "newName": "renamedValue",
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 15,
            "method": "textDocument/rename",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 4, "character": 12},
                "newName": "innerOther",
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 16,
            "method": "textDocument/hover",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 17,
            "method": "textDocument/hover",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 4, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 18,
            "method": "textDocument/documentHighlight",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 1, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 19,
            "method": "textDocument/documentLink",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 20,
            "method": "textDocument/linkedEditingRange",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "position": {"line": 4, "character": 12},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 21,
            "method": "textDocument/inlayHint",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "range": {"start": {"line": 0, "character": 0},
                          "end": {"line": 10, "character": 0}},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 22,
            "method": "textDocument/codeLens",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-dependency.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 23,
            "method": "completionItem/resolve",
            "params": {
                "label": "value",
                "kind": 13,
                "detail": "[int]",
                "documentation": {"kind": "markdown", "value": "**value**"},
                "textEdit": {
                    "range": {
                        "start": {"line": 1, "character": 2},
                        "end": {"line": 1, "character": 7},
                    },
                    "newText": "value",
                },
                "additionalTextEdits": [],
                "tags": [1],
                "data": {"label": "value", "nested": [True, None, {"x": 1}]},
                "x-vj-client-field": {"preserve": True},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 27,
            "method": "completionItem/resolve",
            "params": {"kind": 13, "data": {"withoutLabel": True}},
        },
        {
            "jsonrpc": "2.0",
            "id": 24,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "range": {"start": {"line": 6, "character": 15},
                          "end": {"line": 6, "character": 24}},
                "context": {"only": ["refactor.extract"], "diagnostics": []},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 25,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "range": {"start": {"line": 1, "character": 10},
                          "end": {"line": 1, "character": 15}},
                "context": {"only": ["quickfix"], "diagnostics": [
                    {
                        "code": "undefined-variable",
                        "range": {"start": {"line": 1, "character": 10},
                                  "end": {"line": 1, "character": 15}},
                        "message": "undefined variable",
                    },
                    {
                        "code": "missing-import",
                        "range": {"start": {"line": 1, "character": 10},
                                  "end": {"line": 1, "character": 15}},
                        "message": "missing import",
                    },
                    {
                        "code": "unused-import",
                        "range": {"start": {"line": 0, "character": 9},
                                  "end": {"line": 0, "character": 14}},
                        "message": "unused import",
                    },
                    {
                        "code": "unused-variable",
                        "range": {"start": {"line": 1, "character": 4},
                                  "end": {"line": 1, "character": 9}},
                        "message": "unused variable",
                    },
                    {
                        "code": "unreachable-code",
                        "range": {"start": {"line": 1, "character": 0},
                                  "end": {"line": 1, "character": 5}},
                        "message": "unreachable code",
                    },
                ]},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 26,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"},
                "range": {"start": {"line": 6, "character": 15},
                          "end": {"line": 6, "character": 24}},
                "context": {"diagnostics": []},
            },
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didChange",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj", "version": 2},
                "contentChanges": [{"text": "let other = missing;\n"}],
            },
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didChange",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj", "version": 3},
                "contentChanges": [{"text": "let value = ;\n"}],
            },
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didChange",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-phase-a.vj", "version": 2},
                "contentChanges": [{"text": "let stale = ;\n"}],
            },
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didClose",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-phase-a.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didClose",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-dependency.vj"}},
        },
        {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]

    process = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert process.returncode == 0, process.stderr.decode("utf-8", errors="replace")
    assert process.stderr == b"", process.stderr.decode("utf-8", errors="replace")

    responses = read_frames(process.stdout)
    initialize = next(response for response in responses if response.get("id") == 1)
    server_info = initialize["result"]["serverInfo"]
    assert server_info["name"] == "vjls"
    version = (ROOT / "VERSION").read_text().strip().removeprefix("v")
    assert server_info["version"] == version
    assert server_info["languageVersion"] == version
    assert server_info["parserVersion"] == "0.1.0"
    assert server_info["grammarVersion"] == "llstar-native-2026-08-07"
    assert server_info["serverSchemaVersion"] == 1
    assert server_info["astSchemaVersion"] == 1
    assert server_info["semanticIndexVersion"] == 1
    assert server_info["workflowIrVersion"] == workflow_ir_abi_version()
    assert server_info["targetPlatform"] in {"macos", "linux", "windows", "unknown"}
    assert server_info["buildRevision"]
    assert initialize["result"]["capabilities"]["textDocumentSync"] == 1
    assert initialize["result"]["capabilities"]["signatureHelpProvider"]["triggerCharacters"] == ["(", ","]
    assert initialize["result"]["capabilities"]["typeDefinitionProvider"] is True
    assert initialize["result"]["capabilities"]["implementationProvider"] is True
    assert initialize["result"]["capabilities"]["callHierarchyProvider"] is True
    symbols = next(response for response in responses if response.get("id") == 3)
    assert [symbol["name"] for symbol in symbols["result"]] == ["value", "other", "helper", "computed"]
    completion = next(response for response in responses if response.get("id") == 4)
    assert completion["result"]["isIncomplete"] is False
    assert "value" in [item["label"] for item in completion["result"]["items"]]
    hover = next(response for response in responses if response.get("id") == 5)
    assert hover["result"]["contents"]["value"] == "```vj\nother: int\n```", hover
    workspace = next(response for response in responses if response.get("id") == 6)
    assert [item["name"] for item in workspace["result"]] == ["value"]
    formatting = next(response for response in responses if response.get("id") == 7)
    assert formatting["result"] and formatting["result"][0]["newText"] != "import { value } from \"./vjls-dependency\";\nlet other=value;\nfunc helper() {\n    let other=1;\n    return other;\n}\n"
    definition = next(response for response in responses if response.get("id") == 8)
    assert definition["result"]["uri"] == "file:///tmp/vjls-dependency.vj"
    assert definition["result"]["range"]["start"] == {"line": 0, "character": 11}
    references = next(response for response in responses if response.get("id") == 9)
    # References include the exported definition, the named import specifier,
    # and both consumer uses.  The import specifier is a real binding
    # occurrence, not a re-export forwarding node.
    assert len(references["result"]) == 4
    assert {item["uri"] for item in references["result"]} == {
        "file:///tmp/vjls-phase-a.vj",
        "file:///tmp/vjls-dependency.vj",
    }
    folding = next(response for response in responses if response.get("id") == 10)
    assert any(item["endLine"] > item["startLine"] for item in folding["result"])
    semantic_tokens = next(response for response in responses if response.get("id") == 11)
    assert len(semantic_tokens["result"]["data"]) >= 5
    shadow_definition = next(response for response in responses if response.get("id") == 12)
    assert shadow_definition["result"]["uri"] == "file:///tmp/vjls-phase-a.vj"
    assert shadow_definition["result"]["range"]["start"] == {"line": 3, "character": 8}
    shadow_references = next(response for response in responses if response.get("id") == 13)
    assert len(shadow_references["result"]) == 2
    imported_rename = next(response for response in responses if response.get("id") == 14)
    assert set(imported_rename["result"]["changes"]) == {
        "file:///tmp/vjls-phase-a.vj",
        "file:///tmp/vjls-dependency.vj",
    }
    assert sum(len(edits) for edits in imported_rename["result"]["changes"].values()) == 4
    shadow_rename = next(response for response in responses if response.get("id") == 15)
    assert set(shadow_rename["result"]["changes"]) == {"file:///tmp/vjls-phase-a.vj"}
    assert len(shadow_rename["result"]["changes"]["file:///tmp/vjls-phase-a.vj"]) == 2
    imported_hover = next(response for response in responses if response.get("id") == 16)
    assert imported_hover["result"]["contents"]["value"] == "```vj\nvalue: int\n```"
    shadow_hover = next(response for response in responses if response.get("id") == 17)
    assert shadow_hover["result"]["contents"]["value"] == "```vj\nother: int\n```"
    document_highlights = next(response for response in responses if response.get("id") == 18)
    assert document_highlights["result"] == [
        {"range": {"start": {"line": 1, "character": 10},
                    "end": {"line": 1, "character": 15}}, "kind": 2},
        {"range": {"start": {"line": 6, "character": 15},
                    "end": {"line": 6, "character": 20}}, "kind": 2},
    ]
    document_links = next(response for response in responses if response.get("id") == 19)
    assert document_links["result"] == [{
        "range": {"start": {"line": 0, "character": 23},
                  "end": {"line": 0, "character": 40}},
        "target": "file:///tmp/vjls-dependency.vj",
    }]
    linked_editing = next(response for response in responses if response.get("id") == 20)
    assert linked_editing["result"] == {
        "ranges": [
            {"start": {"line": 3, "character": 8},
             "end": {"line": 3, "character": 13}},
            {"start": {"line": 4, "character": 11},
             "end": {"line": 4, "character": 16}},
        ],
        "wordPattern": "[A-Za-z_][A-Za-z0-9_]*",
    }
    inlay_hints = next(response for response in responses if response.get("id") == 21)
    assert {
        "position": {"line": 3, "character": 13},
        "label": ": int",
        "kind": 1,
        "paddingLeft": True,
    } in inlay_hints["result"]
    code_lenses = next(response for response in responses if response.get("id") == 22)
    assert code_lenses["result"]
    assert any(item["command"]["title"] == "1 reference" for item in code_lenses["result"]), code_lenses
    assert any(item["command"]["title"] == "0 references" for item in code_lenses["result"])
    completion_resolve = next(response for response in responses if response.get("id") == 23)
    assert completion_resolve["result"] == {
        "label": "value",
        "kind": 13,
        "detail": "[int]",
        "documentation": {"kind": "markdown", "value": "**value**"},
        "textEdit": {
            "range": {
                "start": {"line": 1, "character": 2},
                "end": {"line": 1, "character": 7},
            },
            "newText": "value",
        },
        "additionalTextEdits": [],
        "tags": [1],
        "data": {"label": "value", "nested": [True, None, {"x": 1}]},
        "x-vj-client-field": {"preserve": True},
    }
    completion_resolve_without_label = next(response for response in responses if response.get("id") == 27)
    assert completion_resolve_without_label["result"] == {
        "kind": 13,
        "data": {"withoutLabel": True},
    }
    extracted_actions = next(response for response in responses if response.get("id") == 24)
    assert {action["title"] for action in extracted_actions["result"]} == {
        "Extract variable 'extracted'",
        "Extract function 'extractedFn'",
    }
    quickfix_actions = next(response for response in responses if response.get("id") == 25)
    assert quickfix_actions["result"][0]["kind"] == "quickfix"
    assert quickfix_actions["result"][0]["title"] == "Declare variable 'value'"
    assert {action["title"] for action in quickfix_actions["result"]} >= {
        "Import 'value'",
        "Remove unused import 'value'",
        "Remove unused variable 'other'",
        "Remove unreachable code",
        "Prefix with underscore",
    }
    default_code_actions = next(response for response in responses if response.get("id") == 26)
    assert {action["title"] for action in default_code_actions["result"]} == {
        "Extract variable 'extracted'",
        "Extract function 'extractedFn'",
    }

    diagnostics = [
        response
        for response in responses
        if response.get("method") == "textDocument/publishDiagnostics"
    ]
    assert len(diagnostics) == 6, diagnostics
    assert diagnostics[0]["params"]["diagnostics"] == []
    assert diagnostics[1]["params"]["diagnostics"] == [], diagnostics[1]
    assert diagnostics[2]["params"]["diagnostics"][0]["source"] == "vjls/semantic"
    assert diagnostics[2]["params"]["diagnostics"][0]["severity"] == 1
    assert diagnostics[2]["params"]["diagnostics"][0]["code"] == "undefined-variable"
    assert diagnostics[3]["params"]["diagnostics"][0]["source"] == "vjls/llstar"
    assert diagnostics[3]["params"]["diagnostics"][0]["severity"] == 1
    assert diagnostics[4]["params"]["diagnostics"] == []
    assert diagnostics[5]["params"]["diagnostics"] == []

    shutdown = next(response for response in responses if response.get("id") == 2)
    assert shutdown["result"] is None

    link_messages = [
        {"jsonrpc": "2.0", "id": 50, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-link-target.vj",
                "version": 1,
                "languageId": "vj",
                "text": "export let value=1;\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-link-source.vj",
                "version": 1,
                "languageId": "vj",
                "text": "import \"./vjls-link-target\";\nimport \"./missing\";\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-linked-import.vj",
                "version": 1,
                "languageId": "vj",
                "text": "import { value } from \"./vjls-link-target\";\nlet first = value;\nlet second = value;\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 51,
            "method": "textDocument/documentLink",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-link-source.vj"}},
        },
        {
            "jsonrpc": "2.0",
            "id": 53,
            "method": "textDocument/linkedEditingRange",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-linked-import.vj"},
                "position": {"line": 2, "character": 14},
            },
        },
        {"jsonrpc": "2.0", "id": 52, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    link_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in link_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert link_run.returncode == 0, link_run.stderr.decode("utf-8", errors="replace")
    link_responses = read_frames(link_run.stdout)
    link_result = next(response for response in link_responses if response.get("id") == 51)["result"]
    assert link_result == [{
        "range": {"start": {"line": 0, "character": 8},
                   "end": {"line": 0, "character": 26}},
        "target": "file:///tmp/vjls-link-target.vj",
    }]
    linked_import_result = next(
        response for response in link_responses if response.get("id") == 53
    )["result"]
    assert linked_import_result is None

    capture_messages = [
        {"jsonrpc": "2.0", "id": 60, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-extract-capture.vj",
                "version": 1,
                "languageId": "vj",
                "text": "func calculate(scale: int) {\n    let base = scale + 1;\n    let result = base + scale;\n    return result;\n}\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-extract-statements.vj",
                "version": 1,
                "languageId": "vj",
                "text": "func process(seed: int) {\n    let value = seed + 1;\n    println(value);\n}\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-extract-unique.vj",
                "version": 1,
                "languageId": "vj",
                "text": "let extracted = 0;\nlet extracted2 = 0;\nlet extractedFn = 0;\nlet extractedFn2 = 0;\nlet value = 1 + 2;\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 61,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-extract-capture.vj"},
                "range": {
                    "start": {"line": 2, "character": 17},
                    "end": {"line": 2, "character": 29},
                },
                "context": {"diagnostics": [], "only": ["refactor.extract"]},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 63,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-extract-statements.vj"},
                "range": {
                    "start": {"line": 1, "character": 4},
                    "end": {"line": 3, "character": 0},
                },
                "context": {"diagnostics": [], "only": ["refactor.extract"]},
            },
        },
        {
            "jsonrpc": "2.0",
            "id": 64,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": "file:///tmp/vjls-extract-unique.vj"},
                "range": {
                    "start": {"line": 4, "character": 12},
                    "end": {"line": 4, "character": 17},
                },
                "context": {"diagnostics": [], "only": ["refactor.extract"]},
            },
        },
        {"jsonrpc": "2.0", "id": 62, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    capture_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in capture_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert capture_run.returncode == 0, capture_run.stderr.decode("utf-8", errors="replace")
    capture_responses = read_frames(capture_run.stdout)
    capture_actions = next(response for response in capture_responses if response.get("id") == 61)
    capture_function = next(
        action for action in capture_actions["result"]
        if action["title"] == "Extract function 'extractedFn'"
    )
    capture_edits = capture_function["edit"]["changes"]["file:///tmp/vjls-extract-capture.vj"]
    capture_text = "".join(edit["newText"] for edit in capture_edits)
    assert "func extractedFn(base: any, scale: any)" in capture_text, capture_text
    assert "extractedFn(base, scale)" in capture_text, capture_text
    capture_source = (
        "func calculate(scale: int) {\n"
        "    let base = scale + 1;\n"
        "    let result = base + scale;\n"
        "    return result;\n"
        "}\n"
    )
    assert_vj_source_parses(binary, apply_text_edits(capture_source, capture_edits))
    statement_actions = next(response for response in capture_responses if response.get("id") == 63)
    statement_function = next(
        action for action in statement_actions["result"]
        if action["title"] == "Extract function 'extractedFn'"
    )
    statement_edits = statement_function["edit"]["changes"]["file:///tmp/vjls-extract-statements.vj"]
    statement_text = "".join(edit["newText"] for edit in statement_edits)
    assert "func extractedFn(seed: any)" in statement_text, statement_text
    assert "let value = seed + 1;" in statement_text, statement_text
    assert "println(value);" in statement_text, statement_text
    assert "extractedFn(seed)" in statement_text, statement_text
    statement_source = (
        "func process(seed: int) {\n"
        "    let value = seed + 1;\n"
        "    println(value);\n"
        "}\n"
    )
    assert_vj_source_parses(binary, apply_text_edits(statement_source, statement_edits))
    unique_actions = next(response for response in capture_responses if response.get("id") == 64)
    assert {action["title"] for action in unique_actions["result"]} == {
        "Extract variable 'extracted3'",
        "Extract function 'extractedFn3'",
    }
    unique_variable = next(
        action for action in unique_actions["result"]
        if action["title"] == "Extract variable 'extracted3'"
    )
    unique_text = unique_variable["edit"]["changes"]["file:///tmp/vjls-extract-unique.vj"][0]["newText"]
    assert unique_text == "let extracted3 = 1 + 2\n"
    unique_source = (
        "let extracted = 0;\n"
        "let extracted2 = 0;\n"
        "let extractedFn = 0;\n"
        "let extractedFn2 = 0;\n"
        "let value = 1 + 2;\n"
    )
    assert_vj_source_parses(
        binary,
        apply_text_edits(
            unique_source,
            unique_variable["edit"]["changes"]["file:///tmp/vjls-extract-unique.vj"],
        ),
    )

    incompatible = {
        "jsonrpc": "2.0",
        "id": 10,
        "method": "initialize",
        "params": {"initializationOptions": {
            "nativeServer": "legacy",
            "grammarVersion": "old",
            "serverSchemaVersion": 999,
        }},
    }
    rejected = subprocess.run(
        [binary, "--stdio"],
        input=frame(incompatible) + frame({"jsonrpc": "2.0", "method": "exit"}),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert rejected.returncode == 1
    rejection = read_frames(rejected.stdout)[0]
    assert rejection["error"]["code"] == -32001
    malformed = subprocess.run(
        [binary, "--stdio"],
        input=(b"Content-Length: 5\r\n\r\n{bad!" +
               frame({"jsonrpc": "2.0", "id": 11, "method": "initialize", "params": {}}) +
               frame({"jsonrpc": "2.0", "id": 12, "method": "shutdown", "params": None}) +
               frame({"jsonrpc": "2.0", "method": "exit"})),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert malformed.returncode == 0, malformed.stderr.decode("utf-8", errors="replace")
    malformed_responses = read_frames(malformed.stdout)
    assert malformed_responses[0]["error"]["code"] == -32700

    traversal_messages = [
        {"jsonrpc": "2.0", "id": 20, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {
                "textDocument": {
                    "uri": "file:///tmp/project/src/entry.vj",
                    "version": 1,
                    "text": "import \"../../../../etc/passwd\";\n",
                }
            },
        },
        {"jsonrpc": "2.0", "id": 21, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    traversal = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in traversal_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert traversal.returncode == 0, traversal.stderr.decode("utf-8", errors="replace")
    traversal_responses = read_frames(traversal.stdout)
    traversal_diagnostics = next(
        response for response in traversal_responses
        if response.get("method") == "textDocument/publishDiagnostics"
    )
    assert traversal_diagnostics["params"]["diagnostics"][0]["source"] == "vjls/security"

    with tempfile.TemporaryDirectory(prefix="vjls-disk-index-") as workspace:
        workspace_path = Path(workspace)
        dependency_path = workspace_path / "dependency.vj"
        main_path = workspace_path / "main.vj"
        dependency_path.write_text("export let value=42;\n", encoding="utf-8")
        main_path.write_text(
            'import { value } from "./dependency";\nlet other=value;\n',
            encoding="utf-8",
        )
        disk_uri = main_path.as_uri()
        disk_messages = [
            {"jsonrpc": "2.0", "id": 30, "method": "initialize", "params": {}},
            {
                "jsonrpc": "2.0",
                "method": "textDocument/didOpen",
                "params": {"textDocument": {
                    "uri": disk_uri,
                    "version": 1,
                    "text": main_path.read_text(encoding="utf-8"),
                }},
            },
            {
                "jsonrpc": "2.0",
                "id": 31,
                "method": "textDocument/definition",
                "params": {"textDocument": {"uri": disk_uri},
                           "position": {"line": 1, "character": 11}},
            },
            {"jsonrpc": "2.0", "id": 32, "method": "workspace/symbol",
             "params": {"query": "value"}},
            {"jsonrpc": "2.0", "id": 33, "method": "shutdown", "params": None},
            {"jsonrpc": "2.0", "method": "exit"},
        ]
        disk_run = subprocess.run(
            [binary, "--stdio"],
            input=b"".join(frame(message) for message in disk_messages),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        assert disk_run.returncode == 0, disk_run.stderr.decode("utf-8", errors="replace")
        disk_responses = read_frames(disk_run.stdout)
        disk_definition = next(response for response in disk_responses if response.get("id") == 31)
        assert disk_definition["result"]["uri"] == dependency_path.as_uri()
        disk_workspace = next(response for response in disk_responses if response.get("id") == 32)
        assert any(item["name"] == "value" and item["location"]["uri"] == dependency_path.as_uri()
                   for item in disk_workspace["result"])

    with tempfile.TemporaryDirectory(prefix="vjls-resource-limit-") as workspace:
        workspace_path = Path(workspace)
        huge_path = workspace_path / "huge.vj"
        main_path = workspace_path / "main.vj"
        huge_path.write_bytes(b"\n" * (16 * 1024 * 1024 + 1))
        main_path.write_text('import "./huge";\n', encoding="utf-8")
        resource_messages = [
            {"jsonrpc": "2.0", "id": 34, "method": "initialize", "params": {}},
            {
                "jsonrpc": "2.0",
                "method": "textDocument/didOpen",
                "params": {"textDocument": {
                    "uri": main_path.as_uri(),
                    "version": 1,
                    "text": main_path.read_text(encoding="utf-8"),
                }},
            },
            {"jsonrpc": "2.0", "id": 35, "method": "shutdown", "params": None},
            {"jsonrpc": "2.0", "method": "exit"},
        ]
        resource_run = subprocess.run(
            [binary, "--stdio"],
            input=b"".join(frame(message) for message in resource_messages),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        assert resource_run.returncode == 0, (
            f"returncode={resource_run.returncode}\n" +
            resource_run.stderr.decode("utf-8", errors="replace") +
            resource_run.stdout.decode("utf-8", errors="replace")
        )
        resource_responses = read_frames(resource_run.stdout)
        assert any(
            response.get("method") == "textDocument/publishDiagnostics" and
            response["params"]["uri"] == huge_path.as_uri() and
            response["params"]["diagnostics"][0]["source"] == "vjls/resource"
            for response in resource_responses
        )

    with tempfile.TemporaryDirectory(prefix="vjls-watcher-") as workspace:
        workspace_path = Path(workspace)
        dependency_path = workspace_path / "dependency.vj"
        main_path = workspace_path / "main.vj"
        dependency_path.write_text("export let oldValue=1;\n", encoding="utf-8")
        main_path.write_text('import "./dependency";\n', encoding="utf-8")
        watcher = subprocess.Popen(
            [binary, "--stdio"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        assert watcher.stdin is not None and watcher.stdout is not None

        def send_watcher(message: Any) -> None:
            watcher.stdin.write(frame(message))
            watcher.stdin.flush()

        send_watcher({"jsonrpc": "2.0", "id": 80, "method": "initialize", "params": {}})
        assert read_stream_frame(watcher.stdout)["id"] == 80
        send_watcher({
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": main_path.as_uri(),
                "version": 1,
                "text": main_path.read_text(encoding="utf-8"),
            }},
        })
        while read_stream_frame(watcher.stdout).get("method") != "textDocument/publishDiagnostics":
            pass
        dependency_path.write_text("export let newValue=2;\n", encoding="utf-8")
        send_watcher({
            "jsonrpc": "2.0",
            "method": "workspace/didChangeWatchedFiles",
            "params": {"changes": [{"uri": dependency_path.as_uri(), "type": 2}]},
        })
        send_watcher({"jsonrpc": "2.0", "id": 81, "method": "workspace/symbol", "params": {"query": "Value"}})
        send_watcher({"jsonrpc": "2.0", "id": 82, "method": "shutdown", "params": None})
        send_watcher({"jsonrpc": "2.0", "method": "exit"})
        watcher.stdin.close()
        watcher_output = watcher.stdout.read()
        watcher_error = watcher.stderr.read() if watcher.stderr is not None else b""
        watcher_returncode = watcher.wait()
        assert watcher_returncode == 0, watcher_error.decode("utf-8", errors="replace")
        watcher_responses = read_frames(watcher_output)
        watcher_symbols = next(response for response in watcher_responses if response.get("id") == 81)
        assert any(item["name"] == "newValue" for item in watcher_symbols["result"])
        assert not any(item["name"] == "oldValue" for item in watcher_symbols["result"])

    signature_messages = [
        {"jsonrpc": "2.0", "id": 40, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-signature.vj",
                "version": 1,
                "text": 'func add(left: int, right: string) -> int { return left; }\nlet result=add(1, "");\n',
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 41,
            "method": "textDocument/signatureHelp",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-signature.vj"},
                       "position": {"line": 1, "character": 18}},
        },
        {"jsonrpc": "2.0", "id": 42, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    signature_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in signature_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert signature_run.returncode == 0, signature_run.stderr.decode("utf-8", errors="replace")
    signature_responses = read_frames(signature_run.stdout)
    signature = next(response for response in signature_responses if response.get("id") == 41)
    assert signature["result"]["activeParameter"] == 1
    assert signature["result"]["signatures"][0]["label"] == "fn add(left: int, right: string) -> int"
    assert [parameter["label"] for parameter in signature["result"]["signatures"][0]["parameters"]] == [
        "left: int", "right: string"
    ]

    pattern_messages = [
        {"jsonrpc": "2.0", "id": 50, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-pattern.vj",
                "version": 1,
                "text": "func pattern() {\n    let pair = [1, 2];\n    let [left, right] = pair;\n    return left;\n}\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 51,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-pattern.vj"},
                       "position": {"line": 3, "character": 12}},
        },
        {
            "jsonrpc": "2.0",
            "id": 52,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-pattern.vj"},
                       "position": {"line": 3, "character": 12},
                       "context": {"includeDeclaration": True}},
        },
        {"jsonrpc": "2.0", "id": 53, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    pattern_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in pattern_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert pattern_run.returncode == 0, pattern_run.stderr.decode("utf-8", errors="replace")
    pattern_responses = read_frames(pattern_run.stdout)
    pattern_definition = next(response for response in pattern_responses if response.get("id") == 51)
    assert pattern_definition["result"]["range"]["start"] == {"line": 2, "character": 9}
    pattern_references = next(response for response in pattern_responses if response.get("id") == 52)
    assert len(pattern_references["result"]) == 2

    scope_messages = [
        {"jsonrpc": "2.0", "id": 60, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-scope.vj",
                "version": 1,
                "text": "enum Color { Red, Blue }\nlet selected = Color::Red;\n",
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 61,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-scope.vj"},
                       "position": {"line": 1, "character": 22}},
        },
        {
            "jsonrpc": "2.0",
            "id": 62,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-scope.vj"},
                       "position": {"line": 1, "character": 22},
                       "context": {"includeDeclaration": True}},
        },
        {
            "jsonrpc": "2.0",
            "id": 64,
            "method": "textDocument/typeDefinition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-scope.vj"},
                       "position": {"line": 1, "character": 15}},
        },
        {"jsonrpc": "2.0", "id": 63, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    scope_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in scope_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert scope_run.returncode == 0, scope_run.stderr.decode("utf-8", errors="replace")
    scope_responses = read_frames(scope_run.stdout)
    scope_definition = next(response for response in scope_responses if response.get("id") == 61)
    assert scope_definition["result"]["range"]["start"] == {"line": 0, "character": 13}
    scope_references = next(response for response in scope_responses if response.get("id") == 62)
    assert len(scope_references["result"]) == 2
    scope_type_definition = next(response for response in scope_responses if response.get("id") == 64)
    assert scope_type_definition["result"]["uri"] == "file:///tmp/vjls-scope.vj"
    assert scope_type_definition["result"]["range"] == {
        "start": {"line": 0, "character": 5},
        "end": {"line": 0, "character": 10},
    }

    member_source = "struct Point { x: int; y: int; }\nfunc read(point: Point) -> int { return point.x + point.length(); }\nimpl Point { func length() -> int { return 1; } }\n"
    member_messages = [
        {"jsonrpc": "2.0", "id": 65, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-member.vj",
                "version": 1,
                "text": member_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 66,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-member.vj"},
                       "position": {"line": 1, "character": member_source.splitlines()[1].index("point.x") + 6}},
        },
        {
            "jsonrpc": "2.0",
            "id": 67,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-member.vj"},
                       "position": {"line": 1, "character": member_source.splitlines()[1].index("point.x") + 6},
                       "context": {"includeDeclaration": True}},
        },
        {
            "jsonrpc": "2.0",
            "id": 68,
            "method": "textDocument/rename",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-member.vj"},
                       "position": {"line": 1, "character": member_source.splitlines()[1].index("point.x") + 6},
                       "newName": "horizontal"},
        },
        {
            "jsonrpc": "2.0",
            "id": 69,
            "method": "textDocument/implementation",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-member.vj"},
                       "position": {"line": 1, "character": member_source.splitlines()[1].index("Point") + 1}},
        },
        {
            "jsonrpc": "2.0",
            "id": 71,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-member.vj"},
                       "position": {"line": 1, "character": member_source.splitlines()[1].index("point.length") + 7}},
        },
        {"jsonrpc": "2.0", "id": 70, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    member_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in member_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert member_run.returncode == 0, member_run.stderr.decode("utf-8", errors="replace")
    member_responses = read_frames(member_run.stdout)
    member_definition = next(response for response in member_responses if response.get("id") == 66)
    assert member_definition["result"]["range"]["start"] == {
        "line": 0, "character": member_source.splitlines()[0].index("x:")
    }
    member_references = next(response for response in member_responses if response.get("id") == 67)
    assert len(member_references["result"]) == 2
    member_rename = next(response for response in member_responses if response.get("id") == 68)
    assert len(member_rename["result"]["changes"]["file:///tmp/vjls-member.vj"]) == 2
    member_implementation = next(response for response in member_responses if response.get("id") == 69)
    assert member_implementation["result"][0]["range"]["start"] == {"line": 2, "character": 0}
    member_method_definition = next(response for response in member_responses if response.get("id") == 71)
    assert member_method_definition["result"]["uri"] == "file:///tmp/vjls-member.vj"
    assert member_method_definition["result"]["range"]["start"]["line"] == 2

    inferred_member_source = (
        "struct Point { x: int; y: int; }\n"
        "func makePoint() -> Point { return Point { x: 1, y: 2 }; }\n"
        "func readPoint() -> int { let point = makePoint(); return point.x; }\n"
    )
    inferred_member_messages = [
        {"jsonrpc": "2.0", "id": 85, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-inferred-member.vj",
                "version": 1,
                "text": inferred_member_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 86,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-inferred-member.vj"},
                       "position": {"line": 2,
                                    "character": inferred_member_source.splitlines()[2].index("point.x") + 6}},
        },
        {"jsonrpc": "2.0", "id": 87, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    inferred_member_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in inferred_member_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert inferred_member_run.returncode == 0, inferred_member_run.stderr.decode("utf-8", errors="replace")
    inferred_member_responses = read_frames(inferred_member_run.stdout)
    inferred_member_definition = next(
        response for response in inferred_member_responses if response.get("id") == 86
    )
    assert inferred_member_definition["result"]["range"]["start"] == {
        "line": 0, "character": inferred_member_source.splitlines()[0].index("x:")
    }

    overload_source = (
        "export func choose(value: int) -> int { return value; }\n"
        "export func choose(value: string) -> string { return value; }\n"
        "func useInt() -> int { return choose(1); }\n"
        "func useString() -> string { return choose(\"x\"); }\n"
    )
    overload_messages = [
        {"jsonrpc": "2.0", "id": 88, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-overloads.vj",
                "version": 1,
                "text": overload_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 89,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-overloads.vj"},
                       "position": {"line": 2, "character": overload_source.splitlines()[2].index("choose") + 2}},
        },
        {
            "jsonrpc": "2.0",
            "id": 90,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-overloads.vj"},
                       "position": {"line": 3, "character": overload_source.splitlines()[3].index("choose") + 2}},
        },
        {
            "jsonrpc": "2.0",
            "id": 91,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-overloads.vj"},
                       "position": {"line": 2, "character": overload_source.splitlines()[2].index("choose") + 2},
                       "context": {"includeDeclaration": True}},
        },
        {"jsonrpc": "2.0", "id": 92, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    overload_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in overload_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert overload_run.returncode == 0, overload_run.stderr.decode("utf-8", errors="replace")
    overload_responses = read_frames(overload_run.stdout)
    int_definition = next(response for response in overload_responses if response.get("id") == 89)
    string_definition = next(response for response in overload_responses if response.get("id") == 90)
    assert int_definition["result"]["range"]["start"] == {
        "line": 0, "character": overload_source.splitlines()[0].index("choose")
    }
    assert string_definition["result"]["range"]["start"] == {
        "line": 1, "character": overload_source.splitlines()[1].index("choose")
    }
    int_references = next(response for response in overload_responses if response.get("id") == 91)
    assert len(int_references["result"]) == 2
    assert all(location["range"]["start"]["line"] in (0, 2) for location in int_references["result"])

    generic_source = (
        "func identity<T>(value: T) -> T { return value; }\n"
        "func useIdentity() -> int { return identity(1); }\n"
    )
    generic_messages = [
        {"jsonrpc": "2.0", "id": 93, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-generic.vj",
                "version": 1,
                "text": generic_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 94,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-generic.vj"},
                       "position": {"line": 1, "character": generic_source.splitlines()[1].index("identity") + 2}},
        },
        {"jsonrpc": "2.0", "id": 95, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    generic_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in generic_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert generic_run.returncode == 0, generic_run.stderr.decode("utf-8", errors="replace")
    generic_responses = read_frames(generic_run.stdout)
    generic_definition = next(response for response in generic_responses if response.get("id") == 94)
    assert generic_definition["result"]["range"]["start"] == {"line": 0, "character": 5}

    call_source = "func leaf() -> int {\n    return 1;\n}\nfunc root() -> int {\n    return leaf();\n}\n"
    call_messages = [
        {"jsonrpc": "2.0", "id": 76, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-call-hierarchy.vj",
                "version": 1,
                "text": call_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 77,
            "method": "textDocument/prepareCallHierarchy",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-call-hierarchy.vj"},
                       "position": {"line": 4, "character": 11}},
        },
        {
            "jsonrpc": "2.0",
            "id": 78,
            "method": "callHierarchy/incomingCalls",
            "params": {"item": {
                "name": "leaf",
                "uri": "file:///tmp/vjls-call-hierarchy.vj",
                "data": {"symbolId": "file:///tmp/vjls-call-hierarchy.vj#scope=0:leaf"},
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 79,
            "method": "callHierarchy/outgoingCalls",
            "params": {"item": {
                "name": "root",
                "uri": "file:///tmp/vjls-call-hierarchy.vj",
                "data": {"symbolId": "file:///tmp/vjls-call-hierarchy.vj#scope=0:root"},
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 80,
            "method": "textDocument/selectionRange",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-call-hierarchy.vj"},
                       "positions": [{"line": 4, "character": 11}]},
        },
        {"jsonrpc": "2.0", "id": 81, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    call_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in call_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert call_run.returncode == 0, call_run.stderr.decode("utf-8", errors="replace")
    call_responses = read_frames(call_run.stdout)
    prepared = next(response for response in call_responses if response.get("id") == 77)
    assert prepared["result"][0]["name"] == "root"
    incoming = next(response for response in call_responses if response.get("id") == 78)
    assert [entry["from"]["name"] for entry in incoming["result"]] == ["root"]
    assert incoming["result"][0]["fromRanges"]
    outgoing = next(response for response in call_responses if response.get("id") == 79)
    assert [entry["to"]["name"] for entry in outgoing["result"]] == ["leaf"]
    assert outgoing["result"][0]["fromRanges"]
    selection = next(response for response in call_responses if response.get("id") == 80)
    assert selection["result"][0]["range"]["start"] == {"line": 4, "character": 11}
    assert selection["result"][0]["parent"]["range"]["start"] == {"line": 3, "character": 19}
    assert selection["result"][0]["parent"]["parent"]["range"]["start"] == {
        "line": 4, "character": 0
    }

    action_source = 'import { z as localZ, a } from "./z";\nimport { a } from "./a";\nlet value = 1;\n'
    action_messages = [
        {"jsonrpc": "2.0", "id": 82, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-code-action.vj",
                "version": 1,
                "text": action_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 83,
            "method": "textDocument/codeAction",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-code-action.vj"},
                       "range": {"start": {"line": 0, "character": 0},
                                 "end": {"line": 2, "character": 0}},
                       "context": {"only": ["source.organizeImports"]}},
        },
        {"jsonrpc": "2.0", "id": 84, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    action_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in action_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert action_run.returncode == 0, action_run.stderr.decode("utf-8", errors="replace")
    action_responses = read_frames(action_run.stdout)
    actions = next(response for response in action_responses if response.get("id") == 83)
    assert actions["result"][0]["kind"] == "source.organizeImports"
    assert actions["result"][0]["edit"]["changes"]["file:///tmp/vjls-code-action.vj"][0]["newText"].startswith(
        'import { a } from "./a"'
    )
    assert "import { a, z as localZ } from \"./z\"" in actions["result"][0]["edit"]["changes"][
        "file:///tmp/vjls-code-action.vj"
    ][0]["newText"]

    match_source = "func choose(value: int) -> int {\n    match value {\n        n => {\n            return n;\n        }\n    }\n}\n"
    match_messages = [
        {"jsonrpc": "2.0", "id": 73, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": "file:///tmp/vjls-match.vj",
                "version": 1,
                "text": match_source,
            }},
        },
        {
            "jsonrpc": "2.0",
            "id": 74,
            "method": "textDocument/definition",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-match.vj"},
                       "position": {"line": 3, "character": 19}},
        },
        {
            "jsonrpc": "2.0",
            "id": 75,
            "method": "textDocument/references",
            "params": {"textDocument": {"uri": "file:///tmp/vjls-match.vj"},
                       "position": {"line": 3, "character": 19},
                       "context": {"includeDeclaration": True}},
        },
        {"jsonrpc": "2.0", "id": 76, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    match_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in match_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert match_run.returncode == 0, match_run.stderr.decode("utf-8", errors="replace")
    match_responses = read_frames(match_run.stdout)
    match_definition = next(response for response in match_responses if response.get("id") == 74)
    assert match_definition["result"]["range"]["start"] == {"line": 2, "character": 8}
    match_references = next(response for response in match_responses if response.get("id") == 75)
    assert len(match_references["result"]) == 2

    cancellation_messages = [
        {"jsonrpc": "2.0", "id": 70, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "$/cancelRequest", "params": {"id": 71}},
        {"jsonrpc": "2.0", "id": 71, "method": "workspace/symbol", "params": {"query": ""}},
        {"jsonrpc": "2.0", "id": 72, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    cancellation_run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in cancellation_messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert cancellation_run.returncode == 0, cancellation_run.stderr.decode("utf-8", errors="replace")
    cancellation_responses = read_frames(cancellation_run.stdout)
    cancellation = next(response for response in cancellation_responses if response.get("id") == 71)
    assert cancellation["error"]["code"] == -32800

    large_source = "\n".join(f"let value{index} = {index};" for index in range(10000)) + "\n"
    in_flight = subprocess.Popen(
        [binary, "--stdio"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    assert in_flight.stdin is not None and in_flight.stdout is not None

    def send_in_flight(message: Any) -> None:
        in_flight.stdin.write(frame(message))
        in_flight.stdin.flush()

    send_in_flight({"jsonrpc": "2.0", "id": 90, "method": "initialize", "params": {}})
    assert read_stream_frame(in_flight.stdout)["id"] == 90
    send_in_flight({
        "jsonrpc": "2.0",
        "method": "textDocument/didOpen",
        "params": {"textDocument": {
            "uri": "file:///tmp/vjls-large-cancellation.vj",
            "version": 1,
            "languageId": "vj",
            "text": large_source,
        }},
    })
    while read_stream_frame(in_flight.stdout).get("method") != "textDocument/publishDiagnostics":
        pass
    send_in_flight({"jsonrpc": "2.0", "id": 91, "method": "workspace/symbol", "params": {"query": ""}})
    time.sleep(0.001)
    send_in_flight({"jsonrpc": "2.0", "method": "$/cancelRequest", "params": {"id": 91}})
    send_in_flight({"jsonrpc": "2.0", "id": 92, "method": "shutdown", "params": None})
    send_in_flight({"jsonrpc": "2.0", "method": "exit"})
    in_flight.stdin.close()
    in_flight_output = in_flight.stdout.read()
    in_flight_error = in_flight.stderr.read() if in_flight.stderr is not None else b""
    assert in_flight.wait() == 0, in_flight_error.decode("utf-8", errors="replace")
    in_flight_responses = read_frames(in_flight_output)
    in_flight_cancellation = next(response for response in in_flight_responses if response.get("id") == 91)
    assert in_flight_cancellation["error"]["code"] == -32800
    assert not any(response.get("id") == 91 and "result" in response for response in in_flight_responses)
    assert next(response for response in in_flight_responses if response.get("id") == 92)["result"] is None

    type_uri = "file:///tmp/vjls-type-hierarchy.vj"
    type_source = (
        "interface Drawable { func draw(); }\n"
        "struct Circle {}\n"
        "impl Drawable for Circle { func draw() {} }\n"
    )
    type_messages = [
        {"jsonrpc": "2.0", "id": 100, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": type_uri, "version": 1, "languageId": "vj", "text": type_source}
        }},
        {"jsonrpc": "2.0", "id": 101, "method": "textDocument/prepareTypeHierarchy", "params": {
            "textDocument": {"uri": type_uri}, "position": {"line": 0, "character": 11}
        }},
        {"jsonrpc": "2.0", "id": 102, "method": "typeHierarchy/supertypes", "params": {
            "item": {"name": "Circle", "uri": type_uri}
        }},
        {"jsonrpc": "2.0", "id": 103, "method": "typeHierarchy/subtypes", "params": {
            "item": {"name": "Drawable", "uri": type_uri}
        }},
        {"jsonrpc": "2.0", "id": 104, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    type_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in type_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert type_run.returncode == 0, type_run.stderr.decode("utf-8", errors="replace")
    type_responses = read_frames(type_run.stdout)
    prepared_type = next(response for response in type_responses if response.get("id") == 101)
    assert prepared_type["result"][0]["name"] == "Drawable"
    supertype = next(response for response in type_responses if response.get("id") == 102)
    assert [item["name"] for item in supertype["result"]] == ["Drawable"]
    subtype = next(response for response in type_responses if response.get("id") == 103)
    assert [item["name"] for item in subtype["result"]] == ["Circle"]

    cross_type_uri = "file:///tmp/vjls-type-hierarchy-cross.vj"
    cross_impl_uri = "file:///tmp/vjls-type-hierarchy-impl.vj"
    cross_type_source = (
        "export interface Base { func base(); }\n"
        "export interface Drawable { func draw(); }\n"
        "export interface Visible : Base, Drawable { func show(); }\n"
    )
    cross_impl_source = (
        'import { Drawable as Paint, Visible as Sight } from "./vjls-type-hierarchy-cross";\n'
        "struct Circle {}\n"
        "impl Paint for Circle { func draw() {} }\n"
        "struct Window {}\n"
        "impl Sight for Window { func draw() {} func show() {} }\n"
    )
    cross_type_messages = [
        {"jsonrpc": "2.0", "id": 105, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": cross_type_uri, "version": 1, "languageId": "vj", "text": cross_type_source}
        }},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": cross_impl_uri, "version": 1, "languageId": "vj", "text": cross_impl_source}
        }},
        {"jsonrpc": "2.0", "id": 106, "method": "typeHierarchy/supertypes", "params": {
            "item": {"name": "Circle", "uri": cross_impl_uri}
        }},
        {"jsonrpc": "2.0", "id": 107, "method": "typeHierarchy/supertypes", "params": {
            "item": {"name": "Window", "uri": cross_impl_uri}
        }},
        {"jsonrpc": "2.0", "id": 108, "method": "typeHierarchy/subtypes", "params": {
            "item": {"name": "Drawable", "uri": cross_type_uri}
        }},
        {"jsonrpc": "2.0", "id": 109, "method": "typeHierarchy/subtypes", "params": {
            "item": {"name": "Base", "uri": cross_type_uri}
        }},
        {"jsonrpc": "2.0", "id": 110, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    cross_type_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in cross_type_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert cross_type_run.returncode == 0, cross_type_run.stderr.decode("utf-8", errors="replace")
    cross_type_responses = read_frames(cross_type_run.stdout)
    circle_supers = next(response for response in cross_type_responses if response.get("id") == 106)
    assert [(item["name"], item["uri"]) for item in circle_supers["result"]] == [
        ("Drawable", cross_type_uri)
    ]
    window_supers = next(response for response in cross_type_responses if response.get("id") == 107)
    assert [(item["name"], item["uri"]) for item in window_supers["result"]] == [
        ("Visible", cross_type_uri)
    ]
    drawable_subtypes = next(response for response in cross_type_responses if response.get("id") == 108)
    assert [(item["name"], item["uri"]) for item in drawable_subtypes["result"]] == [
        ("Visible", cross_type_uri),
        ("Circle", cross_impl_uri),
    ]
    base_subtypes = next(response for response in cross_type_responses if response.get("id") == 109)
    assert [(item["name"], item["uri"]) for item in base_subtypes["result"]] == [
        ("Visible", cross_type_uri)
    ]

    method_lens_uri = "file:///tmp/vjls-code-lens-impl.vj"
    method_lens_source = (
        "struct Point {}\n"
        "impl Point {\n"
        "    func length() -> int { return 1 }\n"
        "}\n"
        "func main() -> int {\n"
        "    let point = Point {}\n"
        "    return point.length()\n"
        "}\n"
    )
    method_lens_messages = [
        {"jsonrpc": "2.0", "id": 111, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": method_lens_uri, "version": 1, "languageId": "vj", "text": method_lens_source}
        }},
        {"jsonrpc": "2.0", "id": 112, "method": "textDocument/codeLens", "params": {
            "textDocument": {"uri": method_lens_uri}
        }},
        {"jsonrpc": "2.0", "id": 113, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    method_lens_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in method_lens_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert method_lens_run.returncode == 0, method_lens_run.stderr.decode("utf-8", errors="replace")
    method_lens_responses = read_frames(method_lens_run.stdout)
    method_lenses = next(response for response in method_lens_responses if response.get("id") == 112)
    length_lenses = [
        item for item in method_lenses["result"]
        if item["command"]["arguments"][0] == method_lens_uri and
        item["command"]["title"] == "2 references"
    ]
    assert length_lenses, method_lenses

    blocked_highlight_uri = "file:///tmp/vjls-highlight-blocked.vj"
    blocked_highlight_source = "func main() -> int { return 1 }\n"
    blocked_highlight_messages = [
        {"jsonrpc": "2.0", "id": 114, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": blocked_highlight_uri, "version": 1, "languageId": "vj", "text": blocked_highlight_source}
        }},
        {"jsonrpc": "2.0", "id": 115, "method": "textDocument/documentHighlight", "params": {
            "textDocument": {"uri": blocked_highlight_uri}, "position": {"line": 0, "character": 22}
        }},
        {"jsonrpc": "2.0", "id": 116, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    blocked_highlight_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in blocked_highlight_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert blocked_highlight_run.returncode == 0, blocked_highlight_run.stderr.decode("utf-8", errors="replace")
    blocked_highlight_responses = read_frames(blocked_highlight_run.stdout)
    blocked_highlight = next(response for response in blocked_highlight_responses if response.get("id") == 115)
    assert blocked_highlight["result"] is None

    composite_inlay_uri = "file:///tmp/vjls-inlay-composite.vj"
    composite_inlay_source = (
        "struct Point { x: int }\n"
        "func main() -> int {\n"
        "    let points = [Point { x: 1 }]\n"
        "    let values = [1, 2]\n"
        "    return points[0].x + values[0]\n"
        "}\n"
    )
    composite_inlay_messages = [
        {"jsonrpc": "2.0", "id": 117, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": composite_inlay_uri, "version": 1, "languageId": "vj", "text": composite_inlay_source}
        }},
        {"jsonrpc": "2.0", "id": 118, "method": "textDocument/inlayHint", "params": {
            "textDocument": {"uri": composite_inlay_uri},
            "range": {"start": {"line": 0, "character": 0}, "end": {"line": 6, "character": 0}},
        }},
        {"jsonrpc": "2.0", "id": 119, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    composite_inlay_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in composite_inlay_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert composite_inlay_run.returncode == 0, composite_inlay_run.stderr.decode("utf-8", errors="replace")
    composite_inlay_responses = read_frames(composite_inlay_run.stdout)
    composite_inlay = next(response for response in composite_inlay_responses if response.get("id") == 118)
    assert {hint["label"] for hint in composite_inlay["result"]} >= {": [Point]", ": [int]"}

    invalid_extract_uri = "file:///tmp/vjls-invalid-extract.vj"
    invalid_extract_source = (
        "func main() -> int {\n"
        "    let value = (1 + 2)\n"
        "    return value\n"
        "}\n"
    )
    invalid_extract_messages = [
        {"jsonrpc": "2.0", "id": 120, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": invalid_extract_uri, "version": 1,
                              "languageId": "vj", "text": invalid_extract_source}
        }},
        {"jsonrpc": "2.0", "id": 121, "method": "textDocument/codeAction", "params": {
            "textDocument": {"uri": invalid_extract_uri},
            "range": {"start": {"line": 1, "character": 16},
                      "end": {"line": 1, "character": 22}},
            "context": {"only": ["refactor.extract"], "diagnostics": []},
        }},
        {"jsonrpc": "2.0", "id": 122, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    invalid_extract_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in invalid_extract_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert invalid_extract_run.returncode == 0, invalid_extract_run.stderr.decode("utf-8", errors="replace")
    invalid_extract_responses = read_frames(invalid_extract_run.stdout)
    invalid_extract = next(response for response in invalid_extract_responses if response.get("id") == 121)
    assert invalid_extract["result"] == []

    alias_import_uri = "file:///tmp/vjls-unused-import-alias.vj"
    alias_import_source = (
        "import { keep, orig as dead, tail } from \"m\"\r\n"
        "func main() -> int { return keep }\r\n"
    )
    alias_import_messages = [
        {"jsonrpc": "2.0", "id": 123, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": alias_import_uri, "version": 1,
                              "languageId": "vj", "text": alias_import_source}
        }},
        {"jsonrpc": "2.0", "id": 124, "method": "textDocument/codeAction", "params": {
            "textDocument": {"uri": alias_import_uri},
            "range": {"start": {"line": 0, "character": 23},
                      "end": {"line": 0, "character": 27}},
            "context": {"only": ["quickfix"], "diagnostics": [{
                "code": "unused-import",
                "range": {"start": {"line": 0, "character": 23},
                          "end": {"line": 0, "character": 27}},
                "message": "unused import",
            }]},
        }},
        {"jsonrpc": "2.0", "id": 125, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    alias_import_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in alias_import_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert alias_import_run.returncode == 0, alias_import_run.stderr.decode("utf-8", errors="replace")
    alias_import_responses = read_frames(alias_import_run.stdout)
    alias_import_actions = next(response for response in alias_import_responses if response.get("id") == 124)
    remove_alias = next(action for action in alias_import_actions["result"]
                        if action["title"] == "Remove unused import 'dead'")
    remove_alias_edit = remove_alias["edit"]["changes"][alias_import_uri][0]
    assert remove_alias_edit["newText"] == ""
    assert remove_alias_edit["range"] == {
        "start": {"line": 0, "character": 15},
        "end": {"line": 0, "character": 29},
    }

    late_import_uri = "file:///tmp/vjls-late-imports.vj"
    late_import_source = (
        "func main() -> int { return 0 }\n"
        "import { zeta, alpha as a } from \"std/z\"\n"
        "import { beta } from \"std/a\"\n"
    )
    late_import_messages = [
        {"jsonrpc": "2.0", "id": 126, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": late_import_uri, "version": 1,
                              "languageId": "vj", "text": late_import_source}
        }},
        {"jsonrpc": "2.0", "id": 127, "method": "textDocument/codeAction", "params": {
            "textDocument": {"uri": late_import_uri},
            "range": {"start": {"line": 0, "character": 0},
                      "end": {"line": 0, "character": 0}},
            "context": {"only": ["source.organizeImports"], "diagnostics": []},
        }},
        {"jsonrpc": "2.0", "id": 128, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    late_import_run = subprocess.run(
        [binary, "--stdio"], input=b"".join(frame(message) for message in late_import_messages),
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    assert late_import_run.returncode == 0, late_import_run.stderr.decode("utf-8", errors="replace")
    late_import_responses = read_frames(late_import_run.stdout)
    late_import_actions = next(response for response in late_import_responses if response.get("id") == 127)
    assert len(late_import_actions["result"]) == 1
    late_import_edit = late_import_actions["result"][0]["edit"]["changes"][late_import_uri][0]
    assert late_import_edit["range"] == {
        "start": {"line": 1, "character": 0},
        "end": {"line": 3, "character": 0},
    }
    assert late_import_edit["newText"] == (
        "import { beta } from \"std/a\"\n"
        "import { alpha as a, zeta } from \"std/z\"\n"
    )

    print("vjls stdio contract: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
