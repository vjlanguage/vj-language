"""Compare standalone installed listeners with the pinned Express timeout observations."""
import http.client
from pathlib import Path
import socket
import time

from check_standalone_listen import listener_port, run_consumer


TIMEOUT_RESPONSE = b"HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n"


def probe_deadline(port, record, name, payload, deadline_ms):
    with socket.create_connection(("127.0.0.1", port), timeout=3) as client:
        started = time.monotonic()
        client.sendall(payload)
        with client.makefile("rb") as reader:
            raw = reader.read()
        elapsed = round(1000 * (time.monotonic() - started))
    record["responses"].append(dict(case=name, wire=raw.hex(), elapsedMs=elapsed))
    assert raw == TIMEOUT_RESPONSE, (name, raw)
    assert deadline_ms - 50 <= elapsed < deadline_ms + 450, (name, elapsed)


def exercise(process, log, record):
    port = listener_port(process, log)
    record["port"] = port
    probe_deadline(port, record, "headers", b"GET / HTTP/1.1\r\nHost: local", 300)
    probe_deadline(port, record, "request",
                   b"POST /body HTTP/1.1\r\nHost: localhost\r\nContent-Length: 8\r\n\r\nab", 950)
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        conn.request("GET", "/arm", headers={"Connection": "close"})
        response = conn.getresponse()
        assert response.status == 200 and response.read() == b"armed"
    finally:
        conn.close()
    with socket.create_connection(("127.0.0.1", port), timeout=3) as client:
        started = time.monotonic()
        while "timeout" not in log.read_text().splitlines():
            if process.poll() is not None or time.monotonic() - started > 1.5:
                raise AssertionError("timeout listener did not fire on an accepted idle connection")
            time.sleep(0.01)
        elapsed = round(1000 * (time.monotonic() - started))
        record["timeoutMs"] = elapsed
        assert 100 <= elapsed < 600, elapsed
        # The timeout listener owns the still-open socket, even past the previous header deadline.
        time.sleep(max(0, started + 0.5 - time.monotonic()))
        client.sendall(b"GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
        with http.client.HTTPResponse(client) as response:
            response.begin()
            body = response.read()
            record["recovery"] = {"status": response.status, "body": body.decode()}
            assert response.status == 200 and body == b"recovered"
    assert process.wait(timeout=3) == 0
    expected = ["body-aborted", "timeout", "closed"]
    events = [line for line in log.read_text().splitlines() if line in expected]
    record["events"] = events
    assert events == expected, events


if __name__ == "__main__":
    run_consumer(Path(__file__).with_name("standaloneTimeouts.vj"), exercise, __doc__)
