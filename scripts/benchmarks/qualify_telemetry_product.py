#!/usr/bin/env python3
"""Qualify ordinary telemetry products; no performance acceptance is inferred."""

from __future__ import annotations

import argparse
import base64
import gzip
import hashlib
import http.client
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import sys
import threading
import time

cancelled = False


def request_cancel(_signum: int, _frame: object) -> None:
    """Request controlled cancellation without interrupting cleanup."""
    global cancelled
    cancelled = True


def check_cancelled() -> None:
    if cancelled:
        raise RuntimeError("Collector cancellation requested")


def digest(path: Path) -> str:
    """Hash an input without loading its full contents into memory."""
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def source_pins(stage: Path) -> dict:
    """Read source provenance, checking authenticated compressed custody."""
    original = stage / "source-identities.json"
    if original.exists():
        return json.loads(original.read_text())
    receipt = json.loads((stage / "source-identities-compression.json").read_text())
    archive = stage / "source-identities.json.gz"
    if digest(archive) != receipt["archiveSha256"]:
        raise ValueError("Source identity archive changed")
    with gzip.open(archive, "rb") as stream:
        encoded = stream.read()
    if hashlib.sha256(encoded).hexdigest() != receipt["originalSha256"]:
        raise ValueError("Source identity archive does not restore original bytes")
    return json.loads(encoded)


def strict_equal(actual: object, expected: object) -> bool:
    """Compare JSON while distinguishing booleans, numbers and null."""
    if type(actual) is not type(expected):
        return False
    if isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(
            strict_equal(actual[key], value) for key, value in expected.items())
    if isinstance(expected, list):
        return len(actual) == len(expected) and all(
            strict_equal(a, b) for a, b in zip(actual, expected))
    return actual == expected


def request(port: int, spec: dict) -> dict:
    """Capture a complete response with a bounded request lifetime and body."""
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=2)
    timer = None
    captured = {"status": None, "headers": [], "body": "", "transportError": None}
    try:
        started = time.monotonic()
        connection.connect()
        transport = connection.sock
        def expire() -> None:
            try:
                transport.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
        remaining = 2 - (time.monotonic() - started)
        if remaining <= 0:
            raise TimeoutError("Absolute request deadline expired during connection")
        timer = threading.Timer(remaining, expire)
        timer.start()
        body = spec.get("body", "").encode()
        connection.request(spec.get("method", "POST"), spec.get("path", "/v1/aggregate"),
                           body=body, headers={"content-type": spec.get(
                               "contentType", "application/json; charset=utf-8")})
        response = connection.getresponse()
        captured.update(status=response.status, headers=response.getheaders())
        data = bytearray()
        try:
            while True:
                chunk = response.read1(min(65536, 1_048_577 - len(data)))
                if not chunk:
                    break
                data.extend(chunk)
                if len(data) > 1_048_576:
                    raise ValueError("Response exceeds qualification storage limit")
            if time.monotonic() - started >= 2:
                raise TimeoutError("Absolute request deadline expired")
            if response.length not in (None, 0):
                raise ValueError("Incomplete response body")
            captured["body"] = data.decode("utf-8")
        except Exception as error:
            captured["transportError"] = f"{type(error).__name__}: {error}"
            captured["rawBodyBase64"] = base64.b64encode(data).decode("ascii")
        return captured
    finally:
        if timer is not None:
            timer.cancel()
            timer.join()
        connection.close()


def validate(response: dict, spec: dict, required: dict) -> None:
    """Require the fixed status, JSON contract and unique response headers."""
    if response.get("transportError"):
        raise ValueError(response["transportError"])
    if response["status"] != spec["status"]:
        raise ValueError(f"Unexpected status: {response['status']}")
    if not strict_equal(json.loads(response["body"]), spec["expected"]):
        raise ValueError("Response body violates telemetry contract")
    for name, value in required.items():
        values = [v for k, v in response["headers"] if k.lower() == name]
        if values != [value]:
            raise ValueError(f"Response header violates contract: {name}")


def retire(child: subprocess.Popen) -> dict:
    """Retire the process group even if its leader has already exited."""
    def alive() -> bool:
        try:
            os.killpg(child.pid, 0)
            return True
        except ProcessLookupError:
            return False

    def send(value: signal.Signals) -> None:
        try:
            os.killpg(child.pid, value)
        except ProcessLookupError:
            pass

    result = {"exitCode": child.poll(), "forced": False, "groupRetired": False,
              "retirementFailure": None}
    try:
        send(signal.SIGTERM)
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            child.poll()
            if not alive():
                break
            time.sleep(.02)
        if alive():
            result["forced"] = True
            send(signal.SIGKILL)
        child.wait(timeout=5)
        deadline = time.monotonic() + 5
        while alive() and time.monotonic() < deadline:
            time.sleep(.02)
        result["exitCode"] = child.returncode
        result["groupRetired"] = not alive()
    except Exception as error:
        result["retirementFailure"] = f"{type(error).__name__}: {error}"
    return result


def qualify(repo: Path, output: Path, binary: Path, node: str, contract: dict,
            lane: str, artifact: Path | None = None) -> dict:
    """Run one public application and retain failures and child retirement."""
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    if lane == "source":
        command = [str(binary), "run", str(repo / "benchmarks/http/vjTelemetryAggregateServer.vj")]
    elif lane == "artifact" and artifact is not None:
        command = [str(binary), "run", str(artifact)]
    elif lane == "node":
        command = [node, str(repo / "benchmarks/http/nodeTelemetryAggregateServer.mjs")]
    else:
        raise ValueError("Qualification requires source, node, or artifact with an explicit path")
    environment = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"),
                   "HOME": os.environ["HOME"], "LANG": "C", "LC_ALL": "C",
                   "BENCHMARK_PORT": str(port)}
    for name in ("VJ_COMPONENT_COST_PROFILE_FILE", "VJ_COMPONENT_COST_SAMPLE_PERIOD"):
        if os.environ.get(name):
            environment[name] = os.environ[name]
    row = {"lane": lane, "command": command, "cases": [], "readinessResponses": [], "failure": None,
           "exitCode": None, "forced": False, "groupRetired": False}
    with (output / f"{lane}.stdout.log").open("wb") as stdout, \
            (output / f"{lane}.stderr.log").open("wb") as stderr:
        child = None
        readers = []
        row["logs"] = {}
        def drain(name: str, source, target) -> None:
            retained = omitted = 0
            try:
                while chunk := source.read(65536):
                    keep = chunk[:max(0, 262144 - retained)]
                    target.write(keep)
                    retained += len(keep)
                    omitted += len(chunk) - len(keep)
                target.flush()
                row["logs"][name] = {"retainedBytes": retained, "omittedBytes": omitted}
            except Exception as error:
                row["logs"][name] = {"failure": repr(error)}
            finally:
                source.close()
        try:
            check_cancelled()
            child = subprocess.Popen(command, cwd=repo, env=environment,
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
            row["pid"] = child.pid
            readers = [threading.Thread(target=drain, args=(name, source, target), daemon=True)
                       for name, source, target in [("stdout", child.stdout, stdout), ("stderr", child.stderr, stderr)]]
            for reader in readers:
                reader.start()
            deadline = time.monotonic() + 30
            while True:
                check_cancelled()
                if child.poll() is not None:
                    raise RuntimeError("Application exited before readiness")
                try:
                    health = request(port, contract["cases"][0])
                except (OSError, http.client.HTTPException):
                    if time.monotonic() >= deadline:
                        raise TimeoutError("Application readiness deadline")
                    time.sleep(.01)
                    continue
                row["readinessResponses"].append(health)
                validate(health, contract["cases"][0], contract["headers"])
                break
            for spec in contract["cases"]:
                check_cancelled()
                record = {"request": spec, "response": None, "valid": False}
                row["cases"].append(record)
                record["response"] = request(port, spec)
                validate(record["response"], spec, contract["headers"])
                record["valid"] = True
        except Exception as error:
            row["failure"] = f"{type(error).__name__}: {error}"
        finally:
            if child is not None:
                row.update(retire(child))
            else:
                row["groupRetired"] = True
            for reader in readers:
                if reader.ident is not None:
                    reader.join(timeout=5)
            if any(reader.is_alive() for reader in readers) or any(
                    record.get("failure") or record.get("omittedBytes", 0) for record in row["logs"].values()):
                row["failure"] = row["failure"] or "Log capture incomplete or storage limit exceeded"
            if row["exitCode"] != 0 or row["forced"] or not row["groupRetired"]:
                row["failure"] = row["failure"] or "Application retirement failed"
    return row


def main() -> int:
    signal.signal(signal.SIGTERM, request_cancel)
    signal.signal(signal.SIGINT, request_cancel)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--node", required=True)
    parser.add_argument("--artifact", type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    stage = args.stage.resolve()
    artifact = args.artifact.resolve() if args.artifact else None
    artifact_identity = {"path": str(artifact), "sha256": digest(artifact)} if artifact else None
    product = json.loads((stage / "product-identity.json").read_text())
    binary = Path(product["binary"])
    if digest(binary) != product["sha256"]:
        raise ValueError("Product identity changed")
    source_identities = source_pins(stage)
    if not all(digest(repo / path) == value for path, value in source_identities.items()):
        raise ValueError("Build source generation changed")
    output = stage / f"telemetry-qualification-{time.time_ns()}"
    output.mkdir(exist_ok=False)
    module = (repo / "scripts/benchmarks/telemetry_contract.mjs").as_uri()
    contract_command = [args.node, "--input-type=module", "-e",
                        f"import {{telemetryCases,telemetryHeaders}} from {json.dumps(module)};"
                        "console.log(JSON.stringify({cases:telemetryCases,headers:telemetryHeaders}));"]
    contract = json.loads(subprocess.check_output(contract_command, text=True, timeout=10))
    inputs = [Path(__file__), repo / "scripts/benchmarks/telemetry_contract.mjs",
              repo / "benchmarks/http/vjTelemetryAggregateServer.vj",
              repo / "benchmarks/http/nodeTelemetryAggregateServer.mjs"]
    identities = {str(p.relative_to(repo)): digest(p) for p in inputs}
    report = {"schema": "vj-telemetry-qualification/v1", "performanceScoringEnabled": False,
              "product": product, "inputs": identities, "artifact": artifact_identity, "rows": [],
              "command": [sys.executable, *sys.argv],
              "node": {"path": args.node, "sha256": digest(Path(args.node)),
                       "version": subprocess.check_output([args.node, "--version"], text=True).strip()}}
    for lane in (["source", "artifact", "node"] if artifact else ["source", "node"]):
        report["rows"].append(qualify(repo, output, binary, args.node, contract, lane, artifact))
        pending = output / "responses.json.gz.pending"
        encoded = json.dumps(report, separators=(",", ":")).encode("utf-8")
        with gzip.open(pending, "wb") as stream:
            stream.write(encoded)
        with gzip.open(pending, "rb") as stream:
            if stream.read() != encoded:
                raise ValueError("Compressed qualification records failed round-trip verification")
        pending.replace(output / "responses.json.gz")
    unchanged = digest(binary) == product["sha256"] and all(
        digest(repo / path) == value for path, value in identities.items()) and all(
        digest(repo / path) == value for path, value in source_identities.items()) and \
        digest(Path(args.node)) == report["node"]["sha256"]
    unchanged = unchanged and (artifact is None or digest(artifact) == artifact_identity["sha256"])
    summary = {"inputsUnchanged": unchanged, "performanceScoringEnabled": False,
               "rows": [{key: row[key] for key in ["lane", "failure", "exitCode", "forced", "groupRetired"]}
                        | {"validCases": sum(case["valid"] for case in row["cases"])}
                        for row in report["rows"]],
               "recordsSha256": digest(output / "responses.json.gz"), "output": str(output),
               "uncompressedRecordBytes": len(encoded),
               "compressedRecordBytes": (output / "responses.json.gz").stat().st_size}
    (output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2))
    return 0 if unchanged and all(row["failure"] is None for row in report["rows"]) else 1


if __name__ == "__main__":
    raise SystemExit(main())
