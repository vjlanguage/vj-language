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
import socket
import struct
import time
from typing import Any, BinaryIO, Callable

import check_vj_service_correctness as gate

ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/integration/http/computeCancellation.vj"
JSON = Any
LANES = ("source", "program", "aot")
SCENARIOS = ("cancel", "drainAbort", "drainComplete")
MODULES = {f"{lane}-{scenario}": (lane, scenario)
           for lane in LANES for scenario in SCENARIOS}


def module_selection(module_id: str | None) -> tuple[tuple[str, ...], tuple[str, ...]]:
    """Return the exact lane and scenario owned by a selectable module."""
    if module_id is None:
        return LANES, SCENARIOS
    if module_id not in MODULES:
        raise ValueError("unknown cancellation module: " + module_id)
    lane, scenario = MODULES[module_id]
    return (lane,), (scenario,)


class ComputationClient(gate.Client):
    """Retain this public fixture's wire bytes without changing shared redaction."""

    def _expect_label(self, label: str, method: str, path: str, status: int,
                      oracle: gate.Predicate, **kwargs: Any) -> JSON:
        responses = kwargs["responses"]
        before = len(responses)
        try:
            return super()._expect_label(label, method, path, status, oracle, **kwargs)
        finally:
            if len(responses) > before:
                response = responses[-1]
                gate.require(response.label == label, "retained computation response identity differs")
                raw = kwargs.get("raw")
                data = kwargs.get("data")
                body = raw if raw is not None else json.dumps(data).encode() if data is not None else b""
                target = self.process.directory / (label + ".json")
                record = gate.strict_json(target.read_bytes())
                record.update(inputBase64=base64.b64encode(body).decode(),
                              bodyBase64=base64.b64encode(response.body).decode())
                gate.write_json(target, record)


def wait_listener_closed(port: int, record: dict[str, JSON]) -> int:
    """Require refusal; a reset, timeout or accepted handshake is inconclusive."""
    deadline = time.monotonic() + 5
    probes = record["listenerCloseProbes"] = []
    while True:
        now = time.monotonic()
        gate.require(now < deadline, "shutdown did not stop admission")
        outcome = "connected"
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=min(.1, deadline - now)):
                pass
        except ConnectionResetError:
            outcome = "reset"
        except ConnectionRefusedError:
            outcome = "refused"
        except TimeoutError:
            outcome = "timeout"
        observed = time.time_ns() // 1000
        probes.append({"outcome": outcome, "observedUnixUs": observed})
        if outcome == "refused":
            return observed
        time.sleep(.001)


class TraceCursor:
    """Read each complete raw event once, retaining a partial writer tail."""

    def __init__(self, process: gate.Process, *, stdout_events: bool = False):
        self.process = process
        self.stdout_events = stdout_events
        self.started_work: set[str] = set()
        self.publications: dict[str, JSON] = {}
        self.stream: BinaryIO | None = None

    def close(self) -> None:
        if self.stream is not None:
            self.stream.close()

    def next_event(self) -> JSON | None:
        source = self.process.directory / ("stdout" if self.stdout_events else "trace.jsonl")
        if self.stream is None and source.exists():
            self.stream = source.open("rb")
        if self.stream is None:
            return None
        position = self.stream.tell()
        line = self.stream.readline()
        if line.endswith(b"\n"):
            if self.stdout_events and not line.startswith(b"{"):
                text = line.decode().rstrip("\n")
                gate.require(text.startswith(("LISTENING ", "work-started:", "work-finished:")),
                             "unexpected computation stdout record")
                if text.startswith("work-started:"):
                    self.started_work.add(text)
                return None
            event = gate.strict_json(line)
            gate.require(isinstance(event, dict), "computation trace record must be an object")
            phase = event.get("phase")
            if phase in {"cpp.component-tier.jit-published.function.total",
                         "cpp.component-tier.native-promotion.function.total"}:
                self.publications.setdefault(phase, event)
            return event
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

    def wait_work_started(self, limit: int) -> None:
        """Observe the actual application's work marker, with no sleep inference."""
        marker = "work-started:" + str(limit)
        deadline = time.monotonic() + 10
        while marker not in self.started_work:
            gate.require(time.monotonic() < deadline and self.process.process.poll() is None,
                         "actual computation work marker missing")
            if self.next_event() is None:
                time.sleep(.001)


def computation_execution(summary: dict[str, JSON], lane: str,
                          target_name: str = "total") -> dict[str, JSON]:
    """Publication or another function's work cannot prove target execution."""
    gate.require(lane in {"source", "program", "aot"}, "unknown computation lane")
    gate.require(target_name in {"total", "work"}, "unknown computation target function")
    targets = [row for row in summary["functions"] if row["name"].split("::")[-1] == target_name]
    gate.require(len(targets) == 1, "computation must have one exact physical function")
    rooted = targets[0]["rootedTierInstructions"]
    borrowed = targets[0].get("borrowedTierInstructions", [0, 0, 0])
    # A specialized trace is accounted independently of the rooted and
    # borrowed catalogs. It proves target execution, not JIT execution.
    trace_work = targets[0].get("nativeTraceInstructions", 0)
    jit_work = (rooted[1] > 0 or borrowed[1] > 0) if lane != "aot" else False
    optimized_work = rooted[2] > 0 or borrowed[2] > 0
    gate.require(jit_work or optimized_work or trace_work > 0,
                 "actual computation promoted execution missing for " + target_name)
    return targets[0]


def validate_request_jit_snapshot(cost: dict[str, JSON], request: int, function: int,
                                  required_tier: str = "jit") -> dict[str, JSON]:
    """Require completed work at one exact tier for the request before abort."""
    gate.require(type(request) is int and request > 0 and type(function) is int and function >= 0
                 and required_tier in {"jit", "optimized"},
                 "invalid request or checked function identity")
    attribution = cost.get("requestTierAttribution")
    gate.require(isinstance(attribution, dict) and attribution.get("incomplete") is False
                 and isinstance(attribution.get("entries"), list), "request attribution missing or incomplete")
    entries = [row for row in attribution["entries"] if isinstance(row, dict)
               and type(row.get("request")) is int and row["request"] == request]
    gate.require(entries, "request attribution missing")
    identities = set()
    for row in entries:
        owner, slot, generation = row.get("owner"), row.get("slot"), row.get("generation")
        gate.require(type(owner) is int and owner > 0 and type(slot) is int and slot >= 0
                     and type(generation) is int and generation > 0, "invalid scheduler identity")
        identities.add((owner, slot, generation))
    gate.require(len(identities) == 1, "ambiguous request identity")
    targets = [row for row in entries if type(row.get("function")) is int and row["function"] == function]
    gate.require(len(targets) == 1 and targets[0].get("abortCaptured") is True,
                 "unique pre-abort function snapshot missing")
    row = targets[0]
    for key in ("instructions", "borrowedInstructions", "abortInstructions", "abortBorrowedInstructions"):
        values = row.get(key)
        gate.require(isinstance(values, list) and len(values) == 3
                     and all(type(value) is int and value >= 0 for value in values), "invalid tier snapshot")
    gate.require(all(before <= final for before, final in zip(row["abortInstructions"], row["instructions"]))
                 and all(before <= final for before, final in zip(row["abortBorrowedInstructions"], row["borrowedInstructions"])),
                 "abort snapshot exceeds completed work")
    tier = 1 if required_tier == "jit" else 2
    gate.require(row["abortInstructions"][tier] > 0 or row["abortBorrowedInstructions"][tier] > 0,
                 "request did not execute required " + required_tier + " tier before abort")
    return row


def validate_single_work_output(output: str, limit: int, scenario: str) -> None:
    """Reject process-wide counters unless only the pending work was invoked."""
    gate.require(type(limit) is int and limit > 0 and scenario in {"cancel", "drainAbort", "drainComplete"},
                 "invalid isolated computation identity")
    lines = output.splitlines()
    starts = [line for line in lines if line.startswith("work-started:")]
    finishes = [line for line in lines if line.startswith("work-finished:")]
    gate.require(starts == [f"work-started:{limit}"], "computation process has multiple or missing work calls")
    gate.require(finishes == ([f"work-finished:{limit}"] if scenario == "drainComplete" else []),
                 "computation completion differs from the request action")


def verify_warmed_request_jit(directory: Path, record: dict[str, JSON], *,
                              producer: Path | None = None, program: Path | None = None,
                              entry: Path | None = None,
                              producer_sha256: str | None = None, program_sha256: str | None = None) -> dict[str, JSON]:
    """Replay response, lifecycle and pre-abort tier evidence from raw files."""
    gate.require(record.get("lane") in {"source", "program"}, "invalid warmed JIT lane")
    warmups = record.get("warmupCompleted")
    gate.require(isinstance(warmups, list) and 0 < len(warmups) <= 128
                 and all(type(x) is int and x > 0 for x in warmups)
                 and all(a <= b for a, b in zip(warmups, warmups[1:])), "invalid warmup history")
    read = lambda name: gate.strict_json((directory / name).read_bytes())
    command, exit_record = read("command.json"), read("exit.json")
    gate.require(producer is not None and program is not None and producer_sha256 is not None and program_sha256 is not None,
                 "producer and program identity required for warmed replay")
    entry = entry or program
    args = command.get("command")
    gate.require(isinstance(args, list) and len(args) == 5 and args[0] == str(producer)
                 and args[1:3] == ["run", "--env-file"] and args[4] == str(entry)
                 and gate.digest(producer) == producer_sha256 and gate.digest(program) == program_sha256
                 and gate.digest(entry) == record.get("entrySha256", gate.digest(entry)),
                 "warmed producer or program identity differs")
    gate.require(type(command.get("pid")) is int and command["pid"] > 0
                 and type(exit_record.get("exit")) is int and exit_record["exit"] == 0
                 and exit_record.get("forced") is False and exit_record.get("childReaped") is True
                 and exit_record.get("processGroupExited") is True, "warmed process did not retire cleanly")
    events = [gate.strict_json(line) for line in (directory / "trace.jsonl").read_bytes().splitlines()]
    lifecycle = {**record, "scenario": "cancel", "actionStartedUnixUs": record.get("cancelUnixUs")}
    validate_lifetime(events, lifecycle, command["pid"])
    gate.require(warmups[-1] <= record["admitted"]["observed_unix_us"], "warmup completed after target admission")
    output = (directory / "stdout").read_text().splitlines()
    gate.require([line for line in output if line.startswith("work-started:")] ==
                 ["work-started:1"] * len(warmups) + ["work-started:1000000000"]
                 and [line for line in output if line.startswith("work-finished:")] ==
                 ["work-finished:1"] * len(warmups), "warmed work effects differ")
    requests = sorted(directory.glob("request-*.json"))
    gate.require(len(requests) == len(warmups) + 2, "warmed response population differs")
    ready = [read(path.name) for path in sorted(directory.glob("readiness-*.json"))]
    ready = [row for row in ready if row.get("validated") is True]
    gate.require(len(ready) == 1, "warmed readiness response missing")
    for index, raw in enumerate([*map(lambda path: read(path.name), requests), *ready]):
        work = index < len(warmups)
        gate.require(raw.get("validated") is True and raw.get("method") == ("POST" if work else "GET")
                     and raw.get("path") == ("/work" if work else "/health")
                     and base64.b64decode(raw["inputBase64"], validate=True) == (b"1" if work else b""),
                     "warmed request input differs")
        response = gate.Response(str(index), raw["status"], raw["headers"],
                                 base64.b64decode(raw["bodyBase64"], validate=True))
        expected = 0 if work else {"status": "ok"}
        gate.validate_response(response, 200, lambda value, expected=expected: gate.json_equal(value, expected))
    observed = gate.inspect_lane_trace(directory, record["lane"], diagnostic_tiers=True)
    gate.require(read("tier-observations.json") == observed, "warmed tier observation differs")
    target_name = "work" if record.get("requiredTier") == "optimized" else "total"
    target = computation_execution(observed, record["lane"], target_name)
    required_tier = record.get("requiredTier", "jit")
    snapshot = validate_request_jit_snapshot(read("cost.json"), record["admitted"]["value"],
                                             target["id"], required_tier)
    retained = record.get("requestTierSnapshot", record.get("requestJitSnapshot"))
    gate.require(snapshot == retained, "retained request tier snapshot differs")
    return {"request": record["admitted"]["value"], "function": target["id"],
            "warmupResponses": len(warmups), "validatedResponses": len(requests) + 1}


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
    # Promotion is process-scoped and may be published by an earlier request
    # that exercised the same checked function.  Requiring publication after
    # this request's admission would reject the valid reuse path and confuse
    # a tier publication timestamp with request ownership.  The lifecycle
    # proof only needs the target publication to belong to this process and to
    # precede the cancellation action; request admission and abort remain
    # independently authenticated below.
    gate.require(publication["observed_unix_us"] < stamp,
                 "publication must precede the request action")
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


def verify_observation(directory: Path, record: dict[str, JSON], *, shared_requests: bool = False) -> dict[str, JSON]:
    command = json.loads((directory / "command.json").read_text())
    exit_record = json.loads((directory / "exit.json").read_text())
    gate.require(type(exit_record.get("exit")) is int and exit_record["exit"] == 0
                 and exit_record.get("forced") is False, "computation process did not exit cleanly")
    gate.require(command["command"] == [command["command"][0], "run", "--env-file",
                                         command["command"][command["command"].index("--env-file") + 1],
                                         record["program"]]
                 and gate.digest(Path(record["program"])) == record["programSha256"], "program command/identity differs")
    observed = gate.inspect_lane_trace(directory, record["lane"], diagnostic_tiers=True)
    summary = gate.strict_json((directory / "tier-observations.json").read_bytes())
    gate.require(summary == observed, "retained tier observation differs from read-only trace verification")
    computation = computation_execution(summary, record["lane"])
    events = [json.loads(line) for line in (directory / "trace.jsonl").read_text().splitlines()]
    validate_lifetime(events, record, command["pid"])
    output = (directory / "stdout").read_text()
    preflight = directory.parent / "preflight"
    if not shared_requests:
        preflight_command = gate.strict_json((preflight / "command.json").read_bytes())
        preflight_exit = gate.strict_json((preflight / "exit.json").read_bytes())
        gate.require(type(preflight_command.get("pid")) is int and preflight_command["pid"] != command["pid"]
                 and preflight_command["command"][0] == command["command"][0]
                 and preflight_command["command"][-1] == record["program"]
                 and type(preflight_exit.get("exit")) is int and preflight_exit["exit"] == 0
                     and preflight_exit.get("forced") is False, "preflight process identity or exit differs")
        preflight_output = (preflight / "stdout").read_text()
        gate.require(preflight_output.splitlines().count("work-started:1000") == 1
                 and preflight_output.splitlines().count("work-finished:1000") == 1
                     and "work-started:-1" not in preflight_output, "finite/invalid input effects differ")
    limit = record["limit"]
    gate.require(type(limit) is int and limit == (10000000 if record["scenario"] == "drainComplete" else 1000000000),
                 "computation input differs")
    if shared_requests:
        effects = ["work-started:1000", "work-finished:1000", f"work-started:{limit}"]
        if record["scenario"] == "drainComplete":
            effects.append(f"work-finished:{limit}")
        gate.require(output.splitlines() == effects, "shared computation effects differ")
    else:
        validate_single_work_output(output, limit, record["scenario"])
    roles = {"ready", "independent"}
    if shared_requests:
        roles.update({"finite", "invalid"})
    if record["scenario"] == "cancel":
        roles.add("afterReset")
    if record["scenario"] == "drainComplete":
        roles.add("drained")
    gate.require(set(record["responses"]) == roles and
                 len(set(record["responses"].values())) == len(roles), "response evidence roles differ")
    for role, label in record["responses"].items():
        prefix = "readiness-" if role == "ready" else "request-"
        gate.require(isinstance(label, str) and label.startswith(prefix) and label[len(prefix):].isdigit(),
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
    for role, expected, status in (() if shared_requests else (("finite", 499500, 200), ("invalid", {"error": "invalid_limit"}, 400))):
        label = record["preflightResponses"][role]
        raw = gate.strict_json((preflight / (label + ".json")).read_bytes())
        gate.require(raw["method"] == "POST" and raw["path"] == "/work"
                     and base64.b64decode(raw["inputBase64"], validate=True) == (b"1000" if role == "finite" else b"-1"),
                     "preflight input differs")
        response = gate.Response(label, raw["status"], raw["headers"], base64.b64decode(raw["bodyBase64"], validate=True))
        gate.validate_response(response, status, lambda value, expected=expected: gate.json_equal(value, expected))
        evidence["preflight/" + label + ".json"] = gate.digest(preflight / (label + ".json"))
    if not shared_requests:
        for name in ("command.json", "exit.json", "stdout", "stderr"):
            evidence["preflight/" + name] = gate.digest(preflight / name)
    return {"validatedResponses": len(roles) + (0 if shared_requests else 2), "computation": computation,
            "tierExecutionRequestAttribution": "shared-process" if shared_requests else "isolated-single-work-activation",
            "processId": command["pid"], "evidenceSha256": evidence}


def exercise(process: gate.Process, port: int, record: dict[str, JSON], *, owner: str = "vj", isolated_work: bool = False) -> None:
    """Drive identical requests and actions; only VJ requires tier publication."""
    gate.require(owner in {"vj", "node"}, "unknown computation acquisition owner")
    lane, scenario = record["lane"], record["scenario"]
    client = ComputationClient(process, port, blog=False)
    client.ready(lambda value: gate.json_equal(value, {"status": "ok"}))
    record["responses"]["ready"] = client.readiness_responses[-1].label
    if not isolated_work:
        client.expect("POST", "/work", 200, lambda value: gate.json_equal(value, 499500), data=1000)
        record["responses"]["finite"] = client.responses[-1].label
        client.expect("POST", "/work", 400, lambda value: gate.json_equal(value, {"error": "invalid_limit"}), data=-1)
        record["responses"]["invalid"] = client.responses[-1].label
    cursor = TraceCursor(process, stdout_events=owner == "node")
    try:
        completed = set()
        while len(completed) < (1 if isolated_work else 3):
            event = cursor.wait(lambda event: event.get("metric") == "cpp.http.request.completed")
            gate.require(type(event.get("value")) is int and event["value"] not in completed,
                         "pre-computation response identity repeated")
            completed.add(event["value"])
        limit = 10000000 if scenario == "drainComplete" else 1000000000
        record["limit"] = limit
        body = str(limit).encode()
        pending_label = f"request-{client.attempts:04d}"
        client.attempts += 1
        with socket.create_connection(("127.0.0.1", port), timeout=5) as connection:
            connection.sendall((f"POST /work HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                f"Content-Type: application/json\r\nContent-Length: {len(body)}\r\n"
                                f"Connection: close\r\nX-Request-ID: {pending_label}\r\n\r\n").encode() + body)
            record["admitted"] = cursor.wait(lambda event: event.get("metric") == "cpp.http.request.admitted")
            if owner == "vj":
                phase = "native-promotion" if lane == "aot" else "jit-published"
                phase = "cpp.component-tier." + phase + ".function.total"
                record["publication"] = cursor.publications.get(phase) or cursor.wait(lambda event: event.get("phase") == phase)
            else:
                cursor.wait_work_started(limit)
            gate.require(not select.select([connection], [], [], 0)[0], "work completed before independent request")
            client.expect("GET", "/health", 200, lambda value: gate.json_equal(value, {"status": "ok"}))
            record["responses"]["independent"] = client.responses[-1].label
            # Bind the observed health completion before the action; receiving a
            # response alone need not mean the trace writer has flushed its event.
            cursor.wait(lambda event: event.get("metric") == "cpp.http.request.completed" and
                        event.get("value") != record["admitted"]["value"])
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
                record["aborted"] = cursor.wait(lambda event: event.get("metric") == "cpp.http.request.aborted" and
                                                event.get("value") == record["admitted"]["value"])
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
                gate.write_json(process.directory / (pending_label + ".json"), {
                    "method":"POST", "path":"/work", "inputBase64":base64.b64encode(body).decode(),
                    "status":response.status, "headers":response.headers,
                    "bodyBase64":base64.b64encode(response.body).decode(), "validated":True})
                record["responses"]["drained"] = pending_label
                process.finish(10)
    finally:
        cursor.close()


def run_observation(binary: Path, program: Path, directory: Path, lane: str, scenario: str) -> dict[str, JSON]:
    port = gate.free_port()
    record: dict[str, JSON] = {"status": "in-progress", "lane": lane, "scenario": scenario, "responses": {},
                               "program": str(program), "programSha256": gate.digest(program)}
    directory.mkdir(parents=True)
    try:
        preflight_port = gate.free_port()
        preflight_env = directory / "preflight.env"
        preflight_env.write_text(f"HTTP_COMPUTE_PORT={preflight_port}\n")
        with gate.Process(directory / "preflight", [str(binary), "run", str(program)],
                          {"HTTP_COMPUTE_PORT": str(preflight_port)}, env_file=preflight_env) as preflight:
            client = ComputationClient(preflight, preflight_port, blog=False)
            client.ready(lambda value: gate.json_equal(value, {"status": "ok"}))
            client.expect("POST", "/work", 200, lambda value: gate.json_equal(value, 499500), data=1000)
            finite = client.responses[-1].label
            client.expect("POST", "/work", 400, lambda value: gate.json_equal(value, {"error": "invalid_limit"}), data=-1)
            record["preflightResponses"] = {"finite": finite, "invalid": client.responses[-1].label}
            preflight.finish(10, terminate=True)
        env_file = directory / "runtime.env"
        env_file.write_text(f"HTTP_COMPUTE_PORT={port}\n")
        with gate.Process(directory / "process", [str(binary), "run", str(program)],
                          {"HTTP_COMPUTE_PORT": str(port)}, diagnostic_tiers=True,
                          env_file=env_file) as process:
            exercise(process, port, record, isolated_work=True)
        gate.verify_lane_trace(directory / "process", lane, diagnostic_tiers=True)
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
    parser.add_argument("--source-evidence-manifest", type=Path,
                        help="sealed v3 source manifest for cross-runtime evidence")
    parser.add_argument("--vj-only", action="store_true",
                        help="acquire only current-producer VJ source/program/AOT evidence; never run Node")
    parser.add_argument("--module", choices=tuple(MODULES),
                        help="run one isolated VJ lane/scenario module and write its own acceptance receipt")
    parser.add_argument("--artifact-root", type=Path,
                        help="write generated VJP products outside the evidence directory")
    args = parser.parse_args()
    if not args.vj_only and args.source_evidence_manifest is None:
        parser.error("--source-evidence-manifest is required unless --vj-only is selected")
    if args.module is not None and not args.vj_only:
        parser.error("--module requires --vj-only")
    output, binary = args.evidence.resolve(), args.binary.resolve()
    output.mkdir(parents=True, exist_ok=False)
    artifact_root = output
    if args.artifact_root is not None:
        artifact_root = args.artifact_root.resolve()
        gate.require(artifact_root != output, "artifact root must be separate from evidence")
        artifact_root.mkdir(parents=True, exist_ok=False)
    report: dict[str, JSON] = {"status": "in-progress", "performance": "unknown", "nodeComparisons": "not run",
                               "fullReplacementGate": False, "observations": []}
    report["artifactRoot"] = str(artifact_root)
    if args.module is not None:
        report.update(moduleId=args.module, moduleScope="one-lane-one-scenario")
    try:
        identities = gate.acquisition_inputs(binary)
        for file in (Path(__file__).resolve(), Path(__file__).with_name("correctness_evidence.py"),
                     FIXTURE, ROOT / "tests/unit/test_http_computation_cancellation_oracle.py"):
            identities[str(file)] = gate.digest(file)
        if args.vj_only:
            # VJ-only acquisition is deliberately not a replacement gate. It
            # retains the exact current source identities without inventing a
            # v3 manifest, so a later Node gate can still require a sealed
            # producer-bound archive.
            gate.write_json(output / "source-input-reference.json", {
                "schema": "vj.vj-only-inputs/v1",
                "producerSha256": gate.digest(binary),
                "sourceInventory": identities,
                "producerCopied": False,
                "nodeComparisons": "not run"
            })
        else:
            from correctness_evidence import retain_input_reference
            retain_input_reference(args.source_evidence_manifest, binary, output, identities)
        gate.write_json(output / "identities.json", identities)
        lanes, scenarios = module_selection(args.module)
        programs: dict[str, Path] = {}
        if "source" in lanes:
            programs["source"] = FIXTURE
        for lane in lanes:
            if lane == "source":
                continue
            artifact = artifact_root / (lane + ".vjp")
            with gate.Process(output / "build" / lane, [str(binary), "build", str(FIXTURE), "--emit", "program", *(["--aot"] if lane == "aot" else []), "-o", str(artifact)], {}) as process:
                process.finish(120)
            programs[lane] = artifact
        artifacts = {str(path): gate.digest(path) for lane, path in programs.items() if lane != "source"}
        gate.write_json(output / "artifacts.json", artifacts)
        report["artifacts"] = artifacts
        for lane, program in programs.items():
            for scenario in scenarios:
                report["observations"].append(run_observation(binary, program, output / lane / scenario, lane, scenario))
        gate.require(all(gate.digest(Path(file)) == expected for file, expected in identities.items()), "acquisition inputs changed")
        gate.require(all(gate.digest(Path(file)) == expected for file, expected in artifacts.items()), "generated artifacts changed")
        gate.require(all(row["programSha256"] == (identities if row["lane"] == "source" else artifacts)[row["program"]]
                         for row in report["observations"]), "observed program differs from acquired identity")
        # Each accepted observation must have proved the only target-function
        # invocation in its process was the pending work. Process-wide counts
        # without that isolation cannot establish a request's executing tier.
        attributed = bool(report["observations"]) and all(row.get("tierExecutionRequestAttribution") == "isolated-single-work-activation"
                         for row in report["observations"])
        def tier_observed(row: dict[str, JSON], index: int) -> bool:
            computation = row.get("computation", {})
            return any(isinstance(computation.get(field), list) and len(computation[field]) == 3
                       and type(computation[field][index]) is int and computation[field][index] > 0
                       for field in ("rootedTierInstructions", "borrowedTierInstructions"))

        cancellation_rows = [row for row in report["observations"] if row.get("scenario") == "cancel"]
        jit_lanes = {row["lane"] for row in cancellation_rows if tier_observed(row, 1)}
        optimized_lanes = {row["lane"] for row in cancellation_rows if tier_observed(row, 2)}
        trace_lanes = {row["lane"] for row in cancellation_rows
                       if type(row.get("computation", {}).get("nativeTraceInstructions")) is int
                       and row["computation"]["nativeTraceInstructions"] > 0}
        promoted_lanes = jit_lanes | optimized_lanes | trace_lanes
        cancellation_tier_complete = {"source", "program", "aot"} <= promoted_lanes
        optimized_complete = {"source", "program"} <= optimized_lanes
        module_lane, module_scenario = MODULES[args.module] if args.module is not None else (None, None)
        module_cancellation_tier_complete = (module_scenario != "cancel"
                                             or module_lane in promoted_lanes)
        acceptance_complete = (attributed and
                               (module_cancellation_tier_complete if args.module is not None
                                else cancellation_tier_complete))
        report.update(status=("passed-vj-module" if args.module is not None else
                              "passed-vj-only" if args.vj_only else "passed-scoped")
                      if acceptance_complete
                      else "incomplete-promoted-tier-cancellation" if attributed
                      else "incomplete-request-tier-attribution",
                      mode="vj-only-module" if args.module is not None else
                      "vj-only" if args.vj_only else "cross-runtime-ready",
                      tierExecutionRequestAttribution="isolated-single-work-activation" if attributed else "unknown",
                      cancellationTierCoverageLanes=sorted(promoted_lanes),
                      jitCoverageLanes=sorted(jit_lanes),
                      optimizedCoverageLanes=sorted(optimized_lanes),
                      optimizedCoverageStatus="complete" if optimized_complete else "partial",
                      traceCoverageLanes=sorted(trace_lanes),
                      validatedResponses=sum(row["validatedResponses"] for row in report["observations"]),
                      producerSha256=gate.digest(binary), originalHistoricalReset="unresolved; not attributed by this acquisition")
    except BaseException as error:
        report.update(status="failed", error=type(error).__name__ + ": " + str(error))
        raise
    finally:
        gate.write_json(output / "acceptance.json", report)
    print(json.dumps({"status": report["status"], "moduleId": report.get("moduleId"),
                      "observations": len(report["observations"]),
                      "validatedResponses": report["validatedResponses"], "performance": "unknown"}))
    if report["status"].startswith("incomplete-"):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
