"""Verify that a synchronous entry returning after listen leaves a working server."""
import http.client
from pathlib import Path

from check_standalone_listen import listener_port, run_consumer


def exercise(process, log, record):
    port = listener_port(process, log)
    assert port > 0
    events = log.read_text().splitlines()
    assert events.index("returned") < events.index(f"READY {port}")
    for _ in range(2):
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        try:
            conn.request("GET", "/health")
            response = conn.getresponse()
            body = response.read()
            record["responses"].append(dict(status=response.status, body=body.hex()))
            assert response.status == 200 and body == b"standalone"
        finally:
            conn.close()
    process.terminate()
    assert process.wait(timeout=4) == 0
    assert log.read_text().splitlines().count("closed") == 1


if __name__ == "__main__":
    run_consumer(Path(__file__).with_name("standaloneMain.vj"), exercise, __doc__)
