"""Check standalone backendBoot TCP socket controls against one VJ runtime."""

import argparse
import json
import os
import shutil
import socket
import subprocess
import tempfile
from pathlib import Path

from check_standalone_listen import listener_port
from check_standalone_socket_input import observations, wait_for


HERE = Path(__file__).resolve().parent
REQUEST = b"GET /probe HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n"


def invoke(binary, evidence, scenario, engine, checked_program):
    with tempfile.TemporaryDirectory(prefix="backendboot-socket-controls-") as directory:
        app = Path(directory).resolve()
        fixture = HERE / "standaloneSocketControls.vj"
        entry = app / fixture.name
        entry.write_bytes(fixture.read_bytes())
        package = app / "vj_packages/backendBoot"
        package.mkdir(parents=True)
        shutil.copytree(HERE.parent / "src", package / "src")
        manifest = HERE.parent / "vj.json"
        shutil.copyfile(manifest, package / "vj.json")
        app_manifest = {
            "manifestVersion": 1, "name": "socketControlsProbe", "version": "1.0.0",
            "entry": entry.name, "exports": {".": entry.name},
        }
        if engine == "rust":
            dependency = "vj_packages/backendBoot"
            app_manifest["dependencies"] = {"backendBoot": {"path": dependency}}
            app_manifest["workspace"] = {"members": [dependency]}
        else:
            app_manifest["dependencies"] = {"backendBoot": json.loads(manifest.read_text())["version"]}
        (app / "vj.json").write_text(json.dumps(app_manifest))
        log = evidence / f"{scenario}.log"
        environment = dict(os.environ, HOME=directory, VJ_SOCKET_CONTROL_CASE=scenario)
        command = [str(binary), "run", "--no-env", str(entry)]
        if checked_program:
            program = app / "socketControls.vjp"
            with (evidence / f"{scenario}.build.log").open("w") as output:
                subprocess.run(
                    [str(binary), "build", str(entry), "--emit", "program", "-o", str(program)],
                    cwd=app, env=environment, stdout=output, stderr=output, timeout=30, check=True,
                )
            command = [str(binary.with_name("vj-run")), str(program)]
        with log.open("w") as output, subprocess.Popen(
            command, cwd=app, env=environment, stdout=output, stderr=output,
        ) as process:
            try:
                with socket.create_connection(("127.0.0.1", listener_port(process, log)), timeout=3) as client:
                    if scenario == "reset":
                        try:
                            data = client.recv(1)
                        except ConnectionResetError:
                            pass
                        else:
                            raise AssertionError(("reset should send TCP RST", data))
                    else:
                        wait_for(process, log, "OBS paused true")
                        if scenario == "pause":
                            client.sendall(REQUEST)
                        response = b""
                        while chunk := client.recv(4096):
                            response += chunk
                        if scenario == "pause":
                            assert response.startswith(b"HTTP/1.1 200 "), response
                            assert response.endswith(b"\r\n\r\nok"), response
                        else:
                            assert response == (b"queued" if scenario == "destroySoonQueued" else b""), response
                assert process.wait(timeout=4) == 0, log.read_text()
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()

        events = observations(log)
        if scenario == "pause":
            assert events.index("OBS timeout 200") < events.index(f"OBS data {len(REQUEST)}"), events
            assert "OBS resumed false" in events, events
            _, _, error, received, sent, timeout = next(event.split() for event in events if event.startswith("OBS close "))
            assert (error, int(received), int(sent), timeout) == ("false", len(REQUEST), len(response), "0"), events
        elif scenario in ("destroySoon", "destroySoonQueued"):
            assert "OBS timeout 200" in events and f"OBS close false 0 {len(response)} 0" in events, events
        else:
            assert "OBS close false 0 0 -1" in events, events
        return events


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--engine", required=True, choices=("cpp", "rust"))
    parser.add_argument("--checked-program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    results = {scenario: invoke(args.runtime.resolve(), args.evidence, scenario, args.engine, args.checked_program)
               for scenario in ("pause", "destroySoon", "destroySoonQueued", "reset")}
    (args.evidence / "result.json").write_text(json.dumps(results, indent=2) + "\n")
    print("backendBoot socket control contract passed")


if __name__ == "__main__":
    main()
