"""Compare application-scoped backendBoot requests against Express 5.3.0 over TCP."""
import argparse
import json
import os
import http.client
from pathlib import Path
import socket
import subprocess
import time

from check_request import FORWARDED, request, server


CASES = [
    ("freshness uses current staged response", "GET", "/", {**FORWARDED, "If-None-Match": 'W/"context"'}, None),
    ("route metadata survives route exit", "GET", "/route-meta/item", FORWARDED, None),
    ("extended nested query", "GET", "/extended/?user%5Bname%5D=Ada&list%5B%5D=a&list%5B%5D=b", FORWARDED, None),
    ("extended sparse indices", "GET", "/extended/?items%5B1%5D=one&items%5B0%5D=zero&items%5B22%5D=wide", FORWARDED, None),
    ("extended deep and duplicate query", "GET", "/extended/?a%5Bb%5D%5Bc%5D%5Bd%5D%5Be%5D%5Bf%5D%5Bg%5D=x&x=1&x=2", FORWARDED, None),
    ("default settings", "GET", "/?tag=a&tag=b&x=hello+world", FORWARDED, None),
    ("positional media, charset, encoding and language candidates", "GET", "/", {
        **FORWARDED,
        "Accept": "text/html;q=.2, application/json;q=1",
        "Accept-Charset": "iso-8859-1;q=1, utf-8;q=.5",
        "Accept-Encoding": "gzip;q=.5, br;q=1",
        "Accept-Language": "en;q=.4, fr;q=1",
    }, None),
    ("raw header casing, mixed-case duplicates and wire order", "GET", "/", {
        "Host": "edge.internal:8080", "X-Probe": ["first"], "x-probe": ["second"], "x-trace": "third"
    }, None),
    ("empty query delimiter remains in originalUrl", "GET", "/?", FORWARDED, None),
    ("absolute target and received Host remain intact", "GET", "http://example.test:1234/?a=1",
     {**FORWARDED, "Host": "wire-host"}, None),
    ("all addresses and a subdomain offset of one", "GET", "/all/?x=1", FORWARDED, None),
    ("child inherits trust and has its own default subdomain offset", "GET", "/all/inherited/?x=1", FORWARDED, None),
    ("child disables inherited trust and query parsing", "GET", "/all/disabled/?x=1", FORWARDED, None),
    ("numeric hops and negative subdomain offset", "GET", "/hops/", FORWARDED, None),
    ("named and explicit networks across both address families", "GET", "/named/", {
        **FORWARDED, "X-Forwarded-For": "203.0.113.7, 2001:db8:ee::1, 198.51.100.40, 2001:db8:abcd::34, ::ffff:192.0.2.55, "
        "169.254.9.8, fe80::10, fc00::9, ::ffff:192.168.50.2"
    }, None),
    ("nonmatching CIDR prefix stops trust", "GET", "/named/", {
        **FORWARDED, "X-Forwarded-For": "203.0.113.7, 192.0.2.150, 10.0.0.4"
    }, None),
    ("typed parser, callback, body, parameters and headers", "POST", "/custom/item%20id?tag=x&tag=y", {
        **FORWARDED, "X-Forwarded-For": "203.0.113.7, 198.51.100.8",
        "Content-Type": "application/json", "Accept": "application/json",
        "X-Requested-With": "XMLHttpRequest", "X-Probe": "header value"
    }, '{"active":true}'),
    ("range default preserves overlapping intervals", "GET", "/", {
        **FORWARDED, "Range": "bytes=0-5,4-9"
    }, None),
    ("child inherits a custom trust callback and uses its own parser", "GET", "/custom/child/?tag=x&tag=y", {
        **FORWARDED, "X-Forwarded-For": "203.0.113.7, 198.51.100.8"
    }, None),
]


def request_chunked(port):
    prefix = (
        "GET / HTTP/1.1\r\n"
        "Host: edge.internal:8080\r\n"
        "Transfer-Encoding: chunked\r\n"
        "Trailer: X-Probe, Cookie, Set-Cookie, Authorization, X-Trace\r\n"
        "Connection: close\r\n\r\n"
        "3\r\nabc\r\n"
        "0\r\nX-Probe: fi"
    ).encode("ascii")
    suffix = (
        "rst\r\n"
        "x-probe: second\r\n"
        "Cookie: a=1\r\n"
        "cookie: b=2\r\n"
        "Set-Cookie: a=1\r\n"
        "set-cookie: b=2\r\n"
        "Authorization: first\r\n"
        "authorization: second\r\n"
        "X-Trace: end\r\n\r\n"
    ).encode("ascii")
    with socket.create_connection(("127.0.0.1", port), timeout=2) as connection:
        connection.sendall(prefix)
        time.sleep(0.02)
        connection.sendall(suffix)
        response = http.client.HTTPResponse(connection)
        response.begin()
        content = response.read()
        assert response.status == 200, (response.status, content)
        return json.loads(content)


def request_http10(port):
    with socket.create_connection(("127.0.0.1", port), timeout=2) as connection:
        connection.sendall(b"GET / HTTP/1.0\r\nHost: edge.internal:8080\r\nConnection: close\r\n\r\n")
        response = http.client.HTTPResponse(connection)
        response.begin()
        content = response.read()
        try:
            body = json.loads(content)
        except json.JSONDecodeError:
            body = content.decode("utf-8", errors="replace")
        return {"status": response.status, "body": body}


def request_http10_without_host(port):
    with socket.create_connection(("127.0.0.1", port), timeout=2) as connection:
        connection.sendall(b"GET / HTTP/1.0\r\nConnection: close\r\n\r\n")
        response = http.client.HTTPResponse(connection)
        response.begin()
        content = response.read()
        try:
            body = json.loads(content)
        except json.JSONDecodeError:
            body = content.decode("utf-8", errors="replace")
        return {"status": response.status, "body": body}


def request_error(port, method, path, headers, body):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
    try:
        connection.request(method, path, body=body, headers={"Host": "backend.test", **headers})
        response = connection.getresponse()
        content = response.read()
        selected_headers = {
            name: response.getheader(name)
            for name in ("Content-Type", "Content-Length", "Content-Security-Policy", "X-Content-Type-Options")
        }
        return {"status": response.status, "headers": selected_headers,
                "body": content.decode("utf-8", errors="replace")}
    finally:
        connection.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--node-path", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    environment = dict(os.environ, NODE_PATH=str(args.node_path.resolve()), NODE_ENV="production")
    version_script = (
        "const fs=require('fs'),path=require('path');"
        "const root=process.env.NODE_PATH;"
        "const version=name=>JSON.parse(fs.readFileSync(path.join(root,name,'package.json'),'utf8')).version;"
        "console.log(JSON.stringify({"
        "express:version('express'),router:version('router'),"
        "pathToRegexp:version('path-to-regexp'),accepts:version('accepts'),"
        "negotiator:version('negotiator')}))"
    )
    versions = json.loads(subprocess.check_output([
        "node", "-e", version_script
    ], text=True, env=environment).strip())
    expected_versions = {"express": "5.3.0", "router": "2.3.0", "pathToRegexp": "8.4.2",
                         "accepts": "2.0.0", "negotiator": "1.1.0"}
    assert versions == expected_versions, versions
    runtime = str(args.runtime.resolve())
    entry = Path(__file__).with_name("contextRequestService.vj").resolve()
    record = {"versions": versions, "runtime": runtime, "program": args.program, "cases": [], "passed": False}
    try:
        if args.program:
            program = args.evidence.resolve() / "contextRequestService.vjp"
            build = subprocess.run([runtime, "build", "--no-env", str(entry), "--emit", "program",
                                    "-o", str(program)], env=environment, capture_output=True, text=True, timeout=30)
            (args.evidence / "build.log").write_text(build.stdout + build.stderr)
            assert build.returncode == 0, build.stderr
            entry = program
        oracle = Path(__file__).with_name("contextRequestReference.cjs").resolve()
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
                invalid_headers = {**FORWARDED, "Accept": "text/html"}
                expected = request_error(expected_port, "GET", "/invalid-accept", invalid_headers, None)
                actual = request_error(actual_port, "GET", "/invalid-accept", invalid_headers, None)
                record["cases"].append({"name": "non-string dynamic positional negotiation candidate",
                                        "expected": expected, "actual": actual, "passed": actual == expected})
                expected = request_error(expected_port, "GET", "/invalid-accept-json-string", invalid_headers, None)
                actual = request_error(actual_port, "GET", "/invalid-accept-json-string", invalid_headers, None)
                record["cases"].append({"name": "JSON string variant is not a positional string candidate",
                                        "expected": expected, "actual": actual, "passed": actual == expected})
                expected = request_chunked(expected_port)
                actual = request_chunked(actual_port)
                record["cases"].append({"name": "chunked request trailers including duplicate merge rules",
                                        "expected": expected, "actual": actual, "passed": actual == expected})
                expected = request_http10(expected_port)
                actual = request_http10(actual_port)
                record["cases"].append({"name": "HTTP/1.0 request version projection",
                                        "expected": expected, "actual": actual, "passed": actual == expected})
                expected = request_http10_without_host(expected_port)
                actual = request_http10_without_host(actual_port)
                record["cases"].append({"name": "HTTP/1.0 without Host",
                                        "expected": expected, "actual": actual, "passed": actual == expected})
        mismatches = [case for case in record["cases"] if not case["passed"]]
        assert not mismatches, json.dumps(mismatches, indent=2)
        record["passed"] = True
    finally:
        (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
        completed = len(record["cases"])
        outcome = "passed" if record["passed"] else "completed with failures"
        print(f"{completed} Express {versions['express']} context request cases {outcome} over TCP")


if __name__ == "__main__":
    main()
