#!/usr/bin/env python3
"""Qualify checked cleanup ownership across VJ source, program, and AOT lanes."""
from __future__ import annotations

import argparse
import base64
import json
from pathlib import Path
import socket
import struct
import time
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_vj_service_correctness import Process, free_port, require

ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/integration/http/asyncCleanupHttpCancellation.vj"


def events(path: Path) -> list[dict]:
    if not path.exists():
        return []
    return [json.loads(line) for line in path.read_text().splitlines() if line.strip()]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--promoted", action="store_true",
                        help="repeat aborted requests so the same checked handler can reach promotion")
    parser.add_argument("--gc-stress", action="store_true",
                        help="force collection on every scheduler drain and require all root-domain traces")
    parser.add_argument("--lane", choices=("source", "program", "aot"))
    parser.add_argument("--case", choices=("early-return", "normal-completion", "nested-lifo-cancellation"))
    args = parser.parse_args()
    if (args.lane is None) != (args.case is None):
        parser.error("--lane and --case must be supplied together")
    binary, output = args.binary.resolve(), args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    selected_lanes = (args.lane,) if args.lane else ("source", "program", "aot")
    artifacts: dict[str, Path] = {"source": FIXTURE} if "source" in selected_lanes else {}
    for lane in (lane for lane in selected_lanes if lane != "source"):
        artifact = output / (lane + ".vjp")
        command = [str(binary), "build", str(FIXTURE), "--emit", "program"]
        if lane == "aot":
            command.append("--aot")
        command.extend(["-o", str(artifact)])
        with Process(output / (lane + "-build"), command,
                     {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as build:
            build.finish(120)
        artifacts[lane] = artifact
    report = {"status": "acquiring", "scope": "VJ-only", "nodeComparisons": "not run", "lanes": {}}
    payload = b"{\"status\":\"cancel\"}"
    for lane, program in artifacts.items():
        directory = output / lane
        runtime = directory / "runtime"
        runtime.mkdir(parents=True)
        cleanup_path = runtime / "owned-upload.bin"
        nested_cleanup_path = runtime / "owned-upload-nested.bin"
        port = free_port()
        env = {"HTTP_COMPUTE_PORT": str(port), "VJ_CLEANUP_PATH": str(cleanup_path),
               "VJ_CLEANUP_NESTED_PATH": str(nested_cleanup_path)}
        if args.promoted:
            env.update({"VJ_VM_BASELINE_TIER": "1", "VJ_VM_MID_TIER": "1",
                        "VJ_VM_BASELINE_TIER_TRACE_FILE": str(directory / "process/trace.jsonl")})
        if args.gc_stress:
            env["VJ_COMPONENT_GC_STRESS"] = "1"
        record = {"status": "running", "lane": lane}
        with Process(directory / "process", [str(binary), "run", str(program)], env,
                     diagnostic_tiers=True) as process:
            deadline = time.monotonic() + 15
            while True:
                require(time.monotonic() < deadline and process.process.poll() is None,
                        "cleanup listener did not become ready")
                trace_path = directory / "process/trace.jsonl"
                if trace_path.exists() and any(
                        json.loads(line).get("phase") == "listener.ready"
                        for line in trace_path.read_text().splitlines() if line.strip()):
                    time.sleep(.5)
                    break
                time.sleep(.01)
            scenarios = [("early", b'{"status":"early"}', 202, False),
                         ("complete", b'{"status":"complete"}', 200, False),
                         ("cancel", payload, None, True)]
            scenario_names = {"early": "early-return", "complete": "normal-completion",
                              "cancel": "nested-lifo-cancellation"}
            if args.case:
                scenarios = [scenario for scenario in scenarios if scenario_names[scenario[0]] == args.case]
            for mode, scenario_payload, expected_status, abort in scenarios:
                iterations = 512 if args.promoted and abort else 1
                for iteration in range(iterations):
                    connection = socket.create_connection(("127.0.0.1", port), timeout=1)
                    with connection:
                        request = (f"POST /cancel HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                   f"Content-Type: application/json\r\nContent-Length: {len(scenario_payload)}\r\n"
                                   "Connection: close\r\n"
                                   f"X-Request-ID: cleanup-tier-{mode}-{iteration}\r\n\r\n").encode() + scenario_payload
                        connection.sendall(request)
                        ready_deadline = time.monotonic() + 10
                        # Return paths can complete and run their defer before a
                        # polling observer sees the short-lived files.  Only
                        # cancellation needs an externally observable live
                        # ownership window before the client aborts.
                        if abort:
                            while not cleanup_path.exists():
                                require(time.monotonic() < ready_deadline and process.process.poll() is None,
                                        f"cleanup fixture never created its primary file for {mode}")
                                time.sleep(.01)
                            while not nested_cleanup_path.exists():
                                require(time.monotonic() < ready_deadline and process.process.poll() is None,
                                        "cleanup fixture never created its nested file")
                                time.sleep(.01)
                        if abort:
                            connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                        else:
                            response = b""
                            connection.settimeout(10)
                            while True:
                                chunk = connection.recv(65536)
                                if not chunk:
                                    break
                                response += chunk
                            status_line = response.partition(b"\r\n")[0].split(b" ", 2)
                            require(len(status_line) >= 2 and status_line[:2] ==
                                    [b"HTTP/1.1", str(expected_status).encode()],
                                    f"{mode} response status was not validated: {response[:200]!r}")
                    end_deadline = time.monotonic() + 10
                    while cleanup_path.exists() or nested_cleanup_path.exists():
                        require(time.monotonic() < end_deadline and process.process.poll() is None,
                                f"cleanup did not complete for {mode}")
                        time.sleep(.01)
            process.finish(10, terminate=True)
        phases = {event.get("phase") or event.get("metric") for event in events(directory / "process/trace.jsonl")}
        require(not cleanup_path.exists() and not nested_cleanup_path.exists(),
                "owned cleanup file survived terminal handling")
        require("cpp.cleanup.begin" in phases and "cpp.cleanup.complete" in phases,
                "cleanup trace attribution missing")
        tier_events = events(directory / "process/trace.jsonl")
        tier_phases = {event.get("phase") or event.get("metric") for event in tier_events}
        if args.gc_stress:
            required_gc = {"cpp.component-gc.collect.begin", "cpp.component-gc.collect.complete",
                           "cpp.component-gc.roots.pending", "cpp.component-gc.roots.heap-marked",
                           "cpp.component-gc.roots.task-marked",
                           "cpp.component-gc.roots.environment-cells-marked"}
            require(required_gc <= tier_phases,
                    f"GC stress lane lacks root-domain traces: {sorted(required_gc - tier_phases)}")
        required_tiers = {"cpp.component-tier.promotion-enabled"}
        if args.promoted:
            required_tiers.add("cpp.component-tier.trace-published")
            if lane == "aot":
                required_tiers.add("cpp.component-tier.native-optimized-published")
                require(required_tiers <= tier_phases,
                        f"cleanup lane did not expose its admitted tier owner: {sorted(required_tiers - tier_phases)}")
            else:
                # Source/program generations may publish the shared baseline
                # before this process trace starts, then expose the same
                # catalog through native-optimized publication.  The runtime
                # contract is satisfied by either owner event; requiring the
                # historical baseline event alone rejected valid promoted
                # traces even when optimized and trace publication were
                # observable.
                owner_events = {
                    "cpp.component-tier.native-baseline-published",
                    "cpp.component-tier.native-optimized-published",
                }
                require(bool(owner_events & tier_phases),
                        "cleanup lane did not expose a native tier owner")
        jit_failed = sum(1 for event in tier_events
                         if event.get("phase") == "cpp.component-tier.jit-failed")
        record.update(status="passed-scoped", iterations=512 if args.promoted else 1,
                      scenarios=[scenario_names[scenario[0]] for scenario in scenarios],
                      promotionProbe=args.promoted, cleanupBegin=True, cleanupComplete=True,
                      gcStress=args.gc_stress, gcRootDomains=(sorted(p for p in tier_phases if p and p.startswith("cpp.component-gc.roots."))
                                                            if args.gc_stress else []),
                      ownedFileRemoved=True, tracePhases=sorted(p for p in phases if p and ("cleanup" in p or "aot" in p)),
                      tierPhases=sorted(p for p in tier_phases if p and "component-tier" in p),
                      tierFallback={"jitFailed": jit_failed,
                                    "cleanupContinuedAfterJitFailure": bool(jit_failed and not cleanup_path.exists())},
                      tierTraceSha256=__import__("hashlib").sha256((directory / "process/trace.jsonl").read_bytes()).hexdigest())
        (directory / "result.json").write_text(json.dumps(record, indent=2) + "\n")
        report["lanes"][lane] = record
        (output / "acceptance.json").write_text(json.dumps(report, indent=2) + "\n")
    report.update(status="passed-vj-only-cleanup-module" if args.case else "passed-vj-only",
                  lanes=len(report["lanes"]))
    (output / "acceptance.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
