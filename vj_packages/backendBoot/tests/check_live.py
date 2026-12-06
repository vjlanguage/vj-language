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


def open_exchange(port, path):
    conn = socket.create_connection(("127.0.0.1", port), timeout=3)
    conn.sendall(f"GET {path} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    return conn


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
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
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


def check(port, small, file_data):
    status, headers, body = request(port, "/mounted/chunks")
    assert (status, headers.get("x-mode"), headers.get("x-staged"), headers.get("transfer-encoding"), body) == (
        201, "chunks", "ready", "chunked", b"firstsecondlast")
    assert "x-too-late" not in headers
    with open_exchange(port, "/headers-only") as conn:
        head = until(conn, b"\r\n\r\n").lower()
        assert b"x-mode: headers-only\r\n" in head
    with open_exchange(port, "/information") as conn:
        information = until(conn, b"done")
    statuses = [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", information)]
    assert statuses == [103, 102, 100, 110, 200], information
    assert b"link: </app.css>; rel=preload; as=style\r\n" in information.lower(), information
    assert b"x-progress: 50%\r\n" in information.lower(), information
    with open_exchange(port, "/early-hints-without-link") as conn:
        without_link = until(conn, b"done")
    assert [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", without_link)] == [200], without_link
    assert b"x-trace-id" not in without_link.lower(), without_link
    with open_exchange(port, "/early-hints-uppercase-link") as conn:
        uppercase_link = until(conn, b"done")
    assert [int(value) for value in re.findall(rb"HTTP/1\.1 (\d{3}) ", uppercase_link)] == [200], uppercase_link
    expect = socket.create_connection(("127.0.0.1", port), timeout=3)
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
    status, headers, body = request(port, "/fixed")
    assert (status, headers.get("content-length"), headers.get("transfer-encoding"), body) == (
        200, "10", None, b"firstlast!")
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
    return {"binaryEtag": binary_etag, "callbacks": [line.decode() for line in lines],
            "drainedUnfinished": True, "informationalStatuses": statuses,
            "earlyHintsWithoutLink": False, "earlyHintsUppercaseLink": False,
            "expectContinue": True}


@contextmanager
def listener(command, environment, log):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    environment = dict(environment, VJ_ROUTE_TEST_PORT=str(port))
    with log.open("w") as stream:
        process = subprocess.Popen(command, env=environment, stdout=stream, stderr=stream)
        try:
            deadline = time.monotonic() + 12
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
    parser.add_argument("--program", action="store_true")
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
    results = {}
    try:
        oracle = ["node", str(fixtures / "liveReference.cjs"), str(args.oracle_dependencies.resolve())]
        with listener(oracle, env, root / "express.log") as port:
            results["express"] = check(port, small, file_data)
        if args.program:
            entry = root / "liveService.vjp"
            with (root / "build.log").open("w") as out:
                subprocess.run([runtime, "build", "--no-env", str(source), "-o", str(entry)],
                               env=env, stdout=out, stderr=subprocess.STDOUT, check=True, timeout=60)
        else:
            entry = source
        with listener([runtime, "run", "--no-env", str(entry)], env, root / "backendBoot.log") as port:
            connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
            try:
                connection.request("GET", "/invalid-length")
                rejected = connection.getresponse()
                rejected_body = rejected.read()
                assert rejected.status == 500 and rejected_body, "Rejected live framing did not complete an error response"
                assert rejected.getheader("X-Error-Handler") == "observed", "Live framing failure bypassed ordered error middleware"
                results["nativePolicy"] = {"invalidLengthStatus": rejected.status, "completed": True}
            finally:
                connection.close()
            results["backendBoot"] = check(port, small, file_data)
        assert results["backendBoot"] == results["express"], results
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        (root / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        for product in (small_path, file_path, large_path):
            product.unlink()
    print("Express and backendBoot live TCP cases passed")


if __name__ == "__main__":
    main()
