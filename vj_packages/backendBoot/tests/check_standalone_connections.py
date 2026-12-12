"""Compare the installed server with a separately recorded Express run."""
import http.client
import json
from pathlib import Path
import socket
import subprocess
import sys
import time
from check_standalone_listen import listener_port, run_consumer


def exercise(process, log, record):
    port = listener_port(process, log)
    clients = []

    def send(path):
        client = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        clients.append(client)
        client.request("GET", path)
        return client

    def receive(client):
        response = client.getresponse()
        body = response.read()
        assert (response.status, body) == (200, b"ok")
        record["responses"].append([response.status, body.hex(), response.getheader("Keep-Alive")])

    def closed(sock):
        try:
            assert sock.recv(1) == b""
        except ConnectionResetError:
            pass

    def active(count):
        client = send("/slow")
        deadline = time.monotonic() + 2
        while log.read_text().count("OBS active") < count:
            assert time.monotonic() < deadline
            time.sleep(.01)
        return client

    try:
        idle = send("/health?probe=1")
        receive(idle)
        slow = active(1)
        control = send("/idle")
        receive(control)
        closed(idle.sock)
        receive(slow)
        blocked = active(2)
        killer = send("/all")
        for client in (control, slow, blocked, killer):
            closed(client.sock)
        with socket.create_connection(("127.0.0.1", port), timeout=3) as fresh:
            closed(fresh)
        stop = send("/stop")
        receive(stop)
        stop.close()
        assert process.wait(timeout=3) == 0
        record["events"] = [line for line in log.read_text().splitlines() if line.startswith("OBS ")]
        assert "OBS timeout" in record["events"]
        assert "OBS request GET /health?probe=1" in record["events"]
        assert record["events"].count("OBS connection") == 7
        if reference:
            expected = json.loads(reference.read_text())
            for key in ("events", "responses"):
                assert record[key] == expected[key], (key, record[key], expected[key])
    finally:
        for client in clients:
            client.close()


if __name__ == "__main__":
    if sys.argv[1] == "--record":
        reference = None
        out = Path(sys.argv[2])
        out.mkdir()
        log = out / "server.log"
        result = {"responses": []}
        with log.open("w") as output:
            proc = subprocess.Popen(["node", Path(__file__).with_name("standaloneConnections.cjs"),
                                     Path(sys.argv[3]).resolve()], stdout=output, stderr=output)
            try:
                exercise(proc, log, result)
                (out / "result.json").write_text(json.dumps(result, indent=2))
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
    else:
        assert sys.argv[-2] == "--reference"
        reference = Path(sys.argv[-1])
        del sys.argv[-2:]
        run_consumer(Path(__file__).with_name("standaloneConnections.vj"), exercise, __doc__)
