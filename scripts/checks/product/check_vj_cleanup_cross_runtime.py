#!/usr/bin/env python3
"""Pair the current VJ cleanup stress result with an equivalent Node witness."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time


NODE_SOURCE = r'''import { createServer } from "node:http";
import { writeFile, unlink, access } from "node:fs/promises";
const port = Number(process.env.HTTP_COMPUTE_PORT);
const primary = process.env.VJ_CLEANUP_PATH;
const nested = process.env.VJ_CLEANUP_NESTED_PATH;
const cleanup = async () => { for (const file of [nested, primary]) { try { await unlink(file); } catch (error) { if (error.code !== "ENOENT") throw error; } } };
const server = createServer(async (req, res) => {
  if (req.method !== "POST" || req.url !== "/cancel") { res.writeHead(404); res.end(); return; }
  let body = "";
  req.setEncoding("utf8");
  req.on("data", chunk => { body += chunk; });
  const abort = () => { void cleanup(); };
  req.once("aborted", abort);
  res.once("close", () => { if (!res.writableFinished) void cleanup(); });
  try {
    await new Promise((resolve, reject) => { req.once("end", resolve); req.once("error", reject); });
    await writeFile(primary, body);
    if (body === '{"status":"early"}') { res.writeHead(202, {"content-type":"application/json; charset=utf-8"}); res.end(body); return; }
    await writeFile(nested, body);
    process.stdout.write("cleanup-owner-ready\n");
    if (body === '{"status":"complete"}') { res.writeHead(200, {"content-type":"application/json; charset=utf-8"}); res.end(body); return; }
    await new Promise(resolve => setTimeout(resolve, 60000));
    if (!res.writableEnded) { res.writeHead(200, {"content-type":"application/json; charset=utf-8"}); res.end(body); }
  } catch (error) { await cleanup(); if (!res.headersSent) { res.writeHead(500); res.end(); } }
});
server.listen(port, "127.0.0.1", () => process.stdout.write("listener.ready\n"));
const shutdown = async () => { await cleanup(); await new Promise(resolve => server.close(resolve)); process.exit(0); };
process.once("SIGTERM", shutdown); process.once("SIGINT", shutdown);
'''


def wait_for_line(process: subprocess.Popen[str], needle: str) -> None:
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(f"node exited before {needle}: {process.stderr.read()}")
        line = process.stdout.readline()
        if needle in line:
            return
    raise TimeoutError(f"did not observe {needle}")


def post(port: int, body: bytes, *, abort: bool) -> tuple[int | None, bytes]:
    connection = socket.create_connection(("127.0.0.1", port), timeout=5)
    request = (f"POST /cancel HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
               f"Content-Type: application/json\r\nContent-Length: {len(body)}\r\n"
               "Connection: close\r\n\r\n").encode() + body
    connection.sendall(request)
    if abort:
        time.sleep(0.01)
        connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        connection.close()
        return None, b""
    data = b""
    while True:
        chunk = connection.recv(65536)
        if not chunk:
            break
        data += chunk
    connection.close()
    return int(data.split(b" ", 2)[1]), data


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj-evidence", type=Path, required=True)
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    vj_acceptance = json.loads((args.vj_evidence / "acceptance.json").read_text())
    if vj_acceptance.get("status") != "passed-vj-only" or vj_acceptance.get("lanes") != 3:
        raise RuntimeError("current VJ cleanup stress evidence is not passed for all lanes")
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="vj-cleanup-node-") as temp:
        root = Path(temp)
        primary, nested = root / "owned-upload.bin", root / "owned-upload-nested.bin"
        port = socket.socket(); port.bind(("127.0.0.1", 0)); chosen = port.getsockname()[1]; port.close()
        env = os.environ.copy(); env.update({"HTTP_COMPUTE_PORT": str(chosen), "VJ_CLEANUP_PATH": str(primary), "VJ_CLEANUP_NESTED_PATH": str(nested)})
        source = root / "cleanup.mjs"; source.write_text(NODE_SOURCE)
        process = subprocess.Popen(["node", str(source)], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            wait_for_line(process, "listener.ready")
            status_early, _ = post(chosen, b'{"status":"early"}', abort=False)
            status_complete, _ = post(chosen, b'{"status":"complete"}', abort=False)
            for iteration in range(512):
                post(chosen, b'{"status":"cancel"}', abort=True)
                deadline = time.monotonic() + 5
                while primary.exists() or nested.exists():
                    if time.monotonic() >= deadline:
                        raise RuntimeError(f"Node cleanup survived cancellation {iteration}")
                    time.sleep(0.005)
            result = {"statusEarly": status_early, "statusComplete": status_complete,
                      "cancelIterations": 512, "filesRemoved": not primary.exists() and not nested.exists()}
            process.terminate(); process.wait(timeout=10)
        finally:
            if process.poll() is None:
                process.kill(); process.wait()
        passed = result == {"statusEarly": 202, "statusComplete": 200, "cancelIterations": 512, "filesRemoved": True}
    output = {"schema": "vj.cleanup-cross-runtime.v1", "status": "passed" if passed else "failed",
              "producerSha256": subprocess.check_output(["shasum", "-a", "256", str(args.vj)], text=True).split()[0],
              "vjEvidence": str(args.vj_evidence), "node": result,
              "lanes": ["source", "program", "aot"], "matchingCleanupContract": passed,
              "nodeComparisons": "correctness-only", "performance": "unknown"}
    (args.output / "result.json").write_text(json.dumps(output, indent=2) + "\n")
    print(json.dumps({"status": output["status"], "nodeCancelIterations": 512, "matchingCleanupContract": passed}))
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
