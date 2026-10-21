#!/usr/bin/env python3
"""Validate source package provenance separately from runtime package ownership."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def acquire(binary: Path, output: Path, label: str, arguments: list[str],
            expected: bytes | None = None, trace: bool = False) -> list[dict]:
    environment = os.environ.copy()
    trace_path = output / f"{label}.trace.jsonl"
    environment.pop("VJ_STARTUP_TRACE_FILE", None)
    if trace:
        environment["VJ_STARTUP_TRACE_FILE"] = str(trace_path)
    command = [str(binary), *arguments]
    (output / f"{label}.json").write_text(json.dumps({"command": command, "state": "launching"}, indent=2) + "\n")
    started = time.monotonic()
    timed_out = False
    with (output / f"{label}.stdout").open("wb") as stdout, \
            (output / f"{label}.stderr").open("wb") as stderr:
        process = subprocess.Popen(command, stdout=stdout, stderr=stderr,
                                   env=environment, start_new_session=True)
        try:
            code = process.wait(timeout=120)
        except subprocess.TimeoutExpired:
            timed_out = True
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
            code = 124
    (output / f"{label}.json").write_text(json.dumps({
        "command": command, "exit": code, "timedOut": timed_out,
        "wallSeconds": time.monotonic() - started,
        "purpose": "correctness acquisition; not an acceptance performance metric",
    }, indent=2) + "\n")
    if code != 0:
        raise AssertionError(f"{label} failed: inspect retained stdout/stderr")
    if expected is not None and (output / f"{label}.stdout").read_bytes() != expected:
        raise AssertionError(f"{label} returned an invalid output")
    return [json.loads(line) for line in trace_path.read_text().splitlines()] if trace else []


def bindings(records: list[dict], fixture: Path) -> list[tuple[int, str, int, int]]:
    locations: dict[str, str] = {}
    identities = set()
    rows = []
    totals = []
    declarations = {}
    for record in records:
        phase = record.get("phase", "")
        if phase.startswith("cpp.semantic-package.location."):
            identity, location = phase.removeprefix("cpp.semantic-package.location.").split(".", 1)
            decoded = bytes.fromhex(location).decode()
            matches = [name for name in ("app", "blue", "red") if str(fixture / name) == decoded]
            if len(matches) != 1 or identity in locations:
                raise AssertionError("unexpected or duplicate canonical package location")
            locations[identity] = matches[0]
        if phase.startswith("cpp.semantic-package.identity."):
            identity = phase.removeprefix("cpp.semantic-package.identity.")
            if identity in identities:
                raise AssertionError("duplicate semantic package identity")
            identities.add(identity)
        if phase.startswith("cpp.semantic-function.owner."):
            slot, package, symbol, kind = phase.removeprefix("cpp.semantic-function.owner.").split(".")
            rows.append((int(slot), package, int(symbol), int(kind)))
        if phase.startswith("cpp.semantic-function.declaration."):
            slot, path, offset, name = phase.removeprefix("cpp.semantic-function.declaration.").split(".")
            if int(slot) in declarations:
                raise AssertionError("duplicate source declaration attribution")
            declarations[int(slot)] = (bytes.fromhex(path).decode(), int(offset), bytes.fromhex(name).decode())
        if record.get("metric") == "cpp.semantic-function.bound-count":
            totals.append(record["value"])
    if len(locations) != 3 or identities != set(locations) or totals != [17]:
        raise AssertionError("source catalog/binding count differs from the checked fixture")
    if sorted(slot for slot, _, _, _ in rows) != list(range(17)):
        raise AssertionError("source bindings do not cover each physical slot exactly once")
    if set(declarations) != set(range(17)):
        raise AssertionError("source declaration attribution is incomplete")
    for name, expected_kinds in (("app", {0: 1}), ("blue", {0: 3, 1: 3, 2: 2}),
                                 ("red", {0: 3, 1: 3, 2: 2})):
        package_rows = [row for row in rows if locations.get(row[1]) == name]
        observed = {kind: sum(row[3] == kind for row in package_rows) for kind in expected_kinds}
        if (observed != expected_kinds or len(package_rows) != sum(expected_kinds.values())
                or len({row[2] for row in package_rows}) != len(package_rows)
                or any(not 0 <= row[2] < (1 << 64) for row in package_rows)):
            raise AssertionError(f"{name} lacks its exact unique instance/lambda/initializer bindings")
        expected_names = {("main", 0): 1} if name == "app" else {
            ("exercise", 0): 1, ("echoInteger", 0): 1, ("echoText", 0): 1,
            ("exercise", 1): 1, ("firstReader", 1): 1, ("secondReader", 1): 1,
            ("firstReader", 2): 1, ("secondReader", 2): 1,
        }
        observed_names: dict[tuple[str, int], int] = {}
        source = fixture / name / ("entry.vj" if name == "app" else "index.vj")
        text = source.read_text()
        for slot, _, local, kind in sorted(package_rows):
            path, offset, declaration = declarations[slot]
            if path != str(source) or not 0 <= offset < len(text):
                raise AssertionError("canonical declaration source differs")
            key = (declaration, kind)
            prefix = "let " if declaration.endswith("Reader") else ""
            if key not in expected_names or offset != text.index(prefix + declaration):
                raise AssertionError("source slot does not belong to its exact fixture declaration/kind")
            observed_names[key] = observed_names.get(key, 0) + 1
        if observed_names != expected_names:
            raise AssertionError(f"{name} source callable attribution differs from the fixture")
    return sorted(rows)


def runtime_owners(records: list[dict], expected: list[tuple[int, str, int, int]]) -> None:
    owners: dict[int, tuple[str, int]] = {}
    counts = []
    for record in records:
        phase = record.get("phase", "")
        if phase.startswith("cpp.runtime-function.count."):
            counts.append(int(phase.removeprefix("cpp.runtime-function.count.")))
        if phase.startswith("cpp.runtime-function.owner."):
            physical, package, symbol = phase.removeprefix("cpp.runtime-function.owner.").split(".")
            slot = int(physical)
            if slot in owners or len(package) != 64 or bytes.fromhex(package).hex() != package or not 0 <= int(symbol) < (1 << 64):
                raise AssertionError("duplicate or malformed runtime function owner")
            owners[slot] = (package, int(symbol))
    if counts != [len(owners)] or not owners or set(owners) != set(range(len(owners))) or len(set(owners.values())) != len(owners):
        raise AssertionError("runtime owner rows do not cover their physical layout")
    for slot, package, symbol, _ in expected:
        if owners.get(slot) != (package, symbol):
            raise AssertionError("runtime owner differs from its exact checked source binding")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    arguments = parser.parse_args()
    binary = arguments.binary.resolve(strict=True)
    output = arguments.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    producer = digest(binary)
    (output / "producer.json").write_text(json.dumps({"path": str(binary), "sha256": producer}, indent=2) + "\n")
    repository = Path(__file__).resolve().parents[3]
    fixture = output / "fixture"
    shutil.copytree(repository / "tests/integration/semanticFunctionOwner", fixture)
    entry = fixture / "app/entry.vj"
    expected = b"SEMANTIC_FUNCTION_OWNER_PASS\n"
    source_records = acquire(binary, output, "source", ["run", str(entry)], expected, True)
    repeat_records = acquire(binary, output, "repeat", ["run", str(entry)], expected, True)
    first = bindings(source_records, fixture)
    repeated = bindings(repeat_records, fixture)
    runtime_owners(source_records, first)
    runtime_owners(repeat_records, first)
    if first != repeated:
        raise AssertionError("unchanged checked input produced different logical source symbols")
    artifact = output / "checked.program"
    acquire(binary, output, "artifact-build", ["build", str(entry), "--emit", "program", "-o", str(artifact)])
    artifact_trace = acquire(binary, output, "artifact", ["run", str(artifact)], expected, True)
    aot = output / "aot.program"
    acquire(binary, output, "aot-build", ["build", str(entry), "--emit", "program", "--aot", "-o", str(aot)])
    aot_trace = acquire(binary, output, "aot", ["run", str(aot)], expected, True)
    for lane, records in (("artifact", artifact_trace), ("aot", aot_trace)):
        runtime_owners(records, first)
        if not any(record.get("phase") == "artifact.load" for record in records):
            raise AssertionError(f"{lane} did not authenticate its checked artifact")
    if not any(record.get("phase") == "artifact.native-image-decode" for record in aot_trace):
        raise AssertionError("AOT image validation was not observed")
    if digest(binary) != producer:
        raise AssertionError("producer changed during acquisition")
    (output / "acceptance.json").write_text(json.dumps({
        "sourceBindings": first, "validatedSourceRuns": 2, "validatedArtifactRuns": 1,
        "validatedAotRuns": 1, "runtimePackagePartition": "exact 17 source bindings verified in source, repeat, artifact and AOT",
        "performanceMetrics": "unknown", "nodeRatios": "unknown",
    }, indent=2) + "\n")
    print("SEMANTIC_FUNCTION_PROVENANCE_PASS")


if __name__ == "__main__":
    main()
