"""Compare backend error dispatch over TCP and inspect committed SQLite effects."""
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


def request(port, method, path):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request(method, path)
        response = connection.getresponse()
        return {"status": response.status, "body": response.read().decode(),
                "contentType": response.getheader("content-type"), "allow": response.getheader("allow"),
                "errorMetadata": response.getheader("x-error-metadata")}
    finally:
        connection.close()


def effects(database, path):
    with sqlite3.connect(database) as store:
        rows = store.execute("SELECT event FROM events WHERE request = ? ORDER BY rowid", (path,))
        events = [row[0] for row in rows]
        writes = store.execute("SELECT count(*) FROM writes").fetchone()[0]
        return {"events": events, "writes": writes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--oracle", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    source = Path(__file__).with_name("errorService.vj").resolve()
    oracle = json.loads(args.oracle.read_text())
    def error_page(message):
        return ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
                '<title>Error</title>\n</head>\n<body>\n<pre>' + message +
                '</pre>\n</body>\n</html>\n')

    extra_cases = [
        {"name": "unhandled native rejection uses the framework final handler", "method": "POST",
         "path": "/unhandled", "status": 500, "body": error_page("no such table: deliberately_missing_table"),
         "contentType": "text/html; charset=utf-8", "events": ["cleanup"], "writes": 0},
        {"name": "unhandled typed rejection preserves its HTTP status", "method": "GET",
         "path": "/unhandled-typed", "status": 429, "body": error_page("retry later"), "contentType": "text/html; charset=utf-8", "events": [], "writes": 0},
        {"name": "repeated user next does not replace the late rejection", "method": "GET",
         "path": "/late?double", "status": 409, "body": "late",
         "events": ["first error", "late rejection", "next error"], "writes": 1},
        {"name": "error middleware continuation admits one downstream call", "method": "GET",
         "path": "/duplicate-error", "status": 500, "body": error_page("continuation_already_called"),
         "contentType": "text/html; charset=utf-8", "events": ["admitted once"], "writes": 1},
    ]
    metadata_cases = [
        {"name": "valid status takes precedence over statusCode and carries error headers and stack", "method": "GET",
         "path": "/error-metadata-priority", "status": 409,
         "body": error_page("typed error stack: primary"), "contentType": "text/html; charset=utf-8",
         "errorMetadata": "primary", "events": [], "writes": 0},
        {"name": "statusCode supplies the final response status", "method": "GET",
         "path": "/error-metadata-status-code", "status": 422,
         "body": error_page("typed error stack: fallback"), "contentType": "text/html; charset=utf-8",
         "errorMetadata": "fallback", "events": [], "writes": 0},
    ]
    cases = extra_cases[:2] + metadata_cases + oracle["cases"] + extra_cases[2:]
    record = {"runtime": str(runtime), "source": str(source), "program": args.program,
              "oracle": oracle["versions"], "cases": [], "mismatches": [], "passed": False}
    try:
        with tempfile.TemporaryDirectory(prefix="backend-boot-errors-") as directory:
            database = Path(directory) / "store.db"
            with socket.socket() as lease:
                lease.bind(("127.0.0.1", 0))
                port = lease.getsockname()[1]
            environment = dict(os.environ, VJ_ENV_FILE=os.devnull, BOOT_ERROR_DATABASE=str(database),
                               VJ_ROUTE_TEST_PORT=str(port))
            entry = source
            if args.program:
                entry = args.evidence.resolve() / "errorService.vjp"
                build = subprocess.run([str(runtime), "build", str(source), "-o", str(entry)],
                                       env=environment, capture_output=True, text=True, timeout=30)
                (args.evidence / "build.stdout.log").write_text(build.stdout)
                (args.evidence / "build.stderr.log").write_text(build.stderr)
                assert build.returncode == 0, build.stderr
            command = [str(runtime), "run", str(entry)]
            record["command"] = command
            log_path = args.evidence / "server.log"
            with log_path.open("w") as log:
                process = subprocess.Popen(command, env=environment, stdout=log, stderr=log)
                try:
                    deadline = time.monotonic() + 8
                    while True:
                        try:
                            health = request(port, "GET", "/health")
                        except OSError:
                            assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                            time.sleep(0.02)
                        else:
                            assert health["status"] == 200 and health["body"] == "ok", (health, log_path.read_text())
                            break
                    for case in cases:
                        path = case["path"]
                        response = request(port, case["method"], path)
                        observed = effects(database, path)
                        if case.get("allow") is not None:
                            deadline = time.monotonic() + 3
                            while len(observed["events"]) < len(case["events"]) and time.monotonic() < deadline:
                                time.sleep(0.02)
                                observed = effects(database, path)
                        actual = {**response, **observed}
                        record["cases"].append({"name": case["name"], "path": path, **actual})
                        if any(actual[key] != case[key] for key in actual if key in case):
                            record["mismatches"].append({"expected": case, "actual": actual})
                    process.terminate()
                    record["exit"] = process.wait(timeout=5)
                    assert record["exit"] == 0, record["exit"]
                    assert not record["mismatches"], json.dumps(record["mismatches"], indent=2)
                    record["passed"] = True
                finally:
                    if process.poll() is None:
                        process.terminate()
                        try:
                            process.wait(timeout=3)
                        except subprocess.TimeoutExpired:
                            process.kill()
                            process.wait()
    except Exception as failure:
        record["failure"] = repr(failure)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(oracle['cases'])} Express and {len(extra_cases) + len(metadata_cases)} VJ error cases passed over TCP with exact SQLite effects")


if __name__ == "__main__":
    main()
