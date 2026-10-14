#!/usr/bin/env python3
"""Independently replay retained telemetry responses and measurement derivation."""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import math
from pathlib import Path

from qualify_telemetry_product import validate
from analyze_telemetry_sample import main_thread_tree


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def expected(batch_id: str) -> dict:
    totals = [{"service": service, "count": 0, "totalDurationMs": 0, "failures": 0}
              for service in ["api", "worker", "scheduler"]]
    for index in range(32):
        group = totals[index % 3]
        group["count"] += 1
        group["totalDurationMs"] += index + 1
        group["failures"] += int(index % 4 == 0)
    return {"batchId": batch_id, "accepted": 32, "totals": totals}


def near(actual: float, derived: float) -> None:
    if not math.isfinite(actual) or not math.isclose(actual, derived, rel_tol=1e-9, abs_tol=1e-9):
        raise ValueError(f"Measurement derivation differs: {actual} != {derived}")


def cpu_ms(snapshot: dict) -> float:
    raw = snapshot["raw"]
    return ((int(raw["userTicks"]) + int(raw["systemTicks"])) * raw["timebaseNumer"] // raw["timebaseDenom"]) / 1_000_000


def replay_lane(directory: Path, summary: dict) -> dict:
    path = directory / "responses.jsonl.gz"
    before = digest(path)
    count = summary["validResponses"]
    if not isinstance(count, int) or not 0 < count <= 10_000_000:
        raise ValueError("Response count outside replay bounds")
    seen = bytearray(count)
    latencies = []
    headers = {"content-type": "application/json; charset=utf-8", "cache-control": "no-store",
               "x-content-type-options": "nosniff"}
    with gzip.open(path, "rt", encoding="utf-8") as stream:
        for line in stream:
            row = json.loads(line)
            index = row["index"]
            if not isinstance(index, int) or not 0 <= index < count or seen[index]:
                raise ValueError("Missing, repeated or foreign request index")
            seen[index] = 1
            batch_id = f"load_{index:010d}"
            if row["batchId"] != batch_id or row["failure"] is not None:
                raise ValueError("Invalid retained request identity or response")
            response = row["response"]
            raw_headers = response["rawHeaders"]
            if len(raw_headers) % 2:
                raise ValueError("Malformed raw response headers")
            normalized = {"status": response["statusCode"], "body": response["body"],
                          "headers": list(zip(raw_headers[::2], raw_headers[1::2]))}
            validate(normalized, {"status": 200, "expected": expected(batch_id)}, headers)
            latency = row["latencyNs"]
            if not isinstance(latency, int) or latency < 0:
                raise ValueError("Invalid latency value")
            latencies.append(latency)
    if len(latencies) != count or not all(seen):
        raise ValueError("Retained record population differs")
    latencies.sort()
    near(summary["latencyP95Ms"], latencies[math.ceil(count * .95) - 1] / 1e6)
    near(summary["throughput"], count / (summary["loadDurationMs"] / 1000))
    resources = summary["processResources"]
    if resources["start"]["raw"]["pid"] != resources["end"]["raw"]["pid"] or \
            resources["start"]["raw"]["processStartTicks"] != resources["end"]["raw"]["processStartTicks"]:
        raise ValueError("Process resource owner changed")
    near(summary["cpuMsPerValidResponse"], (cpu_ms(resources["end"]) - cpu_ms(resources["start"])) / count)
    if summary["peakRssBytesThroughLoad"] != int(resources["end"]["raw"]["peakResidentSetBytes"]):
        raise ValueError("Peak RSS derivation differs")
    with path.open("rb") as stream:
        identity = hashlib.file_digest(stream, "sha256").hexdigest()
    if identity != before:
        raise ValueError("Response archive changed during replay")
    return {"validResponses": count, "archiveSha256": identity, "archiveBytes": path.stat().st_size,
            "capacityEvidenceQualified": summary["capacityEvidenceQualified"]}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve()
    consumed = {"acquisition.json": digest(stage / "acquisition.json")}
    report = json.loads((stage / "acquisition.json").read_text())
    result = {"schema": "vj-telemetry-independent-replay/v2", "rows": [], "failure": None,
              "consumedInputs": consumed,
              "verifierInputs": {str(Path(__file__).resolve()): digest(Path(__file__).resolve()),
                                 str(Path(validate.__code__.co_filename).resolve()):
                                 digest(Path(validate.__code__.co_filename).resolve()),
                                 str(Path(main_thread_tree.__code__.co_filename).resolve()):
                                 digest(Path(main_thread_tree.__code__.co_filename).resolve())},
              "doesNotProveCapacityOrOverallPerformance": True}
    try:
        if report["failure"] is not None or report.get("inputsUnchanged") is not True or len(report["rows"]) != report["rounds"] * 3:
            raise ValueError("Acquisition incomplete or failed")
        keys = set()
        for row in report["rows"]:
            key = (row["round"], row["lane"])
            if key in keys or not 1 <= key[0] <= report["rounds"] or key[1] not in ["source", "artifact", "node"]:
                raise ValueError("Unexpected acquisition population")
            keys.add(key)
            directory = stage / f"round-{row['round']:02d}-{row['lane']}"
            for name in ["lane.json.gz", "client-summary.json"]:
                path = directory / name
                consumed[str(path.relative_to(stage))] = digest(path)
            with gzip.open(directory / "lane.json.gz", "rt") as stream:
                captured = json.load(stream)
            client_summary = json.loads((directory / "client-summary.json").read_text())
            if captured["failure"] or captured["load"] != row["load"] or client_summary != row["load"]:
                raise ValueError("Lane capture disagrees with acquisition")
            if any(row.get(name) != value for name, value in captured.items()):
                raise ValueError("Captured lane provenance differs from acquisition")
            sampling = report.get("sampleSourceSeconds", 0) if key[1] == "source" else 0
            if captured.get("sampleSeconds", 0) != sampling:
                raise ValueError("Sampling admission differs from acquisition")
            retirement_names = ["serverRetirement", "clientRetirement"]
            if sampling:
                if report.get("performanceScoresExcluded") is not True or captured.get("performanceScoresExcluded") is not True:
                    raise ValueError("Sampled acquisition must exclude performance scores")
                retirement_names.append("samplerRetirement")
                before, after = captured["sampleIntervalBefore"], captured["sampleIntervalAfter"]
                resources = captured["load"]["processResources"]
                start, end = resources["start"]["raw"], resources["end"]["raw"]
                if captured.get("sampleIntervalContainedInLoad") is not True or any(
                        snapshot["pid"] != start["pid"] or
                        snapshot["processStartTicks"] != start["processStartTicks"]
                        for snapshot in [before, after]) or not (
                        int(start["snapshotEndTicks"]) <= int(before["snapshotBeginTicks"]) <=
                        int(before["snapshotEndTicks"]) <= int(after["snapshotBeginTicks"]) <=
                        int(after["snapshotEndTicks"]) <= int(end["snapshotBeginTicks"])):
                    raise ValueError("Sample interval not contained in load window")
                path = directory / "sample.txt.gz"
                identity = digest(path)
                if identity != captured["sampleCustody"]["archiveSha256"]:
                    raise ValueError("Sample archive identity differs")
                with gzip.open(path, "rb") as stream:
                    original = stream.read()
                if hashlib.sha256(original).hexdigest() != captured["sampleCustody"]["originalSha256"] or \
                        len(original) != captured["sampleCustody"]["originalBytes"]:
                    raise ValueError("Sample archive does not restore original bytes")
                observations = main_thread_tree(original.decode("utf-8"))["count"]
                if observations < sampling * 100 or observations != captured.get("sampleMainThreadObservations"):
                    raise ValueError("Insufficient or inconsistent main-thread observations")
                consumed[str(path.relative_to(stage))] = identity
            for name in retirement_names:
                receipt = captured[name]
                if receipt["exitCode"] != 0 or receipt["forced"] or not receipt["groupRetired"] or not receipt["logReadersRetired"]:
                    raise ValueError("Process retirement unproved")
            result["rows"].append({"round": key[0], "lane": key[1], **replay_lane(directory, row["load"])})
        if any(digest(stage / name) != identity for name, identity in consumed.items()):
            raise ValueError("Replay input changed during verification")
    except Exception as error:
        result["failure"] = repr(error)
    destination = stage / "independent-replay-v2.json"
    with destination.open("x") as stream:
        json.dump(result, stream, indent=2)
        stream.write("\n")
    print(json.dumps(result, indent=2))
    return 0 if result["failure"] is None else 1


if __name__ == "__main__":
    raise SystemExit(main())
