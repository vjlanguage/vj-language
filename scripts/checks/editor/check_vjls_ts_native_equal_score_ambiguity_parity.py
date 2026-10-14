#!/usr/bin/env python3
"""Compare equal-score constrained-method diagnostics from native vjls and TS."""

from __future__ import annotations

import json
import os
import select
import subprocess
import sys
import time
from pathlib import Path
from typing import Any

from check_vjls_ts_native_rich_parity import (
    CORPUS,
    ROOT,
    frame,
    read_available_frames,
    read_frames,
)


CASES = (
    (
        CORPUS / "ambiguousEqualScoreConstraint.vj",
        "Ambiguous constrained method 'ping'",
    ),
)


def run_server_notifications(
    command: list[str], cwd: Path, messages: list[dict[str, Any]]
) -> list[dict[str, Any]]:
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
    process.stdin = None
    remaining_stdout, remaining_stderr = process.communicate()
    responses.extend(read_frames(buffer + remaining_stdout) if buffer or remaining_stdout else [])
    if process.returncode != 0:
        raise AssertionError(
            f"{command[0]} exited {process.returncode}: "
            f"stderr={remaining_stderr.decode(errors='replace')}"
        )
    if remaining_stderr:
        raise AssertionError(
            f"{command[0]} wrote stderr: {remaining_stderr.decode(errors='replace')}"
        )
    return responses


def diagnostic_messages(responses: list[dict[str, Any]], uri: str) -> list[str]:
    messages: list[str] = []
    for response in responses:
        if response.get("method") != "textDocument/publishDiagnostics":
            continue
        params = response.get("params") or {}
        if params.get("uri") != uri:
            continue
        for item in params.get("diagnostics") or []:
            if isinstance(item, dict) and isinstance(item.get("message"), str):
                messages.append(item["message"])
    return messages


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit(
            "usage: check_vjls_ts_native_equal_score_ambiguity_parity.py <vjls>"
        )

    for path, expected in CASES:
        uri = path.as_uri()
        source = path.read_text(encoding="utf-8")
        messages: list[dict[str, Any]] = [
            {
                "jsonrpc": "2.0",
                "id": 1,
                "method": "initialize",
                "params": {
                    "rootUri": CORPUS.as_uri(),
                    "workspaceFolders": [{"uri": CORPUS.as_uri(), "name": "vj-lsp-corpus"}],
                },
            },
            {"jsonrpc": "2.0", "method": "initialized", "params": {}},
            {
                "jsonrpc": "2.0",
                "method": "textDocument/didOpen",
                "params": {
                    "textDocument": {
                        "uri": uri,
                        "languageId": "vj",
                        "version": 1,
                        "text": source,
                    }
                },
            },
            {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
            {"jsonrpc": "2.0", "method": "exit"},
        ]
        native = run_server_notifications([sys.argv[1], "--stdio"], ROOT, messages)
        typescript = run_server_notifications(
            ["node", "server/dist/server.js", "--stdio"], ROOT / "vscode-vj", messages
        )
        native_messages = diagnostic_messages(native, uri)
        typescript_messages = diagnostic_messages(typescript, uri)
        if expected not in native_messages:
            raise AssertionError(
                f"native missing {expected!r} for {path.name}: {native_messages}"
            )
        if expected not in typescript_messages:
            raise AssertionError(
                f"typescript missing {expected!r} for {path.name}: "
                f"{typescript_messages}"
            )
        print(f"ok {path.name}: {expected}")

    print(f"vjls TS/native equal-score ambiguity parity: PASS ({len(CASES)} cases)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
