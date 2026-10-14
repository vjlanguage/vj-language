#!/usr/bin/env python3
"""Verify that the real VJ language-server process consumes canonical metadata."""

from __future__ import annotations

import os
import json
from pathlib import Path
import select
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[3]


class LspProcess:
    def __init__(self, command: list[str]) -> None:
        self.process = subprocess.Popen(
            command, cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        self.next_id = 1

    def send(self, method: str, params: object, request: bool = True) -> int | None:
        identifier = self.next_id if request else None
        if request:
            self.next_id += 1
        message: dict[str, object] = {"jsonrpc": "2.0", "method": method, "params": params}
        if identifier is not None:
            message["id"] = identifier
        encoded = json.dumps(message, separators=(",", ":")).encode()
        assert self.process.stdin is not None
        self.process.stdin.write(f"Content-Length: {len(encoded)}\r\n\r\n".encode())
        self.process.stdin.write(encoded)
        self.process.stdin.flush()
        return identifier

    def receive_response(self, identifier: int) -> dict[str, object]:
        assert self.process.stdout is not None
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            line = self.process.stdout.readline()
            if not line:
                break
            if not line.lower().startswith(b"content-length:"):
                continue
            length = int(line.split(b":", 1)[1].strip())
            separator = self.process.stdout.readline()
            if separator not in (b"\r\n", b"\n"):
                raise RuntimeError("invalid LSP header separator")
            body = self.process.stdout.read(length)
            message = json.loads(body)
            if "id" in message and message["id"] == identifier:
                return message
            # The server registers capabilities through client requests. A
            # minimal client acknowledges them so the protocol can progress.
            if "id" in message and "method" in message:
                response = {"jsonrpc": "2.0", "id": message["id"], "result": None}
                encoded = json.dumps(response, separators=(",", ":")).encode()
                assert self.process.stdin is not None
                self.process.stdin.write(f"Content-Length: {len(encoded)}\r\n\r\n".encode())
                self.process.stdin.write(encoded)
                self.process.stdin.flush()
        exit_code = self.process.poll()
        stderr = ""
        if exit_code is not None and self.process.stderr is not None:
            stderr = self.process.stderr.read().decode(errors="replace").strip()
        details = f"; process exit code {exit_code}" if exit_code is not None else ""
        if stderr:
            details += f"; stderr: {stderr}"
        raise RuntimeError(f"LSP response {identifier} was not received{details}")

    def acknowledge_pending_requests(self) -> None:
        assert self.process.stdout is not None
        while select.select([self.process.stdout], [], [], 0.1)[0]:
            line = self.process.stdout.readline()
            if not line or not line.lower().startswith(b"content-length:"):
                continue
            length = int(line.split(b":", 1)[1].strip())
            self.process.stdout.readline()
            message = json.loads(self.process.stdout.read(length))
            if "id" in message and "method" in message:
                response = {"jsonrpc": "2.0", "id": message["id"], "result": None}
                encoded = json.dumps(response, separators=(",", ":")).encode()
                assert self.process.stdin is not None
                self.process.stdin.write(f"Content-Length: {len(encoded)}\r\n\r\n".encode())
                self.process.stdin.write(encoded)
                self.process.stdin.flush()

    def close(self) -> None:
        try:
            if self.process.poll() is None:
                try:
                    self.send("exit", {}, request=False)
                except BrokenPipeError:
                    pass
        finally:
            if self.process.poll() is None:
                self.process.kill()
            self.process.wait(timeout=5)


def main() -> int:
    vj = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    server = ROOT / "vscode-vj/server/dist/server.js"
    fixture = ROOT / "tests/misc/testReflectLspMetadata.vj"
    with tempfile.TemporaryDirectory(prefix="vj-introspection-lsp-") as raw:
        workdir = Path(raw)
        sidecar = workdir / "fixture.metadata.bin"
        build = subprocess.run(
            [str(vj), "build", "--debug", "--metadata=full", "--emit", "exe",
             "--metadata-sidecar", str(sidecar), str(fixture)],
            cwd=workdir, text=True, capture_output=True, check=False,
        )
        if build.returncode != 0:
            print(build.stdout, end="")
            print(build.stderr, end="")
            return build.returncode

        client = LspProcess(["node", str(server), "--stdio"])
        try:
            initialize_id = client.send("initialize", {
                "processId": None,
                "rootUri": None,
                "capabilities": {},
            })
            assert initialize_id is not None
            initialize = client.receive_response(initialize_id)
            if "result" not in initialize:
                raise RuntimeError("language server failed to initialize")
            client.send("initialized", {}, request=False)
            time.sleep(0.2)
            client.acknowledge_pending_requests()
            client.send("workspace/didChangeConfiguration", {
                "settings": {"vj": {
                    "compilerPath": str(vj),
                    "metadataPath": str(sidecar),
                    "maxNumberOfProblems": 100,
                }}
            }, request=False)
            uri = "file:///tmp/vj-introspection-lsp-client.vj"
            client.send("textDocument/didOpen", {
                "textDocument": {"uri": uri, "languageId": "vj", "version": 1,
                                  "text": "ReflectWidget"}
            }, request=False)
            time.sleep(0.2)
            client.acknowledge_pending_requests()
            completion_id = client.send("textDocument/completion", {
                "textDocument": {"uri": uri}, "position": {"line": 0, "character": 13}
            })
            assert completion_id is not None
            completion = client.receive_response(completion_id)
            result = completion.get("result", [])
            items = result if isinstance(result, list) else result.get("items", [])
            matches = [item for item in items if item.get("label") == "ReflectWidget" and
                       "canonical type #" in item.get("detail", "")]
            if not matches:
                raise RuntimeError("LSP completion did not expose canonical metadata identity: " + json.dumps(items))
            definition_id = client.send("textDocument/definition", {
                "textDocument": {"uri": uri}, "position": {"line": 0, "character": 5}
            })
            assert definition_id is not None
            definition = client.receive_response(definition_id)
            locations_result = definition.get("result", [])
            locations = locations_result if isinstance(locations_result, list) else [locations_result]
            if not locations or str(fixture) not in locations[0].get("uri", ""):
                raise RuntimeError("LSP definition did not resolve canonical source span: " + json.dumps(locations))
            print(json.dumps({"lspManifest": "pass", "canonicalType": matches[0],
                              "definition": locations[0]}))
            return 0
        finally:
            client.close()


if __name__ == "__main__":
    raise SystemExit(main())
