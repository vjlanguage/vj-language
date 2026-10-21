#!/usr/bin/env python3
"""Qualify real HTTP progress, computation cancellation and active shutdown."""
from __future__ import annotations

import argparse
import base64
import json
import http.client
import os
import signal
from pathlib import Path
import select
import shutil
import socket
import struct
import time
from typing import Any, BinaryIO, Callable

import check_vj_service_correctness as gate

ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/integration/http/computeCancellation.vj"
JSON = Any


def wait_listener_closed(port: int, record: dict[str, JSON]) -> int:
    """Require refusal; a reset or accepted handshake is not closure proof."""
    deadline = time.monotonic() + 5
    probes = record["listenerCloseProbes"] = []
    while True:
        gate.require(time.monotonic() < deadline, "shutdown did not stop admission")
        outcome = "connected"
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=.1):
                pass
        except ConnectionResetError:
            outcome = "reset"
        except ConnectionRefusedError:
            outcome = "refused"
        observed = time.time_ns() // 1000
        probes.append({"outcome": outcome, "observedUnixUs": observed})
        if outcome == "refused":
            return observed
        time.sleep(.001)


class TraceCursor:
    """Read each complete raw event once, retaining a partial writer tail."""

    def __init__(self, process: gate.Process):
        self.process = process
        self.stream: BinaryIO | None = None

    def close(self) -> None:
        if self.stream is not None:
            self.stream.close()

    def next_event(self) -> JSON | None:
        if self.stream is None and (self.process.directory / "trace.jsonl").exists():
            self.stream = (self.process.directory / "trace.jsonl").open("rb")
        if self.stream is None:
            return None
        position = self.stream.tell()
        line = self.stream.readline()
        if line.endswith(b"\n"):
            return json.loads(line)
        self.stream.seek(position)
        return None

    def wait(self, predicate: Callable[[JSON], bool]) -> dict[str, JSON]:
        deadline = time.monotonic() + 10
        while True:
            gate.require(time.monotonic() < deadline, "required computation event missing")
            event = self.next_event()
            if event is not None:
                if predicate(event):
                    return event
                continue
            gate.require(time.monotonic() < deadline, "required computation event missing")
            gate.require(self.process.process.poll() is None, "server exited while awaiting event")
            time.sleep(.001)


def computation_execution(summary: dict[str, JSON], lane: str) -> dict[str, JSON]:
    """Publication or another function's work cannot prove target execution."""
    gate.require(lane in {"source", "program", "aot"}, "unknown computation lane")
    targets = [row for row in summary["functions"] if row["name"].split("::")[-1] == "total"]
    gate.require(len(targets) == 1, "computation must have one exact physical function")
    index = 2 if lane == "aot" else 1
    gate.require(targets[0]["rootedTierInstructions"][index] > 0,
                 "actual computation JIT/AOT execution missing")
    return targets[0]


def validate_lifetime(events: list[JSON], record: dict[str, JSON], pid: int) -> None:
    """Authenticate the raw pending/admission/action/abort ordering."""
    gate.require(record["scenario"] in {"cancel", "drainAbort", "drainComplete"} and record["lane"] in {"source", "program", "aot"},
                 "unknown computation action/lane")
    admitted, publication = record["admitted"], record["publication"]
    stamp = record["actionStartedUnixUs"]
    gate.require(type(pid) is int and pid > 0 and type(stamp) is int and stamp > 0,
                 "invalid process/action identity")
    for event in (admitted, publication):
        gate.require(any(gate.json_equal(event, raw) for raw in events) and type(event.get("trace_pid")) is int and event["trace_pid"] == pid
                     and type(event.get("observed_unix_us")) is int
                     and 0 < event["observed_unix_us"] < stamp, "unbound or late pending witness")
    gate.require(admitted.get("metric") == "cpp.http.request.admitted"
                 and type(admitted.get("value")) is int and admitted["value"] > 0,
                 "invalid admitted request identity")
    gate.require(admitted["observed_unix_us"] <= publication["observed_unix_us"], "publication predates target request")
    phase = "native-promotion" if record["lane"] == "aot" else "jit-published"
    gate.require(publication.get("phase") == "cpp.component-tier." + phase + ".function.total",
                 "publication is not the computation target")
    gate.require(gate.completion_before_reset(events, admitted["value"], stamp) is None,
                 "request already completed before action")
    if record["scenario"] != "cancel":
        signal_started, listener_closed = record["signalStartedUnixUs"], record["listenerClosedUnixUs"]
        gate.require(type(signal_started) is int and type(listener_closed) is int
                     and 0 < signal_started <= listener_closed
                     and publication["observed_unix_us"] < signal_started, "invalid shutdown ordering")
        gate.require((signal_started == stamp if record["scenario"] == "drainComplete"
                      else listener_closed <= stamp), "shutdown and request action ordering differs")
    if record["scenario"] in {"cancel", "drainAbort"}:
        aborted = record["aborted"]
        gate.require(any(gate.json_equal(aborted, raw) for raw in events) and aborted.get("metric") == "cpp.http.request.aborted"
                     and type(aborted.get("value")) is int and aborted["value"] == admitted["value"]
                     and type(aborted.get("trace_pid")) is int and aborted["trace_pid"] == pid
                     and type(aborted.get("observed_unix_us")) is int
                     and aborted["observed_unix_us"] >= stamp, "missing exact post-reset abort")
    else:
        completed = [event for event in events if event.get("metric") == "cpp.http.request.completed"
                     and type(event.get("value")) is int and event["value"] == admitted["value"]]
        gate.require(len(completed) == 1 and type(completed[0].get("observed_unix_us")) is int
                     and completed[0]["observed_unix_us"] >= stamp, "active drain response completion missing")


def verify_observation(directory: Path, record: dict[str, JSON]) -> dict[str, JSON]:
    command = json.loads((directory / "command.json").read_text())
    exit_record = json.loads((directory / "exit.json").read_text())
    gate.require(type(exit_record.get("exit")) is int and exit_record["exit"] == 0
                 and exit_record.get("forced") is False, "computation process did not exit cleanly")
    gate.require(command["command"] == [command["command"][0], "run", "--no-env", record["program"]]
                 and gate.digest(Path(record["program"])) == record["programSha256"], "program command/identity differs")
    gate.verify_lane_trace(directory, record["lane"], diagnostic_tiers=True)
    summary = gate.strict_json((directory / "tier-observations.json").read_bytes())
    computation = computation_execution(summary, record["lane"])
    events = [json.loads(line) for line in (directory / "trace.jsonl").read_text().splitlines()]
    validate_lifetime(events, record, command["pid"])
    output = (directory / "stdout").read_text()
    gate.require(output.splitlines().count("work-started:1000") == 1
                 and output.splitlines().count("work-finished:1000") == 1
                 and "work-started:-1" not in output, "finite/invalid input effects differ")
    limit = record["limit"]
    gate.require(type(limit) is int and limit == (10000000 if record["scenario"] == "drainComplete" else 1000000000),
                 "computation input differs")
    gate.require(output.splitlines().count("work-started:" + str(limit)) == 1
                 and output.splitlines().count("work-finished:" + str(limit)) ==
                 (1 if record["scenario"] == "drainComplete" else 0), "long computation effects differ")
    roles = {"ready", "finite", "invalid", "independent"}
    if record["scenario"] == "cancel":
        roles.add("afterReset")
    if record["scenario"] == "drainComplete":
        roles.add("drained")
    gate.require(set(record["responses"]) == roles and
                 len(set(record["responses"].values())) == len(roles), "response evidence roles differ")
    for role, label in record["responses"].items():
        gate.require(isinstance(label, str) and label.startswith("request-") and label[8:].isdigit(),
                     "invalid response evidence identity")
        raw = json.loads((directory / (label + ".json")).read_text())
        finite, invalid, drained = role == "finite", role == "invalid", role == "drained"
        expected = (limit * (limit - 1) // 2) if drained else 499500 if finite else {"error": "invalid_limit"} if invalid else {"status": "ok"}
        gate.require(raw["method"] == ("POST" if finite or invalid or drained else "GET")
                     and raw["path"] == ("/work" if finite or invalid or drained else "/health")
                     and (not finite or base64.b64decode(raw["inputBase64"], validate=True) == b"1000")
                     and (not invalid or base64.b64decode(raw["inputBase64"], validate=True) == b"-1")
                     and (not drained or base64.b64decode(raw["inputBase64"], validate=True) == str(limit).encode()),
                     "response input differs from the required operation")
        response = gate.Response(label, raw["status"], raw["headers"],
                                 base64.b64decode(raw["bodyBase64"], validate=True))
        gate.validate_response(response, 400 if invalid else 200,
                               lambda value, expected=expected: gate.json_equal(value, expected))
    evidence = {name: gate.digest(directory / name) for name in
                ("cost.json", "trace.jsonl", "command.json", "exit.json", "stdout", "stderr", "tier-observations.json")}
    evidence.update({label + ".json": gate.digest(directory / (label + ".json"))
                     for label in record["responses"].values()})
    return {"validatedResponses": len(roles), "computation": computation,
            "processId": command["pid"], "evidenceSha256": evidence}


def run_observation(binary: Path, program: Path, directory: Path, lane: str, scenario: str) -> dict[str, JSON]:
    port = gate.free_port()
    record: dict[str, JSON] = {"status": "in-progress", "lane": lane, "scenario": scenario, "responses": {},
                               "program": str(program), "programSha256": gate.digest(program)}
    directory.mkdir(parents=True)
    try:
        with gate.Process(directory / "process", [str(binary), "run", str(program)],
                          {"HTTP_COMPUTE_PORT": str(port)}, diagnostic_tiers=True) as process:
            client = gate.Client(process, port, blog=False)
            client.ready(lambda value: gate.json_equal(value, {"status": "ok"}))
            record["responses"]["ready"] = client.responses[-1].label
            client.expect("POST", "/work", 200, lambda value: gate.json_equal(value, 499500), data=1000)
            record["responses"]["finite"] = client.responses[-1].label
            client.expect("POST", "/work", 400, lambda value: gate.json_equal(value, {"error": "invalid_limit"}), data=-1)
            record["responses"]["invalid"] = client.responses[-1].label
            after = len(gate.trace_metrics(process))
            limit = 10000000 if scenario == "drainComplete" else 1000000000
            record["limit"] = limit
            body = str(limit).encode()
            pending_label = f"request-{client.attempts:04d}"
            client.attempts += 1
            with socket.create_connection(("127.0.0.1", port), timeout=5) as connection:
                connection.sendall((f"POST /work HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                    f"Content-Type: application/json\r\nContent-Length: {len(body)}\r\n"
                                    f"Connection: close\r\nX-Request-ID: {pending_label}\r\n\r\n").encode() + body)
                record["admitted"] = gate.await_metric(process, "cpp.http.request.admitted", after)
                cursor = TraceCursor(process)
                try:
                    phase = "native-promotion" if lane == "aot" else "jit-published"
                    record["publication"] = cursor.wait(
                        lambda event: event.get("phase") == "cpp.component-tier." + phase + ".function.total")
                    gate.require(not select.select([connection], [], [], 0)[0], "work completed before independent request")
                    client.expect("GET", "/health", 200, lambda value: gate.json_equal(value, {"status": "ok"}))
                    record["responses"]["independent"] = client.responses[-1].label
                    gate.require(not select.select([connection], [], [], 0)[0], "work completed before action")
                    if scenario != "cancel":
                        record["signalStartedUnixUs"] = time.time_ns() // 1000
                        os.killpg(process.process.pid, signal.SIGTERM)
                        record["listenerClosedUnixUs"] = wait_listener_closed(port, record)
                    if scenario in {"cancel", "drainAbort"}:
                        gate.require(process.process.poll() is None and not select.select([connection], [], [], 0)[0],
                                     "active request retired before reset")
                        connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                        record["actionStartedUnixUs"] = time.time_ns() // 1000
                        connection.close()
                        record["aborted"] = cursor.wait(lambda event: event.get("metric") == "cpp.http.request.aborted"
                                                         and event.get("value") == record["admitted"]["value"])
                        if scenario == "cancel":
                            client.expect("GET", "/health", 200, lambda value: gate.json_equal(value, {"status": "ok"}))
                            record["responses"]["afterReset"] = client.responses[-1].label
                        else:
                            process.finish(10)
                    else:
                        record["actionStartedUnixUs"] = record["signalStartedUnixUs"]
                        with http.client.HTTPResponse(connection) as reply:
                            reply.begin()
                            response = gate.Response(pending_label, reply.status, reply.getheaders(), reply.read())
                        gate.validate_response(response, 200, lambda value: gate.json_equal(value, limit * (limit - 1) // 2))
                        gate.write_json(process.directory / (pending_label + ".json"),
                                        {"method": "POST", "path": "/work", "inputBase64": base64.b64encode(body).decode(),
                                         "status": response.status, "headers": response.headers,
                                         "bodyBase64": base64.b64encode(response.body).decode(), "validated": True})
                        record["responses"]["drained"] = pending_label
                        process.finish(10)
                finally:
                    cursor.close()
        record.update(verify_observation(directory / "process", record), status="passed-scoped")
    except BaseException as error:
        record.update(status="failed", error=type(error).__name__ + ": " + str(error))
        raise
    finally:
        gate.write_json(directory / "observation.json", record)
    return record


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    output, binary = args.evidence.resolve(), args.binary.resolve()
    output.mkdir(parents=True)
    report: dict[str, JSON] = {"status": "in-progress", "performance": "unknown", "nodeComparisons": "not run",
                               "fullReplacementGate": False, "observations": []}
    try:
        identities = gate.acquisition_inputs(binary)
        for file in (Path(__file__).resolve(), FIXTURE, ROOT / "tests/unit/test_http_computation_cancellation_oracle.py"):
            identities[str(file)] = gate.digest(file)
        gate.archive_inputs(output, identities)
        gate.write_json(output / "identities.json", identities)
        shutil.copy2(binary, output / "producer-final")
        programs = {"source": FIXTURE}
        for lane in ("program", "aot"):
            artifact = output / (lane + ".vjp")
            with gate.Process(output / "build" / lane, [str(binary), "build", str(FIXTURE), "--emit", "program", *(["--aot"] if lane == "aot" else []), "-o", str(artifact)], {}) as process:
                process.finish(120)
            programs[lane] = artifact
        artifacts = {str(path): gate.digest(path) for lane, path in programs.items() if lane != "source"}
        gate.write_json(output / "artifacts.json", artifacts)
        report["artifacts"] = artifacts
        for lane, program in programs.items():
            for scenario in ("cancel", "drainAbort", "drainComplete"):
                report["observations"].append(run_observation(binary, program, output / lane / scenario, lane, scenario))
        gate.require(all(gate.digest(Path(file)) == expected for file, expected in identities.items()), "acquisition inputs changed")
        gate.require(all(gate.digest(Path(file)) == expected for file, expected in artifacts.items()), "generated artifacts changed")
        gate.require(all(row["programSha256"] == (identities if row["lane"] == "source" else artifacts)[row["program"]]
                         for row in report["observations"]), "observed program differs from acquired identity")
        report.update(status="passed-scoped", validatedResponses=sum(row["validatedResponses"] for row in report["observations"]),
                      producerSha256=gate.digest(binary), originalHistoricalReset="unresolved; not attributed by this acquisition")
    except BaseException as error:
        report.update(status="failed", error=type(error).__name__ + ": " + str(error))
        raise
    finally:
        gate.write_json(output / "acceptance.json", report)
    print(json.dumps({"status": report["status"], "observations": len(report["observations"]),
                      "validatedResponses": report["validatedResponses"], "performance": "unknown"}))


if __name__ == "__main__":
    main()
