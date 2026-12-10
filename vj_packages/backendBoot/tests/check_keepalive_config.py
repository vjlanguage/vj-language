"""Compare configurable backendBoot keep-alive behavior with Node 26 and Express 5."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import select
import shutil
import socket
import statistics
import subprocess
import time


CASES = [
    {"name": "non-round-timeout-and-buffer", "timeout": 2300, "buffer": 700, "reuse": False},
    {"name": "zero-timeout-ignores-buffer", "timeout": 0, "buffer": 1000, "reuse": False},
    {"name": "reuse-resets-full-deadline", "timeout": 1800, "buffer": 600, "reuse": True},
    {"name": "no-early-close-above-int-max", "timeout": 2147483648, "buffer": 0,
     "reuse": False, "observationMs": 2000},
]
RUNS = 3


def free_port():
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        return listener.getsockname()[1]


def wait_ready(process, port, log, timeout=20):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f"server exited before accepting TCP: {log.read_text(errors='replace')}")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.025)
    raise AssertionError(f"server did not listen on {port}: {log.read_text(errors='replace')}")


@contextmanager
def server(command, environment, port, log):
    with log.open("w") as output:
        process = subprocess.Popen(command, cwd=environment["VJ_REPOSITORY_ROOT"],
                                   env=environment, stdout=output, stderr=output)
        try:
            wait_ready(process, port, log)
            yield process
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def read_response(sock, prefix=b""):
    wire = bytearray(prefix)
    while b"\r\n\r\n" not in wire:
        chunk = sock.recv(4096)
        assert chunk, "connection closed before response headers completed"
        wire.extend(chunk)
    head_end = wire.index(b"\r\n\r\n") + 4
    header_lines = bytes(wire[:head_end]).split(b"\r\n")
    content_length = next((int(line.split(b":", 1)[1].strip()) for line in header_lines[1:-2]
                           if line.lower().startswith(b"content-length:")), None)
    assert content_length is not None, bytes(wire[:head_end])
    response_end = head_end + content_length
    while len(wire) < response_end:
        chunk = sock.recv(4096)
        assert chunk, "connection closed before response body completed"
        wire.extend(chunk)
    return bytes(wire[:response_end]), bytes(wire[response_end:])


def contract(raw):
    head, body = raw.split(b"\r\n\r\n", 1)
    lines = head.split(b"\r\n")
    fields = []
    for line in lines[1:]:
        name, value = line.split(b":", 1)
        if name.lower() == b"date":
            leading = len(value) - len(value.lstrip(b" \t"))
            trailing = len(value) - len(value.rstrip(b" \t"))
            end = len(value) - trailing if trailing else len(value)
            value = value[:leading] + b"<Date>" + value[end:]
            line = name + b":" + value
        fields.append(line.decode("latin1"))
    return {"status": lines[0].decode("latin1"), "headers": fields, "bodyHex": body.hex()}


def prepare_evidence(directory, inputs):
    if directory.exists() and any(directory.iterdir()):
        raise SystemExit(f"evidence directory must be empty: {directory}")
    directory.mkdir(parents=True, exist_ok=True)
    input_directory = directory / "inputs"
    input_directory.mkdir(exist_ok=True)
    for source in inputs:
        shutil.copy2(source, input_directory / source.name)


def provenance(runtime, reference, repository, source, checker, extra_inputs=()):
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=repository,
                                   text=True).strip()
    dirty = bool(subprocess.check_output(["git", "status", "--porcelain"],
                                         cwd=repository, text=True).strip())
    return {
        "runtimePath": str(runtime.resolve()),
        "referencePackages": str(reference.resolve()),
        "nodeVersion": subprocess.check_output(["node", "--version"], text=True).strip(),
        "repositoryHead": head,
        "worktreeDirty": dirty,
        "sourceFixture": str(source.resolve()),
        "inputSnapshots": [f"inputs/{checker.name}", f"inputs/{source.name}",
                           "inputs/keepAliveConfigReference.cjs",
                           *(f"inputs/{path.name}" for path in extra_inputs)],
    }


def exchange(port, case):
    observation_ms = case.get("observationMs")
    timeout_ms = max(2, (case["timeout"] + case["buffer"]) / 1000 + 1)
    responses = []
    raw_responses = []
    closed = False
    observation_timeout = case["timeout"] == 0 or observation_ms is not None
    with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
        sock.settimeout(max(2, min(timeout_ms, observation_ms / 1000 + 1))
                        if observation_ms else timeout_ms)
        sock.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n")
        raw, leftover = read_response(sock)
        responses.append(contract(raw))
        raw_responses.append(raw)
        deadline_origin = time.monotonic()
        if case["reuse"]:
            assert not leftover, f"surplus response bytes before reuse: {leftover.hex()}"
            time.sleep(0.25)
            readable, _, _ = select.select([sock], [], [], 0)
            if readable:
                pending = sock.recv(4096)
                assert pending, "server closed the persistent socket before reuse"
                raise AssertionError(f"unexpected bytes before reuse request: {pending.hex()}")
            sock.sendall(b"GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n")
            raw, leftover = read_response(sock)
            responses.append(contract(raw))
            raw_responses.append(raw)
            deadline_origin = time.monotonic()
        observed_at = time.monotonic()
        try:
            if observation_timeout:
                sock.settimeout((observation_ms or 1500) / 1000)
            while True:
                chunk = sock.recv(4096)
                if not chunk:
                    closed = True
                    break
                leftover += chunk
        except socket.timeout:
            pass
        assert not leftover, f"surplus response bytes: {leftover.hex()}"
        elapsed_ms = round((time.monotonic() - deadline_origin) * 1000)
        observation_elapsed_ms = round((time.monotonic() - observed_at) * 1000)
    return {"responses": responses, "rawWireHex": [value.hex() for value in raw_responses],
            "closedByServer": closed, "elapsedMs": elapsed_ms,
            "observationTimeout": observation_timeout, "observationMs": observation_elapsed_ms}


def run_mode(args, case, mode, evidence):
    port = free_port()
    environment = dict(os.environ, VJ_REPOSITORY_ROOT=str(args.repository.resolve()),
                       VJ_KEEPALIVE_PORT=str(port), VJ_KEEPALIVE_TIMEOUT=str(case["timeout"]),
                       VJ_KEEPALIVE_BUFFER=str(case["buffer"]), VJ_ENV_FILE=os.devnull,
                       VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0",
                       VJ_STDLIB_PATH=str(args.repository.resolve() / "engine/vj/rust/std"))
    fixture = Path(__file__).resolve().parent
    if mode == "node":
        command = ["node", str(fixture / "keepAliveConfigReference.cjs"), str(args.reference.resolve())]
    else:
        source = fixture / "keepAliveConfigService.vj"
        if mode == "source":
            command = [str(args.runtime.resolve()), "run", "--no-env", str(source)]
        else:
            artifact = evidence / "keepAliveConfigService.vjp"
            command = [str(args.runtime.resolve()), "run", "--no-env", str(artifact)]
    log = evidence / f"{case['name']}-{mode}.log"
    with server(command, environment, port, log):
        return exchange(port, case)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--program", action="store_true")
    parser.add_argument("--repository", type=Path, default=Path.cwd())
    args = parser.parse_args()
    fixture = Path(__file__).resolve().parent / "keepAliveConfigService.vj"
    prepare_evidence(args.evidence, [Path(__file__).resolve(), fixture,
                                     fixture.with_name("keepAliveConfigReference.cjs")])
    if args.program:
        artifact = args.evidence / "keepAliveConfigService.vjp"
        with (args.evidence / "build.log").open("w") as output:
            subprocess.run([str(args.runtime.resolve()), "build", "--no-env", str(fixture), "-o", str(artifact)],
                           cwd=args.repository, stdout=output, stderr=subprocess.STDOUT, check=True, timeout=120)
    results = {"node": "v26.13.0", "express": "5.3.0", "mode": "vjp" if args.program else "source", "cases": [],
               "provenance": provenance(args.runtime, args.reference, args.repository, fixture,
                                         Path(__file__).resolve())}
    try:
        for case in CASES:
            mode = "vjp" if args.program else "source"
            observation_ms = case.get("observationMs")
            expected_runs = [run_mode(args, case, "node", args.evidence) for _ in range(RUNS)]
            actual_runs = [run_mode(args, case, mode, args.evidence) for _ in range(RUNS)]
            for expected, actual in zip(expected_runs, actual_runs):
                assert actual["responses"] == expected["responses"], (case, actual, expected)
                assert actual["closedByServer"] == expected["closedByServer"], (case, actual, expected)
                if case["timeout"] > 0 and observation_ms is None:
                    assert expected["closedByServer"] and actual["closedByServer"], (
                        case, actual, expected)
                elif case["timeout"] == 0 or observation_ms is not None:
                    assert not expected["closedByServer"] and not actual["closedByServer"], (
                        case, actual, expected)
                    minimum_observation_ms = (observation_ms or 1500) * 0.9
                    assert expected["observationMs"] >= minimum_observation_ms and \
                        actual["observationMs"] >= minimum_observation_ms, (
                            case, actual, expected)
            if case["timeout"] != 0:
                expected_times = [sample["elapsedMs"] for sample in expected_runs]
                actual_times = [sample["elapsedMs"] for sample in actual_runs]
                expected_median = statistics.median(expected_times)
                actual_median = statistics.median(actual_times)
                expected_jitter = max(abs(value - expected_median) for value in expected_times)
                actual_jitter = max(abs(value - actual_median) for value in actual_times)
                tolerance = max(100, int(25 + 3 * max(expected_jitter, actual_jitter)))
                assert tolerance <= 300, (case, expected_runs, actual_runs, tolerance)
                assert abs(actual_median - expected_median) <= tolerance, (
                    case, expected_runs, actual_runs, tolerance)
            results["cases"].append({"case": case, "runs": RUNS,
                "express": expected_runs, "backendBoot": actual_runs,
                "medianElapsedMs": {
                    "express": statistics.median(s["elapsedMs"] for s in expected_runs),
                    "backendBoot": statistics.median(s["elapsedMs"] for s in actual_runs),
                }})
    except Exception as error:
        results["failure"] = repr(error)
        raise
    finally:
        (args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"PASS {len(results['cases'])} Node keep-alive configuration cases in {results['mode']} mode")


if __name__ == "__main__":
    main()
