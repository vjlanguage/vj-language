"""Verify statement retention through the existing production diagnostic owner."""

import json
import os
import pathlib
import subprocess
import sys
import tempfile


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(binary, root, scenario):
    path = root / (scenario + ".jsonl")
    env = dict(os.environ, VJ_CPP_SQLITE_COST_PROFILE_FILE=str(path))
    result = subprocess.run([binary, scenario], env=env, capture_output=True, text=True, timeout=30)
    require(result.returncode == 0, result.stdout + result.stderr)
    events = [json.loads(line) for line in path.read_text().splitlines()]
    require(len(events) == 2, "Expected one complete connection lifecycle")
    opening, closing = events
    require(opening["event"] == "connection_open" and closing["event"] == "connection_complete", "Invalid lifecycle order")
    require(opening["schema"] == closing["schema"] == 2, "Unexpected profile schema")
    require((opening["pid"], opening["epoch"]) == (closing["pid"], closing["epoch"]), "Mismatched connection identity")
    phases = closing["phases"]
    require(set(phases) == {"prepare", "bind", "step", "decode", "finalize", "query", "execute", "reset", "close"}, "Unexpected phases")
    for phase in phases.values():
        require(set(phase) == {"calls", "cpuNs"}, "Unexpected counter fields")
        require(all(type(value) is int and value >= 0 for value in phase.values()), "Invalid counter")
    child = sum(phases[key]["cpuNs"] for key in ["prepare", "bind", "step", "decode", "finalize", "reset"])
    parent = sum(phases[key]["cpuNs"] for key in ["query", "execute", "close"])
    require(child <= parent, "Child CPU exceeds parent CPU")
    work = closing["statementWork"]
    require(set(work) == {"runs", "reprepares", "fullScanSteps", "sorts", "vmSteps"}, "Unexpected statement counters")
    require(all(type(value) is int and value >= 0 for value in work.values()), "Invalid statement counters")
    require(work["runs"] == phases["bind"]["calls"], "Statement execution count mismatch")
    require(work["reprepares"] == 0, "Constant fixture unexpectedly recompiled")
    require(work["vmSteps"] > 0, "Missing statement VM work")
    shapes = closing.get("statementShapes")
    require(isinstance(shapes, list) and len(shapes) <= 64, "Missing bounded statement shapes")
    require(type(closing.get("statementShapesDropped")) is int and closing["statementShapesDropped"] >= 0,
            "Invalid dropped statement-shape count")
    for shape in shapes:
        require(set(shape) == {"hash", "runs", "reprepares", "fullScanSteps", "sorts", "vmSteps"},
                "Invalid statement-shape fields")
        require(all(type(value) is int and value >= 0 for value in shape.values()),
                "Invalid statement-shape counter")
    return result.stdout, phases


def main():
    require(len(sys.argv) == 2, "Pass the statement-owner test executable")
    binary = str(pathlib.Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory(prefix="vj-statement-owner-") as directory:
        root = pathlib.Path(directory)
        for scenario in ["countBudget", "byteBudget", "oversized", "bindingFailure"]:
            output, phases = run(binary, root, scenario)
            if scenario == "countBudget":
                prepares, queries, bindings = 66, 68, 68
            elif scenario == "byteBudget":
                markers = [line for line in output.splitlines() if line.startswith("BYTE_BUDGET_FIT=")]
                require(len(markers) == 1, "Missing charge-derived capacity")
                fit = int(markers[0].split("=", 1)[1])
                require(1 < fit < 26, "Invalid capacity")
                prepares, queries, bindings = fit + 2, fit + 3, fit + 3
            elif scenario == "oversized":
                prepares, queries, bindings = 2, 2, 2
            else:
                prepares, queries, bindings = 1, 3, 2
            expected = {"prepare": prepares, "finalize": prepares, "query": queries,
                        "execute": 0, "bind": bindings, "reset": queries,
                        "step": bindings * 2, "decode": bindings}
            for key, count in expected.items():
                require(phases[key]["calls"] == count, f"{scenario}: {key}: {phases[key]['calls']} != {count}")
            print(scenario, "PASS", json.dumps(expected, sort_keys=True))


if __name__ == "__main__":
    main()
