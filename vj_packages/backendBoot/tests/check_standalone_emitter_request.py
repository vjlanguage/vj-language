"""Compare prepended and appended listeners around a live HTTP handler."""
import http.client
import json
from pathlib import Path
import subprocess
import sys

from check_standalone_listen import listener_port, run_consumer


def exercise(process, log, record):
    port = listener_port(process, log)
    for index in range(2):
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
        try:
            connection.request("GET", f"/probe?id={index}", headers={"Connection": "close"})
            response = connection.getresponse()
            record["responses"].append([response.status, response.read().hex()])
        finally:
            connection.close()
    assert process.wait(timeout=5) == 0
    record["events"] = [line[4:] for line in log.read_text().splitlines() if line.startswith("OBS ")]
    assert record["responses"] == [[200, "6f6b"], [200, "6f6b"]]
    if reference:
        expected = json.loads(reference.read_text())
        for key in ("events", "responses"):
            assert record[key] == expected[key], (record[key], expected[key])


if __name__ == "__main__":
    if sys.argv[1] == "--record":
        reference = None
        out = Path(sys.argv[2])
        out.mkdir()
        result = {"responses": []}
        log = out / "server.log"
        with log.open("w") as output:
            process = subprocess.Popen(["node", Path(__file__).with_name("standaloneEmitterRequest.cjs"),
                                        sys.argv[3]], stdout=output, stderr=output)
            try:
                exercise(process, log, result)
                (out / "result.json").write_text(json.dumps(result, indent=2))
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
    else:
        if sys.argv[-2] != "--reference":
            raise SystemExit("Pass --reference with result.json from the Express recording")
        reference = Path(sys.argv[-1])
        del sys.argv[-2:]
        run_consumer(Path(__file__).with_name("standaloneEmitterRequest.vj"), exercise, __doc__)
