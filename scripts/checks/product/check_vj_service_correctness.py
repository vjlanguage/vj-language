#!/usr/bin/env python3
"""Acquire real service evidence without running a Node.js comparison."""
from __future__ import annotations

import argparse
import base64
from contextlib import closing
from dataclasses import dataclass
import hashlib
import http.client
import importlib.util
import json
import math
import os
from pathlib import Path
import signal
import select
import shutil
import socket
import sqlite3
import struct
import subprocess
import time
from typing import Any, Callable

ROOT = Path(__file__).resolve().parents[3]
GROUP_OWNER_PATH = ROOT / "scripts/lib/maintenance/with_vj_build_lock.py"
_group_spec = importlib.util.spec_from_file_location("service_process_group_owner", GROUP_OWNER_PATH)
assert _group_spec is not None and _group_spec.loader is not None
_group_owner = importlib.util.module_from_spec(_group_spec)
_group_spec.loader.exec_module(_group_owner)
JSON = Any
Predicate = Callable[[JSON], bool]


class CheckFailure(RuntimeError):
    """A required application or evidence invariant failed."""


def require(condition: bool, message: str) -> None:
    if not condition:
        raise CheckFailure(message)


def write_json(path: Path, value: JSON) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def strict_json(raw: bytes) -> JSON:
    def pairs(items: list[tuple[str, JSON]]) -> dict[str, JSON]:
        result: dict[str, JSON] = {}
        for key, value in items:
            require(key not in result, "duplicate response JSON key")
            result[key] = value
        return result

    def constant(_value: str) -> JSON:
        raise CheckFailure("non-JSON numeric constant")

    try:
        return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs, parse_constant=constant)
    except (ValueError, UnicodeError) as error:
        raise CheckFailure("response is not strict UTF-8 JSON") from error


def json_equal(actual: JSON, expected: JSON) -> bool:
    """Compare JSON without Python's boolean/numeric coercion."""
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(json_equal(actual[key], value) for key, value in expected.items())
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(json_equal(a, b) for a, b in zip(actual, expected))
    return actual == expected


def verify_tier_profile(profile: JSON, process_id: int) -> dict[str, JSON]:
    """Validate actual execution evidence without treating publication as use."""
    require(isinstance(profile, dict), "tier profile must be an object")
    require(profile.get("schema") == "vj-component-cost/v5", "unexpected tier profile schema")
    require(profile.get("performanceScoresExcluded") is True, "profile is not excluded from performance scores")
    require(profile.get("borrowedCountersOverlapRootedBudget") is True, "borrowed attribution lacks overlap declaration")
    require(type(process_id) is int and process_id > 0 and
            type(profile.get("processId")) is int and profile["processId"] == process_id,
            "tier profile belongs to another process")

    def count(value: JSON) -> int:
        require(type(value) is int and 0 <= value <= (1 << 64) - 1, "malformed tier execution count")
        return value

    functions = profile.get("functions")
    require(isinstance(functions, list) and bool(functions), "profile lacks physical functions")
    identities: set[int] = set()
    observed_functions: list[dict[str, JSON]] = []
    for function in functions:
        require(isinstance(function, dict), "malformed physical function")
        identity = count(function.get("id"))
        require(identity not in identities, "duplicate physical function id")
        identities.add(identity)
        name_hex = function.get("nameHex")
        require(isinstance(name_hex, str), "missing function name identity")
        try:
            name_bytes = bytes.fromhex(name_hex)
            name = name_bytes.decode("utf-8")
        except (ValueError, UnicodeError) as error:
            raise CheckFailure("malformed function name identity") from error
        require(name_bytes.hex() == name_hex, "noncanonical function name identity")
        attempts = function.get("rootedTierAttempts")
        instructions = function.get("rootedTierInstructions")
        require(isinstance(attempts, list) and len(attempts) == 3 and
                isinstance(instructions, list) and len(instructions) == 3,
                "malformed rooted catalog counters")
        attempts = [count(value) for value in attempts]
        instructions = [count(value) for value in instructions]
        require(all(not work or attempt for work, attempt in zip(instructions, attempts)),
                "catalog work lacks an acquired entry")
        borrowed_attempts = function.get("borrowedTierAttempts")
        borrowed_instructions = function.get("borrowedTierInstructions")
        require(isinstance(borrowed_attempts, list) and len(borrowed_attempts) == 3 and
                isinstance(borrowed_instructions, list) and len(borrowed_instructions) == 3,
                "malformed borrowed catalog counters")
        borrowed_attempts = [count(value) for value in borrowed_attempts]
        borrowed_instructions = [count(value) for value in borrowed_instructions]
        require(all(not work or attempt for work, attempt in zip(borrowed_instructions, borrowed_attempts)),
                "borrowed catalog work lacks an acquired entry")
        observed_functions.append({"id": identity, "name": name,
                                   "rootedTierAttempts": attempts, "rootedTierInstructions": instructions,
                                   "borrowedTierAttempts": borrowed_attempts, "borrowedTierInstructions": borrowed_instructions,
                                   "nativeTraceAttempts": count(function.get("nativeTraceAttempts")),
                                   "nativeTraceInstructions": count(function.get("nativeTraceInstructions")),
                                   "nativeTraceExits": count(function.get("nativeTraceExits", 0))})
    require(type(profile.get("entryFunction")) is int and profile["entryFunction"] in identities,
            "profile lacks its admitted entry identity")
    execution = profile.get("execution")
    require(isinstance(execution, dict), "missing execution counters")

    def counter_map(name: str, total: str) -> dict[str, int]:
        values = execution.get(name)
        require(isinstance(values, dict), "missing per-function execution map: " + name)
        for key, value in values.items():
            require(isinstance(key, str) and key.isascii() and key.isdecimal() and
                    str(int(key)) == key and int(key) in identities, "foreign physical function counter")
            count(value)
        require(sum(values.values()) == count(execution.get(total)), "inconsistent execution total: " + total)
        return values

    checked = counter_map("checkedInstructionsByFunction", "checkedInstructions")
    checked_opcodes = execution.get("checkedInstructionOpcodes")
    require(isinstance(checked_opcodes, dict), "missing checked opcode attribution")
    for opcode, value in checked_opcodes.items():
        require(isinstance(opcode, str) and opcode.isascii() and opcode.isdecimal() and
                0 <= int(opcode) < 256, "invalid checked opcode attribution key")
        count(value)
    require(sum(checked_opcodes.values()) == count(execution.get("checkedInstructions")),
            "inconsistent checked opcode attribution total")
    native = counter_map("nativeInstructionsByFunction", "nativeInstructions")
    runs = counter_map("nativeRunsByFunction", "nativeRuns")
    # These counters describe terminal outcomes at the direct/indirect native
    # boundary.  Keep them separate from trace work: a handoff is not proof of
    # deoptimization, and a fallback is not proof that the checked body ran.
    direct_calls = count(execution.get("nativeDirectCalls", 0))
    direct_completions = count(execution.get("nativeDirectCompletions", 0))
    direct_fallbacks = count(execution.get("nativeDirectFallbacks", 0))
    indirect_fallbacks = count(execution.get("nativeIndirectFallbacks", 0))
    native_handoffs = count(execution.get("nativeHandoffs", 0))
    require(direct_completions + direct_fallbacks <= direct_calls,
            "direct terminal outcomes exceed direct calls")
    accounting = {
        "directCalls": direct_calls,
        "directCompletions": direct_completions,
        "directFallbacks": direct_fallbacks,
        "indirectFallbacks": indirect_fallbacks,
        "fallbacks": direct_fallbacks + indirect_fallbacks,
        "nativeHandoffs": native_handoffs,
        # The current runtime records handoffs but does not classify every
        # handoff as a deoptimization. Never infer that classification.
        "deoptimization": "unknown",
    }
    rooted_attempts = execution.get("rootedNativeEntryAttempts")
    require(isinstance(rooted_attempts, dict), "missing rooted catalog attempt totals")
    catalog_names = ["baseline", "jit", "optimized"]
    tiers: dict[str, JSON] = {}
    for index, name in enumerate(catalog_names):
        attempts = sum(function["rootedTierAttempts"][index] for function in observed_functions)
        require(attempts == count(rooted_attempts.get(name)), "inconsistent rooted catalog attempt total")
        instructions = sum(function["rootedTierInstructions"][index] for function in observed_functions)
        tiers[name] = {"attempts": attempts, "instructions": instructions,
                       "completedInstructions": instructions,
                       "status": "observed" if instructions else "not-observed"}
    tiers["borrowed"] = {"overlapsRootedBudget": True, "catalogs": {
        name: {"attempts": sum(function["borrowedTierAttempts"][index] for function in observed_functions),
               "instructions": sum(function["borrowedTierInstructions"][index] for function in observed_functions),
               "completedInstructions": sum(function["borrowedTierInstructions"][index] for function in observed_functions)}
        for index, name in enumerate(catalog_names)}}
    trace = sum(function["nativeTraceInstructions"] for function in observed_functions)
    trace_attempts = sum(function["nativeTraceAttempts"] for function in observed_functions)
    trace_exits = sum(function["nativeTraceExits"] for function in observed_functions)
    aggregate_trace_attempts = execution.get("nativeTraceAttempts")
    if aggregate_trace_attempts is not None:
        require(trace_attempts == count(aggregate_trace_attempts),
                "inconsistent trace attempt total")
        trace_attempts = count(aggregate_trace_attempts)
    require(trace == count(execution.get("nativeTraceCompletedInstructions")), "inconsistent trace instruction total")
    require(not trace or trace_attempts > 0, "trace work lacks an acquired entry")
    require(trace_exits <= trace_attempts, "trace exits exceed trace attempts")
    tiers["trace"] = {"attempts": trace_attempts, "exits": trace_exits,
                       "instructions": trace, "completedInstructions": trace,
                       "status": "observed" if trace else "not-observed"}
    tiers["typedSlot"] = {"instructions": execution["checkedInstructions"],
                           "completedInstructions": execution["checkedInstructions"],
                           "opcodeInstructions": checked_opcodes,
                          "status": "observed" if execution["checkedInstructions"] else "not-observed"}
    tiers["accounting"] = accounting
    require(execution["checkedInstructions"] + execution["nativeInstructions"] > 0, "profile contains no actual work")
    for function in observed_functions:
        identity = str(function["id"])
        function.update(checkedInstructions=checked.get(identity, 0),
                        nativeInstructions=native.get(identity, 0), nativeRuns=runs.get(identity, 0))
        require(not function["nativeTraceInstructions"] or function["nativeTraceAttempts"] > 0,
                "trace instructions lack an acquired entry for the same function")
        native_entries = sum(function["rootedTierAttempts"]) + sum(function["borrowedTierAttempts"])
        require(function["nativeTraceAttempts"] <= native_entries,
                "trace attempts exceed native entries for the same function")
        require(function["nativeTraceExits"] <= function["nativeTraceAttempts"],
                "trace exits exceed attempts for the same function")
        require(sum(function["rootedTierInstructions"]) <= function["nativeInstructions"] and
                function["nativeTraceInstructions"] <= function["nativeInstructions"] + sum(function["borrowedTierInstructions"]),
                "catalog or trace instructions exceed actual native work")
    return {"processId": process_id, "entryFunction": profile["entryFunction"],
            "performance": "unknown", "performanceScoresExcluded": True,
            "tiers": tiers, "functions": observed_functions}


@dataclass
class Response:
    label: str
    status: int
    headers: list[tuple[str, str]]
    body: bytes
    validated: bool = False


def validate_response(response: Response, status: int, oracle: Predicate, *,
                      required_headers: dict[str, str] | None = None,
                      side_effect: Callable[[], bool] = lambda: True,
                      media_type: str = "application/json") -> JSON:
    require(not response.validated, response.label + ": response already counted")
    require(response.status == status, f"{response.label}: expected status {status}, got {response.status}")
    headers: dict[str, list[str]] = {}
    for name, value in response.headers:
        headers.setdefault(name.lower(), []).append(value)
    types = headers.get("content-type", [])
    require(len(types) == 1, response.label + ": missing or duplicate content-type")
    parts = [part.strip().lower() for part in types[0].split(";")]
    require(parts[0] == media_type, response.label + ": wrong response media type")
    for part in parts[1:]:
        if part.startswith("charset="):
            require(part.split("=", 1)[1].strip('"') == "utf-8", response.label + ": non-UTF-8 charset")
    for name, value in (required_headers or {}).items():
        require(headers.get(name.lower()) == [value], response.label + ": required header differs: " + name)
    if "content-length" in headers:
        require(headers["content-length"] == [str(len(response.body))], response.label + ": body length differs")
    payload = strict_json(response.body) if media_type == "application/json" else response.body.decode("utf-8")
    require(oracle(payload) is True, response.label + ": body contract failed")
    require(side_effect() is True, response.label + ": persisted effect contract failed")
    response.validated = True
    return payload


class Process:
    def __init__(self, directory: Path, command: list[str], environment: dict[str, str], *,
                 diagnostic_tiers: bool = False, coordinated_tiers: bool = False):
        directory.mkdir(parents=True)
        if len(command) > 1 and command[1] in {"run", "build"}:
            command = [*command[:2], "--no-env", *command[2:]]
        self.directory, self.command, self.environment = directory, command, environment
        self.stdout = (directory / "stdout").open("wb")
        self.stderr = (directory / "stderr").open("wb")
        env = {key: value for key, value in os.environ.items()
               if key in {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL", "SYSTEMROOT",
                          "VJ_DISABLE_INSTALLED_PACKAGES"}}
        env.update(environment)
        env["VJ_STARTUP_TRACE_FILE"] = str(directory / "trace.jsonl")
        if diagnostic_tiers:
            require(len(command) > 1 and command[1] == "run", "tier diagnostics require a product run")
            env["VJ_COMPONENT_COST_PROFILE_FILE"] = str(directory / "cost.json")
            env["VJ_COMPONENT_COST_SAMPLE_PERIOD"] = "4096"
        if coordinated_tiers:
            require(len(command) > 1 and command[1] == "run", "coordinated tiers require a product run")
            env.update({"VJ_VM_BASELINE_TIER": "1", "VJ_VM_MID_TIER": "1",
                        "VJ_VM_BASELINE_TIER_TRACE_FILE": str(directory / "component-tier.trace.jsonl"),
                        "VJ_COMPONENT_GC_STRESS": "1"})
        self.environment = env
        try:
            self.process = subprocess.Popen(command, cwd=ROOT, env=env, stdout=self.stdout,
                                            stderr=self.stderr, start_new_session=True)
        except OSError as error:
            self.stdout.close()
            self.stderr.close()
            write_json(directory / "launch-failure.json", {"error": str(error), "command": command})
            raise
        self.forced = False
        self.closed = False
        write_json(directory / "command.json", {"command": command, "cwd": str(ROOT),
                   "environment": env, "pid": self.process.pid})

    def finish(self, timeout: float, *, terminate: bool = False, expected_exit: int = 0) -> None:
        if self.closed:
            return
        interruption = None
        retirement_error = None
        try:
            if terminate and self.process.poll() is None:
                try:
                    os.killpg(self.process.pid, signal.SIGTERM)
                except ProcessLookupError:
                    pass
            try:
                self.process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                self.forced = True
                _group_owner.retire(self.process)
            if _group_owner.group_alive(self.process.pid, 1):
                self.forced = True
                _group_owner.retire(self.process)
        except BaseException as error:
            interruption = error
            self.forced = True
            try:
                _group_owner.retire(self.process)
            except BaseException as cleanup_error:
                retirement_error = repr(cleanup_error)
        finally:
            code = self.process.poll()
            reaped = code is not None
            try:
                group_exited = not _group_owner.group_alive(self.process.pid, 1)
            except BaseException as observation_error:
                group_exited = False
                retirement_error = retirement_error or repr(observation_error)
            self.closed = reaped and group_exited
            if self.closed:
                self.stdout.close()
                self.stderr.close()
            write_json(self.directory / "exit.json", {
                "exit": code, "expectedExit": expected_exit, "forced": self.forced,
                "childReaped": reaped, "processGroupExited": group_exited,
                "interrupted": repr(interruption) if interruption is not None else None,
                "retirementError": retirement_error})
        if interruption is not None:
            raise interruption
        require(self.closed and retirement_error is None and not self.forced and code == expected_exit,
                str(self.directory) + ": process did not settle with expected status " + str(expected_exit))

    def __enter__(self) -> Process:
        return self

    def __exit__(self, kind: Any, value: Any, traceback: Any) -> bool:
        try:
            self.finish(10, terminate=True)
        except CheckFailure:
            if kind is None:
                raise
        return False


def free_port() -> int:
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        return reservation.getsockname()[1]


class Client:
    def __init__(self, process: Process, port: int, *, blog: bool):
        self.process, self.port, self.blog = process, port, blog
        self.responses: list[Response] = []
        self.attempts = 0

    def expect(self, method: str, path: str, status: int, oracle: Predicate, *,
               data: JSON = None, token: str = "", raw: bytes | None = None,
               content_type: str = "application/json", media_type: str = "application/json",
               effect: Callable[[], bool] = lambda: True) -> JSON:
        require(self.process.process.poll() is None, "server exited before request")
        label = f"request-{self.attempts:04d}"
        self.attempts += 1
        headers = {"Connection": "close", "X-Request-ID": label}
        body = raw if raw is not None else (json.dumps(data).encode() if data is not None else None)
        if body is not None:
            headers["Content-Type"] = content_type
        if token:
            headers["Authorization"] = "Bearer " + token
        target = self.process.directory / (label + ".json")
        record = {"method": method, "path": path, "requestHeaders": headers,
                  "inputBase64": base64.b64encode(body or b"").decode(), "validated": False}
        write_json(target, record)
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        try:
            connection.request(method, path, body=body, headers=headers)
            reply = connection.getresponse()
            response = Response(label, reply.status, reply.getheaders(), reply.read())
        except (OSError, http.client.HTTPException) as error:
            record["transportError"] = str(error)
            write_json(target, record)
            raise
        finally:
            connection.close()
        self.responses.append(response)
        record.update({"status": response.status, "headers": response.headers,
                       "bodyBase64": base64.b64encode(response.body).decode()})
        write_json(target, record)
        required = {"x-request-id": label, "x-content-type-options": "nosniff"} if self.blog else {}
        result = validate_response(response, status, oracle, required_headers=required,
                                   side_effect=effect, media_type=media_type)
        record["validated"] = True
        write_json(target, record)
        return result

    def ready(self, oracle: Predicate) -> None:
        deadline = time.monotonic() + 30
        while True:
            try:
                self.expect("GET", "/health", 200, oracle)
                return
            except (OSError, http.client.HTTPException):
                require(self.process.process.poll() is None, "server exited before readiness")
                require(time.monotonic() < deadline, "listener readiness timed out")
                time.sleep(0.02)


def rows(database: Path, sql: str, parameters: tuple[JSON, ...] = ()) -> list[tuple[JSON, ...]]:
    with closing(sqlite3.connect(database, timeout=5)) as connection:
        return connection.execute(sql, parameters).fetchall()


def verify_lane_trace(directory: Path, lane: str, *, diagnostic_tiers: bool = False) -> None:
    events = [json.loads(line) for line in (directory / "trace.jsonl").read_text().splitlines()]
    phases = {event.get("phase") for event in events}
    if lane == "source":
        require({"source.parse", "cpp.checked-program-lowering"} <= phases, "source lane skipped source admission")
    else:
        require(not phases & {"source.parse", "cpp.checked-program-lowering"}, "artifact re-entered compiler")
        require(any(event.get("phase") == "artifact.file-read.digest" for event in events),
                "artifact lane lacks authenticated loading")
        if lane == "aot":
            require({"artifact.native-image-decode", "cpp.component-runtime.aot",
                     "cpp.component-tier.native-optimized-published"} <= phases,
                    "AOT lane lacks native image admission and publication")
    if diagnostic_tiers:
        command = strict_json((directory / "command.json").read_bytes())
        exit_record = strict_json((directory / "exit.json").read_bytes())
        require(type(exit_record.get("exit")) is int and exit_record["exit"] == 0 and
                exit_record.get("forced") is False, "tier profile process did not exit cleanly")
        profile_path = directory / "cost.json"
        require(command["environment"].get("VJ_COMPONENT_COST_PROFILE_FILE") == str(profile_path),
                "cost profile path differs from the acquired command")
        observation = verify_tier_profile(strict_json(profile_path.read_bytes()), command["pid"])
        require(all(type(event.get("trace_pid")) is int and event["trace_pid"] == observation["processId"]
                    for event in events), "trace and profile belong to different processes")
        observation.update(lane=lane, evidenceSha256={name: digest(directory / name)
                           for name in ["cost.json", "trace.jsonl", "command.json", "exit.json"]})
        write_json(directory / "tier-observations.json", observation)


def trace_metrics(process: Process) -> list[dict[str, JSON]]:
    path = process.directory / "trace.jsonl"
    if not path.exists():
        return []
    lines = path.read_bytes().splitlines(keepends=True)
    return [json.loads(line) for line in lines if line.endswith(b"\n") and json.loads(line).get("kind") == "metric"]


def completion_before_reset(metrics: list[dict[str, JSON]], request: int,
                            reset_started_unix_us: int | None) -> dict[str, JSON] | None:
    """A historical parked event cannot prove pending lifetime at reset."""
    if (type(request) is not int or request <= 0 or
            type(reset_started_unix_us) is not int or reset_started_unix_us <= 0):
        return None
    for event in metrics:
        stamp = event.get("observed_unix_us")
        if (event.get("metric") == "cpp.http.request.completed" and
                type(event.get("value")) is int and event["value"] == request and
                type(stamp) is int and 0 < stamp < reset_started_unix_us):
            return event
    return None


def await_metric(process: Process, metric: str, after: int, expected: int | None = None) -> dict[str, JSON]:
    deadline = time.monotonic() + 5
    while True:
        require(process.process.poll() is None, "server exited during cancellation acquisition")
        for event in trace_metrics(process)[after:]:
            if event.get("metric") == metric and (expected is None or event.get("value") == expected):
                return event
        require(time.monotonic() < deadline, "missing cancellation evidence: " + metric)
        time.sleep(0.001)


def blocked_write_contract(client: Client, database: Path, token: str) -> None:
    """Cancel actual post creation after a required query parks behind an external lock."""
    process = client.process
    request = {"title": "Cancelled write", "slug": "correctness-cancelled", "excerpt": "",
               "body_source": "Cancelled", "status": "draft", "category_ids": [], "tag_ids": []}
    body = json.dumps(request).encode()
    wire = (f"POST /api/v1/admin/posts HTTP/1.1\r\nHost: 127.0.0.1:{client.port}\r\n"
            f"Authorization: Bearer {token}\r\nContent-Type: application/json\r\n"
            f"Content-Length: {len(body)}\r\nX-Request-ID: cancellation-probe\r\n\r\n").encode() + body
    record: dict[str, JSON] = {"status": "in-progress", "validatedResponses": 0,
                               "requestBase64": base64.b64encode(wire).decode(), "resetAttempted": False}
    target = process.directory / "cancellation.json"
    write_json(target, record)
    with closing(sqlite3.connect(database, timeout=5)) as lock:
        lock.execute("BEGIN EXCLUSIVE")
        after = len(trace_metrics(process))
        reset_after = after
        with socket.create_connection(("127.0.0.1", client.port), timeout=5) as connection:
            connection.sendall(wire)
            admitted = await_metric(process, "cpp.http.request.admitted", after)
            parked = await_metric(process, "cpp.database.operation.parked", after)
            record.update({"admitted": admitted, "parked": parked})
            ready, _, _ = select.select([connection], [], [], 0)
            if ready:
                observed = connection.recv(4096, socket.MSG_PEEK)
                record["earlyReplyBase64"] = base64.b64encode(observed).decode()
                write_json(target, record)
                raise CheckFailure("blocked request replied or closed before cancellation")
            before_reset = trace_metrics(process)
            require(not any(event.get("metric") == "cpp.http.request.aborted" and event.get("value") == admitted["value"]
                            or event.get("metric") == "cpp.database.operation.cancelled" and event.get("value") == parked["value"]
                            for event in before_reset[after:]), "request or database job cancelled before client reset")
            reset_after = len(before_reset)
            record["resetMetricBoundary"] = reset_after
            record["pendingSocketObserved"] = True
            write_json(target, record)
            # A reset is an unambiguous disconnect; a write half-close can mean
            # a legitimate request followed by a still-readable response stream.
            # Trace parsing and evidence writes above may expire the first peek.
            # Keep the final successful pending check adjacent to actual close.
            ready, _, _ = select.select([connection], [], [], 0)
            if ready:
                observed = connection.recv(4096, socket.MSG_PEEK)
                record["preResetCheckUnixUs"] = time.time_ns() // 1000
                record["earlyReplyBase64"] = base64.b64encode(observed).decode()
                witness = completion_before_reset(trace_metrics(process), admitted["value"],
                                                  record["preResetCheckUnixUs"])
                record["probeValidity"] = "completed-before-reset" if witness is not None else "unproven"
                if witness is not None:
                    record["completionBeforeReset"] = witness
                write_json(target, record)
                raise CheckFailure("pending cancellation snapshot expired before reset; reset not attempted")
            connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            record["resetStartedUnixUs"] = time.time_ns() // 1000
        record["resetCompletedUnixUs"] = time.time_ns() // 1000
        record["resetAttempted"] = True
        write_json(target, record)
        try:
            aborted = await_metric(process, "cpp.http.request.aborted", reset_after, admitted["value"])
            cancelled = await_metric(process, "cpp.database.operation.cancelled", reset_after, parked["value"])
        except CheckFailure:
            witness = completion_before_reset(trace_metrics(process), admitted["value"],
                                              record["resetStartedUnixUs"])
            if witness is not None:
                record["probeValidity"] = "expired-before-reset"
                record["completionBeforeReset"] = witness
            else:
                record["probeValidity"] = "unproven"
            write_json(target, record)
            if witness is not None:
                raise CheckFailure("cancellation probe expired before reset; completion witness retained") from None
            raise
        require(lock.execute("SELECT id FROM posts WHERE slug=?", (request["slug"],)).fetchall() == [],
                "blocked cancelled write unexpectedly persisted")
        record.update({"admitted": admitted, "parked": parked, "aborted": aborted, "cancelled": cancelled})
        client.expect("GET", "/api/auth/session", 401,
                      lambda value: value["error"] == "unauthorized",
                      effect=lambda: lock.execute("SELECT id FROM posts WHERE slug=?",
                                                  (request["slug"],)).fetchall() == [])
        record["independentRequest"] = {"label": client.responses[-1].label,
                                        "validated": client.responses[-1].validated,
                                        "beforeLockRelease": True}
        write_json(target, record)
        lock.rollback()
    require(rows(database, "SELECT id FROM posts WHERE slug=?", (request["slug"],)) == [],
            "cancelled write persisted after releasing external lock")
    recovery = {**request, "slug": "correctness-after-cancel"}
    created = client.expect("POST", "/api/v1/admin/posts", 201,
                            lambda value: str(value["post"]["id"]).isdigit(), data=recovery, token=token,
                            effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (recovery["slug"],)) == [("draft",)])
    identity = created["post"]["id"]
    client.expect("DELETE", "/api/v1/admin/posts/" + identity, 200,
                  lambda value: json_equal(value, {"ok": True, "id": identity}), token=token,
                  effect=lambda: rows(database, "SELECT id FROM posts WHERE slug IN (?,?)",
                                      (request["slug"], recovery["slug"])) == [])
    record["status"] = "passed"
    write_json(target, record)


def blog_contract(binary: Path, programs: dict[str, Path], directory: Path, lane: str, *,
                  diagnostic_tiers: bool = False, coordinated_tiers: bool = False) -> int:
    runtime = directory / "runtime"
    runtime.mkdir(parents=True)
    port = free_port()
    env = {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "development",
           "VJBLOG_ROOT": str(runtime), "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog"),
           "VJBLOG_PORT": str(port), "VJBLOG_JWT_ALLOW_EPHEMERAL": "1",
           "VJBLOG_ADMIN_USERNAME": "admin", "VJBLOG_ADMIN_PASSWORD": "admin"}
    with Process(directory / "migration", [str(binary), "run", str(programs["migration"])], env,
                 diagnostic_tiers=diagnostic_tiers) as migration:
        migration.finish(120)
    database = runtime / "data/vjblog.db"
    require(rows(database, "PRAGMA integrity_check") == [("ok",)], "migration database corrupt")
    require(rows(database, "SELECT slug,status FROM posts ORDER BY id") ==
            [("hello-vjblog", "published"), ("scheduled-example", "scheduled")], "migration seeds differ")
    with Process(directory / "api", [str(binary), "run", str(programs["api"])], env,
                 diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers) as api:
        client = Client(api, port, blog=True)
        healthy = lambda value: value["status"] == "ok" and value["database"]["schema_ready"] is True and value["app"]["root_dir"] == str(runtime)
        client.ready(healthy)
        client.expect("GET", "/api/posts", 200, lambda value: value["total_items"] == "1" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/categories", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/tags", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/feed", 200, lambda value: value["limit"] == "20" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/metadata", 200, lambda value: "site_title" in value and "site_description" in value)
        client.expect("GET", "/api/archive", 200, lambda value: isinstance(value["items"], list))
        client.expect("GET", "/api/search", 400,
                      lambda value: value["error"] == "invalid_query" and
                      value["message"] == "Search query is required.")
        client.expect("GET", "/api/search?q=Hello", 200,
                      lambda value: value["query"] == "Hello" and
                      value["total_items"] == "1" and
                      [post["slug"] for post in value["items"]] == ["hello-vjblog"])
        client.expect("GET", "/api/archive/20x5", 400,
                      lambda value: value["error"] == "invalid_archive")
        client.expect("GET", "/api/archive/2025/13", 400,
                      lambda value: value["error"] == "invalid_archive")
        client.expect("POST", "/api/search", 405,
                      lambda value: json_equal(value, {"error": "method_not_allowed",
                                                        "message": "The request method is not allowed for this resource."}))
        for slug in ["scheduled-example", "does-not-exist"]:
            client.expect("GET", "/api/posts/" + slug, 404, lambda value: value["error"] == "not_found")
        client.expect("GET", "/api/auth/session", 401, lambda value: value["error"] == "unauthorized")
        client.expect("POST", "/api/auth/login", 400, lambda value: value["error"] == "invalid_request", raw=b"{")
        client.expect("POST", "/api/auth/login", 401,
                      lambda value: value["error"] == "invalid_credentials",
                      data={"username": "admin", "password": "wrong-password"})
        def refresh_rows(refresh_token: str) -> list[tuple[JSON, ...]]:
            return rows(database, "SELECT family_id,used_at,revoked_at FROM refresh_tokens WHERE token_hash=?",
                        (hashlib.sha256(refresh_token.encode()).hexdigest(),))

        def valid_login(value: JSON) -> bool:
            if not isinstance(value["access_token"], str) or len(value["access_token"].split(".")) != 3:
                return False
            if not isinstance(value["refresh_token"], str) or not value["refresh_token"]:
                return False
            stored = refresh_rows(value["refresh_token"])
            return len(stored) == 1 and bool(stored[0][0]) and stored[0][1:] == ("", "")

        login = client.expect("POST", "/api/auth/login", 200, valid_login,
                              data={"username": "admin", "password": "admin"})
        token, refresh = login["access_token"], login["refresh_token"]
        family = refresh_rows(refresh)[0][0]
        client.expect("GET", "/api/auth/session", 200, lambda value: value["user"]["username"] == "admin", token=token)
        parts = token.split(".")
        forged = ".".join([parts[0], parts[1], ("A" if parts[2][0] != "A" else "B") + parts[2][1:]])
        client.expect("GET", "/api/auth/session", 401, lambda value: value["error"] == "unauthorized", token=forged)
        for resource in ["posts", "pages", "categories", "tags", "media"]:
            client.expect("GET", "/api/v1/admin/" + resource, 200, lambda value: isinstance(value["items"], list), token=token)
        client.expect("GET", "/api/v1/admin/settings", 200, lambda value: "settings" in value, token=token)
        client.expect("POST", "/api/v1/admin/posts", 400, lambda value: value["error"] == "invalid_request", raw=b"{", token=token,
                      effect=lambda: rows(database, "SELECT COUNT(*) FROM posts") == [(2,)])
        post = {"title": "Correctness post", "slug": "correctness-post", "excerpt": "validated mutation",
                "body_source": "# Correctness post", "status": "draft", "category_ids": [], "tag_ids": []}
        created = client.expect("POST", "/api/v1/admin/posts", 201,
                                lambda value: str(value["post"]["id"]).isdigit(), data=post, token=token,
                                effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (post["slug"],)) == [("draft",)])
        post_id = str(created["post"]["id"])
        client.expect("GET", "/api/v1/admin/posts/" + post_id, 200,
                      lambda value: str(value["post"]["id"]) == post_id, token=token)
        html = '<h1 id="correctness-post">Correctness post</h1>'
        client.expect("PATCH", "/api/v1/admin/posts/" + post_id, 200,
                      lambda value: value["post"]["status"] == "published", data={**post, "status": "published"}, token=token,
                      effect=lambda: rows(database, "SELECT status,body_source,body_html FROM posts WHERE id=?", (post_id,)) ==
                      [("published", post["body_source"], html)])
        client.expect("GET", "/api/posts/correctness-post", 200,
                      lambda value: value["post"]["body_html"] == html and value["post"]["id"] == post_id)
        client.expect("DELETE", "/api/v1/admin/posts/" + post_id, 200, lambda value: json_equal(value, {"ok": True, "id": post_id}), token=token,
                      effect=lambda: rows(database, "SELECT id FROM posts WHERE id=?", (post_id,)) == [])
        for kind in ["categories", "tags"]:
            slug = "correctness-" + kind
            created = client.expect("POST", "/api/v1/admin/" + kind, 201,
                                    lambda value: str(value["item"]["id"]).isdigit(),
                                    data={"name": slug, "slug": slug, "description": "validated"}, token=token,
                                    effect=lambda kind=kind, slug=slug: rows(database, f"SELECT slug FROM {kind} WHERE slug=?", (slug,)) == [(slug,)])
            identity = str(created["item"]["id"])
            client.expect("PATCH", "/api/v1/admin/" + kind + "/" + identity, 200,
                          lambda value, identity=identity: str(value["item"]["id"]) == identity,
                          data={"name": slug + " updated", "slug": slug + "-updated", "description": "updated"}, token=token)
            client.expect("DELETE", "/api/v1/admin/" + kind + "/" + identity, 200,
                          lambda value, identity=identity: json_equal(value, {"ok": True, "id": identity}), token=token,
                          effect=lambda kind=kind, identity=identity: rows(database, f"SELECT id FROM {kind} WHERE id=?", (identity,)) == [])
        page = {"title": "Correctness page", "slug": "correctness-page", "excerpt": "page mutation",
                "body_source": "# Page", "status": "draft", "show_in_nav": "1", "nav_order": "1",
                "nav_label": "Page", "cover_media_id": "0", "seo_title": "", "seo_description": ""}
        created = client.expect("POST", "/api/v1/admin/pages", 201,
                                lambda value: str(value["page"]["id"]).isdigit(), data=page, token=token,
                                effect=lambda: rows(database, "SELECT slug FROM pages WHERE slug=?", (page["slug"],)) == [(page["slug"],)])
        page_id = str(created["page"]["id"])
        client.expect("PATCH", "/api/v1/admin/pages/" + page_id, 200,
                      lambda value: str(value["page"]["id"]) == page_id,
                      data={**page, "title": "Updated page", "slug": "correctness-page-updated", "status": "published"}, token=token)
        client.expect("GET", "/api/pages/correctness-page-updated", 200,
                      lambda value: value["page"]["slug"] == "correctness-page-updated")
        client.expect("GET", "/api/v1/admin/pages/" + page_id, 200,
                      lambda value: str(value["page"]["id"]) == page_id, token=token)
        client.expect("DELETE", "/api/v1/admin/pages/" + page_id, 200,
                      lambda value: json_equal(value, {"ok": True, "id": page_id}), token=token,
                      effect=lambda: rows(database, "SELECT id FROM pages WHERE id=?", (page_id,)) == [])
        settings = {"site_title": "Correctness site", "site_tagline": "Listener", "site_description": "Validated settings",
                    "site_footer_text": "", "site_about_url": "/about", "site_github_url": "", "site_x_url": "",
                    "site_logo_media_id": "0", "site_favicon_media_id": "0", "public_theme": "default",
                    "author_display_name": "Admin", "author_bio": "", "author_avatar_media_id": "0",
                    "author_website_url": "", "author_github_url": "", "author_x_url": ""}
        client.expect("PATCH", "/api/v1/admin/settings", 200,
                      lambda value: value["settings"]["site_title"] == settings["site_title"], data=settings, token=token,
                      effect=lambda: rows(database, "SELECT value FROM site_settings WHERE key='site_title'") == [(settings["site_title"],)])
        png = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jWTkAAAAASUVORK5CYII=")
        client.expect("POST", "/api/v1/admin/media", 400,
                      lambda value: value["error"] == "invalid_request" and
                      value["message"] == "Multipart form data is required.",
                      raw=b"{}", content_type="application/json", token=token)
        boundary = "vj-correctness-upload"
        multipart = (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="correctness.png"\r\n'
                     'Content-Type: image/png\r\n\r\n').encode() + png + f"\r\n--{boundary}--\r\n".encode()

        def stored_media(value: JSON) -> bool:
            if not isinstance(value.get("media"), list) or len(value["media"]) != 1:
                return False
            media = value["media"][0]
            stored = rows(database, "SELECT storage_path,size_bytes,id,mime_type FROM media WHERE original_name='correctness.png'")
            if len(stored) != 1 or stored[0][1] != len(png):
                return False
            if (media["mime_type"] != "image/png" or str(stored[0][2]) != media["id"] or stored[0][0] != media["storage_path"] or
                    stored[0][3] != media["mime_type"] or media["size_bytes"] != str(len(png))):
                return False
            path = (runtime / stored[0][0].lstrip("/")).resolve()
            return path.is_relative_to(runtime.resolve()) and path.is_file() and path.read_bytes() == png

        uploaded = client.expect("POST", "/api/v1/admin/media", 201,
                                 stored_media, raw=multipart,
                                 content_type="multipart/form-data; boundary=" + boundary, token=token)
        media_id = uploaded["media"][0]["id"]
        media_path = runtime / uploaded["media"][0]["storage_path"].lstrip("/")
        client.expect("GET", "/api/v1/admin/media/" + media_id + "/preview", 200,
                      lambda value: value["media"]["mime_type"] == "image/png" and
                      value["media"]["id"] == media_id and
                      value["preview_kind"] == "image/png", token=token)
        client.expect("PATCH", "/api/v1/admin/media/" + media_id, 200,
                      lambda value: str(value["media"]["id"]) == media_id,
                      data={"alt_text": "updated"}, token=token)
        client.expect("POST", "/api/v1/admin/media/bulk", 200,
                      lambda value: value.get("updated") == "1",
                      data={"operation": "update_alt_text", "ids": [media_id], "alt_text": "bulk"}, token=token)
        client.expect("DELETE", "/api/v1/admin/media/" + media_id, 200,
                      lambda value: json_equal(value, {"ok": True, "id": media_id}), token=token,
                      effect=lambda: rows(database, "SELECT id FROM media WHERE id=?", (media_id,)) == [] and not media_path.exists() and
                      rows(database, "SELECT id FROM media WHERE original_name='correctness.png'") == [])
        due = {**post, "slug": "correctness-due", "status": "scheduled", "published_at": "2000-01-01 00:00:00"}
        client.expect("POST", "/api/v1/admin/posts", 201, lambda value: str(value["post"]["id"]).isdigit(), data=due, token=token,
                      effect=lambda: rows(database, "SELECT status FROM posts WHERE slug=?", (due["slug"],)) == [("scheduled",)])
        feedback_wait_seconds = float(os.environ.get("VJBLOG_WORKER_FEEDBACK_WAIT_SECONDS", "20.2"))
        require(math.isfinite(feedback_wait_seconds) and 0 <= feedback_wait_seconds <= 900,
                "worker feedback wait must be finite and between 0 and 900 seconds")
        with Process(directory / "worker", [str(binary), "run", str(programs["worker"])],
                     {**env, "VJBLOG_WORKER_INTERVAL_MS": "1000"},
                     diagnostic_tiers=diagnostic_tiers, coordinated_tiers=coordinated_tiers) as worker:
            deadline = time.monotonic() + 30
            while rows(database, "SELECT status FROM posts WHERE slug=?", (due["slug"],)) != [("published",)]:
                require(worker.process.poll() is None and time.monotonic() < deadline, "worker failed to publish due post")
                time.sleep(0.02)
            # Keep the ordinary worker loop alive after the first publication
            # so checked feedback observes repeated no-op polling iterations.
            # The bounded duration is configurable for threshold-crossing
            # evidence and exits early if the worker stops.
            feedback_deadline = time.monotonic() + feedback_wait_seconds
            while time.monotonic() < feedback_deadline:
                require(worker.process.poll() is None, "worker stopped during feedback observation")
                time.sleep(min(0.02, feedback_deadline - time.monotonic()))
            require(rows(database, "SELECT status FROM posts WHERE slug='scheduled-example'") == [("scheduled",)], "worker published future post")
            client.expect("GET", "/health", 200, healthy)
        blocked_write_contract(client, database, token)

        def valid_rotation(value: JSON) -> bool:
            if not valid_login(value) or value["refresh_token"] == refresh:
                return False
            old = refresh_rows(refresh)
            return (refresh_rows(value["refresh_token"])[0][0] == family and
                    len(old) == 1 and bool(old[0][1]) and old[0][2] == "")

        def revoked_family(identity: str) -> bool:
            stored = rows(database, "SELECT revoked_at FROM refresh_tokens WHERE family_id=?", (identity,))
            return bool(stored) and all(bool(row[0]) for row in stored)

        rotated = client.expect("POST", "/api/auth/refresh", 200, valid_rotation, data={"refresh_token": refresh})
        client.expect("GET", "/api/auth/session", 200, lambda value: value["user"]["username"] == "admin",
                      token=rotated["access_token"])
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": refresh}, effect=lambda: revoked_family(family))
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": rotated["refresh_token"]})
        fresh = client.expect("POST", "/api/auth/login", 200, valid_login,
                              data={"username": "admin", "password": "admin"})
        fresh_family = refresh_rows(fresh["refresh_token"])[0][0]
        require(fresh_family != family, "independent login reused revoked family")
        client.expect("POST", "/api/auth/logout", 200, lambda value: json_equal(value, {"ok": True}),
                      data={"refresh_token": fresh["refresh_token"]}, effect=lambda: revoked_family(fresh_family))
        client.expect("POST", "/api/auth/refresh", 401, lambda value: value["error"] == "refresh_invalid",
                      data={"refresh_token": fresh["refresh_token"]})
        for _ in range(32):
            client.expect("GET", "/api/posts/hello-vjblog", 200,
                          lambda value: value["post"]["slug"] == "hello-vjblog" and value["post"]["title"] == "Hello VJ Blog")
        count = sum(response.validated for response in client.responses)
    require(rows(database, "PRAGMA integrity_check") == [("ok",)], "database failed after shutdown")
    require(rows(database, "SELECT id FROM posts WHERE slug='correctness-cancelled'") == [],
            "abandoned write appeared before shutdown")
    write_json(directory / "database.json", {"integrity": "ok", "posts": rows(database, "SELECT slug,status FROM posts ORDER BY id")})
    for name in ["migration", "api", "worker"]:
        verify_lane_trace(directory / name, lane, diagnostic_tiers=diagnostic_tiers)
    return count


def express_contract(binary: Path, program: Path, directory: Path, lane: str, *,
                     diagnostic_tiers: bool = False) -> int:
    port = free_port()
    with Process(directory, [str(binary), "run", str(program)],
                 {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "BENCHMARK_PORT": str(port)},
                 diagnostic_tiers=diagnostic_tiers) as server:
        client = Client(server, port, blog=False)
        client.ready(lambda value: json_equal(value, {"status": "ok"}))
        client.expect("GET", "/api/items/a%20b", 200, lambda value: json_equal(value, {"id": "a b", "status": "ok"}))
        for body, name in [({"name": "Alice"}, "Alice"), ({}, ""), ({"name": 42}, "")]:
            client.expect("POST", "/api/echo", 200, lambda value, name=name: json_equal(value, {"echo": name, "status": "ok"}), data=body)
        client.expect("POST", "/api/echo", 400, lambda value: json_equal(value, {"error": "invalid_request"}), raw=b"{")
        client.expect("GET", "/missing", 404, lambda value: value == "not found", media_type="text/plain")
        client.expect("GET", "/api/echo", 405, lambda value: value == "method not allowed", media_type="text/plain")
        # Keep the ordinary product route hot enough for tier diagnostics to
        # observe feedback-driven promotion. Every response still goes through
        # the same status, headers, body, and side-effect validation as the
        # correctness cases above; this is not a benchmark-only selector.
        if diagnostic_tiers:
            for _ in range(32):
                client.expect("GET", "/api/items/a%20b", 200,
                              lambda value: json_equal(value, {"id": "a b", "status": "ok"}))
        count = sum(response.validated for response in client.responses)
    verify_lane_trace(directory, lane, diagnostic_tiers=diagnostic_tiers)
    return count


def acquisition_inputs(binary: Path) -> dict[str, str]:
    paths = {binary, Path(__file__).resolve(), GROUP_OWNER_PATH, ROOT / "tests/unit/test_service_correctness_oracle.py"}
    suffixes = {".vj", ".json", ".cpp", ".hpp", ".h", ".zig", ".vjp", ".vjsi"}
    for root in [ROOT / name for name in ["src", "engine", "include", "stdlib", "build", "vjblog"]] + [binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"]:
        if root.is_dir():
            paths.update(path for path in root.rglob("*") if path.is_file() and path.suffix in suffixes
                         and not set(path.relative_to(root).parts) & {"node_modules", ".git", ".cache", ".vjbuild"})
    paths.update(path for path in [ROOT / "vj.json", ROOT / "build.zig",
                                  ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj"] if path.is_file())
    return {str(path): digest(path) for path in sorted(paths)}


def archive_inputs(directory: Path, identities: dict[str, str]) -> None:
    for name, expected in identities.items():
        source = Path(name)
        target = directory / "inputs" / name.lstrip("/")
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        require(digest(target) == expected, "source changed during evidence archive: " + name)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--lanes", nargs="+", choices=["source", "program", "aot"], default=["source", "program", "aot"])
    parser.add_argument("--diagnostic-tiers", action="store_true",
                        help="retain actual service execution counters; excluded from performance acceptance")
    parser.add_argument("--coordinated-tiers", action="store_true",
                        help="enable baseline and mid-tier admission for ordinary VJ-only lifecycle diagnostics")
    args = parser.parse_args()
    directory, binary = args.evidence.resolve(), args.binary.resolve()
    directory.mkdir(parents=True, exist_ok=False)
    report: dict[str, JSON] = {"status": "in-progress", "metrics": "unknown", "nodeRatios": "unknown",
                               "nodeComparisons": "not run", "fullReplacementGate": False,
                               "diagnosticTiers": args.diagnostic_tiers,
                               "coordinatedTiers": args.coordinated_tiers, "lanes": {}}
    try:
        require(binary.is_file(), "missing product binary")
        programs = {"express": ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj",
                    "migration": ROOT / "vjblog/migrate.vj", "api": ROOT / "vjblog/api.vj", "worker": ROOT / "vjblog/worker.vj"}
        identities = acquisition_inputs(binary)
        write_json(directory / "identities.json", identities)
        archive_inputs(directory, identities)
        artifact_identities: dict[str, str] = {}
        for lane in args.lanes:
            selected = programs.copy()
            if lane != "source":
                for name, source in programs.items():
                    artifact = directory / "artifacts" / lane / (name + ".vjp")
                    artifact.parent.mkdir(parents=True, exist_ok=True)
                    with Process(directory / "build" / lane / name,
                                 [str(binary), "build", str(source), "--emit", "program", *(["--aot"] if lane == "aot" else []), "-o", str(artifact)],
                                 {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as build:
                        build.finish(120)
                    artifact_identities[str(artifact)] = digest(artifact)
                    write_json(directory / "artifact-identities.json", artifact_identities)
                    selected[name] = artifact
            express = express_contract(binary, selected["express"], directory / lane / "express", lane,
                                       diagnostic_tiers=args.diagnostic_tiers)
            blog = blog_contract(binary, selected, directory / lane / "blog", lane,
                                 diagnostic_tiers=args.diagnostic_tiers,
                                 coordinated_tiers=args.coordinated_tiers)
            if args.diagnostic_tiers:
                entries = {name: directory / lane / name / "tier-observations.json"
                           for name in ["express", "blog/migration", "blog/api", "blog/worker"]}
                if lane == "aot":
                    require(any(strict_json(path.read_bytes())["tiers"]["optimized"]["instructions"] > 0
                                for path in entries.values()), "AOT lane published code without observed package execution")
                report.setdefault("tierEvidence", {})[lane] = {name: {"path": str(path), "sha256": digest(path)}
                                                               for name, path in entries.items()}
            report["lanes"][lane] = {"expressValidatedResponses": express, "blogValidatedResponses": blog, "status": "passed"}
            write_json(directory / "acceptance.json", report)
        final_identities = acquisition_inputs(binary)
        write_json(directory / "identities-final.json", final_identities)
        require(identities == final_identities, "acquisition inputs changed during run")
        require(all(digest(Path(path)) == expected for path, expected in artifact_identities.items()),
                "generated artifact changed during acquisition")
        report["inputStability"] = "verified"
        report["status"] = "passed-scoped"
        report["remaining"] = ["complete workload/error/input equivalence", "active-query cancellation and shutdown races",
                               "full five-tier workload coverage and invalidation", "quantitative acceptance"]
    except Exception as error:
        report["status"] = "failed"
        report["error"] = f"{type(error).__name__}: {error}"
    finally:
        write_json(directory / "acceptance.json", report)
    print(json.dumps(report))
    return 0 if report["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
