#!/usr/bin/env python3
"""Round-trip exported struct defaults through authenticated semantic packs."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[2]
FIXTURE = Path(__file__).with_name("semanticPackStructDefaults")


def write_capture(path: Path, value: str | bytes | None) -> None:
    if isinstance(value, bytes):
        path.write_bytes(value)
    else:
        path.write_text(value or "")


def write_results(evidence: Path, results: dict) -> None:
    (evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")


def fail(evidence: Path, results: dict, message: str) -> None:
    results["status"] = "failed"
    results["failure"] = message
    write_results(evidence, results)
    raise SystemExit(message)


def require_artifact(evidence: Path, results: dict, name: str, artifact: Path) -> None:
    exists = artifact.is_file()
    size = artifact.stat().st_size if exists else 0
    result = {"name": name, "path": str(artifact), "exists": exists,
              "sizeBytes": size, "accepted": exists and size > 0}
    results["artifacts"].append(result)
    write_results(evidence, results)
    if not result["accepted"]:
        fail(evidence, results, f"{name} was not produced as a non-empty file")


def run_step(evidence: Path, results: dict, name: str, command: list[str],
             environment: dict[str, str], expected_exit: str = "zero") -> subprocess.CompletedProcess:
    try:
        process = subprocess.run(command, cwd=ROOT, env=environment,
                                 capture_output=True, text=True, check=False, timeout=120)
    except subprocess.TimeoutExpired as failure:
        write_capture(evidence / f"{name}.stdout.log", failure.stdout)
        write_capture(evidence / f"{name}.stderr.log", failure.stderr)
        fail(evidence, results, f"{name} timed out after 120 seconds")

    write_capture(evidence / f"{name}.stdout.log", process.stdout)
    write_capture(evidence / f"{name}.stderr.log", process.stderr)
    accepted = process.returncode == 0 if expected_exit == "zero" else process.returncode != 0
    results["steps"].append({
        "name": name,
        "command": command,
        "environment": {key: value for key, value in environment.items()
                        if key.startswith("VJ_")},
        "exitCode": process.returncode,
        "expectedExit": expected_exit,
        "accepted": accepted,
        "stdout": f"{name}.stdout.log",
        "stderr": f"{name}.stderr.log",
    })
    write_results(evidence, results)
    if not accepted:
        fail(evidence, results, f"{name} exited with status {process.returncode}")
    return process


def make_environment(base: dict[str, str], stdlib: Path) -> dict[str, str]:
    return base | {"VJ_STDLIB_PATH": str(stdlib)}


def make_stdlib_snapshot(destination: Path) -> None:
    shutil.copytree(ROOT / "engine/vj/cpp/product/std", destination)
    http_types = destination / "httpTypes.vj"
    http_types.write_text(
        http_types.read_text() + "\n" + (FIXTURE / "library/index.vj").read_text())


def make_entry(path: Path, type_name: str, include_string: bool = False) -> None:
    imports = ('import string from "std.string"\n' if include_string else "")
    function = (f'export func length(value: {type_name}) -> int {{ return string.len(value.text) }}\n'
                if include_string else
                f'export func preserve(value: {type_name}) -> {type_name} {{ return value }}\n')
    path.write_text(imports + f'import {{ {type_name} }} from "std.httpTypes"\n'
                    + function + "func main() -> void {}\n")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    inputs = evidence / "inputs"
    stdlib = inputs / "std"
    make_stdlib_snapshot(stdlib)
    shutil.copy2(Path(__file__).resolve(), inputs / "checker.py")
    shutil.copy2(FIXTURE / "packed/packEntry.vj", inputs / "packEntry.vj")
    shutil.copy2(FIXTURE / "packed/consumer.vj", inputs / "consumer.vj")
    shutil.copy2(FIXTURE / "packed/unsupported.vj", inputs / "unsupported.vj")

    base = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
    base = make_environment(base, stdlib)
    packaging = base | {"VJ_PACKAGE_ALL_FUNCTIONS": "1", "VJ_DISABLE_INSTALLED_PACKAGES": "1"}
    aggregate = evidence / "provider.vjp"
    semantic_pack = evidence / "provider.vjsi"
    artifact = evidence / "consumer.vjp"
    consumer_env = base | {
        "VJ_STDLIB_BYTECODE_AGGREGATE": str(aggregate),
        "VJ_STDLIB_SEMANTIC_PACK": str(semantic_pack),
    }

    results = {
        "status": "running",
        "runtime": str(binary),
        "repositoryHead": subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "worktreeDirty": bool(subprocess.check_output(
            ["git", "status", "--porcelain"], cwd=ROOT, text=True).strip()),
        "artifacts": [],
        "steps": [],
    }
    write_results(evidence, results)

    run_step(evidence, results, "aggregate-build",
             [str(binary), "build", "--no-env", str(inputs / "packEntry.vj"), "-o", str(aggregate)],
             packaging)
    run_step(evidence, results, "semantic-pack-build",
             [str(binary), "build", "--no-env", str(inputs / "packEntry.vj"),
              "--emit", "semantic-pack", "-o", str(semantic_pack)],
             packaging | {"VJ_BYTECODE_AGGREGATE_OUTPUT": str(aggregate)})
    require_artifact(evidence, results, "semantic-pack", semantic_pack)
    run_step(evidence, results, "source-consumer",
             [str(binary), "run", "--no-env", str(inputs / "consumer.vj")], consumer_env)
    run_step(evidence, results, "vjp-build",
             [str(binary), "build", "--no-env", str(inputs / "consumer.vj"), "-o", str(artifact)],
             consumer_env)
    run_step(evidence, results, "vjp-consumer",
             [str(binary), "run", "--no-env", str(artifact)], consumer_env)

    unsupported_output = evidence / "unsupported.vjp"
    unsupported = run_step(
        evidence, results, "unsupported-nonliteral-default",
        [str(binary), "build", "--no-env", str(inputs / "unsupported.vj"),
         "-o", str(unsupported_output)], consumer_env, expected_exit="nonzero")
    diagnostic = "Default for field 'computed' in imported struct 'Defaults' is not a literal"
    unsupported_step = results["steps"][-1]
    unsupported_step["expectedDiagnostic"] = diagnostic
    unsupported_step["diagnosticMatched"] = diagnostic in unsupported.stderr
    unsupported_step["outputAbsent"] = not unsupported_output.exists()
    if not unsupported_step["diagnosticMatched"] or not unsupported_step["outputAbsent"]:
        fail(evidence, results, "non-literal imported default was not rejected at the consumer boundary")
    write_results(evidence, results)

    boundary_inputs = inputs / "boundary"
    boundary_stdlib = boundary_inputs / "std"
    make_stdlib_snapshot(boundary_stdlib)
    boundary_size = 1 << 20
    boundary_value = "x" * boundary_size
    with (boundary_stdlib / "httpTypes.vj").open("a") as http_types:
        http_types.write(
        'export struct LimitValue { text: string = "' + boundary_value + '" }\n')
    boundary_entry = boundary_inputs / "packEntry.vj"
    boundary_consumer = boundary_inputs / "consumer.vj"
    make_entry(boundary_entry, "LimitValue", include_string=True)
    boundary_consumer.write_text(
        'import string from "std.string"\n'
        'import { LimitValue } from "std.httpTypes"\n'
        'func main() -> int { let value = LimitValue {}; '
        f'if string.len(value.text) != {boundary_size} {{ return 1 }} return 0 }}\n')
    boundary_base = make_environment(base, boundary_stdlib)
    boundary_packaging = boundary_base | {
        "VJ_PACKAGE_ALL_FUNCTIONS": "1", "VJ_DISABLE_INSTALLED_PACKAGES": "1"}
    boundary_aggregate = evidence / "boundary-provider.vjp"
    boundary_pack = evidence / "boundary-provider.vjsi"
    boundary_artifact = evidence / "boundary-consumer.vjp"
    boundary_consumer_env = boundary_base | {
        "VJ_STDLIB_BYTECODE_AGGREGATE": str(boundary_aggregate),
        "VJ_STDLIB_SEMANTIC_PACK": str(boundary_pack),
    }
    run_step(evidence, results, "boundary-aggregate-build",
             [str(binary), "build", "--no-env", str(boundary_entry), "-o", str(boundary_aggregate)],
             boundary_packaging)
    run_step(evidence, results, "boundary-semantic-pack-build",
             [str(binary), "build", "--no-env", str(boundary_entry), "--emit", "semantic-pack",
              "-o", str(boundary_pack)],
             boundary_packaging | {"VJ_BYTECODE_AGGREGATE_OUTPUT": str(boundary_aggregate)})
    require_artifact(evidence, results, "boundary-semantic-pack", boundary_pack)
    run_step(evidence, results, "boundary-source-consumer",
             [str(binary), "run", "--no-env", str(boundary_consumer)], boundary_consumer_env)
    run_step(evidence, results, "boundary-vjp-build",
             [str(binary), "build", "--no-env", str(boundary_consumer), "-o", str(boundary_artifact)],
             boundary_consumer_env)
    run_step(evidence, results, "boundary-vjp-consumer",
             [str(binary), "run", "--no-env", str(boundary_artifact)], boundary_consumer_env)

    oversized_inputs = inputs / "oversized"
    oversized_stdlib = oversized_inputs / "std"
    make_stdlib_snapshot(oversized_stdlib)
    oversized_size = boundary_size + 1
    oversized_value = "x" * oversized_size
    with (oversized_stdlib / "httpTypes.vj").open("a") as http_types:
        http_types.write(
            'export struct Oversized { value: string = "' + oversized_value + '" }\n')
    oversized_entry = oversized_inputs / "packEntry.vj"
    make_entry(oversized_entry, "Oversized")
    oversized_base = make_environment(base, oversized_stdlib)
    oversized_packaging = oversized_base | {
        "VJ_PACKAGE_ALL_FUNCTIONS": "1", "VJ_DISABLE_INSTALLED_PACKAGES": "1"}
    oversized_aggregate = evidence / "oversized-provider.vjp"
    oversized_pack = evidence / "oversized-provider.vjsi"
    run_step(evidence, results, "oversized-aggregate-build",
             [str(binary), "build", "--no-env", str(oversized_entry), "-o", str(oversized_aggregate)],
             oversized_packaging)
    oversized_result = run_step(
        evidence, results, "oversized-semantic-pack-build",
        [str(binary), "build", "--no-env", str(oversized_entry), "--emit", "semantic-pack",
         "-o", str(oversized_pack)],
        oversized_packaging | {"VJ_BYTECODE_AGGREGATE_OUTPUT": str(oversized_aggregate)},
        expected_exit="nonzero")
    oversized_step = results["steps"][-1]
    oversized_step["outputAbsent"] = not oversized_pack.exists()
    oversized_step["inputStringBytes"] = oversized_size
    oversized_step["productionError"] = "semantic interface production failed" in oversized_result.stderr
    if not oversized_step["outputAbsent"] or not oversized_step["productionError"]:
        fail(evidence, results, "writer did not reject a default string above the reader limit")

    results["status"] = "passed"
    write_results(evidence, results)
    print("PASS semantic-pack struct defaults, exact reader limit, and oversized rejection")


if __name__ == "__main__":
    main()
