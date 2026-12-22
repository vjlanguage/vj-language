#!/usr/bin/env python3
"""Compare native vjls diagnostics with the canonical VJ CLI diagnostics."""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
CASES = (
    (ROOT / "tests/lsp/corpus/syntaxError.vj", re.compile(r"Parse error at line (\d+) near .*: (.+)")),
    (ROOT / "tests/lsp/corpus/workflowInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/lsp/corpus/workflowChooseInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/lsp/corpus/semanticUndefined.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/misc/testGenericDefaultConstraintInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/misc/testInvalidDefaultParameterType.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/misc/testUnknownTypeSurfaceInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/misc/testGenericTypeCompositionInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
    (ROOT / "tests/misc/testMapAnnotationDeferredInvalid.vj", re.compile(r"Parse error at line (\d+) near .*: (.+)")),
    (ROOT / "tests/misc/testUseReservedInvalid.vj", re.compile(r"Parse error at line (\d+) near .*: (.+)")),
    (ROOT / "tests/misc/testGenericUnionAnyCompositionInvalid.vj", re.compile(r":(\d+):\d+: (.+)")),
)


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


def native_diagnostic(binary: str, path: Path) -> tuple[int, str, str]:
    uri = path.as_uri()
    messages = [
        {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}},
        {
            "jsonrpc": "2.0",
            "method": "textDocument/didOpen",
            "params": {"textDocument": {
                "uri": uri,
                "version": 1,
                "languageId": "vj",
                "text": path.read_text(encoding="utf-8"),
            }},
        },
        {"jsonrpc": "2.0", "id": 2, "method": "shutdown", "params": None},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    run = subprocess.run(
        [binary, "--stdio"],
        input=b"".join(frame(message) for message in messages),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    assert run.returncode == 0, run.stderr.decode(errors="replace")
    assert not run.stderr, run.stderr.decode(errors="replace")
    diagnostic_message = next(
        response
        for response in read_frames(run.stdout)
        if response.get("method") == "textDocument/publishDiagnostics"
    )["params"]["diagnostics"][0]
    start = diagnostic_message["range"]["start"]
    return start["line"] + 1, diagnostic_message["message"], diagnostic_message["source"]


def cli_diagnostic(binary: str, path: Path, pattern: re.Pattern[str]) -> tuple[int, str]:
    run = subprocess.run([binary, "run", str(path)], capture_output=True, text=True, check=False)
    output = run.stdout + run.stderr
    match = pattern.search(output) or re.search(r":(\d+):\d+: (.+)", output)
    assert match, f"{path.name}: CLI diagnostic not found in:\n{output}"
    return int(match.group(1)), match.group(2).strip()


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: check_vjls_native_diagnostic_parity.py <vjls> <vj>")
    vjls, vj = sys.argv[1:]
    for path, pattern in CASES:
        cli_line, cli_message = cli_diagnostic(vj, path, pattern)
        lsp_line, lsp_message, source = native_diagnostic(vjls, path)
        assert lsp_line == cli_line, f"{path.name}: line {lsp_line} != CLI line {cli_line}"
        assert lsp_message == cli_message, f"{path.name}: {lsp_message!r} != {cli_message!r}"
        assert source in {"vjls/llstar", "vjls/semantic"}, f"{path.name}: {source}"
    print(f"vjls native diagnostic parity: {len(CASES)} cases passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
