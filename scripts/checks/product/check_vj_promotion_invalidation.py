#!/usr/bin/env python3
"""Verify promoted execution is invalidated by a changed source dependency."""
from __future__ import annotations

import argparse
from contextlib import nullcontext
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from check_vj_combined_provider_invalidation import optimized_execution_observed, optimized_promotion_observed


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def phases(path: Path) -> set[str]:
    return {json.loads(line).get("phase") for line in path.read_text().splitlines() if line.strip()}


def require_optimized_execution(observed: set[str], directory: Path, label: str) -> None:
    profile = directory / f"{label}.cost.json"
    if (not optimized_promotion_observed(observed) or not profile.is_file() or
            not optimized_execution_observed(json.loads(profile.read_text()), "main")):
        raise RuntimeError(f"{label}: checked main did not complete optimized execution")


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


def build(binary: Path, entry: Path, artifact: Path, directory: Path, label: str,
          *, aot: bool = False) -> None:
    command = [str(binary), "build", str(entry), "--emit", "program"]
    if aot:
        command.append("--aot")
    command.extend(["-o", str(artifact)])
    result = subprocess.run(command, capture_output=True, text=True, timeout=120, check=False)
    record = {"command": command, "exit": result.returncode,
              "stdout": result.stdout, "stderr": result.stderr,
              "artifact": str(artifact)}
    (directory / f"{label}.build-result.json").write_text(
        json.dumps(record, indent=2) + "\n", encoding="utf-8")
    if result.returncode != 0 or not artifact.is_file():
        raise RuntimeError(f"{label}: artifact build failed: {result.stderr}")


def run_module(binary: Path, directory: Path, artifact_root: Path | None,
               module: str) -> dict[str, object]:
    if module in {"program", "aot"} and artifact_root is None:
        raise ValueError(f"{module} module requires --artifact-root")
    dependency = directory / "dep.vj"
    entry = directory / "entry.vj"
    dependency.write_text('export let value: int = 1;\n', encoding="utf-8")
    entry.write_text(
        'import io from "std.io";\n'
        'import { value } from "./dep.vj";\n'
        'func readValue() -> int { return value; }\n'
        'func main() -> int { mut i = 0; mut observed = 0; '
        'while i < 200000 { observed = readValue(); i = i + 1; } '
        'if observed == 1 { io.print("ONE"); } else { io.print("BAD"); } return 0; }\n',
        encoding="utf-8")
    result: dict[str, object] = {"status": "in-progress", "module": module,
                                 "producerSha256": digest(binary), "observations": []}
    if module == "source":
        phases_v1 = run(binary, entry, directory, "source-v1", "ONE\n")
        require_optimized_execution(phases_v1, directory, "source-v1")
        dependency.write_text('export let value: int = 2;\n', encoding="utf-8")
        phases_v2 = run(binary, entry, directory, "source-v2", "BAD\n")
        if "source.parse" not in phases_v2 or "artifact.load" in phases_v2:
            raise RuntimeError("source-v2: changed dependency did not return to source execution")
        result["observations"] = [
            {"label": "source-v1", "optimizedPromotion": True},
            {"label": "source-v2", "changedDependencyObserved": True},
        ]
    elif module == "program":
        assert artifact_root is not None
        v1 = artifact_root / "entry-v1.vjp"
        build(binary, entry, v1, directory, "program-v1-build")
        phases_v1 = run(binary, v1, directory, "program-v1", "ONE\n")
        if "artifact.execution-image-decode" not in phases_v1:
            raise RuntimeError("program-v1: checked program was not admitted")
        require_optimized_execution(phases_v1, directory, "program-v1")
        dependency.write_text('export let value: int = 2;\n', encoding="utf-8")
        old_phases = run(binary, v1, directory, "program-v1-after-change", "ONE\n")
        if "artifact.execution-image-decode" not in old_phases:
            raise RuntimeError("program-v1-after-change: retained artifact was not admitted")
        v2 = artifact_root / "entry-v2.vjp"
        build(binary, entry, v2, directory, "program-v2-build")
        new_phases = run(binary, v2, directory, "program-v2", "BAD\n")
        if "artifact.execution-image-decode" not in new_phases:
            raise RuntimeError("program-v2: rebuilt checked program was not admitted")
        result["observations"] = [
            {"label": "program-v1", "optimizedPromotion": True},
            {"label": "program-v1-after-change", "retainedOldValue": True},
            {"label": "program-v2", "changedDependencyObserved": True},
        ]
        result["artifacts"] = {p.name: digest(p) for p in (v1, v2)}
    elif module == "aot":
        assert artifact_root is not None
        v1 = artifact_root / "entry-v1-aot.vjp"
        build(binary, entry, v1, directory, "aot-v1-build", aot=True)
        phases_v1 = run(binary, v1, directory, "aot-v1", "ONE\n")
        if "artifact.native-image-decode" not in phases_v1 or "artifact.load" not in phases_v1:
            raise RuntimeError("aot-v1: native artifact was not admitted")
        dependency.write_text('export let value: int = 2;\n', encoding="utf-8")
        old_phases = run(binary, v1, directory, "aot-v1-after-change", "ONE\n")
        if "artifact.native-image-decode" not in old_phases or "artifact.load" not in old_phases:
            raise RuntimeError("aot-v1-after-change: retained AOT artifact was not admitted")
        v2 = artifact_root / "entry-v2-aot.vjp"
        build(binary, entry, v2, directory, "aot-v2-build", aot=True)
        new_phases = run(binary, v2, directory, "aot-v2", "BAD\n")
        if "artifact.native-image-decode" not in new_phases or "artifact.load" not in new_phases:
            raise RuntimeError("aot-v2: rebuilt AOT artifact was not admitted")
        result["observations"] = [
            {"label": "aot-v1", "nativeAdmission": True},
            {"label": "aot-v1-after-change", "retainedOldValue": True},
            {"label": "aot-v2", "changedDependencyObserved": True},
        ]
        result["artifacts"] = {p.name: digest(p) for p in (v1, v2)}
    else:
        raise ValueError(f"unknown promotion-invalidation module: {module}")
    result["status"] = "passed-scoped-module"
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path,
                        help="retain the authenticated mutation acquisition at this directory")
    parser.add_argument("--module", choices=("source", "program", "aot"),
                        help="run one isolated source/program/AOT invalidation module")
    parser.add_argument("--artifact-root", type=Path,
                        help="write generated VJP artifacts outside the evidence directory")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    repository = Path(__file__).resolve().parents[3]
    if args.evidence:
        evidence = args.evidence.resolve()
        if evidence.exists() and any(p.name != "acquisition-plan.json" for p in evidence.iterdir()):
            raise RuntimeError(f"evidence directory is not empty: {evidence}")
        evidence.mkdir(parents=True, exist_ok=True)
        scope = nullcontext(evidence)
    else:
        scope = tempfile.TemporaryDirectory(prefix=".vj-promotion-invalidation.", dir=repository)
    with scope as raw:
        directory = raw if isinstance(raw, Path) else Path(raw)
        if args.module is not None:
            if args.evidence is None:
                raise ValueError("--module requires --evidence")
            artifact_root = args.artifact_root.resolve() if args.artifact_root else None
            if args.module in {"program", "aot"}:
                if artifact_root is None or artifact_root == directory:
                    raise ValueError(f"{args.module} module requires a separate --artifact-root")
                artifact_root.mkdir(parents=True, exist_ok=False)
            elif artifact_root is not None:
                raise ValueError("source module does not generate VJP artifacts")
            result = run_module(binary, directory, artifact_root, args.module)
            result["artifactRoot"] = str(artifact_root) if artifact_root else None
            (directory / "module-result.json").write_text(
                json.dumps(result, indent=2) + "\n", encoding="utf-8")
            print(json.dumps({"status": result["status"], "module": args.module,
                              "producerSha256": result["producerSha256"]}))
            return 0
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
        if not required <= source_phases:
            missing = sorted(required - source_phases)
            raise RuntimeError(f"source-v1: promotion evidence missing: {missing}")
        require_optimized_execution(source_phases, directory, "source-v1")
        artifact = directory / "entry-v1.vjp"
        built = subprocess.run([str(binary), "build", str(entry), "--emit", "program", "-o", str(artifact)],
                               capture_output=True, text=True, timeout=120, check=False)
        if built.returncode != 0:
            raise RuntimeError(f"artifact build failed: {built.stderr}")
        artifact_phases = run(binary, artifact, directory, "artifact-v1", "ONE\n")
        if "artifact.execution-image-decode" not in artifact_phases:
            raise RuntimeError("artifact-v1: checked program was not admitted")
        require_optimized_execution(artifact_phases, directory, "artifact-v1")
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
