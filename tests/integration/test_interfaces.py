#!/usr/bin/env python3
"""Verify VJ interface constraints, dynamic dispatch, linking, and GC retention."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "tests/integration/interfaces"
MODULES = ("dynamic", "cross-module", "gc", "missing-implementation")


def run(command: list[str], *, cwd: Path, env: dict[str, str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=env, text=True,
                          capture_output=True, check=False)


def run_program(binary: Path, fixture: Path, root: Path, env: dict[str, str]) -> None:
    source = run([str(binary), "run", "--no-env", str(fixture)], cwd=root, env=env)
    if source.returncode != 0:
        raise AssertionError((fixture.name, "source", source.returncode,
                              source.stdout, source.stderr))

    package = root / (fixture.stem + ".vjp")
    built = run([str(binary), "build", "--no-env", str(fixture), "--emit", "program",
                 "-o", str(package)], cwd=root, env=env)
    if built.returncode != 0:
        raise AssertionError((fixture.name, "build", built.returncode,
                              built.stdout, built.stderr))
    packaged = run([str(binary), "run", "--no-env", str(package)], cwd=root, env=env)
    if packaged.returncode != 0:
        raise AssertionError((fixture.name, "package", packaged.returncode,
                              packaged.stdout, packaged.stderr))


def run_gc(binary: Path, root: Path, env: dict[str, str]) -> None:
    fixture = FIXTURES / "gcRetention.vj"
    package = root / "gcRetention.vjp"
    trace = root / "gc-source.trace"
    result = run([str(binary), "run", "--no-env", str(fixture)], cwd=root,
                 env=env | {"VJ_STARTUP_TRACE_FILE": str(trace),
                            "VJ_COMPONENT_GC_STRESS": "1"})
    if result.returncode != 0:
        raise AssertionError(("source", result.returncode, result.stdout, result.stderr))
    if not trace.exists() or "cpp.component-gc.collect.complete" not in trace.read_text():
        raise AssertionError(("source", "interface receiver survived without an observed collection"))

    built = run([str(binary), "build", "--no-env", str(fixture), "--emit", "program",
                 "-o", str(package)], cwd=root, env=env)
    if built.returncode != 0:
        raise AssertionError(("gc package build", built.returncode, built.stdout, built.stderr))
    trace = root / "gc-package.trace"
    packaged = run([str(binary), "run", "--no-env", str(package)], cwd=root,
                   env=env | {"VJ_STARTUP_TRACE_FILE": str(trace),
                              "VJ_COMPONENT_GC_STRESS": "1"})
    if packaged.returncode != 0:
        raise AssertionError(("gc package", packaged.returncode,
                              packaged.stdout, packaged.stderr))
    if not trace.exists() or "cpp.component-gc.collect.complete" not in trace.read_text():
        raise AssertionError(("package", "interface receiver survived without an observed collection"))


def run_expected_compile_failure(binary: Path, fixture: Path, root: Path,
                                 env: dict[str, str], names: tuple[str, ...]) -> None:
    result = run([str(binary), "run", "--no-env", str(fixture)], cwd=root, env=env)
    diagnostic = result.stdout + result.stderr
    if result.returncode == 0:
        raise AssertionError((fixture.name + " unexpectedly compiled", diagnostic))
    for name in names:
        if name not in diagnostic:
            raise AssertionError(("missing implementation diagnostic omits " + name, diagnostic))


def run_missing_implementation(binary: Path, root: Path, env: dict[str, str]) -> None:
    run_expected_compile_failure(binary, FIXTURES / "missingMethod.vj", root, env,
                                 ("Speaker", "Dog", "speak"))
    run_expected_compile_failure(binary, FIXTURES / "missingConstraint.vj", root, env,
                                 ("Speaker", "Dog"))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--list-modules", action="store_true")
    selection.add_argument("--module")
    args = parser.parse_args()
    if args.list_modules:
        print("\n".join(MODULES))
        return
    requested = args.module if args.module is not None else os.environ.get("VJ_GA_TEST_MODULE", "")
    if requested and requested not in MODULES:
        parser.error(f"unknown interface test module: {requested}")

    binary = args.binary.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="vj-interfaces-") as temporary:
        root = Path(temporary).resolve()
        env = os.environ.copy()
        env["VJ_ARTIFACT_ROOT"] = str(binary.parent.parent)
        modules = (requested,) if requested else MODULES
        for index, module in enumerate(modules, start=1):
            print(f"running test module: {module}", flush=True)
            if module == "dynamic":
                run_program(binary, FIXTURES / "dynamicDispatch.vj", root, env)
                run_program(binary, ROOT / "tests/misc/testGenericInterfaceInstantiationContract.vj",
                            root, env)
                run_program(binary, ROOT / "tests/misc/testInterfaceDeclarationNativeContract.vj",
                            root, env)
            elif module == "cross-module":
                run_program(binary, FIXTURES / "crossModule.vj", root, env)
            elif module == "gc":
                run_gc(binary, root, env)
            else:
                run_missing_implementation(binary, root, env)
            if requested:
                print(f"GA test module passed [+1/1]: {module}", flush=True)
            else:
                print(f"GA test module passed [+1, {index}]: {module}", flush=True)
    print(f"GA test modules passed [+{len(modules)}]", flush=True)


if __name__ == "__main__":
    main()
