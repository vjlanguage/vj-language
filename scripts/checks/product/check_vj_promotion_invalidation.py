#!/usr/bin/env python3
"""Verify promoted execution is invalidated by a changed source dependency."""
from __future__ import annotations

import argparse
from contextlib import nullcontext
import json
import os
from pathlib import Path
import subprocess
import tempfile


def phases(path: Path) -> set[str]:
    return {json.loads(line).get("phase") for line in path.read_text().splitlines() if line.strip()}


def run(binary: Path, entry: Path, directory: Path, label: str, expected: str) -> set[str]:
    trace = directory / f"{label}.trace.jsonl"
    cost = directory / f"{label}.cost.json"
    env = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    env.update({"VJ_STARTUP_TRACE_FILE": str(trace), "VJ_COMPONENT_COST_PROFILE_FILE": str(cost)})
    result = subprocess.run([str(binary), "run", str(entry)], env=env, capture_output=True,
                            text=True, timeout=120, check=False)
    (directory / f"{label}.result.json").write_text(json.dumps({
        "command": [str(binary), "run", str(entry)], "exit": result.returncode,
        "stdout": result.stdout, "stderr": result.stderr, "expected": expected,
    }, indent=2) + "\n")
    if result.returncode != 0 or result.stdout != expected or result.stderr:
        raise RuntimeError(f"{label}: output or exit mismatch: {result.returncode!r} {result.stdout!r} {result.stderr!r}")
    observed = phases(trace)
    if not cost.is_file():
        raise RuntimeError(f"{label}: missing promotion profile")
    return observed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path,
                        help="retain the authenticated mutation acquisition at this directory")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    repository = Path(__file__).resolve().parents[3]
    if args.evidence:
        evidence = args.evidence.resolve()
        if evidence.exists() and any(evidence.iterdir()):
            raise RuntimeError(f"evidence directory is not empty: {evidence}")
        evidence.mkdir(parents=True, exist_ok=True)
        scope = nullcontext(evidence)
    else:
        scope = tempfile.TemporaryDirectory(prefix=".vj-promotion-invalidation.", dir=repository)
    with scope as raw:
        directory = raw if isinstance(raw, Path) else Path(raw)
        dependency = directory / "dep.vj"
        entry = directory / "entry.vj"
        dependency.write_text('export let value: int = 1;\n')
        (directory / "dep-v1.vj").write_text(dependency.read_text())
        entry.write_text(
            'import io from "std.io";\n'
            'import { value } from "./dep.vj";\n'
            'func readValue() -> int { return value; }\n'
            'func main() -> int { mut i = 0; mut observed = 0; '
            'while i < 200000 { observed = readValue(); i = i + 1; } '
            'if observed == 1 { io.print("ONE"); } else { io.print("BAD"); } return 0; }\n'
        )
        source_phases = run(binary, entry, directory, "source-v1", "ONE\n")
        required = {"cpp.component-tier.promotion-enabled"}
        promoted = {
            "cpp.component-tier.jit-published",
            "cpp.component-tier.native-optimized-published",
            "cpp.component-tier.trace-published",
        }
        if not required <= source_phases or not source_phases.intersection(promoted):
            missing = sorted(required - source_phases)
            missing.append("one of " + ", ".join(sorted(promoted)))
            raise RuntimeError(f"source-v1: promotion evidence missing: {missing}")
        artifact = directory / "entry-v1.vjp"
        built = subprocess.run([str(binary), "build", str(entry), "--emit", "program", "-o", str(artifact)],
                               capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"artifact build failed: {built.stderr}")
        artifact_phases = run(binary, artifact, directory, "artifact-v1", "ONE\n")
        if "artifact.execution-image-decode" not in artifact_phases:
            raise RuntimeError("artifact-v1: did not execute the checked artifact")
        aot = directory / "entry-v1-aot.vjp"
        built = subprocess.run([str(binary), "build", str(entry), "--emit", "program", "--aot", "-o", str(aot)],
                               capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"AOT build failed: {built.stderr}")
        aot_phases = run(binary, aot, directory, "aot-v1", "ONE\n")
        if "artifact.native-image-decode" not in aot_phases or "artifact.load" not in aot_phases:
            raise RuntimeError("aot-v1: did not admit the native artifact")
        dependency.write_text('export let value: int = 2;\n')
        (directory / "dep-v2.vj").write_text(dependency.read_text())
        changed_source_phases = run(binary, entry, directory, "source-v2", "BAD\n")
        # Source execution may legitimately decode the authenticated standard
        # library checked package.  The application-artifact boundary is the
        # explicit `artifact.load` phase emitted by the CLI before entering
        # the product runner; `artifact.execution-image-decode` alone is not
        # evidence that the changed application source reused its old package.
        if "source.parse" not in changed_source_phases or "artifact.load" in changed_source_phases:
            raise RuntimeError("source-v2: changed dependency did not return to source execution")
        old_artifact_phases = run(binary, artifact, directory, "artifact-v1-again", "ONE\n")
        if "artifact.execution-image-decode" not in old_artifact_phases:
            raise RuntimeError("artifact-v1-again: old artifact was not independently executable")
        old_aot_phases = run(binary, aot, directory, "aot-v1-again", "ONE\n")
        if "artifact.native-image-decode" not in old_aot_phases or "artifact.load" not in old_aot_phases:
            raise RuntimeError("aot-v1-again: old AOT artifact was not independently admitted")
        rebuilt = directory / "entry-v2-aot.vjp"
        built = subprocess.run([str(binary), "build", str(entry), "--emit", "program", "--aot", "-o", str(rebuilt)],
                               capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"changed dependency AOT build failed: {built.stderr}")
        rebuilt_phases = run(binary, rebuilt, directory, "aot-v2", "BAD\n")
        if "artifact.native-image-decode" not in rebuilt_phases or "artifact.load" not in rebuilt_phases:
            raise RuntimeError("aot-v2: rebuilt AOT artifact was not admitted")
    print("promotion invalidation: PASS (promotion reached, dependency mutation returned to source, old program and AOT artifacts stayed immutable, rebuilt AOT reflects mutation)" +
          (f"; evidence={args.evidence.resolve()}" if args.evidence else ""))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
