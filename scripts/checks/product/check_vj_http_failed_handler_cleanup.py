#!/usr/bin/env python3
"""Require a failed handler's nested cleanup before its HTTP failure response."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[3]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true", help="build and run a checked program")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    result = {}
    with tempfile.TemporaryDirectory(prefix="vj-failed-handler-cleanup-") as directory:
        marker = Path(directory) / "cleanup.txt"
        with socket.socket() as lease:
            lease.bind(("127.0.0.1", 0))
            port = lease.getsockname()[1]
        env = dict(os.environ, VJ_ENV_FILE=os.devnull, HTTP_COMPUTE_PORT=str(port), HTTP_CLEANUP_PATH=str(marker))
        entry = ROOT / "tests/integration/http/failedHandlerCleanup.vj"
        result["lane"] = "program" if args.program else "source"
        if args.program:
            program = args.evidence.resolve() / "failedHandlerCleanup.vjp"
            build = [str(args.runtime.resolve()), "build", str(entry), "--emit", "program", "-o", str(program)]
            result["buildCommand"] = build
            with (args.evidence / "build.log").open("w") as out, (args.evidence / "build.stderr.log").open("w") as err:
                subprocess.run(build, env=env, stdout=out, stderr=err, check=True, timeout=60)
            entry = program
        command = [str(args.runtime.resolve()), "run", str(entry)]
        result["command"] = command
        with (args.evidence / "server.log").open("w") as log:
            process = subprocess.Popen(command, env=env, stdout=log, stderr=log)
            def request(path):
                connection = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
                try:
                    connection.request("GET", path)
                    response = connection.getresponse()
                    return {"status": response.status, "body": response.read().decode()}
                finally:
                    connection.close()
            try:
                deadline = time.monotonic() + 8
                while True:
                    try:
                        assert request("/health") == {"status": 200, "body": "ok"}
                        break
                    except OSError:
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise
                        time.sleep(0.02)
                result["failure"] = request("/fail")
                result["cleanupAtResponse"] = marker.read_text() if marker.exists() else None
                assert result["failure"] == {"status": 500, "body": '{"error":"internal_error"}'}
                assert result["cleanupAtResponse"] == "request-cleanup"
                result["subsequentRequest"] = request("/health")
                assert result["subsequentRequest"] == {"status": 200, "body": "ok"}
                process.terminate()
                result["exit"] = process.wait(timeout=5)
                assert result["exit"] == 0
                result["cleanupCount"] = (args.evidence / "server.log").read_text().splitlines().count("request-cleanup")
                assert result["cleanupCount"] == 1
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
                (args.evidence / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    print("HTTP failed-handler nested cleanup passed")


if __name__ == "__main__":
    main()
