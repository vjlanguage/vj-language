#!/usr/bin/env python3
"""Verify that a native vjls restart can rehydrate an open document snapshot."""

from __future__ import annotations

import json
import subprocess
import sys
from typing import Any


def frame(message: Any) -> bytes:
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


def read_stream_frame(stream: Any) -> dict[str, Any]:
    headers: list[bytes] = []
    while True:
        line = stream.readline()
        if not line:
            raise AssertionError("vjls closed before restart precondition completed")
        if line == b"\r\n":
            break
        headers.append(line)
    length = next(
        int(line.split(b":", 1)[1].strip())
        for line in headers
        if line.lower().startswith(b"content-length:")
    )
    return json.loads(stream.read(length))


def run_session(binary: str, include_symbols: bool) -> list[dict[str, Any]]:
    uri = "file:///tmp/vjls-restart.vj"
    source = "func recovered() {\n    let value = 42;\n    return value;\n}\n"
    messages = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": uri, "version": 1, "languageId": "vj", "text": source,
            }},
        },
    ]
    if include_symbols:
        messages.append({
            "jsonrpc": "2.0", "id": 3, "method": "textDocument/documentSymbol",
            "params": {"textDocument": {"uri": uri}},
        })
    messages.extend([
        {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ])
    run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert run.returncode == 0, run.stderr.decode(errors="replace")
    assert not run.stderr, run.stderr.decode(errors="replace")
    return read_frames(run.stdout)


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_vjls_restart.py <vjls>")
    binary = sys.argv[1]
    first = subprocess.Popen([binary, "--stdio"], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert first.stdin is not None
    first.stdin.write(frame({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}}))
    first.stdin.write(frame({
        "jsonrpc": "2.0", "method": "textDocument/didOpen",
        "params": {"textDocument": {
            "uri": "file:///tmp/vjls-restart.vj", "version": 1,
            "languageId": "vj", "text": "func recovered() { return 42; }\n",
        }},
    }))
    first.stdin.flush()
    assert first.stdout is not None
    assert read_stream_frame(first.stdout)["id"] == 1
    assert read_stream_frame(first.stdout)["method"] == "textDocument/publishDiagnostics"
    first.kill()
    first.wait(timeout=5)

    responses = run_session(binary, include_symbols=True)
    diagnostics = [message for message in responses
                   if message.get("method") == "textDocument/publishDiagnostics"]
    assert diagnostics and diagnostics[-1]["params"]["diagnostics"] == []
    symbols = next(message for message in responses if message.get("id") == 3)
    assert [symbol["name"] for symbol in symbols["result"]] == ["recovered"]
    assert next(message for message in responses if message.get("id") == 2)["result"] is None
    print("vjls restart rehydration: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
