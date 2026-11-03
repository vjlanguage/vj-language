#!/usr/bin/env python3
"""Acquire first-invocation tier reachability, never performance scores."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
from typing import Any

import check_vj_source_package_authority as acquisition_support
from check_vj_source_package_authority import digest, write_json


def verify_observations(profile: dict[str, Any], events: list[dict[str, Any]],
                        target: str, lane: str) -> dict[str, Any]:
    """Bind executed work to one physical target and require lane admission."""
    if (profile.get("schema") not in {
            "vj-component-cost/v9", "vj-component-cost/v15",
            "vj-component-cost/v16", "vj-component-cost/v17", "vj-component-cost/v18",
            "vj-component-cost/v19", "vj-component-cost/v20", "vj-component-cost/v21",
        } or
            profile.get("borrowedCountersOverlapRootedBudget") is not True):
        raise ValueError("unexpected promotion profile schema")
    phases = [event.get("phase", "") for event in events]
    phase_set = set(phases)
    source_phases = {"source.parse", "cpp.checked-program-lowering"}
    package_phases = {"artifact.file-read.digest", "artifact.load"}
    # Optimized publication is a shared tier event.  Source and checked
    # program lanes legitimately publish the same optimized catalog after
    # feedback; only artifact decoding/runtime admission identifies AOT.
    aot_phases = {"artifact.native-image-decode", "cpp.component-runtime.aot"}
    if lane == "source":
        # Source compilation may read/authenticate stdlib semantic-pack files;
        # artifact.file-read.digest alone does not mean the entry came from a
        # checked program. artifact.load is the runtime admission boundary.
        admitted = source_phases <= phase_set and not phase_set & aot_phases and "artifact.load" not in phase_set
    elif lane in {"program", "aot"}:
        admitted = (not phase_set & source_phases and package_phases <= phase_set
                    and (aot_phases <= phase_set if lane == "aot" else not phase_set & aot_phases))
    else:
        raise ValueError("unknown acquisition lane")
    functions = profile["functions"]
    ids = [function["id"] for function in functions]
    if any(type(i) is not int or i < 0 for i in ids) or len(set(ids)) != len(ids):
        raise ValueError("malformed physical function identities")
    entry = profile["entryFunction"]
    if type(entry) is not int or entry not in ids:
        raise ValueError("profile lacks admitted entry identity")
    matches = [function for function in functions
               if bytes.fromhex(function["nameHex"]).decode() == target
               and (target != "main" or function["id"] == entry)]
    if len(matches) != 1:
        raise ValueError("target function identity is ambiguous or absent")
    function = matches[0]
    execution = profile["execution"]
    runs = execution["nativeRunsByFunction"].get(str(function["id"]), 0)
    native = execution["nativeInstructionsByFunction"].get(str(function["id"]), 0)
    attempts = function["rootedTierAttempts"]
    instructions = function["rootedTierInstructions"]
    borrowed_attempts = function["borrowedTierAttempts"]
    borrowed_instructions = function["borrowedTierInstructions"]
    trace = function["nativeTraceInstructions"]
    trace_attempts = function["nativeTraceAttempts"]
    trace_exits = function["nativeTraceExits"]
    total_trace = execution["nativeTraceCompletedInstructions"]
    total_attempts = execution["nativeTraceAttempts"]
    total_exits = execution["nativeTraceExits"]
    orphan_exits = execution["nativeTraceOrphanExits"]
    orphan_completions = execution["nativeTraceOrphanCompletions"]
    if (not isinstance(attempts, list) or not isinstance(instructions, list)
            or len(attempts) != 3 or len(instructions) != 3
            or not isinstance(borrowed_attempts, list) or len(borrowed_attempts) != 3
            or not isinstance(borrowed_instructions, list) or len(borrowed_instructions) != 3
            or any(type(value) is not int or value < 0 or value > (1 << 64) - 1
                   for value in [runs, native, trace, trace_attempts, trace_exits,
                                 total_trace, total_attempts, total_exits, orphan_exits, orphan_completions,
                                 *attempts, *instructions, *borrowed_attempts, *borrowed_instructions])):
        raise ValueError("malformed target execution counters")
    if any(work and not attempt for work, attempt in zip(instructions + borrowed_instructions, attempts + borrowed_attempts)):
        raise ValueError("target work lacks an acquired entry")
    if sum(instructions) > native:
        raise ValueError("rooted catalog work exceeds target native instructions")
    rooted_runs, rooted_native = runs, native
    runs += sum(borrowed_attempts)
    native += sum(borrowed_instructions)
    jit_attempts = attempts[1] + borrowed_attempts[1]
    jit_instructions = instructions[1] + borrowed_instructions[1]
    # Borrowed trace instructions are charged to the caller's budget, but
    # attributed to the callee's trace row. Compare like-for-like trace
    # counters rather than the callee's independent native budget.
    if (trace > total_trace or trace_attempts > total_attempts or trace_exits > total_exits
            or trace_exits > trace_attempts or total_exits > total_attempts
            or (trace and not trace_attempts) or (total_trace and not total_attempts)
            or orphan_exits or orphan_completions):
        raise ValueError("inconsistent trace attribution")
    enabled = phases.index("cpp.component-tier.promotion-enabled") if "cpp.component-tier.promotion-enabled" in phases else -1
    initialized = phases.index("cpp.initializers.complete") if "cpp.initializers.complete" in phases else -1
    jit_published = "cpp.component-tier.jit-published" in phase_set
    native_optimized_published = "cpp.component-tier.native-optimized-published" in phase_set
    optimized_published = jit_published or native_optimized_published
    case = {"targetFunction": function["id"], "targetNativeRuns": runs,
            "targetNativeInstructions": native, "targetRootedNativeRuns": rooted_runs,
            "targetRootedNativeInstructions": rooted_native,
            "targetBorrowedAttempts": borrowed_attempts, "targetBorrowedInstructions": borrowed_instructions,
            "targetJitAttempts": jit_attempts, "targetJitInstructions": jit_instructions, "targetTraceInstructions": trace,
            "laneAdmissionValid": bool(admitted), "enabledAfterInitialization": 0 <= initialized < enabled,
            "jitPublished": jit_published,
            "nativeOptimizedPublished": native_optimized_published,
            "optimizedPublished": optimized_published,
            "tracePublished": "cpp.component-tier.trace-published" in phase_set}
    jit_executed = jit_attempts > 0 and jit_instructions > 0
    # A long synchronous backedge can publish and enter trace before a JIT
    # invocation is observed.  That is a valid coordinated path when the
    # checked baseline ran, the trace threshold was crossed, and publication
    # was recorded.  Do not infer it from a large counter or a fixture name.
    trace_dominated = (rooted_runs > 0 and rooted_native > 0 and trace > 0
                       and "cpp.component-tier.trace-published" in phase_set
                       and "cpp.component-tier.trace-backedge-threshold" in phase_set
                       and ((lane == "aot" and native_optimized_published)
                            or (lane != "aot" and not optimized_published)))
    case["executionValid"] = (admitted and (not sum(instructions) or rooted_runs > 0) and runs > 0 and native > 0
                              and (jit_executed or trace_dominated)
                              and trace > 0
                              and case["enabledAfterInitialization"] and (optimized_published or trace_dominated)
                              and case["tracePublished"])
    return case


def acquire(binary: Path, evidence: Path) -> dict[str, Any]:
    evidence.mkdir(parents=True, exist_ok=False)
    producer = {"path": str(binary), "sha256": digest(binary)}
    report: dict[str, Any] = {"status": "running", "producer": producer, "cases": {},
                              "commands": [], "errors": [], "performance": "unknown", "nodeComparisons": "not run"}
    write_json(evidence / "producer.json", producer)
    (evidence / "gate-source.py").write_bytes(Path(__file__).read_bytes())
    helper = Path(acquisition_support.__file__).resolve()
    (evidence / helper.name).write_bytes(helper.read_bytes())
    write_json(evidence / "gate-identities.json", {"gate-source.py": digest(Path(__file__)), helper.name: digest(helper)})
    write_json(evidence / "acquisition-state.json", report)

    def command(label: str, args: list[str], controls: dict[str, str] | None = None) -> subprocess.CompletedProcess[bytes]:
        env = {k: v for k, v in os.environ.items() if not k.startswith("VJ_")}
        env.update(controls or {})
        record: dict[str, Any] = {"label": label, "command": [str(binary), *args],
                                  "controls": controls or {}, "status": "running", "exit": None,
                                  "inputs": {arg: digest(Path(arg)) for arg in args if Path(arg).is_file()}}
        report["commands"].append(record)
        write_json(evidence / (label + ".json"), record)
        write_json(evidence / "acquisition-state.json", report)
        try:
            result = subprocess.run(record["command"], env=env, capture_output=True, timeout=120, check=False)
        except subprocess.TimeoutExpired as error:
            (evidence / (label + ".stdout")).write_bytes(error.stdout or b"")
            (evidence / (label + ".stderr")).write_bytes(error.stderr or b"")
            record["status"] = "timeout"
            write_json(evidence / (label + ".json"), record)
            raise RuntimeError(label + ": command timed out") from error
        except OSError as error:
            record.update(status="launch-failed", error=str(error))
            write_json(evidence / (label + ".json"), record)
            raise
        (evidence / (label + ".stdout")).write_bytes(result.stdout)
        (evidence / (label + ".stderr")).write_bytes(result.stderr)
        record.update(status="completed", exit=result.returncode)
        write_json(evidence / (label + ".json"), record)
        return result

    fixtures = {
        # A dynamic recursive callee retains a real call boundary after whole-program
        # optimization; the earlier flat leaf is legitimately inlined by AOT.
        "helper": ("step", 'func step(value: int, remaining: int) -> int { '
                   'if remaining == 0 { return value + 1; } '
                   'return step(value, remaining - 1); }\n',
                   'value = step(value, value % 8);', 200000),
        "root-loop": ("main", '', 'value = value + 1;', 2000000),
    }
    for fixture in fixtures:
        for lane in ("source", "program", "aot"):
            report["cases"][fixture + "-" + lane] = None
    try:
        for fixture, (target, declaration, body, count) in fixtures.items():
            source = evidence / (fixture + ".vj")
            source.write_text('import io from "std.io";\n' + declaration +
                              f'func main() -> void {{ mut value = 0; while value < {count} {{ {body} }} '
                              f'if value == {count} {{ io.print("valid"); }} else {{ io.print("invalid"); }} }}\n', encoding="utf-8")
            for lane in ("source", "program", "aot"):
                label = fixture + "-" + lane
                entry = source
                if lane != "source":
                    entry = evidence / (label + ".vjp")
                    args = ["build", "--no-env", str(source), "-o", str(entry)]
                    if lane == "aot":
                        args.append("--aot")
                    if command("build-" + label, args).returncode != 0:
                        raise RuntimeError(label + ": artifact production failed")
                trace = evidence / (label + ".trace.jsonl")
                cost = evidence / (label + ".cost.json")
                result = command(label, ["run", "--no-env", str(entry)],
                                 {"VJ_STARTUP_TRACE_FILE": str(trace), "VJ_COMPONENT_COST_PROFILE_FILE": str(cost)})
                case: dict[str, Any] = {"outputValid": result.returncode == 0 and result.stdout == b"valid\n" and result.stderr == b"",
                                       "sourceSha256": digest(source), "entrySha256": digest(entry)}
                if result.returncode == 0 and trace.is_file() and cost.is_file():
                    events = [json.loads(line) for line in trace.read_text().splitlines()]
                    profile = json.loads(cost.read_text())
                    case.update(verify_observations(profile, events, target, lane))
                    case["passed"] = case["outputValid"] and case["executionValid"]
                else:
                    case["passed"] = False
                report["cases"][label] = case
    except Exception as error:
        report["errors"].append(f"{type(error).__name__}: {error}")
    try:
        if digest(binary) != producer["sha256"]:
            report["errors"].append("producer changed during acquisition")
    except OSError as error:
        report["errors"].append(f"producer unavailable: {error}")
    report["status"] = "passed-scoped" if not report["errors"] and all(case and case["passed"] is True for case in report["cases"].values()) else "failed"
    write_json(evidence / "acceptance.json", report)
    write_json(evidence / "acquisition-state.json", report)
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    report = acquire(args.binary.resolve(strict=True), args.evidence.resolve())
    print(json.dumps({"status": report["status"], "cases": report["cases"], "errors": report["errors"]}))
    return 0 if report["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
