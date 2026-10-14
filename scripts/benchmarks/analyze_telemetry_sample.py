#!/usr/bin/env python3
"""Partition authenticated main-thread stack observations, not CPU durations."""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
from pathlib import Path
import re


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main_thread_tree(text: str) -> dict:
    graph = text.split("Call graph:\n", 1)[1].split("Total number in stack", 1)[0]
    roots: list[dict] = []
    stack: list[dict] = []
    for line in graph.splitlines():
        match = re.match(r"^([ +!|:]*)([0-9]+)\s+(.+)$", line)
        if not match:
            continue
        depth = len(match[1])
        node = {"count": int(match[2]), "label": match[3], "children": [], "depth": depth}
        while stack and stack[-1]["depth"] >= depth:
            stack.pop()
        if stack:
            stack[-1]["children"].append(node)
        else:
            roots.append(node)
        stack.append(node)
    main_threads = [node for node in roots if "com.apple.main-thread" in node["label"]]
    if len(main_threads) != 1 or main_threads[0]["count"] <= 0:
        raise ValueError("Exactly one sampled main thread is required")
    return main_threads[0]


def partition(root: dict) -> dict:
    counts: dict[str, int] = {}
    leaves: list[dict] = []

    def visit(node: dict, path: list[str]) -> None:
        own = node["count"] - sum(child["count"] for child in node["children"])
        if own < 0:
            raise ValueError("Child observations exceed their parent")
        path = [*path, node["label"]]
        ancestry = " ".join(path)
        if "ComponentJson::" in ancestry or "JsonValueHost::" in ancestry:
            category = "json-codec-and-materialization"
        elif "ComponentValueAccess::" in ancestry or "walk_component_value" in ancestry:
            category = "value-access-and-validation"
        elif "ComponentHeap::" in ancestry:
            category = "heap-access-and-validation"
        elif "ComponentAggregateExecutor::" in ancestry:
            category = "aggregate-execution"
        elif "ComponentHostExecutor::" in ancestry:
            category = "host-helper-execution"
        elif "call_string_runtime" in ancestry:
            category = "recognized-string-helper"
        elif "execute_primitive_instruction" in ancestry:
            category = "aggregate-primitive"
        elif any(name in node["label"] for name in ["call_continuation_runtime",
                "execute_host_instruction", "decode_execution_value",
                "SessionHostCatalogue::dispatch", "call_plain_host"]):
            category = "boundary-top-frame"
        elif "ComponentBaselineCode::" in ancestry:
            category = "baseline-execution"
        elif "execute_program_step" in ancestry:
            category = "other-execution-including-generated-code"
        else:
            category = "other-transport-host-or-collection"
        counts[category] = counts.get(category, 0) + own
        if own:
            leaves.append({"symbol": node["label"], "observations": own, "category": category})
        for child in node["children"]:
            visit(child, path)

    visit(root, [])
    if sum(counts.values()) != root["count"]:
        raise ValueError("Main-thread partition does not conserve observations")
    return {"mainThreadObservations": root["count"], "categories": counts,
            "observationFractions": {name: count / root["count"] for name, count in counts.items()},
            "largestTopFrames": sorted(leaves, key=lambda item: item["observations"], reverse=True)[:30]}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("--round", type=int, default=1)
    args = parser.parse_args()
    stage = args.stage.resolve()
    acquisition = stage / "acquisition.json"
    report = json.loads(acquisition.read_text())
    if report["failure"] or report.get("performanceScoresExcluded") is not True:
        raise ValueError("Successful diagnostic sampling acquisition required")
    directory = stage / f"round-{args.round:02d}-source"
    lane_path = directory / "lane.json.gz"
    with gzip.open(lane_path, "rt") as stream:
        lane = json.load(stream)
    if lane["failure"] or lane.get("sampleIntervalContainedInLoad") is not True:
        raise ValueError("Authenticated sampled load interval required")
    archive = directory / "sample.txt.gz"
    custody = lane["sampleCustody"]
    if digest(archive) != custody["archiveSha256"]:
        raise ValueError("Sample archive changed")
    with gzip.open(archive, "rb") as stream:
        original = stream.read(64 * 1024 * 1024 + 1)
    if len(original) > 64 * 1024 * 1024 or len(original) != custody["originalBytes"] or \
            hashlib.sha256(original).hexdigest() != custody["originalSha256"]:
        raise ValueError("Sample does not restore authenticated bytes within analysis budget")
    text = original.decode("utf-8")
    pid = lane["load"]["processResources"]["start"]["raw"]["pid"]
    if not re.search(rf"^Process:.*\[{pid}\]$", text, re.MULTILINE):
        raise ValueError("Sample process identity differs from load owner")
    root = main_thread_tree(text)
    minimum = lane["sampleSeconds"] * 100
    if root["count"] < minimum:
        raise ValueError(f"Insufficient main-thread observations: {root['count']} < {minimum}")
    result = {"schema": "vj-sampled-observation-partition/v1", "round": args.round,
              "performanceAcceptance": False, "exclusiveCpuDurationMeasured": False,
              "limits": "Symbol visibility and sampling affect attribution; execution includes useful application work; fractions are observations, not CPU time",
              "inputs": {str(path): digest(path) for path in [acquisition, lane_path, archive, Path(__file__).resolve()]},
              "minimumMainThreadObservations": minimum,
              **partition(root)}
    with (directory / "sample-partition.json").open("x") as stream:
        json.dump(result, stream, indent=2)
        stream.write("\n")
    print(json.dumps({key: value for key, value in result.items() if key != "largestTopFrames"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
