#!/usr/bin/env python3
"""Check provider-source invalidation across source, program, and AOT paths."""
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


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path: Path, value: Any) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def source_promotion_observed(phases: set[str]) -> bool:
    """Accept any published coordinated tier after feedback is enabled."""
    published = {
        "cpp.component-tier.jit-published",
        "cpp.component-tier.native-optimized-published",
        "cpp.component-tier.trace-published",
    }
    return "cpp.component-tier.promotion-enabled" in phases and bool(phases & published)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    producer = digest(binary)
    environment = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    # This fixture owns the provider-package invalidation boundary.  It is
    # intentionally a temporary package workspace, not an installed product
    # tree, so installed stdlib package discovery must not participate in the
    # admission result.  Binding an installed semantic pack here makes the
    # checker fail before provider admission when the temporary workspace has
    # no matching installed aggregate owner.
    environment["VJ_DISABLE_INSTALLED_PACKAGES"] = "1"
    commands: list[dict[str, Any]] = []

    def run(label: str, cwd: Path, arguments: list[str]) -> subprocess.CompletedProcess[str]:
        command = [str(binary), *arguments]
        trace = cwd / f"{label}.trace.jsonl"
        cost = cwd / f"{label}.cost.json"
        env = dict(environment, VJ_STARTUP_TRACE_FILE=str(trace),
                   VJ_COMPONENT_COST_PROFILE_FILE=str(cost))
        result = subprocess.run(command, cwd=cwd, env=env, text=True,
                                capture_output=True, timeout=120, check=False)
        phases = []
        if trace.is_file():
            phases = [json.loads(line).get("phase") for line in trace.read_text().splitlines() if line.strip()]
        commands.append({
            "label": label,
            "command": command,
            "cwd": str(cwd),
            "exit": result.returncode,
            "stdout": result.stdout,
            "stderr": result.stderr,
            "tracePhases": sorted({phase for phase in phases if phase}),
        })
        return result

    with tempfile.TemporaryDirectory(prefix="vj-combined-provider-") as temporary:
        root = Path(temporary)
        service = root / "service"
        app = root / "app"
        service.mkdir()
        app.mkdir()
        (service / "interfaces").mkdir()
        (service / "programs").mkdir()
        (service / "vj.json").write_text(json.dumps({
            "manifestVersion": 1,
            "name": "service",
            "version": "1.0.0",
            "entry": "factory.vj",
            "exports": {".": "module.vj"},
            "checked": {"interface": "interfaces/provider.vjsi", "program": "programs/provider.vjp"},
        }) + "\n")
        provider = service / "module.vj"
        provider.write_text(
            'export func echo<T>(input: T) -> T { return input; }\n'
        )
        (service / "factory.vj").write_text(
            'import service from "./module.vj"; func main() -> int { return 0; }\n'
        )
        (app / "vj.json").write_text(json.dumps({
            "manifestVersion": 1,
            "name": "app",
            "version": "1.0.0",
            "entry": "entry.vj",
            "exports": {".": "entry.vj"},
            "dependencies": {"service": {"path": "../service"}},
        }) + "\n")
        entry = app / "entry.vj"
        entry.write_text(
            'import service from "service"; import io from "std.io";\n'
            'func main() { mut i = 0; mut observed = ""; while i < 200000 { observed = service.echo<string>("BODY"); i = i + 1; } io.print(observed); }\n'
        )
        program = app / "app.vjp"
        aot = app / "app-aot.vjp"
        steps: dict[str, bool] = {}
        steps["provider-program"] = run(
            "provider-program", root,
            ["build", str(service / "factory.vj"), "--emit", "program",
             "-o", str(service / "programs/provider.vjp")],
        ).returncode == 0
        steps["provider-interface"] = run(
            "provider-interface", root,
            ["build", str(service / "factory.vj"), "--emit", "semantic-interface",
             "-o", str(service / "interfaces/provider.vjsi")],
        ).returncode == 0
        steps["app-program"] = run(
            "app-program", root,
            ["build", str(entry), "--emit", "program", "-o", str(program)],
        ).returncode == 0
        steps["app-aot"] = run(
            "app-aot", root,
            ["build", str(entry), "--emit", "program", "--aot", "-o", str(aot)],
        ).returncode == 0
        expected = "BODY\n"
        before = run("source-before", root, ["run", str(entry)])
        steps["source-before"] = before.returncode == 0 and before.stdout == expected and not before.stderr
        source_before = next(command for command in commands if command["label"] == "source-before")
        source_phases = set(source_before.get("tracePhases", []))
        steps["source-promotion-before-mutation"] = source_promotion_observed(source_phases)
        original = provider.read_bytes()
        provider.write_bytes(original.replace(b"return input;", b"return input; // MUTATED"))
        stale = run("source-after-provider-mutation", root, ["run", str(entry)])
        steps["source-rejects-stale-provider"] = (
            stale.returncode == 1 and stale.stdout == "" and
            "Declared checked provider rejected before execution" in stale.stderr
        )
        program_run = run("program-after-provider-mutation", root, ["run", str(program)])
        aot_run = run("aot-after-provider-mutation", root, ["run", str(aot)])
        steps["program-artifact-immutable"] = program_run.returncode == 0 and program_run.stdout == expected and not program_run.stderr
        steps["aot-artifact-immutable"] = aot_run.returncode == 0 and aot_run.stdout == expected and not aot_run.stderr
        provider.write_bytes(original)
        restored = run("source-after-restore", root, ["run", str(entry)])
        steps["source-restores"] = restored.returncode == 0 and restored.stdout == expected and not restored.stderr
        if digest(binary) != producer:
            raise RuntimeError("producer changed during acquisition")

        for path in (service / "vj.json", provider, service / "factory.vj", entry,
                     app / "vj.json", program, aot, service / "programs/provider.vjp",
                     service / "interfaces/provider.vjsi", *root.glob("*.trace.jsonl"), *root.glob("*.cost.json")):
            if path.is_file():
                destination = evidence / path.relative_to(root)
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, destination)
        write_json(evidence / "commands.json", commands)
        result = {
            "schema": "vj.combined-provider-invalidation.v1",
            "status": "passed-scoped" if all(steps.values()) else "failed",
            "producerSha256": producer,
            "steps": steps,
            "nodeComparisons": "not run",
            "performanceAcceptance": "unknown",
            "scope": "provider source mutation after source promotion, with stale-source rejection and immutable checked program/AOT artifacts",
        }
        write_json(evidence / "result.json", result)
        write_json(evidence / "acquisition.json", {
            "schema": "vj-combined-provider-invalidation-acquisition/v1",
            "producerSha256": producer,
            "resultSha256": digest(evidence / "result.json"),
            "nodeComparisons": "not run",
            "performanceAcceptance": "unknown",
        })
        print(json.dumps({"status": result["status"], "steps": steps}))
        return 0 if result["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
