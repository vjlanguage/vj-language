"""Compare VJ's live default handler with Express 5.3.0 over TCP."""

import argparse
from contextlib import contextmanager
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time

CASES = (
    ("GET", "/missing", {}),
    ("POST", "/health", {}),
    ("HEAD", "/missing", {}),
    ("GET", "/mounted/missing%2f%zz<&'\x22?q=disregarded", {}),
    ("GET", "/missing#disregarded", {}),
    ("GET", "/failure", {}),
    ("HEAD", "/failure", {}),
    ("GET", "/fallback", {}),
    ("GET", "/default", {}),
    ("GET", "/unknown", {}),
    ("GET", "/original", {}),
    ("GET", "/file", {"Range": "bytes=999-"}),
)
HEADERS = (
    "Content-Security-Policy", "X-Content-Type-Options", "Content-Type", "Content-Length",
    "Content-Encoding", "Content-Language", "Content-Range", "Set-Cookie", "X-Powered-By", "X-State",
)


def request(port, method, path, headers):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request(method, path, headers=headers)
        response = connection.getresponse()
        return {
            "status": response.status,
            "body": response.read().decode(),
            "headers": {name: response.headers.get_all(name) for name in HEADERS},
        }
    finally:
        connection.close()


@contextmanager
def server(command, environment, log_path):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    with log_path.open("w") as log:
        process = subprocess.Popen(command, env={**environment, "VJ_ROUTE_TEST_PORT": str(port)},
                                   stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 10
            while True:
                try:
                    health = request(port, "GET", "/health", {})
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                    time.sleep(0.025)
                else:
                    assert health["status"] == 200 and health["body"] == "ok", health
                    break
            yield port
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--oracle-root", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    source = Path(__file__).with_name("finalHandlerService.vj")
    reference = source.with_name("finalHandlerReference.cjs")
    runtime = str(args.runtime.resolve())
    record = {"runtime": runtime, "program": args.program, "express": "5.3.0", "cases": []}
    with tempfile.TemporaryDirectory(prefix="backend-boot-final-") as directory:
        fixture = Path(directory) / "range.txt"
        fixture.write_text("small file\n")
        environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_FINAL_TEST_FILE=str(fixture), NODE_ENV="production")
        entry = source
        if args.program:
            entry = args.evidence.resolve() / "finalHandlerService.vjp"
            build = subprocess.run([runtime, "build", str(source), "-o", str(entry)],
                                   env=environment, capture_output=True, text=True, timeout=30)
            (args.evidence / "build.stdout.log").write_text(build.stdout)
            (args.evidence / "build.stderr.log").write_text(build.stderr)
            assert build.returncode == 0, build.stderr
        try:
            with server(["node", str(reference), str(args.oracle_root.resolve())], environment,
                        args.evidence / "express.log") as expected_port:
                with server([runtime, "run", str(entry)], environment, args.evidence / "vj.log") as actual_port:
                    for method, path, headers in CASES:
                        expected = request(expected_port, method, path, headers)
                        actual = request(actual_port, method, path, headers)
                        record["cases"].append({"method": method, "path": path, "express": expected, "vj": actual})
            differences = [case for case in record["cases"] if case["express"] != case["vj"]]
            assert not differences, json.dumps(differences, indent=2)
        finally:
            (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(CASES)} default handler cases match Express 5.3.0")


if __name__ == "__main__":
    main()
