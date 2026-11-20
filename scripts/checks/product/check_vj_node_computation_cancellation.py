#!/usr/bin/env python3
"""Replay authenticated raw computation pairs without launching either runtime."""
from __future__ import annotations

import argparse
import base64
from collections import Counter
from pathlib import Path
import re
from typing import Any

from correctness_evidence import Cohort, EvidenceSet, decode, digest, require, verify_input_reference
import check_vj_service_correctness as service

ROOT = Path(__file__).resolve().parents[3]
NODE_PROGRAM = ROOT / "benchmarks/http/nodeComputeCancellationServer.mjs"
REQUIRED = {"cpp.http.request." + name for name in
            ("admitted", "completed", "abort-observed", "aborted")}
LANES = ("source", "program", "aot")
SCENARIOS = ("cancel", "drainAbort", "drainComplete")


def trace_rows(payload: Cohort, prefix: str) -> list[dict[str, Any]]:
    """Reject corrupt lines even when they would not enter the metric filter."""
    raw = payload.bytes(prefix + "trace.jsonl")
    require(raw.endswith(b"\n"), "trace has an incomplete writer tail")
    rows = [decode(line) for line in raw.splitlines() if line.strip()]
    require(bool(rows) and all(isinstance(row, dict) for row in rows), "trace must contain objects")
    return rows


def observe(payload: Cohort, prefix: str, lane: str, scenario: str, owner: str,
            expected_command: list[str], *, isolated_work: bool = False) -> dict[str, Any]:
    """Derive the contract from original output, responses and request events."""
    require(lane in LANES and scenario in SCENARIOS and owner in {"vj", "node"}, "unknown observation scope")
    record = payload.read(prefix + "observation.json")
    command = payload.read(prefix + "command.json")
    exit_record = payload.read(prefix + "exit.json")
    require(command.get("command") == expected_command and type(command.get("pid")) is int and
            command["pid"] > 0, "computation command/process identity differs")
    require(type(exit_record.get("exit")) is int and exit_record["exit"] == 0 and
            type(exit_record.get("expectedExit")) is int and exit_record["expectedExit"] == 0 and
            exit_record.get("forced") is False and exit_record.get("childReaped") is True and
            exit_record.get("processGroupExited") is True and exit_record.get("interrupted") is None and
            exit_record.get("retirementError") is None, "computation retirement is incomplete")
    require(record.get("lane") == lane and record.get("scenario") == scenario and
            type(record.get("limit")) is int and record["limit"] ==
            (10000000 if scenario == "drainComplete" else 1000000000), "computation workload differs")
    limit, pid = record["limit"], command["pid"]
    if owner == "node" and isolated_work:
        raw_stdout = payload.bytes(prefix + "stdout")
        require(raw_stdout.endswith(b"\n"), "Node stdout has an incomplete writer tail")
        rows = [decode(line) for line in raw_stdout.splitlines() if line.startswith(b"{")]
        require(bool(rows) and all(isinstance(row, dict) for row in rows), "Node trace must contain objects")
    else:
        rows = trace_rows(payload, prefix)
    require(all("metric" not in row or isinstance(row["metric"], str) and
                (not row["metric"].startswith("cpp.http.request.") or row["metric"] in REQUIRED)
                for row in rows), "unknown request metric vocabulary")
    events = [row for row in rows if row.get("metric") in REQUIRED]
    require(bool(events) and all(type(row.get("value")) is int and row["value"] > 0 and
            type(row.get("trace_pid")) is int and row["trace_pid"] == pid and
            type(row.get("observed_unix_us")) is int and row["observed_unix_us"] > 0
            for row in events), "foreign or invalid raw request event")
    admissions = [row for row in events if row["metric"].endswith(".admitted")]
    roles = (["ready", "pending", "independent"] if isolated_work else
             ["ready", "finite", "invalid", "pending", "independent"])
    if scenario == "cancel":
        roles.append("afterReset")
    require(len(admissions) == len(roles) and len({row["value"] for row in admissions}) == len(roles),
            "request admission population differs")
    identities = {role: row["value"] for role, row in zip(roles, admissions, strict=True)}
    role_for_id = {identity: role for role, identity in identities.items()}
    require(all(row["value"] in role_for_id for row in events), "request terminal has no admission")
    stamp = record.get("actionStartedUnixUs")
    pending = record.get("admitted")
    require(type(stamp) is int and stamp > 0 and isinstance(pending, dict) and
            service.json_equal(pending, admissions[roles.index("pending")]) and pending["observed_unix_us"] < stamp,
            "pending witness is unbound or late")
    sequences = {}
    for role, identity in identities.items():
        sequence = [row for row in events if row["value"] == identity]
        sequences[role] = sequence
        names = [row["metric"].removeprefix("cpp.http.request.") for row in sequence]
        aborted = role == "pending" and scenario != "drainComplete"
        require(names == (["admitted", "abort-observed", "aborted"] if aborted else ["admitted", "completed"]),
                "request terminal ordering, count or identity differs")
        require(all(a["observed_unix_us"] <= b["observed_unix_us"]
                    for a, b in zip(sequence, sequence[1:])), "request event timestamps reversed")
        if role == "pending":
            require(sequence[-1]["observed_unix_us"] >= stamp, "request terminal precedes action")
            if aborted:
                require(service.json_equal(record.get("aborted"), sequence[-1]) and
                        sequence[1]["observed_unix_us"] >= stamp, "abort is unbound or precedes action")
    positions = {id(row): index for index, row in enumerate(events)}
    sequential = ("ready", "pending") if isolated_work else ("ready", "finite", "invalid", "pending")
    for first, second in zip(sequential, sequential[1:]):
        completed, admitted = sequences[first][-1], sequences[second][0]
        require(positions[id(completed)] < positions[id(admitted)] and
                completed["observed_unix_us"] <= admitted["observed_unix_us"],
                "sequential response did not complete before the next request")
    health = sequences["independent"]
    terminal = sequences["pending"][-1]
    require(positions[id(sequences["pending"][0])] < positions[id(health[0])] and
            positions[id(health[-1])] < positions[id(terminal)] and
            health[-1]["observed_unix_us"] < stamp,
            "independent request did not complete before action while computation was active")
    if scenario == "cancel":
        resumed = sequences["afterReset"][0]
        require(positions[id(terminal)] < positions[id(resumed)] and
                terminal["observed_unix_us"] <= resumed["observed_unix_us"],
                "post-reset request preceded observed cancellation")
    if scenario != "cancel":
        started, closed = record.get("signalStartedUnixUs"), record.get("listenerClosedUnixUs")
        probes = record.get("listenerCloseProbes", [])
        require(type(started) is int and type(closed) is int and 0 < started <= closed and
                pending["observed_unix_us"] < started and health[-1]["observed_unix_us"] < started and
                (stamp == started if scenario == "drainComplete" else stamp >= closed) and
                bool(probes) and service.json_equal(probes[-1], {"outcome": "refused", "observedUnixUs": closed}),
                "shutdown action or listener closure differs")
    stdout = payload.bytes(prefix + "stdout")
    require(payload.bytes(prefix + "stderr") == b"", "computation stderr is not empty")
    lines = stdout.splitlines()
    expected_effects = ([] if isolated_work else [b"work-started:1000", b"work-finished:1000"])
    expected_effects.append(b"work-started:" + str(limit).encode())
    if scenario == "drainComplete":
        expected_effects.append(b"work-finished:" + str(limit).encode())
    require([line for line in lines if line.startswith((b"work-started:", b"work-finished:"))] == expected_effects,
            "computation work effects differ")
    if owner == "node":
        original_rows = [decode(line) for line in lines if line.startswith(b"{")]
        require(service.json_equal(original_rows, rows), "Node trace is not the actual stdout projection")
        seen_events: list[dict[str, Any]] = []
        for line in lines:
            if line.startswith(b"{"):
                seen_events.append(decode(line))
                continue
            if line in expected_effects:
                identity = identities["finite" if line.endswith(b":1000") else "pending"]
                seen = [row.get("metric") for row in seen_events if row.get("value") == identity]
                require("cpp.http.request.admitted" in seen and
                        "cpp.http.request.completed" not in seen and "cpp.http.request.aborted" not in seen,
                        "Node work marker is outside its active request")
                if line == b"work-started:" + str(limit).encode():
                    require(not any(row.get("metric") == "cpp.http.request.admitted" and
                            row.get("value") == identities["independent"] for row in seen_events),
                            "independent request preceded actual computation")
            else:
                require(re.fullmatch(rb"LISTENING [0-9]+", line) is not None,
                        "unexpected Node stdout effect")
    else:
        require(lines == expected_effects, "unexpected VJ stdout effect")
    response_roles = {"ready", "independent"} if isolated_work else {"ready", "finite", "invalid", "independent"}
    if scenario == "cancel":
        response_roles.add("afterReset")
    if scenario == "drainComplete":
        response_roles.add("drained")
    labels = record.get("responses", {})
    require(isinstance(labels, dict) and set(labels) == response_roles and
            len(set(labels.values())) == len(labels), "response evidence roles differ")
    responses = {}
    for role, label in labels.items():
        require(isinstance(label, str) and re.fullmatch(
            r"readiness-[0-9]+" if role == "ready" else r"request-[0-9]+", label) is not None,
            "invalid raw response label")
        raw = payload.read(prefix + label + ".json")
        expected_input = b"1000" if role == "finite" else b"-1" if role == "invalid" else \
                         str(limit).encode() if role == "drained" else b""
        require(raw.get("method") == ("POST" if expected_input else "GET") and
                raw.get("path") == ("/work" if expected_input else "/health") and
                base64.b64decode(raw["inputBase64"], validate=True) == expected_input,
                "computation response input differs")
        expected = 499500 if role == "finite" else {"error": "invalid_limit"} if role == "invalid" else \
                   limit * (limit - 1) // 2 if role == "drained" else {"status": "ok"}
        response = service.Response(label, raw["status"], raw["headers"], base64.b64decode(raw["bodyBase64"], validate=True))
        try:
            body = service.validate_response(response, 400 if role == "invalid" else 200,
                        lambda value, expected=expected: service.json_equal(value, expected),
                        required_headers={"content-type":"application/json; charset=utf-8",
                                          "content-length":str(len(response.body))})
        except service.CheckFailure as error:
            raise ValueError(str(error)) from error
        responses[role] = {"status": response.status, "body": body, "contentType": "application/json; charset=utf-8"}
    return {"events": [{"metric": row["metric"], "request": role_for_id[row["value"]]} for row in events],
            "observedIds": identities, "responses": responses}


def runtime_inputs(evidence: EvidenceSet, payload: Cohort) -> dict[str, Path]:
    """Require exact current executables, fixture and Linux instruction set."""
    inputs, identities = payload.read("runtime-inputs.json"), payload.read("identities.json")
    require(set(inputs) == {"vj", "node", "nodeProgram"}, "paired runtime input vocabulary differs")
    paths = {}
    for name, row in inputs.items():
        path = Path(row["path"])
        require(path.is_absolute() and path.resolve(strict=True) == path and
                identities.get(str(path)) == row["sha256"] and digest(path) == row["sha256"],
                "paired runtime input identity differs")
        evidence.track(path, row["sha256"])
        paths[name] = path
    require(paths["vj"] == evidence.binary and paths["nodeProgram"] == NODE_PROGRAM,
            "paired computation executable or application differs")
    if evidence.target.startswith("x86_64-linux."):
        expected = ("elf", 62)
    elif evidence.target.startswith("aarch64-linux."):
        expected = ("elf", 183)
    elif evidence.target.startswith("x86_64-macos."):
        expected = ("macho", 0x01000007)
    elif evidence.target.startswith("aarch64-macos."):
        expected = ("macho", 0x0100000C)
    else:
        raise ValueError("paired computation requires a supported isolated target triple")
    for name in ("vj", "node"):
        with paths[name].open("rb") as stream:
            header = stream.read(20)
        if expected[0] == "elf":
            valid = (len(header) == 20 and header[:6] == b"\x7fELF\x02\x01" and
                     int.from_bytes(header[18:20], "little") == expected[1])
        else:
            valid = (len(header) == 20 and header[:4] == b"\xcf\xfa\xed\xfe" and
                     int.from_bytes(header[4:8], "little") == expected[1])
        require(valid, "paired executable instruction set differs")
    return paths


def verify_computation(evidence: EvidenceSet, payload: Cohort) -> dict[str, Any]:
    """Use raw witnesses rather than summary booleans to admit all nine pairs."""
    acquired = payload.read("acceptance.json")
    require(acquired.get("schema") == "vj.raw-computation-pairs/v1" and
            acquired.get("status") == "acquired-raw-pairs", "raw computation acquisition is required")
    verify_input_reference(evidence, payload, payload.read("inputs.json"))
    runtimes = runtime_inputs(evidence, payload)
    pairs = {}
    comparison = {name: True for name in ("metricVocabularyEqual", "terminalCountsEqual",
                                         "terminalIdentitiesEqual", "terminalOrderingEqual", "responsesEqual")}
    from check_vj_http_computation_cancellation import verify_observation
    for lane in LANES:
        for scenario in SCENARIOS:
            one = {}
            for owner in ("vj", "node"):
                prefix = lane + "/" + scenario + "/" + owner + "/"
                record, command = payload.read(prefix + "observation.json"), payload.read(prefix + "command.json")
                if owner == "vj":
                    verified = verify_observation(payload.root / prefix, record, shared_requests=True)
                    require(all(service.json_equal(record.get(key), value) for key, value in verified.items()),
                            "VJ paired tier/lifetime replay differs")
                    arguments = command.get("command", [])
                    require(len(arguments) == 5 and arguments[:3] == [str(evidence.binary), "run", "--env-file"],
                            "VJ paired command differs")
                    expected_command = [str(evidence.binary), "run", "--env-file", arguments[3], record["program"]]
                    evidence.track(Path(record["program"]), record["programSha256"])
                else:
                    expected_command = [str(runtimes["node"]), str(runtimes["nodeProgram"])]
                one[owner] = observe(payload, prefix, lane, scenario, owner, expected_command)
            left, right = one["vj"], one["node"]
            comparison["metricVocabularyEqual"] &= {row["metric"] for row in left["events"]} == {row["metric"] for row in right["events"]}
            comparison["terminalCountsEqual"] &= Counter(row["metric"] for row in left["events"] if row["metric"].endswith((".completed", ".aborted"))) == Counter(row["metric"] for row in right["events"] if row["metric"].endswith((".completed", ".aborted")))
            comparison["terminalIdentitiesEqual"] &= {row["request"] for row in left["events"] if row["metric"].endswith((".completed", ".aborted"))} == {row["request"] for row in right["events"] if row["metric"].endswith((".completed", ".aborted"))}
            comparison["terminalOrderingEqual"] &= left["events"] == right["events"]
            comparison["responsesEqual"] &= service.json_equal(left["responses"], right["responses"])
            pairs[lane + "/" + scenario] = one
    require(all(comparison.values()), "observed computation request, response or lifecycle differs")
    return {"comparison": comparison, "pairs": pairs, "validatedScenarios": len(pairs),
            "validatedRuntimeRequests": {owner: sum(len(pair[owner]["responses"]) for pair in pairs.values())
                                         for owner in ("vj", "node")}}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    evidence = EvidenceSet(args.manifest, args.binary, args.target)
    result = verify_computation(evidence, evidence.cohort("paired-computation"))
    evidence.publish(args.output, {"status": "passed-raw-computation-equivalence",
                     "fullReplacementGate": False, "nodeComparisons": "retained correctness evidence replay only",
                     "performance": "unknown", **result})
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
