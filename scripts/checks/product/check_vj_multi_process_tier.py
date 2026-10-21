#!/usr/bin/env python3
"""Validate concurrent execution of one checked program in independent processes."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from typing import Any


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    producer = sha256(binary)
    base_env = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    artifact_root = binary.parent.parent
    base_env["VJ_ARTIFACT_ROOT"] = os.environ.get("VJ_ARTIFACT_ROOT", str(artifact_root))
    repository = Path(__file__).resolve().parents[3]
    with tempfile.TemporaryDirectory(prefix=".vj-multi-process-tier-", dir=repository) as raw:
        root = Path(raw)
        source = root / "entry.vj"
        source.write_text(
            'import io from "std.io";\n'
            'func spin() -> int { mut i = 0; mut observed = 0; '
            'while i < 200000 { observed = i; i = i + 1; } return observed; }\n'
            'func main() -> int { if spin() > 0 { io.print("OK"); } else { io.print("BAD"); } return 0; }\n'
        )
        artifact = root / "entry.vjp"
        built = subprocess.run([str(binary), "build", str(source), "--emit", "program", "-o", str(artifact)],
                               env=base_env, capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"checked program build failed: {built.stderr}")
        processes: list[tuple[str, subprocess.Popen[str]]] = []
        for index in (1, 2):
            trace = root / f"process-{index}.trace.jsonl"
            cost = root / f"process-{index}.cost.json"
            env = dict(base_env, VJ_STARTUP_TRACE_FILE=str(trace), VJ_COMPONENT_COST_PROFILE_FILE=str(cost))
            process = subprocess.Popen([str(binary), "run", str(artifact)], env=env,
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            processes.append((f"process-{index}", process))
        results: list[dict[str, Any]] = []
        for label, process in processes:
            stdout, stderr = process.communicate(timeout=120)
            trace = root / f"{label}.trace.jsonl"
            phases = []
            if trace.is_file():
                phases = [json.loads(line).get("phase") for line in trace.read_text().splitlines() if line.strip()]
            required = {"artifact.execution-image-decode", "cpp.component-tier.promotion-enabled",
                        "cpp.component-tier.native-promotion", "cpp.component-tier.jit-published"}
            results.append({"label": label, "exit": process.returncode, "stdout": stdout,
                           "stderr": stderr, "tracePhases": sorted({p for p in phases if p}),
                           "requiredPhasesPresent": required <= set(phases),
                           "traceSha256": sha256(trace) if trace.is_file() else None,
                           "costPresent": (root / f"{label}.cost.json").is_file()})
        if any(row["exit"] != 0 or row["stdout"] != "OK\n" or row["stderr"] or
               not row["requiredPhasesPresent"] or not row["costPresent"] for row in results):
            raise RuntimeError(json.dumps(results, indent=2))
        if sha256(binary) != producer:
            raise RuntimeError("producer changed during acquisition")
        for path in (source, artifact):
            shutil.copy2(path, evidence / path.name)
        for path in sorted(root.glob("process-*.trace.jsonl")):
            shutil.copy2(path, evidence / path.name)
        for path in sorted(root.glob("process-*.cost.json")):
            shutil.copy2(path, evidence / path.name)
        (evidence / "result.json").write_text(json.dumps({
            "schema": "vj.multi-process-tier.v1", "status": "passed-vj-only",
            "producerSha256": producer, "processCount": 2, "artifactSha256": sha256(artifact),
            "processes": results, "nodeComparisons": "not run", "performanceAcceptance": "unknown",
        }, indent=2) + "\n")
    print("multi-process tier: PASS (two independent processes executed one checked artifact with promotion evidence)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
