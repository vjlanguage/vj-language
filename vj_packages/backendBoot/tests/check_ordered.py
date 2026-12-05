"""Assert ordered routing behavior independently over a real TCP listener."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--entry", type=Path, default=Path(__file__).with_name("orderedService.vj"))
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    entry = args.entry.resolve()
    with socket.socket() as lease:
        lease.bind(("0.0.0.0", 0))
        port = lease.getsockname()[1]
    environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port))
    if args.program:
        artifact = args.evidence.resolve() / "orderedService.vjp"
        build = subprocess.run([str(runtime), "build", str(entry), "-o", str(artifact)],
                               env=environment, capture_output=True, text=True, timeout=30)
        (args.evidence / "build.stdout.log").write_text(build.stdout)
        (args.evidence / "build.stderr.log").write_text(build.stderr)
        assert build.returncode == 0, build.stderr
        entry = artifact
    command = [str(runtime), "run", str(entry)]
    record = {"command": command, "program": args.program, "cases": []}
    log_path = args.evidence / "server.log"

    def request(method, path):
        if method == "HEAD":
            with socket.create_connection(("127.0.0.1", port), timeout=3) as connection:
                connection.sendall((f"HEAD {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                    "Connection: close\r\n\r\n").encode())
                chunks = []
                while True:
                    chunk = connection.recv(4096)
                    if not chunk:
                        break
                    chunks.append(chunk)
            wire = b"".join(chunks)
            (args.evidence / "head-response.http").write_bytes(wire)
            head, separator, body = wire.partition(b"\r\n\r\n")
            assert separator, wire
            lines = head.decode("iso-8859-1").split("\r\n")
            headers = dict(line.split(":", 1) for line in lines[1:])
            return {"status": int(lines[0].split()[1]), "body": body.decode(),
                    "headers": {name.lower(): value.strip() for name, value in headers.items()}}
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        try:
            connection.request(method, path)
            response = connection.getresponse()
            return {"status": response.status, "body": response.read().decode(),
                    "headers": {name.lower(): value for name, value in response.getheaders()}}
        finally:
            connection.close()

    cases = [
        ("GET", "/health", 200, "health", {}),
        ("GET", "/order/fixed", 200, "parameter:fixed", {}),
        ("GET", "/continue/x", 200, "before>first>between>last", {}),
        ("GET", "/late/x", 200, "registered-after-mount", {}),
        ("GET", "/route-position/x", 200, "original-position", {}),
        ("GET", "/skip/x", 200, "next-route", {}),
        ("GET", "/exit/x", 200, "parent-route", {}),
        ("GET", "/scope/acme/v1/items/42?q=1", 200,
         "child:/items/42|/scope/acme/v1|/scope/acme/v1/items/42?q=1|acme|42|child", {}),
        ("GET", "/restore/acme/v1/items/42?q=1", 200, "restored", {}),
        ("GET", "/sub/x", 200, "parent-restored", {}),
        ("GET", "/nested-app/child/x", 200, "nested-child|none|none|nested-child|nested-child", {}),
        ("GET", "/error/x", 503, "explicit-failure", {}),
        ("GET", "/recover/x", 200, "recovered", {}),
        ("GET", "/methods/x", 200, "get", {"x-handler": "get"}),
        ("HEAD", "/methods/x", 200, "", {"x-handler": "get"}),
        ("OPTIONS", "/methods/x", 200, "GET, HEAD, PUT", {"allow": "GET, HEAD, PUT"}),
        ("POST", "/methods/x", 404, None, {}),
        ("GET", "/boundary/foobar", 404, None, {}),
    ]
    with log_path.open("w") as log:
        process = subprocess.Popen(command, env=environment, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    if request("GET", "/health")["status"] == 200:
                        break
                except OSError:
                    pass
                assert process.poll() is None and time.monotonic() < deadline, log_path.read_text()
                time.sleep(0.02)
            for method, path, status, body, headers in cases:
                actual = request(method, path)
                record["cases"].append({"method": method, "path": path, **actual})
                assert actual["status"] == status, (method, path, actual)
                if body is not None:
                    assert actual["body"] == body, (method, path, actual)
                for name, value in headers.items():
                    assert actual["headers"].get(name) == value, (method, path, actual)
            process.terminate()
            record["exit"] = process.wait(timeout=5)
            assert record["exit"] == 0, record
            record["status"] = "passed"
        except Exception as error:
            record["status"] = "failed"
            record["error"] = repr(error)
            raise
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
            (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(cases)} backendBoot ordered TCP cases passed")


if __name__ == "__main__":
    main()
