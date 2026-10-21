#!/usr/bin/env python3
"""Verify promoted execution is invalidated by a changed source dependency."""
from __future__ import annotations

import argparse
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
    if result.returncode != 0 or result.stdout != expected or result.stderr:
        raise RuntimeError(f"{label}: output or exit mismatch: {result.returncode!r} {result.stdout!r} {result.stderr!r}")
    observed = phases(trace)
    if not cost.is_file():
        raise RuntimeError(f"{label}: missing promotion profile")
    return observed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    repository = Path(__file__).resolve().parents[3]
    with tempfile.TemporaryDirectory(prefix=".vj-promotion-invalidation.", dir=repository) as raw:
        directory = Path(raw)
        dependency = directory / "dep.vj"
        entry = directory / "entry.vj"
        dependency.write_text('export let value: int = 1;\n')
        entry.write_text(
            'import io from "std.io";\n'
            'import { value } from "./dep.vj";\n'
            'func readValue() -> int { return value; }\n'
            'func main() -> int { mut i = 0; mut observed = 0; '
            'while i < 200000 { observed = readValue(); i = i + 1; } '
            'if observed == 1 { io.print("ONE"); } else { io.print("BAD"); } return 0; }\n'
        )
        source_phases = run(binary, entry, directory, "source-v1", "ONE\n")
        required = {"cpp.component-tier.promotion-enabled", "cpp.component-tier.jit-published"}
        if not required <= source_phases:
            raise RuntimeError(f"source-v1: promotion evidence missing: {sorted(required - source_phases)}")
        artifact = directory / "entry-v1.vjp"
        built = subprocess.run([str(binary), "build", str(entry), "--emit", "program", "-o", str(artifact)],
                               capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"artifact build failed: {built.stderr}")
        artifact_phases = run(binary, artifact, directory, "artifact-v1", "ONE\n")
        if "artifact.execution-image-decode" not in artifact_phases:
            raise RuntimeError("artifact-v1: did not execute the checked artifact")
        dependency.write_text('export let value: int = 2;\n')
        changed_source_phases = run(binary, entry, directory, "source-v2", "BAD\n")
        if "source.parse" not in changed_source_phases or "artifact.execution-image-decode" in changed_source_phases:
            raise RuntimeError("source-v2: changed dependency did not return to source execution")
        old_artifact_phases = run(binary, artifact, directory, "artifact-v1-again", "ONE\n")
        if "artifact.execution-image-decode" not in old_artifact_phases:
            raise RuntimeError("artifact-v1-again: old artifact was not independently executable")
    print("promotion invalidation: PASS (promotion reached, dependency mutation returned to source, old artifact stayed immutable)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
