"""Verify bind failure runs caller cleanup and preserves the transport error."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys

import argparse
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
parser.add_argument("--program", action="store_true")
args = parser.parse_args()
root = args.evidence.resolve()
root.mkdir(parents=True, exist_ok=False)
runtime = args.runtime.resolve()
records = {}
for case, deferred in [("plain", ""), ("defer", '    defer { io.print("defer-ran") }\n')]:
    with socket.socket() as blocker:
        blocker.bind(("127.0.0.1", 0))
        blocker.listen()
        port = blocker.getsockname()[1]
        entry = root / f"{case}.vj"
        entry.write_text(
            'import { serve, Request, Response, ServerConfig } from "std.http"\n'
            'import io from "std.io"\n'
            'async func handle(_request: Request) -> Response {\n'
            '    return Response { status: 200, headers: [], body: "", filePath: "", removeFileAfterOpen: false }\n'
            '}\n'
            'async func main() -> int {\n'
            + deferred
            + f'    await serve(ServerConfig {{ host: "127.0.0.1", port: {port}, maxRequestBodyBytes: 1024 }}, handle)\n'
            '    return 0\n}\n'
        )
        target = entry
        if args.program:
            target = root / f"{case}.vjp"
            subprocess.run([runtime, "build", entry, "--emit", "program", "-o", target], check=True)
        trace = root / f"{case}.trace.jsonl"
        env = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_STARTUP_TRACE_FILE=str(trace),
                   VJ_STARTUP_TRACE_MAX_BYTES="65536")
        with (root / f"{case}.log").open("w") as log:
            command = [str(runtime), "run", str(target)]
            process = subprocess.Popen(command, env=env, stdout=log, stderr=log)
            timeout = False
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                timeout = True
                process.kill()
                process.wait()
        records[case] = {"command": command, "port": port, "timedOut": timeout, "exit": process.returncode}
(root / "results.json").write_text(json.dumps(records, indent=2) + "\n")
print(json.dumps(records, indent=2))

for case, result in records.items():
    assert not result["timedOut"] and result["exit"] > 0, (case, result)
    log = (root / f"{case}.log").read_text()
    assert "HTTP listener bind failed" in log, (case, log)
    assert log.splitlines().count("defer-ran") == (1 if case == "defer" else 0), (case, log)
print("HTTP bind failure cleanup passed")
