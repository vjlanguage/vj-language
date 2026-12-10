"""Exercise the package through its separate consumer manifest and TCP listener."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
parser.add_argument("--entry", type=Path, default=Path(__file__).with_name("service.vj"))
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)
entry = args.entry.resolve()
with tempfile.TemporaryDirectory(prefix="backend-boot-contract-") as directory:
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    database = Path(directory) / "store.db"
    environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port), BOOT_DATABASE=str(database))
    def request(method, path, body=None):
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        try:
            headers = {"Content-Type": "text/plain"} if body is not None else {}
            conn.request(method, path, body, headers=headers)
            response = conn.getresponse()
            return {"status": response.status, "body": response.read().decode()}
        finally:
            conn.close()
    def count():
        with sqlite3.connect(database) as db:
            return db.execute("SELECT COUNT(*) FROM writes").fetchone()[0]
    results = {"passed": False, "entry": str(entry), "runtime": str(args.runtime.resolve())}
    log_path = args.evidence / "server.log"
    with log_path.open("w") as log:
        process = subprocess.Popen([str(args.runtime.resolve()), "run", str(entry)], env=environment,
                                   stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    results["public"] = request("GET", "/public/health")
                    break
                except OSError:
                    if process.poll() is not None or time.monotonic() >= deadline:
                        raise AssertionError(log_path.read_text())
                    time.sleep(0.02)
            assert results["public"]["status"] == 200
            for value in ("a%2Bb", "second", "a%2Bb"):
                result = request("GET", f"/api/objects/{value}")
                expected = "a+b" if value == "a%2Bb" else value
                assert result == {"status": 200, "body": f"outer(inner({expected}))"}, result
            results["shortCircuit"] = request("POST", "/protected/writes")
            results["writesAfterShortCircuit"] = count()
            assert results["shortCircuit"]["status"] == 403 and results["writesAfterShortCircuit"] == 0
            results["doubleCall"] = request("POST", "/protected/writes?double")
            results["writesAfterDoubleCall"] = count()
            assert results["doubleCall"]["status"] == 500 and results["writesAfterDoubleCall"] == 1
            results["asyncFailure"] = request("POST", "/protected/writes?once", "fail")
            results["writesAfterAsyncFailure"] = count()
            assert results["asyncFailure"]["status"] == 500 and results["writesAfterAsyncFailure"] == 1
            results["afterFailure"] = request("POST", "/protected/writes?once")
            results["writesAfterRecovery"] = count()
            assert results["afterFailure"]["status"] == 201 and results["writesAfterRecovery"] == 2
            process.terminate()
            results["exit"] = process.wait(timeout=5)
            assert results["exit"] == 0
            results["writesAtExit"] = count()
            results["cleanupCount"] = log_path.read_text().splitlines().count("storage-stopped")
            assert results["writesAtExit"] == 2 and results["cleanupCount"] == 1
            results["passed"] = True
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            (args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
print("backendBoot package TCP contract passed")
