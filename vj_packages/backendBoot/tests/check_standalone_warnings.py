"""Compare listener warnings on stderr with Express in a separate process."""
import json
from pathlib import Path
import socket
import subprocess
import sys

from check_standalone_listen import listener_port, run_consumer

FIXTURE = Path(__file__).with_name("standaloneWarnings.vj")
WARNING = "MaxListenersExceededWarning:"


def probe(process, log, record):
    with socket.create_connection(("127.0.0.1", listener_port(process, log)), timeout=3) as client:
        assert client.recv(1) == b""
    assert process.wait(timeout=4) == 0
    output = log.read_text()
    assert WARNING not in output
    errors = log.with_name("stderr.log").read_text().splitlines()
    record["warnings"] = [line[line.index(WARNING):] for line in errors if WARNING in line]
    record["observations"] = [line for line in output.splitlines() if line.startswith("OBS ")]
    if "command" in record:
        expected = json.loads(reference.read_text())
        for key in ("observations", "warnings"):
            assert record[key] == expected[key], record[key]
    else:
        assert len(record["warnings"]) == 5 and len(record["observations"]) == 2


if __name__ == "__main__":
    reference = Path(sys.argv.pop(1)).resolve()
    if sys.argv[1] == "--record":
        reference.parent.mkdir(parents=True, exist_ok=False)
        express = Path("zig-out/backendBootExpressReference/node_modules/express").resolve()
        log = reference.with_suffix(".log")
        result = {"express": json.loads((express / "package.json").read_text())["version"],
                  "node": subprocess.check_output(["node", "-v"], text=True).strip()}
        with log.open("w") as output, log.with_name("stderr.log").open("w") as errors:
            with subprocess.Popen(["node", FIXTURE.with_suffix(".cjs"), express],
                                  stdout=output, stderr=errors) as process:
                try:
                    probe(process, log, result)
                finally:
                    if process.poll() is None:
                        process.kill()
        reference.write_text(json.dumps(result, indent=2) + "\n")
    else:
        run_consumer(FIXTURE, probe, __doc__, separate_stderr=True)
