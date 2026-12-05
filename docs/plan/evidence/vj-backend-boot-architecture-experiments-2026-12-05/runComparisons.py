"""Compare bounded backend architecture prototypes on actual VJ execution."""
import argparse
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
ENTRY = HERE / "consumer/comparison.vj"


def validate_comparisons(result):
    for records in result["lanes"].values():
        assert records["flat"]["assertions"] == {"registrationOrder": False, "lateChildRegistration": True}
        assert records["flat"]["observations"]["registrationOrder"] == [200, "literal"]
        assert records["normalWrapper"]["observations"]["response"] == [200, "middleware:unavailable|handler:42"]
    source, program = result["lanes"]["source"], result["lanes"]["program"]
    for name, left in source.items():
        right = program[name]
        for key in ("contractPassed", "exit", "assertions", "events"):
            assert left.get(key) == right.get(key), (name, key)
        if name in ("flat", "nested"):
            assert left["observations"] == right["observations"], name
        if name in ("normalWrapper", "parameterWrapper"):
            assert left["observations"]["response"] == right["observations"]["response"], name


def request(port, path):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        connection.request("GET", path)
        response = connection.getresponse()
        return [response.status, response.read().decode()]
    finally:
        connection.close()


def run_case(runtime, entry, output, mode, failure=False):
    name = mode + ("Failure" if failure else "")
    folder = output / name
    folder.mkdir()
    with socket.socket() as lease:
        lease.bind(("127.0.0.1", 0))
        port = lease.getsockname()[1]
    environment = dict(os.environ, VJ_ENV_FILE=os.devnull,
                       VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0",
                       VJ_STDLIB_PATH=str(ROOT / "engine/stdlib/std"),
                       VJ_HTTP_EXECUTION_WORKERS="1", EXPERIMENT_CASE=mode,
                       EXPERIMENT_PORT=str(port), EXPERIMENT_FAILURE="1" if failure else "0",
                       EXPERIMENT_BAD_DATABASE=str(folder.resolve() / "absent/store.sqlite"))
    command = [str(runtime), "run", str(entry)]
    record = {"mode": mode, "failureInjection": failure, "command": command}
    log_path = folder / "process.log"
    with log_path.open("w") as log:
        process = subprocess.Popen(command, cwd=HERE / "consumer", env=environment,
                                   stdout=log, stderr=log)
        try:
            if mode in ("explicit", "registry"):
                process.wait(timeout=8)
                lines = log_path.read_text().splitlines()
                record["events"] = [line for line in lines if line.startswith(("start:", "stop:", "use:"))]
                expected = (["start:root", "start:child", "stop:root"] if failure else
                            ["start:root", "start:child", "use:root|child", "stop:child", "stop:root"])
                record["contractPassed"] = (record["events"] == expected and
                    (process.returncode > 0 and "unable to open database file" in log_path.read_text()
                     if failure else process.returncode == 0))
            else:
                deadline = time.monotonic() + 8
                while True:
                    try:
                        request(port, "/__ready")
                        break
                    except OSError:
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise AssertionError(log_path.read_text())
                        time.sleep(0.01)
                if mode in ("flat", "nested"):
                    observations = {"registrationOrder": request(port, "/api/fixed"),
                                    "lateChildRegistration": request(port, "/api/later/x")}
                    expected = {"registrationOrder": [200, "parameter:fixed"],
                                "lateChildRegistration": [200, "late:x"]}
                    record["observations"] = observations
                    record["assertions"] = {name: observations[name] == value for name, value in expected.items()}
                else:
                    observation = request(port, "/users/42")
                    lines = log_path.read_text().splitlines()
                    record["observations"] = {"response": observation,
                                              "matchedParameterBeforeHandler": lines}
                    available = "middleware-id:42" in lines and "handler-id:42" in lines
                    record["assertions"] = {"parameterAwareResponse": observation == [200, "middleware:42|handler:42"],
                        "parameterAvailableBeforeDownstream": available and lines.index("middleware-id:42") < lines.index("handler-id:42")}
                record["contractPassed"] = all(record["assertions"].values())
                process.terminate()
                process.wait(timeout=5)
                assert process.returncode == 0, log_path.read_text()
            record["exit"] = process.returncode
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            record["finalExit"] = process.returncode
            (folder / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    program = args.output.resolve() / "comparison.vjp"
    environment = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_DISABLE_INSTALLED_PACKAGES="1",
                       VJ_STDLIB_PATH=str(ROOT / "engine/stdlib/std"))
    result = {"runtime": str(runtime), "runtimeSourceCommit": "bf279113", "lanes": {}}
    command = [str(runtime), "build", str(ENTRY), "--emit", "program", "-o", str(program)]
    with (args.output / "build.log").open("w") as log:
        result["buildExit"] = subprocess.run(command, cwd=HERE / "consumer", env=environment,
                                            stdout=log, stderr=log, timeout=60).returncode
    (args.output / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    assert result["buildExit"] == 0, (args.output / "build.log").read_text()
    try:
        for lane, entry in (("source", ENTRY), ("program", program)):
            folder = args.output / lane
            folder.mkdir()
            records = {}
            for mode, failure in (("flat", False), ("nested", False), ("normalWrapper", False),
                                  ("parameterWrapper", False), ("explicit", False), ("registry", False),
                                  ("explicit", True), ("registry", True)):
                records[mode + ("Failure" if failure else "")] = run_case(runtime, entry, folder, mode, failure)
            result["lanes"][lane] = records
            assert not records["flat"]["contractPassed"]
            assert not records["normalWrapper"]["contractPassed"]
            assert all(records[name]["contractPassed"] for name in
                       ("nested", "parameterWrapper", "explicit", "registry", "explicitFailure", "registryFailure"))
        validate_comparisons(result)
        result["comparisonCompleted"] = True
    finally:
        (args.output / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    print("Architecture comparisons completed in source and checked-program lanes")


if __name__ == "__main__":
    main()
