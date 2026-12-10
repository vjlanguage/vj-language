"""Exercise live backendBoot and Express listeners on separate TCP sockets."""

import argparse
from contextlib import contextmanager
import http.client
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import time


def open_exchange(port, path, method="GET"):
    conn = socket.create_connection(("localhost", port), timeout=3)
    conn.sendall(f"{method} {path} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    return conn


def raw_exchange(port, path, method="GET"):
    with open_exchange(port, path, method) as conn:
        received = bytearray()
        while block := conn.recv(4096):
            received.extend(block)
    return bytes(received)


def parse_chunked_body(body):
    payload = bytearray()
    trailer_fields = []
    offset = 0
    while True:
        line_end = body.find(b"\r\n", offset)
        assert line_end >= 0, body
        chunk_size = int(body[offset:line_end].split(b";", 1)[0], 16)
        offset = line_end + 2
        if chunk_size == 0:
            while True:
                line_end = body.find(b"\r\n", offset)
                assert line_end >= 0, body
                field = body[offset:line_end]
                offset = line_end + 2
                if not field:
                    assert offset == len(body), body
                    return bytes(payload), trailer_fields
                trailer_fields.append(field)
        assert body[offset + chunk_size:offset + chunk_size + 2] == b"\r\n", body
        payload.extend(body[offset:offset + chunk_size])
        offset += chunk_size + 2


def raw_response_contract(raw, head_only=False):
    head, separator, body = raw.partition(b"\r\n\r\n")
    assert separator, raw
    lines = head.split(b"\r\n")
    normalized = []
    for line in lines:
        name, delimiter, value = line.partition(b":")
        if delimiter and name.lower() == b"date":
            line = name + b": <dynamic>"
        normalized.append(line)
    if any(line.lower().startswith(b"transfer-encoding:") and b"chunked" in line.lower()
           for line in lines[1:]):
        if head_only and not body:
            body_contract = ("chunked", b"", ())
        else:
            payload, trailers = parse_chunked_body(body)
            body_contract = ("chunked", payload, tuple(trailers))
    else:
        body_contract = ("fixed", body)
    return tuple(normalized), body_contract


def assert_raw_responses_match(express, backend_boot):
    assert set(express) == set(backend_boot), (set(express), set(backend_boot))
    for path in express:
        expected = bytes.fromhex(express[path])
        actual = bytes.fromhex(backend_boot[path])
        head_only = path == "/trailers-head-chunked"
        assert raw_response_contract(actual, head_only) == raw_response_contract(expected, head_only), (
            path, expected, actual)


def until(conn, marker):
    received = bytearray()
    while marker not in received:
        block = conn.recv(4096)
        assert block, bytes(received)
        received.extend(block)
    return bytes(received)


def request(port, path, payload=None, slow=False, method=None, headers=None):
    fields = dict(headers or {})
    if payload is not None:
        fields["Content-Type"] = "application/octet-stream"
    conn = http.client.HTTPConnection("localhost", port, timeout=4)
    try:
        conn.request(method or ("GET" if payload is None else "POST"), path, payload, fields)
        response = conn.getresponse()
        chunks = []
        if slow:
            while block := response.read(4096):
                chunks.append(block)
                time.sleep(0.001)
        else:
            chunks.append(response.read())
        return response.status, dict((name.lower(), value) for name, value in response.getheaders()), b"".join(chunks)
    finally:
        conn.close()


def check(port, small, file_data, raw_wire_hex=None):
    address_status, _, address_body = request(port, "/address")
    assert address_status == 200
    address, family, bound_port = address_body.decode().split("|")
    assert (address in {"::1", "127.0.0.1"} and
            family == ("IPv6" if ":" in address else "IPv4") and int(bound_port) == port), address_body
    status, headers, body = request(port, "/mounted/chunks")
    assert (status, headers.get("x-mode"), headers.get("x-staged"), headers.get("transfer-encoding"), body) == (
        201, "chunks", "ready", "chunked", b"firstsecondlast")
    assert "x-too-late" not in headers
    with open_exchange(port, "/headers-only") as conn:
        head = until(conn, b"\r\n\r\n").lower()
        assert b"x-mode: headers-only\r\n" in head
    with open_exchange(port, "/information") as conn:
        information = until(conn, b"103,102,100,110")
    statuses = [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", information)]
    assert statuses == [103, 102, 100, 110, 200], information
    assert information.endswith(b"103,102,100,110"), information
    assert b"link: </app.css>; rel=preload; as=style\r\n" in information.lower(), information
    assert b"x-progress: 50%\r\n" in information.lower(), information
    trailers = raw_exchange(port, "/trailers")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers"] = trailers.hex()
    trailer_head, separator, trailer_body = trailers.partition(b"\r\n\r\n")
    assert separator and b"transfer-encoding: chunked" in trailer_head.lower(), trailers
    assert trailer_head.lower().splitlines().count(b"connection: close") == 1, trailers
    trailer_payload, trailer_fields = parse_chunked_body(trailer_body)
    assert trailer_payload == b"firstlast", trailers
    assert trailer_fields == [b"X-Checksum: done", b"X-Repeat: one", b"X-Repeat: two"], trailers
    assert b"x-stale" not in trailer_body.lower(), trailers
    direct_trailers = raw_exchange(port, "/trailers-direct")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers-direct"] = direct_trailers.hex()
    direct_head, separator, direct_body = direct_trailers.partition(b"\r\n\r\n")
    assert separator and b"content-length: 4" in direct_head.lower(), direct_trailers
    assert b"transfer-encoding: chunked" not in direct_head.lower(), direct_trailers
    assert b"x-trailer" not in direct_trailers.lower() and direct_body == b"body", direct_trailers
    declared_trailers = raw_exchange(port, "/trailers-declared-direct")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers-declared-direct"] = declared_trailers.hex()
    declared_head, separator, declared_body = declared_trailers.partition(b"\r\n\r\n")
    assert separator and re.search(rb"(?im)^Trailer: X-Trailer\r?$", declared_head), declared_trailers
    assert b"transfer-encoding: chunked" in declared_head.lower(), declared_trailers
    declared_payload, declared_fields = parse_chunked_body(declared_body)
    assert declared_payload == b"body" and declared_fields == [b"X-Trailer: declared"], declared_trailers
    reset_trailers = raw_exchange(port, "/trailers-205")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers-205"] = reset_trailers.hex()
    reset_head, separator, reset_body = reset_trailers.partition(b"\r\n\r\n")
    assert separator and reset_head.startswith(b"HTTP/1.1 205 Reset Content\r\n"), reset_trailers
    assert b"transfer-encoding: chunked" in reset_head.lower(), reset_trailers
    reset_payload, reset_fields = parse_chunked_body(reset_body)
    assert reset_payload == b"body" and reset_fields == [b"X-Trailer: reset"], reset_trailers
    no_content_status, _, no_content_body = request(port, "/trailers-no-content")
    assert (no_content_status, no_content_body) == (500, b"")
    head_status, _, head_body = request(port, "/trailers-head", method="HEAD")
    assert (head_status, head_body) == (500, b"")
    chunked_head = raw_exchange(port, "/trailers-head-chunked", method="HEAD")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers-head-chunked"] = chunked_head.hex()
    chunked_head_headers, separator, chunked_head_body = chunked_head.partition(b"\r\n\r\n")
    assert separator and chunked_head_headers.startswith(b"HTTP/1.1 200 "), chunked_head
    assert b"trailer: x-trailer\r\n" in chunked_head_headers.lower(), chunked_head
    assert b"transfer-encoding: chunked\r\n" in chunked_head_headers.lower(), chunked_head
    assert chunked_head_body == b"", chunked_head
    framing_status, _, framing_body = request(port, "/trailers-declared-fixed")
    assert (framing_status, framing_body) == (500, b"")
    fixed_trailers = raw_exchange(port, "/trailers-content-length")
    if raw_wire_hex is not None:
        raw_wire_hex["/trailers-content-length"] = fixed_trailers.hex()
    fixed_head, separator, fixed_body = fixed_trailers.partition(b"\r\n\r\n")
    assert separator and b"content-length: 10" in fixed_head.lower(), fixed_trailers
    assert b"x-discard" not in fixed_trailers.lower() and fixed_body == b"fixed-body", fixed_trailers
    with open_exchange(port, "/early-hints-without-link") as conn:
        without_link = until(conn, b"done")
    assert [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", without_link)] == [200], without_link
    assert b"x-trace-id" not in without_link.lower(), without_link
    with open_exchange(port, "/early-hints-uppercase-link") as conn:
        uppercase_link = until(conn, b"done")
    assert [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", uppercase_link)] == [200], uppercase_link
    expect = socket.create_connection(("localhost", port), timeout=3)
    try:
        payload = b"\x00\xffVJ"
        expect.sendall(("POST /binary HTTP/1.1\r\nHost: localhost\r\n" +
                        "Expect: 100-continue\r\nContent-Type: application/octet-stream\r\n" +
                        f"Content-Length: {len(payload)}\r\nConnection: close\r\n\r\n").encode())
        interim = until(expect, b"\r\n\r\n")
        assert interim.startswith(b"HTTP/1.1 100 Continue\r\n"), interim
        expect.sendall(payload)
        completed = bytearray()
        while block := expect.recv(4096):
            completed.extend(block)
        assert completed.startswith(b"HTTP/1.1 200 OK\r\n") and payload in completed, completed
    finally:
        expect.close()
    fixed = raw_exchange(port, "/fixed")
    if raw_wire_hex is not None:
        raw_wire_hex["/fixed"] = fixed.hex()
    fixed_head, separator, fixed_body = fixed.partition(b"\r\n\r\n")
    assert separator and fixed_head.startswith(b"HTTP/1.1 200 OK\r\n"), fixed
    assert fixed_head.lower().splitlines().count(b"connection: close") == 1, fixed
    assert b"content-length: 10" in fixed_head.lower().splitlines(), fixed
    assert b"transfer-encoding:" not in fixed_head.lower(), fixed
    assert fixed_body == b"firstlast!", fixed
    status, _, body = request(port, "/sent")
    assert (status, body) == (200, b"already sent")
    assert request(port, "/failed")[::2] == (422, b"early")
    assert request(port, "/unknown")[0] == 404

    with open_exchange(port, "/late") as conn:
        chunks = [until(conn, b"partial")]
        while block := conn.recv(4096):
            chunks.append(block)
    late = b"".join(chunks)
    assert late.count(b"HTTP/1.1 ") == 1 and b"0\r\n\r\n" not in late, late
    with open_exchange(port, "/unfinished") as conn:
        until(conn, b"unfinished\r\n")
        conn.settimeout(0.15)
        try:
            trailing = conn.recv(4096)
        except TimeoutError:
            pass
        else:
            raise AssertionError(("open exchange ended", trailing))

    binary = b"\x00\xff\x80\xfe\x00VJ"
    status, headers, body = request(port, "/binary", binary)
    assert (status, headers.get("content-type"), headers.get("content-length"), body) == (
        200, "application/octet-stream", str(len(binary)), binary)
    assert headers.get("etag"), headers
    status, headers, body = request(port, "/binary-send", binary)
    assert (status, headers.get("content-type"), headers.get("content-length"), body) == (
        200, "application/octet-stream", str(len(binary)), binary)
    assert headers.get("etag"), headers
    assert request(port, "/binary-chunk", binary)[::2] == (200, binary * 2)

    assert request(port, "/small")[::2] == (200, small)
    status, headers, body = request(port, "/download")
    assert (status, body) == (200, small) and headers["content-disposition"].startswith("attachment;"), headers
    assert request(port, "/missing")[::2] == (404, b"Not Found")
    assert request(port, "/file", slow=True)[::2] == (200, file_data)
    with open_exchange(port, "/abort-file") as conn:
        conn.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        until(conn, b"\r\n\r\n")
    wanted = sorted([b"/small=completed", b"/download=completed", b"/missing=failed",
                     b"/file=completed", b"/abort-file=aborted"])
    deadline = time.monotonic() + 3
    while True:
        lines = sorted(request(port, "/callbacks")[2].splitlines())
        if lines == wanted:
            break
        assert time.monotonic() < deadline, (lines, wanted)
        time.sleep(0.02)
    binary_etag = request(port, "/binary", binary)[1]["etag"]
    with open_exchange(port, "/unfinished") as conn:
        until(conn, b"unfinished\r\n")
        assert request(port, "/shutdown")[::2] == (200, b"closing")
        try:
            trailing = conn.recv(4096)
        except ConnectionResetError:
            trailing = b""
        assert not trailing, trailing
    return {"address": address, "family": family, "addressPortMatchesListener": True,
            "binaryEtag": binary_etag, "callbacks": [line.decode() for line in lines],
            "drainedUnfinished": True, "informationalStatuses": statuses,
            "earlyHintsWithoutLink": False, "earlyHintsUppercaseLink": False,
            "expectContinue": True, "responseTrailers": True}


@contextmanager
def listener(command, environment, log):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    environment = dict(environment, VJ_ROUTE_TEST_PORT=str(port))
    with log.open("w") as stream:
        process = subprocess.Popen(command, env=environment, stdout=stream, stderr=stream)
        try:
            deadline = time.monotonic() + 120
            while True:
                try:
                    ready = request(port, "/callbacks")
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log.read_text()
                    time.sleep(0.03)
                else:
                    assert ready[::2] == (200, b""), ready
                    break
            yield port
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("oracle_dependencies", type=Path)
    parser.add_argument("evidence", type=Path)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--program", action="store_true")
    modes.add_argument("--native", action="store_true")
    args = parser.parse_args()
    root = args.evidence.resolve()
    root.mkdir(parents=True, exist_ok=False)
    fixtures = Path(__file__).resolve().parent
    file_data = bytes(range(256)) * 2048
    small = file_data[:1024]
    small_path = root / "small.bin"
    file_path = root / "file.bin"
    large_path = root / "large.bin"
    small_path.write_bytes(small)
    file_path.write_bytes(file_data)
    with large_path.open("wb") as output:
        for _ in range(64):
            output.write(file_data)
    env = dict(os.environ, VJ_LIVE_TEST_SMALL_FILE=str(small_path), VJ_LIVE_TEST_FILE=str(file_path),
               VJ_LIVE_TEST_LARGE_FILE=str(large_path))
    runtime = str(args.runtime.resolve())
    source = fixtures / "liveService.vj"
    results = {"mode": "native" if args.native else "checked" if args.program else "source"}
    raw_wire_hex = {"express": {}, "backendBoot": {}}
    try:
        oracle = ["node", str(fixtures / "liveReference.cjs"), str(args.oracle_dependencies.resolve())]
        with listener(oracle, env, root / "express.log") as port:
            results["express"] = check(port, small, file_data, raw_wire_hex["express"])
        if args.native:
            entry = root / "liveService.native"
            with (root / "native-build.log").open("w") as out:
                subprocess.run([runtime, "build", str(source), "--no-env", "--emit", "executable",
                                "-o", str(entry)], env=env, stdout=out, stderr=subprocess.STDOUT,
                               check=True, timeout=120)
            command = [str(entry)]
        elif args.program:
            entry = root / "liveService.vjp"
            with (root / "build.log").open("w") as out:
                subprocess.run([runtime, "build", "--no-env", str(source), "-o", str(entry)],
                               env=env, stdout=out, stderr=subprocess.STDOUT, check=True, timeout=120)
            command = [runtime, "run", "--no-env", str(entry)]
        else:
            entry = source
            command = [runtime, "run", "--no-env", str(entry)]
        with listener(command, env, root / "backendBoot.log") as port:
            connection = http.client.HTTPConnection("localhost", port, timeout=3)
            try:
                connection.request("GET", "/invalid-length")
                rejected = connection.getresponse()
                rejected_body = rejected.read()
                assert rejected.status == 500 and rejected_body, "Rejected live framing did not complete an error response"
                assert rejected.getheader("X-Error-Handler") == "observed", "Live framing failure bypassed ordered error middleware"
                results["nativePolicy"] = {"invalidLengthStatus": rejected.status, "completed": True}
            finally:
                connection.close()
            results["backendBoot"] = check(port, small, file_data, raw_wire_hex["backendBoot"])
        assert_raw_responses_match(raw_wire_hex["express"], raw_wire_hex["backendBoot"])
        assert results["backendBoot"] == results["express"], results
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        results["rawWireHex"] = raw_wire_hex
        (root / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        for product in (small_path, file_path, large_path):
            product.unlink()
    print("Express and backendBoot live TCP cases passed")


if __name__ == "__main__":
    main()
