#!/usr/bin/env python3
"""Acquire paired ordinary telemetry workloads with compressed replay records."""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import socket
import subprocess
import threading
import time

from qualify_telemetry_product import digest, request, retire, source_pins, validate
from analyze_telemetry_sample import main_thread_tree

cancelled = False


def cancel(_signum: int, _frame: object) -> None:
    global cancelled
    cancelled = True


class OwnedProcess:
    """Own a process group and bounded, continuously drained diagnostic logs."""

    def __init__(self, command: list[str], environment: dict[str, str], output: Path, name: str):
        self.logs: dict[str, dict] = {}
        self.files = []
        self.readers = []
        self.child = None
        self.command = command
        try:
            self.child = subprocess.Popen(command, env=environment, stdin=subprocess.DEVNULL,
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                          start_new_session=True)
            for kind, pipe in [("stdout", self.child.stdout), ("stderr", self.child.stderr)]:
                target = (output / f"{name}.{kind}.log").open("wb")
                self.files.append(target)
                reader = threading.Thread(target=self.drain, args=(kind, pipe, target), daemon=True)
                self.readers.append(reader)
                reader.start()
        except BaseException:
            self.close()
            raise

    def drain(self, kind: str, pipe, target) -> None:
        kept = omitted = 0
        try:
            while data := pipe.read(65536):
                retained = data[:max(0, 262144 - kept)]
                target.write(retained)
                kept += len(retained)
                omitted += len(data) - len(retained)
            target.flush()
            self.logs[kind] = {"retainedBytes": kept, "omittedBytes": omitted}
        except Exception as error:
            self.logs[kind] = {"failure": repr(error)}
        finally:
            pipe.close()

    def close(self) -> dict:
        result = retire(self.child) if self.child else {"groupRetired": True}
        for reader in self.readers:
            if reader.ident is not None:
                reader.join(timeout=5)
        result["logs"] = dict(self.logs)
        result["logReadersRetired"] = not any(reader.is_alive() for reader in self.readers)
        for target in self.files:
            target.close()
        return result


def publish(path: Path, value: dict) -> None:
    temporary = path.with_suffix(path.suffix + ".pending")
    temporary.write_text(json.dumps(value, indent=2) + "\n")
    temporary.replace(path)


def run_lane(repo: Path, output: Path, command: list[str], node: str, observer: str,
             contract: dict, duration_ms: int, concurrency: int, sample_seconds: int = 0,
             diagnostic: bool = False) -> dict:
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    environment = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"), "HOME": os.environ["HOME"],
                   "LANG": "C", "LC_ALL": "C", "BENCHMARK_PORT": str(port)}
    for name in ("VJ_COMPONENT_COST_PROFILE_FILE", "VJ_COMPONENT_COST_SAMPLE_PERIOD"):
        if os.environ.get(name):
            environment[name] = os.environ[name]
    row = {"command": command, "environment": environment, "failure": None,
           "qualification": [], "serverRetirement": None, "clientRetirement": None,
           "sampleSeconds": sample_seconds, "samplerRetirement": None,
           "performanceScoresExcluded": sample_seconds > 0 or diagnostic}
    server = client = sampler = None
    started = time.monotonic_ns()
    try:
        server = OwnedProcess(command, environment, output, "server")
        deadline = time.monotonic() + 30
        while True:
            if cancelled:
                raise RuntimeError("Acquisition cancelled")
            if server.child.poll() is not None:
                raise RuntimeError("Server exited before readiness")
            try:
                health = request(port, contract["cases"][0])
                row["firstHealth"] = health
                row["firstValidHealthMs"] = (time.monotonic_ns() - started) / 1e6
                validate(health, contract["cases"][0], contract["headers"])
                break
            except (OSError, ConnectionError):
                if time.monotonic() >= deadline:
                    raise TimeoutError("Server readiness deadline")
                time.sleep(.005)
        business = contract["cases"][1]
        response = request(port, business)
        row["firstBusiness"] = response
        row["firstValidBusinessMs"] = (time.monotonic_ns() - started) / 1e6
        validate(response, business, contract["headers"])
        ownership = subprocess.run(["/usr/sbin/lsof", "-nP", "-a", "-p", str(server.child.pid),
                                    f"-iTCP:{port}", "-sTCP:LISTEN", "-Fp"],
                                   capture_output=True, text=True, timeout=10)
        row["listenerOwnership"] = {"exit": ownership.returncode, "stdout": ownership.stdout,
                                    "stderr": ownership.stderr}
        if ownership.returncode != 0 or f"p{server.child.pid}" not in ownership.stdout.splitlines():
            raise RuntimeError("Readiness listener ownership unproved")
        for case in contract["cases"]:
            if cancelled:
                raise RuntimeError("Acquisition cancelled")
            result = {"request": case, "response": request(port, case)}
            row["qualification"].append(result)
            validate(result["response"], case, contract["headers"])
        client_command = [node, str(repo / "scripts/benchmarks/telemetry_load_client.mjs"),
                          str(output), str(port), str(server.child.pid), observer,
                          str(duration_ms), str(concurrency)]
        row["clientCommand"] = client_command
        client = OwnedProcess(client_command, environment, output, "client")
        sample_at = time.monotonic() + 2
        sampler_deadline = None
        sample_completion = None
        deadline = time.monotonic() + duration_ms / 1000 + 30
        while client.child.poll() is None:
            if cancelled:
                raise RuntimeError("Acquisition cancelled")
            if time.monotonic() > deadline:
                raise TimeoutError("Client process deadline")
            if sample_seconds and sampler is None and time.monotonic() >= sample_at:
                if server.child.poll() is not None:
                    raise RuntimeError("Owned server exited before sampling")
                row["sampleCommand"] = ["/usr/bin/sample", str(server.child.pid),
                                        str(sample_seconds), "1", "-mayDie", "-file", str(output / "sample.txt")]
                row["sampleIntervalBefore"] = json.loads(subprocess.check_output(
                    [observer, str(server.child.pid)], text=True, timeout=10))
                sampler = OwnedProcess(row["sampleCommand"], environment, output, "sampler")
                sampler_deadline = time.monotonic() + sample_seconds + 20
            if sampler and sampler.child.poll() is None and time.monotonic() > sampler_deadline:
                raise TimeoutError("Sampler process deadline")
            if sampler and sampler.child.poll() is not None and sample_completion is None:
                sample_completion = json.loads(subprocess.check_output(
                    [observer, str(server.child.pid)], text=True, timeout=10))
            time.sleep(.02)
        if client.child.returncode != 0:
            raise RuntimeError("Load client failed")
        row["load"] = json.loads((output / "client-summary.json").read_text())
        if row["load"]["failure"]:
            raise RuntimeError("Client summary reports acquisition failure")
        if sample_seconds:
            if sampler is None:
                raise RuntimeError("Load completed before sampler admission")
            while sampler.child.poll() is None:
                if cancelled:
                    raise RuntimeError("Acquisition cancelled")
                if time.monotonic() > sampler_deadline:
                    raise TimeoutError("Sampler process deadline")
                time.sleep(.02)
            if sampler.child.returncode != 0:
                raise RuntimeError("Sampler process failed")
            if sample_completion is None:
                sample_completion = json.loads(subprocess.check_output(
                    [observer, str(server.child.pid)], text=True, timeout=10))
            row["sampleIntervalAfter"] = sample_completion
            before = row["sampleIntervalBefore"]
            after = row["sampleIntervalAfter"]
            resources = row["load"]["processResources"]
            raw_start, raw_end = resources["start"]["raw"], resources["end"]["raw"]
            if any(snapshot["pid"] != server.child.pid or
                   snapshot["processStartTicks"] != raw_start["processStartTicks"]
                   for snapshot in [before, after]) or not (
                    int(raw_start["snapshotEndTicks"]) <= int(before["snapshotBeginTicks"]) <=
                    int(before["snapshotEndTicks"]) <= int(after["snapshotBeginTicks"]) <=
                    int(after["snapshotEndTicks"]) <= int(raw_end["snapshotBeginTicks"])):
                raise RuntimeError("Sampling interval not contained in authenticated load window")
            row["sampleIntervalContainedInLoad"] = True
            path = output / "sample.txt"
            encoded = path.read_bytes()
            pending = output / "sample.txt.gz.pending"
            with gzip.open(pending, "wb") as stream:
                stream.write(encoded)
            with gzip.open(pending, "rb") as stream:
                if stream.read() != encoded:
                    raise RuntimeError("Sample compression verification failed")
            archive = output / "sample.txt.gz"
            pending.replace(archive)
            row["sampleCustody"] = {"originalSha256": hashlib.sha256(encoded).hexdigest(),
                                    "originalBytes": len(encoded), "archiveSha256": digest(archive),
                                    "archiveBytes": archive.stat().st_size}
            path.unlink()
            row["sampleMainThreadObservations"] = main_thread_tree(encoded.decode("utf-8"))["count"]
            row["sampleMinimumObservations"] = sample_seconds * 100
            if row["sampleMainThreadObservations"] < row["sampleMinimumObservations"]:
                raise RuntimeError("Insufficient main-thread sampling observations")
    except Exception as error:
        row["failure"] = f"{type(error).__name__}: {error}"
    finally:
        if sampler:
            try:
                row["samplerRetirement"] = sampler.close()
            except Exception as error:
                row["failure"] = row["failure"] or f"Sampler cleanup failed: {error}"
                row["samplerRetirement"] = {"retirementFailure": repr(error), "groupRetired": False,
                                            "logReadersRetired": False, "logs": {}}
        if client:
            try:
                row["clientRetirement"] = client.close()
            except Exception as error:
                row["failure"] = row["failure"] or f"Client cleanup failed: {error}"
                row["clientRetirement"] = {"retirementFailure": repr(error), "groupRetired": False,
                                           "logReadersRetired": False, "logs": {}}
        if server:
            try:
                row["serverRetirement"] = server.close()
            except Exception as error:
                row["failure"] = row["failure"] or f"Server cleanup failed: {error}"
                row["serverRetirement"] = {"retirementFailure": repr(error), "groupRetired": False,
                                           "logReadersRetired": False, "logs": {}}
        for receipt in [row["samplerRetirement"], row["clientRetirement"], row["serverRetirement"]]:
            if receipt and (receipt.get("exitCode") != 0 or receipt.get("forced") or
                            not receipt["groupRetired"] or not receipt["logReadersRetired"] or
                            any(v.get("failure") or v.get("omittedBytes", 0) for v in receipt["logs"].values())):
                row["failure"] = row["failure"] or "Process/log retirement failed"
        encoded = json.dumps(row).encode()
        with gzip.open(output / "lane.json.gz", "wb") as stream:
            stream.write(encoded)
        with gzip.open(output / "lane.json.gz", "rb") as stream:
            if stream.read() != encoded:
                raise RuntimeError("Lane record compression verification failed")
    return row


def main() -> int:
    signal.signal(signal.SIGINT, cancel)
    signal.signal(signal.SIGTERM, cancel)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--product-stage", type=Path, required=True)
    parser.add_argument("--node", required=True)
    parser.add_argument("--observer", required=True)
    parser.add_argument("--rounds", type=int, default=10)
    parser.add_argument("--duration-ms", type=int, default=15000)
    parser.add_argument("--concurrency", type=int, default=16)
    parser.add_argument("--artifact", type=Path, required=True)
    parser.add_argument("--sample-source-seconds", type=int, default=0)
    args = parser.parse_args()
    if not 1 <= args.rounds <= 20 or not 1000 <= args.duration_ms <= 120000 or not 1 <= args.concurrency <= 128:
        raise ValueError("Invalid acquisition bounds")
    if not 0 <= args.sample_source_seconds <= 10 or (
            args.sample_source_seconds and args.duration_ms < (args.sample_source_seconds + 4) * 1000):
        raise ValueError("Sample duration must fit inside a qualified load window")
    repo = Path(__file__).resolve().parents[2]
    product_stage = args.product_stage.resolve()
    product = json.loads((product_stage / "product-identity.json").read_text())
    if digest(Path(product["binary"])) != product["sha256"]:
        raise ValueError("Qualified product binary changed")
    output = repo / "docs/plan/evidence" / f"telemetry-sustained-{time.time_ns()}"
    output.mkdir()
    print(output, flush=True)
    initializing = {"schema": "vj-telemetry-sustained-acquisition/v1", "status": "initializing", "performanceAcceptance": False, "failure": None, "rows": []}
    publish(output / "acquisition.json", initializing)
    try:
        product_inputs = source_pins(product_stage)
        for path, expected in product_inputs.items():
            if digest(repo / path) != expected:
                raise ValueError(f"Build generation changed: {path}")
        source_inputs = {str(p): digest(p) for p in [Path(__file__), repo / "scripts/benchmarks/telemetry_load_client.mjs",
                        repo / "scripts/benchmarks/analyze_telemetry_sample.py",
                        repo / "scripts/benchmarks/telemetry_contract.mjs", repo / "scripts/benchmarks/process_metrics.mjs",
                        repo / "scripts/benchmarks/qualify_telemetry_product.py",
                        repo / "benchmarks/http/vjTelemetryAggregateServer.vj",
                        repo / "benchmarks/http/nodeTelemetryAggregateServer.mjs",
                        Path(args.node), Path(args.observer), Path(product["binary"]), args.artifact.resolve()]}
        if source_inputs[str(Path(product["binary"]))] != product["sha256"]:
            raise ValueError("Qualified product identity changed during setup")
        if args.sample_source_seconds:
            source_inputs["/usr/bin/sample"] = digest(Path("/usr/bin/sample"))
        with gzip.open(product_stage / "artifact-qualification.json.gz", "rt") as stream:
            artifact_qualification = json.load(stream)
        if source_inputs[str(args.artifact.resolve())] != artifact_qualification["artifactSha256"] or \
                artifact_qualification["buildCommand"][0] != product["binary"] or \
                artifact_qualification["buildCommand"][2] != str(repo / "benchmarks/http/vjTelemetryAggregateServer.vj"):
            raise ValueError("Artifact is not the qualified ordinary application build")
        node_version = subprocess.check_output([args.node, "--version"], text=True, timeout=10).strip()
        machine = subprocess.check_output(["uname", "-a"], text=True, timeout=10).strip()
        snapshot = output / "collector-source"
        snapshot.mkdir()
        for p in [Path(__file__), repo / "scripts/benchmarks/telemetry_load_client.mjs",
                  repo / "scripts/benchmarks/analyze_telemetry_sample.py",
                  repo / "scripts/benchmarks/telemetry_contract.mjs", repo / "scripts/benchmarks/process_metrics.mjs",
                  repo / "scripts/benchmarks/qualify_telemetry_product.py"]:
            shutil.copyfile(p, snapshot / p.name)
        contract = json.loads(subprocess.check_output([args.node, "--input-type=module", "-e",
            'import {telemetryCases,telemetryHeaders} from "./scripts/benchmarks/telemetry_contract.mjs";'
            'console.log(JSON.stringify({cases:telemetryCases,headers:telemetryHeaders}));'], cwd=repo, text=True, timeout=10))
    except Exception as error:
        initializing["failure"] = f"{type(error).__name__}: {error}"
        initializing["status"] = "setup failed; no owned application started"
        publish(output / "acquisition.json", initializing)
        return 1
    commands = {"source": [product["binary"], "run", str(repo / "benchmarks/http/vjTelemetryAggregateServer.vj")],
                "artifact": [product["binary"], "run", str(args.artifact.resolve())],
                "node": [args.node, str(repo / "benchmarks/http/nodeTelemetryAggregateServer.mjs")]}
    report = {"schema": "vj-telemetry-sustained-acquisition/v1", "performanceAcceptance": False,
              "performanceScoresExcluded": args.sample_source_seconds > 0,
              "sampleSourceSeconds": args.sample_source_seconds,
              "product": product, "productStage": str(product_stage), "sourceInputs": source_inputs,
              "rounds": args.rounds, "durationMs": args.duration_ms, "concurrency": args.concurrency,
              "nodeVersion": node_version, "machine": machine,
              "filesystemColdness": "not measured; no-valid-artifact source path distinct from artifact path",
              "independentListenReady": "unmeasured; first valid health is a separately named observable",
              "sourceAndNodeWorkload": "32 fixed events per request, timed closed-loop at identical concurrency",
              "rows": [], "failure": None, "closeout": "pending independent replay and lease release"}
    publish(output / "acquisition.json", report)
    try:
        for round_index in range(args.rounds):
            lanes = ["source", "artifact", "node"] if round_index % 2 == 0 else ["node", "artifact", "source"]
            for lane in lanes:
                if cancelled:
                    raise RuntimeError("Acquisition cancelled")
                for path, expected in source_inputs.items():
                    if digest(Path(path)) != expected:
                        raise ValueError(f"Acquisition input changed: {path}")
                lane_output = output / f"round-{round_index + 1:02d}-{lane}"
                lane_output.mkdir()
                row = run_lane(repo, lane_output, commands[lane], args.node, args.observer,
                               contract, args.duration_ms, args.concurrency,
                               args.sample_source_seconds if lane == "source" else 0)
                row.update(round=round_index + 1, lane=lane, output=str(lane_output))
                report["rows"].append(row)
                publish(output / "acquisition.json", report)
                print(f"Round {round_index + 1} {lane}: {row['failure'] or 'valid'}", flush=True)
                if row["failure"]:
                    raise RuntimeError("Failed lane retained; acquisition stopped")
        for path, expected in product_inputs.items():
            if digest(repo / path) != expected:
                raise ValueError(f"Build generation changed: {path}")
        report["inputsUnchanged"] = all(digest(Path(p)) == value for p, value in source_inputs.items())
        if not report["inputsUnchanged"]:
            raise ValueError("Acquisition generation changed")
        report["closeout"] = "complete; all owned lane processes retired and inputs rechecked"
    except Exception as error:
        report["failure"] = f"{type(error).__name__}: {error}"
    finally:
        publish(output / "acquisition.json", report)
    return 0 if report["failure"] is None else 1


if __name__ == "__main__":
    raise SystemExit(main())
