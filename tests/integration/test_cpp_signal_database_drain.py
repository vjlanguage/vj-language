"""Ordinary CLI lifecycle acceptance; the recursive SQL is not a benchmark."""
import hashlib
import http.client
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import tempfile
import threading
import time

repo = Path(__file__).resolve().parents[2]
artifact = Path(os.environ["VJ_ARTIFACT_ROOT"]).resolve()
binary = artifact / "bin/vj"
compiler = artifact / "bin/vj-compiler"
records = []
identity = hashlib.sha256(compiler.read_bytes()).hexdigest()
with socket.socket() as preflight:
    preflight.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    preflight.bind(("127.0.0.1", 19475))

def until(predicate, timeout=15):
    deadline = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() > deadline:
            raise AssertionError("lifecycle condition timed out")
        time.sleep(0.005)

for abort in [False, True]:
    with tempfile.TemporaryDirectory(prefix="vj-signal-db-") as temporary:
        root = Path(temporary)
        env = os.environ.copy()
        env["VJ_SIGNAL_TEST_ROOT"] = temporary
        with (root / "stdout.log").open("w") as out, (root / "stderr.log").open("w") as err:
            child = subprocess.Popen([str(binary), "run", "tests/fixtures/cppSignalDatabaseDrain.vj"],
                cwd=repo, env=env, stdout=out, stderr=err)
            reader = None
            connection = None
            try:
                def ready():
                    assert child.poll() is None, (root / "stderr.log").read_text()
                    try:
                        connection = http.client.HTTPConnection("127.0.0.1", 19475, timeout=1)
                        connection.request("GET", "/health")
                        response = connection.getresponse()
                        return response.status == 200 and response.read() == b"ready"
                    except OSError:
                        return False
                    finally:
                        connection.close()
                until(ready)
                results = []
                errors = []
                connection = http.client.HTTPConnection("127.0.0.1", 19475, timeout=15)
                connection.request("GET", "/query")
                def receive():
                    try:
                        response = connection.getresponse()
                        results.append((response.status, response.read().decode()))
                    except Exception as error:
                        errors.append(repr(error))
                reader = None
                if not abort:
                    reader = threading.Thread(target=receive)
                    reader.start()
                until(lambda: (root / "admitted").is_dir())
                assert child.poll() is None and not results
                assert not (root / "closed").exists()
                if abort:
                    connection.close()
                child.send_signal(signal.SIGTERM)
                child.send_signal(signal.SIGTERM)
                if reader:
                    reader.join(15)
                    assert not reader.is_alive()
                    assert not errors and results == [(200, "query-complete")], (results, errors)
                connection.close()
                assert child.wait(15) == 0, (root / "stderr.log").read_text()
                assert (root / "closed").is_dir(), "source continuation after database close did not run"
                with socket.socket() as probe:
                    probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    probe.bind(("127.0.0.1", 19475))
                records.append(dict(clientAbort=abort, exitCode=child.returncode,
                    sourceAfterDatabaseClose=True, portReleased=True, responses=results))
                print(records[-1], flush=True)
            finally:
                if child.poll() is None:
                    child.kill()
                    child.wait()
                if reader and reader.is_alive():
                    connection.close()
                    reader.join(16)
assert hashlib.sha256(compiler.read_bytes()).hexdigest() == identity
output = repo / "docs/plan/evidence/cpp-signal-database-drain-debug-2026-10-02.json"
output.write_text(json.dumps(dict(status="Debug lifecycle acceptance only", compilerSha256=identity,
    fixtureSha256=hashlib.sha256((repo / "tests/fixtures/cppSignalDatabaseDrain.vj").read_bytes()).hexdigest(),
    records=records), indent=2) + "\n")
