"""Verify package cancellation and graceful stop against TCP and SQLite effects."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import sqlite3
import struct
import subprocess
import tempfile
import time


def run_case(runtime, entry, root, case):
    case.mkdir(parents=True, exist_ok=True)
    record = {"status": "running", "entry": str(entry), "runtime": str(runtime)}
    process = None
    pending = None
    with tempfile.TemporaryDirectory(prefix=f"backend-boot-{case.name}-") as directory:
        database = Path(directory) / "store.db"
        with socket.socket() as lease:
            lease.bind(("127.0.0.1", 0))
            port = lease.getsockname()[1]
        log_path = case / "server.log"
        environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port),
                           BOOT_DATABASE=str(database), BOOT_FAIL_PLUGIN="0",
                           VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0",
                           VJ_STDLIB_PATH=str(root / "engine/vj/rust/std"))

        def request(method, path):
            connection = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
            try:
                connection.request(method, path)
                response = connection.getresponse()
                return {"status": response.status, "body": response.read().decode()}
            finally:
                connection.close()

        def wait_until(predicate, message, timeout=6):
            deadline = time.monotonic() + timeout
            while not predicate():
                assert time.monotonic() < deadline, message
                assert process.poll() is None, log_path.read_text()
                time.sleep(0.01)

        def ready():
            try:
                return request("GET", "/public/health") == {"status": 200, "body": '{"ok":true}'}
            except OSError:
                return False

        def events():
            return log_path.read_text().splitlines()

        def writes():
            with sqlite3.connect(database) as connection:
                return connection.execute("SELECT COUNT(*) FROM writes").fetchone()[0]

        with log_path.open("w") as log:
            try:
                process = subprocess.Popen([str(runtime), "run", str(entry)], env=environment,
                                           stdout=log, stderr=log)
                wait_until(ready, "listener did not become ready")
                assert writes() == 0
                pending = socket.create_connection(("127.0.0.1", port), timeout=3)
                wire = (f"POST /protected/writes?once HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                        "Content-Type: text/plain\r\nContent-Length: 4\r\nConnection: close\r\n\r\nhold").encode()
                (case / "request.txt").write_bytes(wire)
                pending.sendall(wire)
                wait_until(lambda: "write-admitted" in events(), "handler admission was not observed")
                record["writesAtAdmission"] = writes()
                assert record["writesAtAdmission"] == 0
                if case.name == "clientDisconnect":
                    pending.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                    pending.close()
                    pending = None
                    wait_until(lambda: "write-settled" in events(), "aborted request did not settle")
                    record["healthAfterDisconnect"] = request("GET", "/public/health")
                    record["writesAfterSettle"] = writes()
                    assert record["healthAfterDisconnect"] == {"status": 200, "body": '{"ok":true}'}
                    assert record["writesAfterSettle"] == 0, record
                    assert "write-committed" not in events(), events()
                    process.terminate()
                else:
                    process.terminate()
                    response = http.client.HTTPResponse(pending)
                    response.begin()
                    record["response"] = {"status": response.status, "headers": response.getheaders(),
                                          "body": response.read().decode()}
                    assert record["response"]["status"] == 201, record
                    assert record["response"]["body"] == '{"saved":true}', record
                    pending.close()
                    pending = None
                record["exit"] = process.wait(timeout=6)
                record["writesAtExit"] = writes()
                record["events"] = events()
                assert record["exit"] == 0, record
                assert record["events"].count("storage-stopped") == 1, record
                assert record["events"].count("write-settled") == 1, record
                assert record["events"].index("write-settled") < record["events"].index("storage-stopped"), record
                if case.name == "drainWrite":
                    assert record["writesAtExit"] == 1, record
                    assert record["events"].index("write-committed") < record["events"].index("write-settled"), record
                else:
                    assert record["writesAtExit"] == 0, record
                record["status"] = "passed"
            except Exception as error:
                record["status"] = "failed"
                record["error"] = repr(error)
            finally:
                if pending is not None:
                    pending.close()
                if process is not None and process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
                record["events"] = events()
                (case / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--entry", type=Path, default=Path(__file__).with_name("service.vj"))
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    root = Path(__file__).resolve().parents[3]
    records = {name: run_case(args.runtime.resolve(), args.entry.resolve(), root, args.evidence / name)
               for name in ("clientDisconnect", "drainWrite")}
    (args.evidence / "results.json").write_text(json.dumps(records, indent=2) + "\n")
    assert all(record["status"] == "passed" for record in records.values()), records
    print("backendBoot client disconnect and in-flight shutdown passed")


if __name__ == "__main__":
    main()
