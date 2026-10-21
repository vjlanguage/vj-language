#!/usr/bin/env python3
"""Validate ordinary generic execution, concrete roots and source provenance."""

import argparse
from collections import Counter
import json
from pathlib import Path
import shutil

from semantic_function_provenance_test import acquire, digest, runtime_owners


CASES = {
    "twoInstances": ("semanticUnitResults/genericTwoInstances.vj", b"GENERIC_INT_41\nGENERIC_STRING_ok\n"),
    "closures": ("semanticUnitResults/genericClosures.vj", b"GENERIC_CLOSURE_INT_41\nGENERIC_CLOSURE_STRING_ok\n"),
    "nestedArrays": ("semanticUnitResults/genericNestedArrays.vj", b"GENERIC_ARRAY_INT_41\nGENERIC_ARRAY_STRING_ok\n"),
    "recursion": ("semanticUnitResults/genericFiniteRecursion.vj", "".join(
        f"GENERIC_STEP_{step}\n" for step in range(8, -1, -1)).encode() + b"GENERIC_RECURSION_41\n"),
    "phantom": ("semanticUnitResults/genericPhantomArguments.vj", b"GENERIC_PHANTOM_82\n"),
    "forwarding": ("executableGenericRoots/forwarding.vj", b"GENERIC_FORWARDING_PASS\n"),
    "forwardingReverse": ("executableGenericRoots/forwardingReverse.vj", b"GENERIC_FORWARDING_REVERSE_PASS\n"),
    "globals": ("executableGenericRoots/globalCalls.vj", b"GENERIC_GLOBAL_CALLS_PASS\n"),
    "functionValues": ("executableGenericRoots/functionValues.vj", b"CONCRETE_FUNCTION_VALUES_PASS\n"),
}


def package_provenance(records: list[dict], fixture: Path) -> list[tuple[int, str, int, int]]:
    """Check exact declaration counts and unique package-owned function identities."""
    locations = {}
    owners = {}
    declarations = {}
    totals = []
    for record in records:
        phase = record.get("phase", "")
        if phase.startswith("cpp.semantic-package.location."):
            identity, location = phase.removeprefix("cpp.semantic-package.location.").split(".", 1)
            path = Path(bytes.fromhex(location).decode())
            if identity in locations or path.parent != fixture or path.name not in {"app", "blue", "red"}:
                raise AssertionError("invalid or duplicate package provenance")
            locations[identity] = path.name
        if phase.startswith("cpp.semantic-function.owner."):
            slot, package, symbol, kind = phase.removeprefix("cpp.semantic-function.owner.").split(".")
            if int(slot) in owners:
                raise AssertionError("duplicate function owner")
            owners[int(slot)] = (package, int(symbol), int(kind))
        if phase.startswith("cpp.semantic-function.declaration."):
            slot, path, offset, name = phase.removeprefix("cpp.semantic-function.declaration.").split(".")
            if int(slot) in declarations:
                raise AssertionError("duplicate declaration provenance")
            declarations[int(slot)] = (Path(bytes.fromhex(path).decode()), int(offset), bytes.fromhex(name).decode())
        if record.get("metric") == "cpp.semantic-function.bound-count":
            totals.append(record["value"])
    if len(locations) != 3 or set(locations.values()) != {"app", "blue", "red"} or totals != [17]:
        raise AssertionError("generic package catalog count differs")
    if set(owners) != set(range(17)) or set(declarations) != set(owners):
        raise AssertionError("generic function provenance is incomplete")
    observed = Counter()
    sequences = {name: [] for name in locations.values()}
    local_ids = {name: [] for name in locations.values()}
    rows = []
    for slot, (identity, local, kind) in sorted(owners.items()):
        name = locations[identity]
        path, offset, declaration = declarations[slot]
        source = fixture / name / ("entry.vj" if name == "app" else "index.vj")
        text = source.read_text()
        prefix = "let " if declaration in {"firstReader", "secondReader"} else "func "
        expected_offset = text.index(prefix + declaration)
        if prefix == "func ":
            expected_offset += len(prefix)
        if path != source or offset != expected_offset:
            raise AssertionError("generic declaration origin differs from the pinned source")
        observed[(name, declaration, kind)] += 1
        local_ids[name].append(local)
        sequences[name].append((local, declaration, kind))
        rows.append((slot, identity, local, kind))
    expected = Counter({("app", "main", 0): 1})
    for name in ("blue", "red"):
        expected.update({(name, "exercise", 0): 1, (name, "identity", 0): 2,
                         (name, "exercise", 1): 1, (name, "firstReader", 1): 1,
                         (name, "secondReader", 1): 1, (name, "firstReader", 2): 1,
                         (name, "secondReader", 2): 1})
    if observed != expected or any(len(ids)!=len(set(ids)) for ids in local_ids.values()):
        raise AssertionError("generic declaration counts or local identities differ")
    return rows


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    producer = digest(binary)
    (output / "producer.json").write_text(json.dumps({"path": str(binary), "sha256": producer}, indent=2))
    repository = Path(__file__).resolve().parents[3]
    fixture = output / "fixture"
    fixture.mkdir()
    for relative, _ in CASES.values():
        target = fixture / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(repository / "tests/integration" / relative, target)
    shutil.copytree(repository / "tests/integration/genericPackageOwner", fixture / "packages")
    negative = fixture / "uninstantiatedValue.vj"
    shutil.copy2(repository / "tests/integration/executableGenericRoots/uninstantiatedValue.vj", negative)
    cases = {**CASES, "packages": ("packages/app/entry.vj", b"GENERIC_PACKAGE_OWNER_PASS\n")}
    accepted = {}
    for name, (relative, expected) in cases.items():
        lane = output / name
        lane.mkdir()
        entry = fixture / relative
        source = acquire(binary, lane, "source", ["run", str(entry)], expected, True)
        repeat = acquire(binary, lane, "repeat", ["run", str(entry)], expected, True)
        if name == "packages" and package_provenance(source, fixture / "packages") != package_provenance(repeat, fixture / "packages"):
            raise AssertionError("unchanged generic source produced different logical identities")
        if name == "packages":
            runtime_owners(source, package_provenance(source, fixture / "packages"))
            runtime_owners(repeat, package_provenance(source, fixture / "packages"))
        for mode in ("artifact", "aot"):
            artifact = lane / f"{mode}.program"
            command = ["build", str(entry), "--emit", "program", "-o", str(artifact)]
            if mode == "aot":
                command.append("--aot")
            acquire(binary, lane, f"{mode}-build", command)
            records = acquire(binary, lane, mode, ["run", str(artifact)], expected, True)
            if name == "packages":
                runtime_owners(records, package_provenance(source, fixture / "packages"))
            phases = {record.get("phase") for record in records}
            if "artifact.load" not in phases or (mode == "aot" and "artifact.native-image-decode" not in phases):
                raise AssertionError(f"{name}/{mode} lacks authenticated lane evidence")
        accepted[name] = {"sourceRuns": 2, "artifactRuns": 1, "aotRuns": 1}
        (output / "accepted-cases.json").write_text(json.dumps(accepted, indent=2))
    try:
        acquire(binary, output, "negative", ["run", str(negative)])
    except AssertionError:
        pass  # Check the precise retained rejection below, including timeout/status.
    status = json.loads((output / "negative.json").read_text())
    if status["exit"] != 1 or status["timedOut"] or (output / "negative.stdout").read_bytes() or \
            "generic callable value lacks checked concrete arguments" not in (output / "negative.stderr").read_text():
        raise AssertionError("uninstantiated function value lacks its required checked rejection")
    if digest(binary) != producer:
        raise AssertionError("producer changed during acquisition")
    (output / "acceptance.json").write_text(json.dumps({
        "cases": accepted, "uninstantiatedValue": "rejected before user output",
        "runtimePackagePartition": "unverified", "replacementGate": "not passed",
        "performanceMetrics": "unknown", "nodeRatios": "unknown",
    }, indent=2))
    print("EXECUTABLE_GENERIC_ROOTS_PASS")


if __name__ == "__main__":
    main()
