"""Compare buffered backendBoot responses against Express over TCP."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import time


def request(port, method, path, headers, fields):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request(method, path, headers=headers)
        response = connection.getresponse()
        received_headers = response.getheaders()
        cookies = [value for name, value in received_headers if name.lower() == "set-cookie"]
        wire_fields = {"set-cookie", "x-custom", "x-array", "x-header-array", "x-lookup-empty-only", "x-lookup-empty",
                       "x-lookup-single", "x-lookup-scalar", "x-lookup-new", "x-lookup-scalar-new"}
        wire_values = {name: [] for name in wire_fields}
        for name, value in received_headers:
            normalized = name.lower()
            if normalized in wire_values:
                wire_values[normalized].append(value)
        return {"status": response.status, "body": response.read().decode(),
                "headers": {field: (cookies or None) if field == "set-cookie" else response.getheader(field)
                            for field in fields}, "wireHeaderValues": wire_values}
    finally:
        connection.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--oracle", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    source = Path(__file__).with_name("responseService.vj").resolve()
    oracle = json.loads(args.oracle.read_text())
    record = {"runtime": str(runtime), "source": str(source), "program": args.program,
              "oracle": oracle["versions"], "cases": [], "mismatches": [], "passed": False}
    try:
        with socket.socket() as lease:
            lease.bind(("127.0.0.1", 0))
            port = lease.getsockname()[1]
        environment = dict(os.environ, VJ_ROUTE_TEST_PORT=str(port))
        entry = source
        if args.program:
            entry = args.evidence.resolve() / "responseService.vjp"
            build = subprocess.run([str(runtime), "build", "--no-env", str(source), "-o", str(entry)],
                                   env=environment, capture_output=True, text=True, timeout=30)
            (args.evidence / "build.stdout.log").write_text(build.stdout)
            (args.evidence / "build.stderr.log").write_text(build.stderr)
            assert build.returncode == 0, build.stderr
        command = [str(runtime), "run", "--no-env", str(entry)]
        record["command"] = command
        log_path = args.evidence / "server.log"
        with log_path.open("w") as log:
            process = subprocess.Popen(command, env=environment, stdout=log, stderr=log)
            try:
                deadline = time.monotonic() + 8
                while True:
                    try:
                        health = request(port, "GET", "/health", {}, [])
                    except OSError:
                        assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                        time.sleep(0.02)
                    else:
                        assert health["status"] == 200 and health["body"] == "ok", (health, log_path.read_text())
                        break
                for case in oracle["cases"]:
                    actual = request(port, case["method"], case["path"], case["requestHeaders"], oracle["fields"])
                    record["cases"].append({"method": case["method"], "path": case["path"], **actual})
                    if any(actual[key] != case[key] for key in actual):
                        record["mismatches"].append({"expected": case, "actual": actual})
                process.terminate()
                record["exit"] = process.wait(timeout=5)
                assert record["exit"] == 0, record["exit"]
                assert not record["mismatches"], json.dumps(record["mismatches"], indent=2, ensure_ascii=False)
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
    print(f"{len(oracle['cases'])} Express response cases passed over TCP")


if __name__ == "__main__":
    main()
