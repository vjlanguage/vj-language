"""Compare split HTTP input and TCP resets with an independent Express listener."""
import json
from pathlib import Path
import socket
import struct
import subprocess
import sys
import time

from check_standalone_listen import listener_port, run_consumer

FIXTURE = Path(__file__).with_name("standaloneSocketInput.vj")
FRAGMENTS = [b"GE", b"T /probe HTTP/1.1\r", b"\nHost: local", b"host\r\n\r", b"\n"]


def observations(log):
    return [line for line in log.read_text().splitlines() if line.startswith("OBS ")]


def wait_for(process, log, event):
    deadline = time.monotonic() + 3
    while event not in observations(log):
        if process.poll() is not None or time.monotonic() >= deadline:
            raise AssertionError((event, observations(log)))
        time.sleep(0.005)


def exercise(process, log, record):
    port = listener_port(process, log)
    with socket.create_connection(("127.0.0.1", port), timeout=3) as client:
        wait_for(process, log, "OBS connected")
        if scenario == "partial":
            fragment = b"GET /partial"
            client.sendall(fragment)
            wait_for(process, log, "OBS data ," + ",".join(map(str, fragment)))
        if scenario in ("reset", "partial"):
            client.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        else:
            for fragment in FRAGMENTS:
                client.sendall(fragment)
                wait_for(process, log, "OBS data ," + ",".join(map(str, fragment)))
            response = b""
            while not response.endswith(b"\r\n\r\nok"):
                chunk = client.recv(4096)
                assert chunk, response
                response += chunk
            assert response.startswith(b"HTTP/1.1 200 ")
            record["wireBytes"] = len(response)
            client.shutdown(socket.SHUT_WR)
            assert client.recv(1) == b""
    assert process.wait(timeout=3) == 0
    record["observations"] = observations(log)
    if "command" in record:
        expected = json.loads(reference.read_text())
        assert record["observations"] == expected["observations"], record["observations"]
        assert record.get("wireBytes") == expected.get("wireBytes")


if __name__ == "__main__":
    scenario = sys.argv.pop(1)
    assert scenario in ("split", "reset", "partial")
    reference = Path(sys.argv.pop(1)).resolve()
    if sys.argv[1] == "--record":
        express = Path("zig-out/backendBootExpressReference/node_modules/express").resolve()
        log = reference.with_suffix(".log")
        result = {"express": json.loads((express / "package.json").read_text())["version"],
                  "node": subprocess.check_output(["node", "-v"], text=True).strip()}
        with log.open("w") as output, subprocess.Popen(
            ["node", FIXTURE.with_suffix(".cjs"), express], stdout=output, stderr=output
        ) as process:
            try:
                exercise(process, log, result)
            finally:
                if process.poll() is None:
                    process.kill()
        reference.write_text(json.dumps(result, indent=2) + "\n")
    else:
        run_consumer(FIXTURE, exercise, __doc__)
