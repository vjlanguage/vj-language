#!/usr/bin/env python3
"""Compare rich LSP responses from native vjls and the TS compatibility server."""

from __future__ import annotations

import json
import os
import select
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
CORPUS = ROOT / "tests/lsp/corpus"


def frame(message: dict[str, Any]) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return b"Content-Length: " + str(len(payload)).encode() + b"\r\n\r\n" + payload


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


def read_available_frames(buffer: bytes) -> tuple[list[dict[str, Any]], bytes]:
    frames: list[dict[str, Any]] = []
    while True:
        separator = buffer.find(b"\r\n\r\n")
        if separator < 0:
            return frames, buffer
        header = buffer[:separator]
        length = next(
            int(line.split(b":", 1)[1].strip())
            for line in header.split(b"\r\n")
            if line.lower().startswith(b"content-length:")
        )
        start = separator + 4
        if len(buffer) < start + length:
            return frames, buffer
        payload = buffer[start:start + length]
        buffer = buffer[start + length:]
        frames.append(json.loads(payload))


def position(source: str, needle: str) -> dict[str, int]:
    offset = source.index(needle)
    line = source.count("\n", 0, offset)
    line_start = source.rfind("\n", 0, offset) + 1
    return {"line": line, "character": offset - line_start}


def response_map(responses: list[dict[str, Any]]) -> dict[int, dict[str, Any]]:
    return {int(item["id"]): item for item in responses if "id" in item}


def run_server(command: list[str], cwd: Path, messages: list[dict[str, Any]]) -> dict[int, dict[str, Any]]:
    process = subprocess.Popen(
        command,
        cwd=cwd,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    assert process.stdin is not None
    assert process.stdout is not None
    process.stdin.write(b"".join(frame(message) for message in messages[:-1]))
    process.stdin.flush()
    buffer = b""
    responses: list[dict[str, Any]] = []
    deadline = time.monotonic() + 15
    sent_exit = False
    shutdown_id = next(
        int(message["id"])
        for message in messages
        if message.get("method") == "shutdown" and "id" in message
    )
    while time.monotonic() < deadline and process.poll() is None:
        ready, _, _ = select.select([process.stdout], [], [], 0.1)
        if not ready:
            continue
        chunk = os.read(process.stdout.fileno(), 65536)
        if not chunk:
            break
        buffer += chunk
        new_frames, buffer = read_available_frames(buffer)
        responses.extend(new_frames)
        if any(response.get("id") == shutdown_id for response in responses):
            process.stdin.write(frame(messages[-1]))
            process.stdin.flush()
            sent_exit = True
            break

    if not sent_exit and process.poll() is None:
        process.stdin.write(frame(messages[-1]))
        process.stdin.flush()
    process.stdin.close()
    # communicate() attempts to flush stdin when the handle is still
    # attached; after an explicit close Python 3.10 raises ValueError on
    # Linux. Detach the closed stream before collecting the child output.
    process.stdin = None
    remaining_stdout, remaining_stderr = process.communicate()
    responses.extend(read_frames(buffer + remaining_stdout) if buffer or remaining_stdout else [])
    if process.returncode != 0:
        raise AssertionError(
            f"{command[0]} exited {process.returncode}: "
            f"stderr={remaining_stderr.decode(errors='replace')}"
        )
    if remaining_stderr:
        raise AssertionError(f"{command[0]} wrote stderr: {remaining_stderr.decode(errors='replace')}")
    return response_map(responses)


def result(responses: dict[int, dict[str, Any]], request_id: int) -> Any:
    response = responses[request_id]
    if "error" in response:
        raise AssertionError(f"request {request_id} failed: {response['error']}")
    return response.get("result")


def comparable(value: Any, *, strip_data: bool) -> Any:
    if isinstance(value, dict):
        return {
            key: comparable(item, strip_data=strip_data)
            for key, item in sorted(value.items())
            if not (strip_data and key == "data")
        }
    if isinstance(value, list):
        return [comparable(item, strip_data=strip_data) for item in value]
    return value


def assert_same(native: dict[int, dict[str, Any]], typescript: dict[int, dict[str, Any]], request_id: int) -> None:
    native_result = result(native, request_id)
    typescript_result = result(typescript, request_id)
    if request_id == 7:
        # Both servers expose use-site references in the GA contract. The TS
        # server also returns the declaration location; strip that protocol-
        # harmless self-location before comparing the actual reference graph.
        def usage_only(value: Any) -> Any:
            if not isinstance(value, list):
                return value
            normalized: list[Any] = []
            for lens in value:
                if not isinstance(lens, dict):
                    normalized.append(lens)
                    continue
                command = lens.get("command")
                arguments = command.get("arguments") if isinstance(command, dict) else None
                if isinstance(arguments, list) and len(arguments) >= 3 and isinstance(arguments[2], list):
                    position = arguments[1]
                    locations = [location for location in arguments[2]
                                 if not isinstance(position, dict) or
                                 not isinstance(location, dict) or
                                 location.get("range", {}).get("start") != position]
                    clone = dict(lens)
                    clone_command = dict(command)
                    clone_arguments = list(arguments)
                    clone_arguments[2] = locations
                    clone_command["arguments"] = clone_arguments
                    clone_command["title"] = f"{len(locations)} reference" + ("" if len(locations) == 1 else "s")
                    clone["command"] = clone_command
                    normalized.append(clone)
                else:
                    normalized.append(lens)
            return normalized
        native_result = usage_only(native_result)
        typescript_result = usage_only(typescript_result)
    # Rich-response `data` fields are server-local resolve handles rather than
    # user-visible payloads. Keep this exclusion explicit so a payload-bearing
    # request cannot silently inherit it.
    native_value = comparable(native_result, strip_data=True)
    typescript_value = comparable(typescript_result, strip_data=True)
    if native_value != typescript_value:
        raise AssertionError(
            f"rich response {request_id} differs\n"
            f"native={json.dumps(native_value, indent=2, sort_keys=True)}\n"
            f"typescript={json.dumps(typescript_value, indent=2, sort_keys=True)}"
        )


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_vjls_ts_native_rich_parity.py <vjls>")

    feature_path = CORPUS / "editorFeatures.vj"
    valid_path = CORPUS / "validModule.vj"
    undefined_path = CORPUS / "semanticUndefined.vj"
    nested_path = CORPUS / "nestedScopes.vj"
    imports_path = CORPUS / "organizeImports.vj"
    method_highlight_path = CORPUS / "documentHighlightMethodDispatch.vj"
    document_links_path = CORPUS / "documentLinksComments.vj"
    linked_editing_path = CORPUS / "linkedEditingScopes.vj"
    inlay_scopes_path = CORPUS / "inlayHintScopes.vj"
    pattern_inlay_path = CORPUS / "matchPatternInlay.vj"
    feature_uri = feature_path.as_uri()
    valid_uri = valid_path.as_uri()
    undefined_uri = undefined_path.as_uri()
    nested_uri = nested_path.as_uri()
    imports_uri = imports_path.as_uri()
    method_highlight_uri = method_highlight_path.as_uri()
    document_links_uri = document_links_path.as_uri()
    linked_editing_uri = linked_editing_path.as_uri()
    inlay_scopes_uri = inlay_scopes_path.as_uri()
    pattern_inlay_uri = pattern_inlay_path.as_uri()
    feature_source = feature_path.read_text(encoding="utf-8")
    undefined_source = undefined_path.read_text(encoding="utf-8")
    nested_source = nested_path.read_text(encoding="utf-8")
    imports_source = imports_path.read_text(encoding="utf-8")
    method_highlight_source = method_highlight_path.read_text(encoding="utf-8")
    document_links_source = document_links_path.read_text(encoding="utf-8")
    linked_editing_source = linked_editing_path.read_text(encoding="utf-8")
    inlay_scopes_source = inlay_scopes_path.read_text(encoding="utf-8")
    pattern_inlay_source = pattern_inlay_path.read_text(encoding="utf-8")

    messages: list[dict[str, Any]] = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {
            "rootUri": CORPUS.as_uri(),
            "workspaceFolders": [{"uri": CORPUS.as_uri(), "name": "vj-lsp-corpus"}],
        }},
        {"jsonrpc": "2.0", "method": "initialized", "params": {}},
    ]
    for uri, path, source in (
        (feature_uri, feature_path, feature_source),
        (valid_uri, valid_path, valid_path.read_text(encoding="utf-8")),
        (undefined_uri, undefined_path, undefined_source),
        (nested_uri, nested_path, nested_source),
        (imports_uri, imports_path, imports_source),
        (method_highlight_uri, method_highlight_path, method_highlight_source),
        (document_links_uri, document_links_path, document_links_source),
        (linked_editing_uri, linked_editing_path, linked_editing_source),
        (inlay_scopes_uri, inlay_scopes_path, inlay_scopes_source),
        (pattern_inlay_uri, pattern_inlay_path, pattern_inlay_source),
    ):
        messages.append({
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": uri, "version": 1, "languageId": "vj", "text": source
            }},
        })

    local = position(feature_source, "local")
    linked_feature_position = position(feature_source, "same")
    widget = position(feature_source, "Widget")
    source_end = {"line": feature_source.count("\n") + 1, "character": 0}
    value_start = position(nested_source, "value + 1")
    value_end = dict(value_start)
    value_end["character"] += len("value + 1")
    statement_start = position(nested_source, "let nested")
    statement_end_offset = nested_source.index("return nested") + len("return nested;")
    statement_end = {
        "line": nested_source.count("\n", 0, statement_end_offset),
        "character": statement_end_offset - nested_source.rfind("\n", 0, statement_end_offset) - 1,
    }
    undefined_pos = position(undefined_source, "missingValue")
    undefined_end = dict(undefined_pos)
    undefined_end["character"] += len("missingValue")
    method_highlight_position = position(method_highlight_source, "alpha.run")
    method_highlight_position["character"] += 2
    outer_value_offset = linked_editing_source.rfind("return value") + len("return ")
    outer_value_position = {
        "line": linked_editing_source.count("\n", 0, outer_value_offset),
        "character": outer_value_offset - linked_editing_source.rfind("\n", 0, outer_value_offset) - 1,
    }
    local_answer_offset = linked_editing_source.index("let answer") + len("let ")
    local_answer_position = {
        "line": linked_editing_source.count("\n", 0, local_answer_offset),
        "character": local_answer_offset - linked_editing_source.rfind("\n", 0, local_answer_offset) - 1,
    }
    pattern_use_position = position(pattern_inlay_source, "number + 1")
    inlay_scopes_end = {
        "line": inlay_scopes_source.count("\n") + 1,
        "character": 0,
    }
    renderable_item = {
        "name": "Renderable",
        "kind": 11,
        "detail": "interface",
        "uri": feature_uri,
        "range": {
            "start": {"line": 2, "character": 10},
            "end": {"line": 4, "character": 1},
        },
        "selectionRange": {
            "start": {"line": 2, "character": 10},
            "end": {"line": 2, "character": 20},
        },
        "data": {"name": "Renderable"},
    }
    messages.extend([
        {"jsonrpc": "2.0", "id": 2, "method": "textDocument/documentHighlight", "params": {"textDocument": {"uri": feature_uri}, "position": local}},
        {"jsonrpc": "2.0", "id": 3, "method": "textDocument/documentLink", "params": {"textDocument": {"uri": feature_uri}}},
        {"jsonrpc": "2.0", "id": 4, "method": "textDocument/linkedEditingRange", "params": {"textDocument": {"uri": feature_uri}, "position": linked_feature_position}},
        {"jsonrpc": "2.0", "id": 5, "method": "textDocument/inlayHint", "params": {"textDocument": {"uri": feature_uri}, "range": {"start": {"line": 0, "character": 0}, "end": source_end}}},
        {"jsonrpc": "2.0", "id": 6, "method": "textDocument/prepareTypeHierarchy", "params": {"textDocument": {"uri": feature_uri}, "position": widget}},
        {"jsonrpc": "2.0", "id": 7, "method": "textDocument/codeLens", "params": {"textDocument": {"uri": feature_uri}}},
        {"jsonrpc": "2.0", "id": 8, "method": "completionItem/resolve", "params": {"kind": 13, "data": {"withoutLabel": True}}},
        {
            "jsonrpc": "2.0",
            "id": 9,
            "method": "textDocument/codeAction",
            "params": {
                "textDocument": {"uri": undefined_uri},
                "range": {"start": undefined_pos, "end": undefined_end},
                "context": {"only": ["quickfix"], "diagnostics": [{
                    "code": "undefined-variable",
                    "range": {"start": undefined_pos, "end": undefined_end},
                    "message": "undefined variable",
                }]},
            },
        },
        {"jsonrpc": "2.0", "id": 10, "method": "textDocument/codeAction", "params": {"textDocument": {"uri": nested_uri}, "range": {"start": value_start, "end": value_end}, "context": {"only": ["refactor.extract"], "diagnostics": []}}},
        {"jsonrpc": "2.0", "id": 11, "method": "textDocument/codeAction", "params": {"textDocument": {"uri": imports_uri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": imports_source.count("\n") + 1, "character": 0}}, "context": {"only": ["source.organizeImports"], "diagnostics": []}}},
        {"jsonrpc": "2.0", "id": 12, "method": "textDocument/documentHighlight", "params": {"textDocument": {"uri": method_highlight_uri}, "position": method_highlight_position}},
        {"jsonrpc": "2.0", "id": 13, "method": "textDocument/definition", "params": {"textDocument": {"uri": method_highlight_uri}, "position": method_highlight_position}},
        {"jsonrpc": "2.0", "id": 14, "method": "textDocument/documentLink", "params": {"textDocument": {"uri": document_links_uri}}},
        {"jsonrpc": "2.0", "id": 15, "method": "textDocument/linkedEditingRange", "params": {"textDocument": {"uri": linked_editing_uri}, "position": outer_value_position}},
        {"jsonrpc": "2.0", "id": 16, "method": "textDocument/linkedEditingRange", "params": {"textDocument": {"uri": linked_editing_uri}, "position": local_answer_position}},
        {"jsonrpc": "2.0", "id": 17, "method": "textDocument/inlayHint", "params": {"textDocument": {"uri": inlay_scopes_uri}, "range": {"start": {"line": 0, "character": 0}, "end": inlay_scopes_end}}},
        {"jsonrpc": "2.0", "id": 18, "method": "typeHierarchy/supertypes", "params": {"item": renderable_item}},
        {"jsonrpc": "2.0", "id": 19, "method": "typeHierarchy/subtypes", "params": {"item": renderable_item}},
        {"jsonrpc": "2.0", "id": 20, "method": "textDocument/codeAction", "params": {"textDocument": {"uri": nested_uri}, "range": {"start": statement_start, "end": statement_end}, "context": {"only": ["refactor.extract"], "diagnostics": []}}},
        {"jsonrpc": "2.0", "id": 21, "method": "textDocument/inlayHint", "params": {"textDocument": {"uri": pattern_inlay_uri}, "range": {"start": {"line": 0, "character": 0}, "end": {"line": pattern_inlay_source.count("\n") + 1, "character": 0}}}},
        {"jsonrpc": "2.0", "id": 22, "method": "textDocument/hover", "params": {"textDocument": {"uri": pattern_inlay_uri}, "position": pattern_use_position}},
        {"jsonrpc": "2.0", "id": 23, "method": "textDocument/definition", "params": {"textDocument": {"uri": pattern_inlay_uri}, "position": pattern_use_position}},
        {"jsonrpc": "2.0", "id": 24, "method": "textDocument/references", "params": {"textDocument": {"uri": pattern_inlay_uri}, "position": pattern_use_position, "context": {"includeDeclaration": True}}},
        {"jsonrpc": "2.0", "id": 25, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ])

    native = run_server([sys.argv[1], "--stdio"], ROOT, messages)
    typescript = run_server(["node", "server/dist/server.js", "--stdio"], ROOT / "vscode-vj", messages)
    for request_id in range(2, 25):
        assert_same(native, typescript, request_id)

    # Equality alone is insufficient: two backends can agree on an empty
    # response while both silently fail to implement the advertised feature.
    required_non_empty = {
        2: "document highlight",
        3: "document links",
        4: "linked editing",
        5: "inlay hints",
        6: "type hierarchy preparation",
        7: "code lens",
        9: "quick fix",
        10: "extract refactor",
        11: "organize imports",
        12: "method document highlight",
        13: "method definition",
        14: "comment document links",
        15: "outer linked editing",
        16: "import-shadow linked editing",
        17: "scoped inlay hints",
        19: "type hierarchy subtypes",
        20: "extract function",
        21: "match type-pattern inlay hints",
        22: "match type-pattern hover",
        23: "match type-pattern definition",
        24: "match type-pattern references",
    }
    for request_id, label in required_non_empty.items():
        value = result(native, request_id)
        has_payload = bool(value) if isinstance(value, (list, dict)) else False
        if not has_payload:
            raise AssertionError(f"rich response {request_id} ({label}) is empty: {value!r}")
    resolved = result(native, 8)
    if not isinstance(resolved, dict):
        raise AssertionError("completion resolve returned no completion item")
    extract_function_actions = result(native, 20)
    if not isinstance(extract_function_actions, list) or not any(
        isinstance(action, dict) and action.get("title") == "Extract function 'extractedFn'"
        for action in extract_function_actions
    ):
        raise AssertionError("extract function response did not contain the expected action")
    print("vjls TS/native rich parity: PASS (23 requests)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
