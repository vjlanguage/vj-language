#!/usr/bin/env python3
"""Qualify initializer failure isolation on ordinary source/program/AOT paths."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess

PLANNED_CHECKS = 30


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def save(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n")


def qualify(binary, output):
    producer = digest(binary)
    shutil.copy2(binary, output / "producer")
    shutil.copy2(Path(__file__), output / "checker.py")
    fixture = output / "fixture"
    fixture.mkdir()
    sources = {
        "ordered": 'import dependency from "./orderedDependency.vj"\nimport io from "std.io"\nfunc initializeRoot() -> int { io.print("ROOT_READY"); return dependency.value() + 2 }\nlet state: int = initializeRoot()\nfunc main() -> int { if state != 42 { return 1 }; io.print("MAIN_READY"); return 0 }\n',
        "plain": 'import io from "std.io"\nfunc main() -> int { io.print("ENTRY_READY"); return 0 }\n',
        "entryFailure": 'import io from "std.io"\nfunc main() -> int { assert(false, "ENTRY_FAILURE"); io.print("MAIN_EFFECT"); return 0 }\n',
        "globalFailure": 'import io from "std.io"\nfunc initialize() -> int { assert(false, "INITIALIZER_FAILURE"); return 7 }\nfunc later() -> int { io.print("LATER_EFFECT"); return 8 }\nlet state: int = initialize()\nlet nextState: int = later()\nfunc main() -> int { io.print("MAIN_EFFECT"); return 0 }\n',
        "dependencyFailure": 'import dependency from "./failingDependency.vj"\nimport io from "std.io"\nfunc initializeRoot() -> int { io.print("ROOT_EFFECT"); return dependency.value() }\nlet state: int = initializeRoot()\nfunc main() -> int { io.print("MAIN_EFFECT"); return 0 }\n',
    }
    for name, text in sources.items():
        (fixture / (name + ".vj")).write_text(text)
    (fixture / "orderedDependency.vj").write_text('import io from "std.io"\nfunc initializeDependency() -> int { io.print("DEPENDENCY_READY"); return 40 }\nlet seed: int = initializeDependency()\nexport func value() -> int { return seed }\n')
    (fixture / "failingDependency.vj").write_text('import io from "std.io"\nfunc initializeDependency() -> int { io.print("INIT_BEGIN"); assert(false, "DEPENDENCY_INITIALIZER_FAILURE"); return 40 }\nlet seed: int = initializeDependency()\nexport func value() -> int { return seed }\n')
    fixture_inputs = {str(p): digest(p) for p in fixture.rglob("*") if p.is_file()}
    dependencies = {}
    for directory in (binary.parent.parent / "stdlib", binary.parent.parent / "cpp-runtime/stdlib"):
        if directory.is_dir():
            dependencies.update({str(p): digest(p) for p in directory.rglob("*") if p.is_file()})
    acquisition = {"status": "running", "plannedChecks": PLANNED_CHECKS,
                   "producer": {"path": str(binary), "sha256": producer},
                   "checkerSha256": digest(Path(__file__)), "fixtureInputs": fixture_inputs,
                   "dependencyInputs": dependencies, "cases": []}
    save(output / "acquisition.json", acquisition)
    environment = {k: v for k, v in os.environ.items() if not k.startswith("VJ_")}

    def run(label, arguments, stdout_expected=b"", error_pattern=None):
        command = [str(binary), arguments[0], "--no-env", *arguments[1:]]
        inputs = dict(fixture_inputs)
        inputs.update({str(Path(arg)): digest(Path(arg)) for arg in arguments[1:]
                       if Path(arg).is_file()})
        record = {"command": command, "state": "running", "inputs": inputs,
                  "producerSha256": digest(binary), "expectedStdout": stdout_expected.decode(),
                  "errorPattern": error_pattern.decode() if error_pattern else None}
        path = output / (label + ".json")
        save(path, record)
        try:
            with (output / (label + ".stdout")).open("wb") as stdout, (output / (label + ".stderr")).open("wb") as stderr:
                process = subprocess.Popen(command, env=environment, stdout=stdout, stderr=stderr,
                                           start_new_session=True)
                try:
                    code = process.wait(timeout=120)
                except subprocess.TimeoutExpired:
                    try:
                        os.killpg(process.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                    process.wait()
                    record.update(state="timeout", passed=False)
                    raise
            stdout = (output / (label + ".stdout")).read_bytes()
            stderr = (output / (label + ".stderr")).read_bytes()
            passed = stdout == stdout_expected and (
                code == 1 and re.fullmatch(error_pattern, stderr) is not None if error_pattern
                else code == 0 and stderr == b"")
            passed = passed and digest(binary) == producer == record["producerSha256"]
            passed = passed and all(digest(Path(p)) == identity for p, identity in inputs.items())
            passed = passed and all(digest(Path(p)) == identity for p, identity in dependencies.items())
            record.update(state="completed", exit=code, passed=passed)
            if not passed:
                raise AssertionError(label + ": inspect retained stdout/stderr")
        except OSError as error:
            record.update(state="launch-failed", error=str(error), passed=False)
            raise
        finally:
            save(path, record)
            acquisition["cases"].append({"label": label, "passed": record.get("passed", False)})
            save(output / "acquisition.json", acquisition)

    expectations = {
        "ordered": (b"DEPENDENCY_READY\nROOT_READY\nMAIN_READY\n", None),
        "plain": (b"ENTRY_READY\n", None),
        "entryFailure": (b"", rb"Error: ENTRY_FAILURE\n"),
        "globalFailure": (b"", rb"Error: initializer [0-9]+: INITIALIZER_FAILURE\n"),
        "dependencyFailure": (b"INIT_BEGIN\n", rb"Error: initializer [0-9]+: DEPENDENCY_INITIALIZER_FAILURE\n"),
    }
    for name, (expected, error_pattern) in expectations.items():
        source = fixture / (name + ".vj")
        run(name + "-check", ["check", str(source)])
        run(name + "-source", ["run", str(source)], expected, error_pattern)
        for lane, options in (("program", []), ("aot", ["--aot"])):
            artifact = output / (name + "-" + lane + ".vjp")
            run(name + "-" + lane + "-build", ["build", str(source), "--emit", "program",
                *options, "-o", str(artifact)],
                f"=== Build Succeeded ===\n  Checked program: {artifact}\n".encode())
            run(name + "-" + lane, ["run", str(artifact)], expected, error_pattern)
    assert len(acquisition["cases"]) == PLANNED_CHECKS
    acquisition.update(status="passed", unobservedChecks=0, performance="unknown", nodeComparisons="not run")
    save(output / "acquisition.json", acquisition)
    save(output / "acceptance.json", acquisition)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    try:
        qualify(args.binary.resolve(), output)
    except Exception as error:
        path = output / "acquisition.json"
        report = json.loads(path.read_text()) if path.exists() else {"cases": []}
        report.update(status="failed", error=str(error), plannedChecks=PLANNED_CHECKS,
                      unobservedChecks=PLANNED_CHECKS - len(report["cases"]))
        save(path, report)
        print(json.dumps({"status": "failed", "error": str(error), "observed": len(report["cases"])}))
        return 1
    print(json.dumps({"status": "passed", "checks": PLANNED_CHECKS}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
