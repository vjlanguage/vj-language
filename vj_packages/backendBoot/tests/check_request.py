"""Compare backendBoot request helpers against Express 5.3.0 over TCP."""
import argparse
from contextlib import contextmanager
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import time


FORWARDED = {
    "Host": "edge.internal:8080",
    "X-Forwarded-Host": "one.two.example.com:443, unused.example.com",
    "X-Forwarded-Proto": "https, http",
    "X-Forwarded-For": "203.0.113.7, 198.51.100.8, 192.0.2.9",
}
CASES = [
    ("defaults and raw path", "GET", "/space%20here", {}, None),
    ("query order and decoding", "GET", "/?tag=one&tag=two&x=a+b&bracket%5B%5D=%E2%82%AC&missing", {}, None),
    ("leading question mark in a query key", "GET", "/??x=one", {}, None),
    ("simple parser pair limit", "GET", "/?" + "x=1&" * 1000 + "extra=2", {}, None),
    ("untrusted forwarding", "GET", "/", FORWARDED, None),
    ("two trusted proxy hops", "GET", "/hops", FORWARDED, None),
    ("trusted socket but untrusted upstream", "GET", "/trustedPeer", FORWARDED, None),
    ("IPv6 host and mixed-case AJAX", "GET", "/", {"Host": "[::1]:4321", "X-Requested-With": "XMLHttpRequest"}, None),
    ("IPv4 host", "GET", "/", {"Host": "127.1.2.3:4321"}, None),
    ("referer fallback", "GET", "/", {"Referer": "https://referer.test"}, None),
    ("referrer precedence", "GET", "/", {"Referer": "https://referer.test", "Referrer": "https://referrer.test"}, None),
    ("content type exact", "POST", "/", {"Content-Type": "application/json; charset=utf-8"}, "{}"),
    ("content type wildcard", "POST", "/", {"Content-Type": "text/csv; charset=utf-8"}, "a,b"),
    ("content type suffix", "POST", "/", {"Content-Type": "application/problem+json"}, "{}"),
    ("present zero-length body and wrong media", "POST", "/", {"Content-Type": "image/png"}, ""),
    ("media weights and exact exclusion", "GET", "/", {"Accept": "text/html;q=0, text/*;q=.9, application/json;q=.6"}, None),
    ("media header order", "GET", "/", {"Accept": "application/json, text/html"}, None),
    ("media parameters", "GET", "/", {"Accept": "text/html;level=1;q=1,application/json;q=.8,text/html;q=.5"}, None),
    ("quoted media parameters", "GET", "/", {"Accept": 'text/html;foo="x,y";q=.8, application/json;q=.3'}, None),
    ("invalid media range is ignored", "GET", "/", {"Accept": "bad, text/html"}, None),
    ("compressions and implicit identity", "GET", "/", {"Accept-Encoding": "br;q=.2, gzip;q=.6"}, None),
    ("explicit identity exclusion", "GET", "/", {"Accept-Encoding": "br;q=.2, *;q=0, identity;q=0"}, None),
    ("charset and language weights", "GET", "/", {"Accept-Charset": "iso-8859-1;q=.8, utf-8;q=.2", "Accept-Language": "en;q=.4, fr-CA;q=.9"}, None),
    ("unacceptable charsets and languages", "GET", "/", {"Accept-Charset": "utf-8;q=0", "Accept-Language": "*;q=0"}, None),
    ("combine ranges in original priority", "GET", "/", {"Range": "bytes=40-49,7-12,8-22,23-29,90-"}, None),
    ("suffix range", "GET", "/", {"Range": "bytes=-5"}, None),
    ("unsatisfiable range", "GET", "/", {"Range": "bytes=100-,200-204"}, None),
    ("malformed member", "GET", "/", {"Range": "bytes=0-9,12dog-17"}, None),
    ("weak ETag match takes precedence", "GET", "/", {"If-None-Match": '"other", W/"cached"', "If-Modified-Since": "Wed, 21 Oct 2015 00:00:00 GMT"}, None),
    ("nonmatching ETag takes precedence", "GET", "/", {"If-None-Match": '"other"', "If-Modified-Since": "Wed, 21 Oct 2015 07:28:01 GMT"}, None),
    ("modified since freshness", "GET", "/", {"If-Modified-Since": "Wed, 21 Oct 2015 07:28:01 GMT"}, None),
    ("invalid modified since", "GET", "/", {"If-Modified-Since": "yesterday"}, None),
    ("cache control denies freshness", "GET", "/", {"If-None-Match": "*", "Cache-Control": "max-age=0, no-cache"}, None),
    ("QUERY freshness", "QUERY", "/", {"If-None-Match": "*"}, None),
    ("POST is stale", "POST", "/", {"If-None-Match": "*"}, ""),
]


def request(port, method, path, headers, body):
    if any(isinstance(value, list) for value in headers.values()):
        fields = {"Host": "backend.test", **headers}
        lines = [f"{method} {path} HTTP/1.1"]
        for name, value in fields.items():
            values = value if isinstance(value, list) else [value]
            lines.extend(f"{name}: {item}" for item in values)
        if not any(name.lower() == "connection" for name in fields):
            lines.append("Connection: close")
        payload = body.encode("utf-8") if isinstance(body, str) else body
        if payload is not None and not any(name.lower() == "content-length" for name in fields):
            lines.append(f"Content-Length: {len(payload)}")
        wire = ("\r\n".join([*lines, "", ""])).encode("ascii")
        with socket.create_connection(("127.0.0.1", port), timeout=2) as connection:
            connection.sendall(wire + (payload or b""))
            response = http.client.HTTPResponse(connection)
            response.begin()
            content = response.read()
            assert response.status == 200, (response.status, content)
            return json.loads(content)
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
    try:
        connection.request(method, path, body=body, headers={"Host": "backend.test", **headers})
        response = connection.getresponse()
        assert response.status == 200, (response.status, response.read())
        return json.load(response)
    finally:
        connection.close()


@contextmanager
def server(command, environment, log):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    with log.open("w") as stream:
        process = subprocess.Popen(command, env=dict(environment, BOOT_REQUEST_PORT=str(port)),
                                   stdout=stream, stderr=stream)
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    request(port, "GET", "/", {}, None)
                    break
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log.read_text()
                    time.sleep(0.02)
            yield port
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--node-path", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    environment = dict(os.environ, NODE_PATH=str(args.node_path.resolve()))
    versions = subprocess.check_output(["node", "-p", "require('express/package.json').version"],
                                       text=True, env=environment).strip()
    assert versions == "5.3.0", versions
    runtime = str(args.runtime.resolve())
    entry = Path(__file__).with_name("requestService.vj").resolve()
    record = {"express": versions, "runtime": runtime, "program": args.program, "cases": [], "passed": False}
    try:
        if args.program:
            program = args.evidence.resolve() / "requestService.vjp"
            build = subprocess.run([runtime, "build", "--no-env", str(entry), "--emit", "program",
                                    "-o", str(program)], env=environment, capture_output=True, text=True, timeout=30)
            (args.evidence / "build.log").write_text(build.stdout + build.stderr)
            assert build.returncode == 0, build.stderr
            entry = program
        oracle = Path(__file__).with_name("requestReference.cjs").resolve()
        record["command"] = [runtime, "run", "--no-env", str(entry)]
        with server(["node", str(oracle)], environment, args.evidence / "express.log") as expected_port:
            with server(record["command"], environment, args.evidence / "server.log") as actual_port:
                for name, method, path, headers, body in CASES:
                    expected = request(expected_port, method, path, headers, body)
                    try:
                        actual = request(actual_port, method, path, headers, body)
                    except AssertionError as exc:
                        raise AssertionError(name) from exc
                    record["cases"].append({"name": name, "expected": expected, "actual": actual,
                                            "passed": actual == expected})
        mismatches = [case for case in record["cases"] if not case["passed"]]
        assert not mismatches, json.dumps(mismatches, indent=2)
        record["passed"] = True
    finally:
        (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(CASES)} Express {versions} request helper cases passed over TCP")


if __name__ == "__main__":
    main()
