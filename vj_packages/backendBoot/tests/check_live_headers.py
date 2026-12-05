"""Verify live backendBoot response headers against Express over TCP."""

import argparse
from contextlib import contextmanager
import http.client
import os
from pathlib import Path
import socket
import subprocess
import time

from check_live import open_exchange


@contextmanager
def listener(command, log):
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    with log.open("w") as stream, subprocess.Popen(
        command, env=dict(os.environ, VJ_ROUTE_TEST_PORT=str(port)), stdout=stream, stderr=stream
    ) as process:
        try:
            deadline = time.monotonic() + 12
            while True:
                try:
                    with socket.create_connection(("127.0.0.1", port), timeout=1):
                        break
                except OSError:
                    assert process.poll() is None and time.monotonic() < deadline, log.read_text()
                    time.sleep(0.03)
            yield port
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    process.kill()


def check(port):
    with open_exchange(port, "/chunked") as connection, connection.makefile("rb") as wire:
        raw = wire.read()
        headers, separator, body = raw.partition(b"\r\n\r\n")
        fields = headers.lower().split(b"\r\n")
        assert separator and fields.count(b"transfer-encoding: chunked") == 1, raw
        assert not any(field.startswith(b"content-length:") for field in fields), raw
        assert body == b"6\r\nchunks\r\n0\r\n\r\n", raw

    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request("GET", "/headers")
        custom = connection.getresponse()
        assert (custom.status, custom.read()) == (200, b"headers")
        assert custom.getheader("Date") == "Sat, 01 Jan 2000 00:00:00 GMT"
        assert custom.getheader("X-Text") == "café"

        socket_before = connection.sock
        assert socket_before is not None
        connection.request("GET", "/length")
        length = connection.getresponse()
        assert connection.sock is socket_before
        assert (length.status, length.read(), length.getheader("Content-Length")) == (200, b"correct length", "14")
        assert len([value for name, value in length.getheaders() if name.lower() == "date"]) == 1
        assert length.getheader("Date") != custom.getheader("Date")
        assert length.getheader("Transfer-Encoding") is None

        connection.request("HEAD", "/chunked")
        head = connection.getresponse()
        assert (head.status, head.getheader("Transfer-Encoding").lower(), head.read()) == (200, "chunked", b"")

        connection.request("GET", "/invalid")
        rejected = connection.getresponse()
        assert (rejected.status, rejected.getheader("X-Text"), rejected.read()) == (500, "original", b"invalid header")
    finally:
        connection.close()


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
    oracle = ["node", str(fixtures / "liveHeadersReference.cjs"), str(args.oracle_dependencies.resolve())]
    with listener(oracle, root / "express.log") as port:
        check(port)

    runtime = str(args.runtime.resolve())
    entry = fixtures / "liveHeadersService.vj"
    if args.program:
        source, entry = entry, root / "liveHeadersService.vjp"
        with (root / "build.log").open("w") as output:
            subprocess.run([runtime, "build", "--no-env", str(source), "-o", str(entry)],
                           stdout=output, stderr=subprocess.STDOUT, check=True, timeout=60)

    with listener([runtime, "run", "--no-env", str(entry)], root / "backendBoot.log") as port:
        check(port)
    print("Express and backendBoot live response headers matched over TCP")


if __name__ == "__main__":
    main()
