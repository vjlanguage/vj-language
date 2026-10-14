#!/usr/bin/env python3
"""Exercise real VM/native HTTP listeners with delayed and malformed input."""

from __future__ import annotations

import argparse
import os
import socket
import subprocess
import tempfile
import time
from pathlib import Path


FIXTURE = "benchmarks/http/vjExpressBenchmarkServer.vj"


def wait_for_port(port: int, process: subprocess.Popen[bytes]) -> None:
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(f"listener exited before readiness: {process.returncode}")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.02)
    raise RuntimeError("listener did not become ready")


def stop(process: subprocess.Popen[bytes]) -> None:
    if process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=2)


def exchange(command: list[str], port: int, payload: bytes, delay: float) -> bytes:
    environment = os.environ.copy()
    environment["BENCHMARK_PORT"] = str(port)
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=environment)
    try:
        wait_for_port(port, process)
        with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
            client.settimeout(2)
            for byte in payload:
                try:
                    client.sendall(bytes((byte,)))
                except BrokenPipeError:
                    break
                time.sleep(delay)
            try:
                client.shutdown(socket.SHUT_WR)
            except OSError:
                pass
            response = bytearray()
            while True:
                try:
                    chunk = client.recv(4096)
                except (socket.timeout, ConnectionResetError):
                    break
                if not chunk:
                    break
                response.extend(chunk)
        return bytes(response)
    finally:
        stop(process)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--artifact-root", type=Path, required=True)
    args = parser.parse_args()
    vj = str(args.vj.resolve())
    fixture = str(args.artifact_root.resolve().parents[3] / FIXTURE)
    with tempfile.TemporaryDirectory(prefix="vj-b08-slow-client-") as directory:
        native = Path(directory) / "vj-express-native"
        subprocess.run(
            [vj, "build", fixture, "--opt", "2", "--emit", "exe", "-o", str(native)],
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            env=os.environ.copy(),
        )
        commands = {
            "vm": [vj, "run", fixture],
            "native": [str(native)],
        }
        positive = b"GET /health HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n"
        negative = b"GET /health HTTP/1.1\nHost: 127.0.0.1\nConnection: close\n\n"
        port = 39331
        for mode, command in commands.items():
            response = exchange(command, port, positive, 0.003)
            if b"HTTP/1.1 200" not in response or b'"status":"ok"' not in response:
                raise RuntimeError(f"{mode} delayed valid request failed: {response!r}")
            response = exchange(command, port, negative, 0.003)
            if b"HTTP/1.1 200" in response or b'"status":"ok"' in response:
                raise RuntimeError(f"{mode} malformed slow request was accepted: {response!r}")
            print(f"{mode}: delayed valid request PASS; malformed slow request negative PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
