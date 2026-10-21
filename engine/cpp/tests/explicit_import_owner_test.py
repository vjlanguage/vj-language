#!/usr/bin/env python3
"""Qualify checked prelude and explicit import ownership on ordinary CLI paths."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import shutil
import subprocess

PLANNED_CHECKS = 78


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def qualify(binary: Path, output: Path) -> None:
    producer = digest(binary)
    shutil.copy2(binary, output / "producer")
    shutil.copy2(Path(__file__), output / "checker.py")
    acquisition = {"status": "running", "producer": {"path": str(binary), "sha256": producer},
                   "checkerSha256": digest(Path(__file__)), "plannedChecks": PLANNED_CHECKS}
    (output / "acquisition.json").write_text(json.dumps(acquisition, indent=2) + "\n")
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith("VJ_")}
    results = []
    dependency_inputs = {}
    for directory in (binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"):
        if directory.is_dir():
            for path in directory.rglob("*"):
                if path.is_file():
                    dependency_inputs[str(path)] = digest(path)
    acquisition["dependencyInputs"] = dependency_inputs
    (output / "acquisition.json").write_text(json.dumps(acquisition, indent=2) + "\n")

    def run(label: str, arguments: list[str], *, diagnostic: bytes | None = None,
            expected: bytes | None = None) -> None:
        command = [str(binary), arguments[0], "--no-env", *arguments[1:]]
        inputs = {str(path): digest(path) for path in fixture.rglob("*") if path.is_file()}
        for argument in arguments[1:]:
            path = Path(argument)
            if path.is_file():
                inputs[str(path)] = digest(path)
        record = {"command": command, "state": "running", "inputs": inputs,
                  "producerSha256": digest(binary), "checkerSha256": acquisition["checkerSha256"],
                  "expectedDiagnostic": diagnostic.decode() if diagnostic else None}
        record_path = output / f"{label}.json"
        record_path.write_text(json.dumps(record, indent=2) + "\n")
        timed_out = False
        with (output / f"{label}.stdout").open("wb") as stdout, \
                (output / f"{label}.stderr").open("wb") as stderr:
            try:
                process = subprocess.Popen(command, env=environment, stdout=stdout,
                                           stderr=stderr, start_new_session=True)
            except OSError as error:
                record.update(state="launch-failed", error=str(error), passed=False)
                record_path.write_text(json.dumps(record, indent=2) + "\n")
                raise
            try:
                code = process.wait(timeout=120)
            except subprocess.TimeoutExpired:
                timed_out = True
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                code = process.wait()
        stdout = (output / f"{label}.stdout").read_bytes()
        stderr = (output / f"{label}.stderr").read_bytes()
        valid = not timed_out and (
            code == 1 and not stdout and diagnostic in stderr if diagnostic is not None
            else code == 0 and not stderr and (expected is None or stdout == expected))
        valid = valid and digest(binary) == producer == record["producerSha256"]
        valid = valid and all(digest(Path(path)) == identity for path, identity in inputs.items())
        valid = valid and all(digest(Path(path)) == identity
                              for path, identity in dependency_inputs.items())
        record.update(state="completed", exit=code, timedOut=timed_out, passed=valid)
        record_path.write_text(json.dumps(record, indent=2) + "\n")
        results.append({"label": label, "passed": valid})
        acquisition.update(status="running" if valid else "failed", cases=results)
        (output / "acquisition.json").write_text(json.dumps(acquisition, indent=2) + "\n")
        if not valid:
            raise AssertionError(f"{label}: inspect retained stdout/stderr")

    fixture = output / "fixture"
    fixture.mkdir()
    for module in ("app", "custom"):
        (fixture / module).mkdir()
    (fixture / "vj.json").write_text(json.dumps({
        "manifestVersion": 1, "workspace": {"members": ["app", "custom"]}}))
    for module, entry in (("app", "entry.vj"), ("custom", "index.vj")):
        manifest = {"manifestVersion": 1, "name": module, "version": "1.0.0",
                    "entry": entry, "exports": {".": entry}}
        if module == "app":
            manifest["dependencies"] = {"custom": {"path": "../custom"}}
        (fixture / module / "vj.json").write_text(json.dumps(manifest))
    (fixture / "custom/index.vj").write_text(
        "export func len(value: string) -> int { return 111 }\n"
        "export func assert(value: string) -> int { return 333 }\n")
    (fixture / "app/local.vj").write_text(
        "export func len(value: string) -> int { return 222 }\n")
    (fixture / "app/sibling.vj").write_text(
        'import { len } from "std.string"\n'
        'export func siblingLength() -> int { return len("abc") }\n')
    sources = {
        "package": 'import { len } from "custom"\n',
        "relative": 'import { len } from "./local.vj"\n',
        "alias": 'import { len as chosen } from "custom"\n',
        "standard": 'import { len } from "std.string"\n',
        "hostIdentity": 'import { assert } from "custom"\n',
    }
    for name, imported in sources.items():
        function = "chosen" if name == "alias" else "assert" if name == "hostIdentity" else "len"
        expected_value = {"relative": 222, "standard": 3, "hostIdentity": 333}.get(name, 111)
        source = fixture / "app" / f"{name}.vj"
        source.write_text('import io from "std.io"\n' + imported +
                          'import { siblingLength } from "./sibling.vj"\n' +
                          f"func main() -> int {{\n    let callable = {function}\n"
                          f'    if {function}("abc") != {expected_value} {{ return 1 }}\n'
                          f'    if callable("abc") != {expected_value} {{ return 2 }}\n'
                          '    if siblingLength() != 3 { return 3 }\n'
                          '    io.print("EXPLICIT_IMPORT_OWNER_PASS")\n    return 0\n}\n')
        run(f"{name}-check", ["check", str(source)])
        run(f"{name}-source", ["run", str(source)], expected=b"EXPLICIT_IMPORT_OWNER_PASS\n")
        for lane, options in (("program", []), ("aot", ["--aot"])):
            artifact = output / f"{name}-{lane}.vjp"
            run(f"{name}-{lane}-build", ["build", str(source), "--emit", "program",
                                       *options, "-o", str(artifact)])
            run(f"{name}-{lane}", ["run", str(artifact)], expected=b"EXPLICIT_IMPORT_OWNER_PASS\n")
    for name, imported in {
        "duplicate": 'import { len } from "custom"\nimport { len } from "./local.vj"\n',
        "missing": 'import { absent as len } from "custom"\n',
        "same-list": 'import { len, len } from "custom"\n',
    }.items():
        source = fixture / "app" / f"{name}.vj"
        source.write_text('import io from "std.io"\n' + imported +
                          'func main() -> int { io.print("UNEXPECTED_EFFECT"); return 0 }\n')
        for command in ("check", "run"):
            run(f"{name}-{command}", [command, str(source)], diagnostic=(
                b"does not export 'absent'" if name == "missing"
                else b"Imported symbol already declared"))
    source = fixture / "app/publicApi.vj"
    source.write_text('''import io from "std.io"
import strings from "std.string"
import clock from "std.clock"
func main() -> int {
    mut values: [int] = [3, 5]
    values.append(7)
    if values.length != 3 { return 1 }
    if values[2] != 7 { return 2 }
    if strings.len("é") != 1 { return 3 }
    if strings.byteLen("é") != 2 { return 4 }
    if strings.fromInt(42) != "42" { return 5 }
    if clock.monotonicTimeMilliseconds() < 0 { return 6 }
    assert(true, "core direct capability")
    let check = assert
    check(true, "core capability value")
    io.print("PRELUDE_PUBLIC_API_PASS")
    return 0
}
''')
    run("publicApi-check", ["check", str(source)])
    run("publicApi-source", ["run", str(source)], expected=b"PRELUDE_PUBLIC_API_PASS\n")
    for lane, options in (("program", []), ("aot", ["--aot"])):
        artifact = output / f"publicApi-{lane}.vjp"
        run(f"publicApi-{lane}-build", ["build", str(source), "--emit", "program",
                                      *options, "-o", str(artifact)])
        run(f"publicApi-{lane}", ["run", str(artifact)], expected=b"PRELUDE_PUBLIC_API_PASS\n")
    for name, failure in (("directAssertion", 'assert(false, "CORE_PRELUDE_ASSERT_FAILURE")'),
                          ("callableAssertion", 'let fail = assert\n    fail(false, "CORE_PRELUDE_ASSERT_FAILURE")')):
        source = fixture / "app" / f"{name}.vj"
        source.write_text('import io from "std.io"\nfunc main() -> int {\n    ' + failure +
                          '\n    io.print("UNEXPECTED_EFFECT")\n    return 0\n}\n')
        run(f"{name}-check", ["check", str(source)])
        run(f"{name}-source", ["run", str(source)], diagnostic=b"CORE_PRELUDE_ASSERT_FAILURE")
        for lane, options in (("program", []), ("aot", ["--aot"])):
            artifact = output / f"{name}-{lane}.vjp"
            run(f"{name}-{lane}-build", ["build", str(source), "--emit", "program",
                                       *options, "-o", str(artifact)])
            run(f"{name}-{lane}", ["run", str(artifact)], diagnostic=b"CORE_PRELUDE_ASSERT_FAILURE")
    # Retired spellings are exact historical negative fixture data, not new APIs.
    for name, spelling in (("retiredLength", "len"), ("retiredClock", "clock"),
                           ("retiredMap", "map_new"), ("retiredFormat", "str"),
                           ("retiredFlush", "flush"), ("retiredRead", "readln")):
        dependency = fixture / "app" / f"{name}Dependency.vj"
        dependency.write_text(f"export func probe() -> void {{ let hidden = {spelling} }}\n")
        source = fixture / "app" / f"{name}.vj"
        source.write_text('import io from "std.io"\n' +
                          f'import {{ probe }} from "./{dependency.name}"\n' +
                          'func main() -> int { io.print("UNEXPECTED_EFFECT"); return 0 }\n')
        diagnostic = f"Undefined variable '{spelling}'".encode()
        for command in ("check", "run"):
            run(f"{name}-{command}", [command, str(source)], diagnostic=diagnostic)
        for lane, options in (("program", []), ("aot", ["--aot"])):
            artifact = output / f"{name}-{lane}.vjp"
            run(f"{name}-{lane}", ["build", str(source), "--emit", "program", *options,
                                  "-o", str(artifact)], diagnostic=diagnostic)
            if artifact.exists():
                raise AssertionError("rejected static dependency published an artifact")
    if len(results) != PLANNED_CHECKS:
        raise AssertionError("acquisition differs from its declared case population")
    if digest(binary) != producer:
        raise AssertionError("producer changed during acquisition")
    inputs = {str(path.relative_to(output)): digest(path)
              for path in fixture.rglob("*") if path.is_file()}
    (output / "acceptance.json").write_text(json.dumps({
        "status": "passed", "purpose": "correctness only; not performance",
        "producer": {"path": str(binary), "sha256": producer},
        "checkerSha256": digest(Path(__file__)), "inputs": inputs,
        "dependencyInputs": dependency_inputs,
        "artifacts": {str(path.relative_to(output)): digest(path)
                      for path in output.glob("*.vjp")}, "cases": results,
    }, indent=2) + "\n")
    acquisition.update(status="passed")
    (output / "acquisition.json").write_text(json.dumps(acquisition, indent=2) + "\n")
    print(json.dumps({"status": "passed", "checks": len(results)}))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    try:
        qualify(binary, output)
    except Exception as error:
        path = output / "acquisition.json"
        record = json.loads(path.read_text()) if path.exists() else {}
        record.update(status="failed", error=f"{type(error).__name__}: {error}")
        record["unobservedChecks"] = PLANNED_CHECKS - len(record.get("cases", []))
        path.write_text(json.dumps(record, indent=2) + "\n")
        for command_path in output.glob("*.json"):
            command = json.loads(command_path.read_text())
            if command.get("state") == "running":
                command.update(state="acquisition-error", error=record["error"], passed=False)
                command_path.write_text(json.dumps(command, indent=2) + "\n")
        raise


if __name__ == "__main__":
    main()
