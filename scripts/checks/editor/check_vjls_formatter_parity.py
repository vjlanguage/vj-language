#!/usr/bin/env python3
"""Compare vjls formatting edits with the canonical native vjfmt output."""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests" / "lsp" / "corpus" / "validModule.vj"


def frame(message: Any) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return b"Content-Length: " + str(len(payload)).encode("ascii") + b"\r\n\r\n" + payload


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


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: check_vjls_formatter_parity.py <vjls> <vjfmt>")
    vjls, vjfmt = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="vjls-formatter-parity-") as raw:
        formatted_path = Path(raw) / SOURCE.name
        shutil.copyfile(SOURCE, formatted_path)
        formatter = subprocess.run([vjfmt, str(formatted_path)], capture_output=True, check=False)
        assert formatter.returncode == 0, formatter.stderr.decode(errors="replace")
        expected = formatted_path.read_text(encoding="utf-8")

    uri = SOURCE.as_uri()
    messages = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {"jsonrpc": "2.0", "method": "textDocument/didOpen", "params": {
            "textDocument": {"uri": uri, "version": 1, "languageId": "vj",
                              "text": SOURCE.read_text(encoding="utf-8")},
        }},
        {"jsonrpc": "2.0", "id": 2, "method": "textDocument/formatting", "params": {
            "textDocument": {"uri": uri}, "options": {"tabSize": 4, "insertSpaces": True},
        }},
        {"jsonrpc": "2.0", "id": 3, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    run = subprocess.run([vjls, "--stdio"], input=b"".join(frame(m) for m in messages),
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    assert run.returncode == 0, run.stderr.decode(errors="replace")
    assert not run.stderr, run.stderr.decode(errors="replace")
    response = next(message for message in read_frames(run.stdout) if message.get("id") == 2)
    assert "error" not in response
    edits = response["result"]
    actual = edits[0]["newText"] if edits else SOURCE.read_text(encoding="utf-8")
    assert actual == expected, "vjls formatting edit differs from vjfmt output"
    print("vjls formatter parity: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
