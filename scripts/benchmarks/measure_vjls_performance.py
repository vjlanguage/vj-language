#!/usr/bin/env python3
"""Measure native vjls request latency and memory against the GA manifest."""

from __future__ import annotations

import json
import platform
import resource
import statistics
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "docs" / "plan" / "vj-language-native-lsp-ga-performance.json"


def frame(message: Any) -> bytes:
    payload = json.dumps(message, separators=(",", ":")).encode("utf-8")
    return b"Content-Length: " + str(len(payload)).encode("ascii") + b"\r\n\r\n" + payload


def read_frame(stream: Any) -> dict[str, Any]:
    headers: list[bytes] = []
    while True:
        line = stream.readline()
        if not line:
            raise AssertionError("vjls closed before performance response")
        if line == b"\r\n":
            break
        headers.append(line)
    length = next(
        int(line.split(b":", 1)[1].strip())
        for line in headers
        if line.lower().startswith(b"content-length:")
    )
    return json.loads(stream.read(length))


def run_case(binary: str, source: str) -> float:
    process = subprocess.Popen(
        [binary, "--stdio"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE
    )
    assert process.stdin is not None and process.stdout is not None
    uri = "file:///tmp/vjls-performance.vj"

    def send(message: Any) -> None:
        process.stdin.write(frame(message))
        process.stdin.flush()

    send({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}})
    assert read_frame(process.stdout).get("id") == 1
    send({
        "jsonrpc": "2.0", "method": "textDocument/didOpen",
        "params": {"textDocument": {
            "uri": uri, "version": 1, "languageId": "vj", "text": source,
        }},
    })
    while read_frame(process.stdout).get("method") != "textDocument/publishDiagnostics":
        pass
    start = time.perf_counter()
    send({
        "jsonrpc": "2.0", "id": 2, "method": "textDocument/documentSymbol",
        "params": {"textDocument": {"uri": uri}},
    })
    response = read_frame(process.stdout)
    elapsed_ms = (time.perf_counter() - start) * 1000
    assert response.get("id") == 2 and "error" not in response
    send({"jsonrpc": "2.0", "id": 3, "method": "shutdown", "params": None})
    assert read_frame(process.stdout).get("id") == 3
    send({"jsonrpc": "2.0", "method": "exit"})
    process.stdin.close()
    stderr = process.stderr.read() if process.stderr is not None else b""
    assert process.wait(timeout=10) == 0, stderr.decode(errors="replace")
    assert not stderr, stderr.decode(errors="replace")
    return elapsed_ms


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: measure_vjls_performance.py <vjls>")
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    iterations = int(manifest["corpus"]["iterationsPerCase"])
    sources = [path.read_text(encoding="utf-8") for path in sorted(
        (ROOT / manifest["corpus"]["sourceDirectory"]).glob("*.vj")
    )]
    binding_count = int(manifest["corpus"]["generatedBindingCount"])
    sources.append("\n".join(f"let value{index} = {index};" for index in range(binding_count)) + "\n")
    samples = [run_case(sys.argv[1], source) for source in sources for _ in range(iterations)]
    p95 = max(samples) if len(samples) < 20 else statistics.quantiles(samples, n=20, method="inclusive")[18]
    max_rss = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    max_rss_mib = max_rss / (1024 * 1024 if platform.system() == "Darwin" else 1024)
    budgets = manifest["budgets"]
    report = {
        "platform": platform.platform(),
        "python": platform.python_version(),
        "cases": len(sources),
        "iterations": iterations,
        "samples": len(samples),
        "documentSymbolP95Ms": round(p95, 2),
        "maxResidentSetMiB": round(max_rss_mib, 2),
    }
    print(json.dumps(report, sort_keys=True))
    assert p95 <= float(budgets["documentSymbolP95Ms"]), report
    assert max_rss_mib <= float(budgets["maxResidentSetMiB"]), report
    print("vjls performance budget: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
