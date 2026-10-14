#!/usr/bin/env python3
"""Run the checked-in VM/native capability matrix and compare observable behavior."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
CAPABILITY_MATRIX = {
    "tests/misc/testVmNativeParityCore.vj": "2\n4\n",
    "tests/misc/testArrayLiteralCompositionContract.vj": "21\n7\n",
    "tests/misc/testObjectLiteralCompositionContract.vj": "",
    "tests/misc/testDeferStatementNativeContract.vj": "",
    "tests/misc/testDeferTryFinallyContract.vj": "",
    "tests/misc/testTypedErrorAbiParityMatrix.vj": "",
    "tests/misc/testTypedCollectionsVjValueContract.vj": "",
    "tests/misc/testTypedCollectionsProductAcceptance.vj": "",
    "tests/misc/testModulePackageFfiBoundary.vj": "",
    "tests/misc/testNativeClosureAbiContract.vj": "",
    "tests/misc/testImportBindingContract.vj": "",
    "tests/misc/testCollectionsPublicContract.vj": "",
    "tests/misc/testComptimeExpressionContract.vj": "",
    "tests/misc/testLanguageMacroExpressionContract.vj": "",
    "tests/misc/testLanguageMacroHygieneContract.vj": "",
    "tests/misc/testPreprocessorLanguageMacroComposition.vj": "",
    "tests/misc/testPreprocessorLanguageMacroNameCollision.vj": "",
    "tests/misc/testGenericOperatorOverloadContract.vj": "",
    "tests/module/workstream2/testModuleAliasImport.vj": "",
}


def run(command: list[str]) -> tuple[int, str, str]:
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True)
    return result.returncode, result.stdout, result.stderr


def vm_program_output(stdout: str) -> str:
    """Extract only the program output from the VM driver's phase log."""
    start_marker = "Phase 5: Executing in VM...\n"
    end_marker = "  ✓ VM execution complete"
    start = stdout.find(start_marker)
    if start < 0:
        return stdout
    start += len(start_marker)
    end = stdout.find(end_marker, start)
    return stdout[start:] if end < 0 else stdout[start:end]


def main() -> int:
    failures = []
    for relative_fixture, expected_output in CAPABILITY_MATRIX.items():
        fixture = ROOT / relative_fixture
        vm_code, vm_out, vm_err = run([os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"), "run", str(fixture)])
        with tempfile.TemporaryDirectory(prefix="vj-parity-") as directory:
            executable = Path(directory) / "program.out"
            build_code, build_out, build_err = run([
                os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"), "build", str(fixture),
                "--emit", "exe", "-o", str(executable),
            ])
            native_code, native_out, native_err = run([str(executable)]) if build_code == 0 else (build_code, "", build_err)

        vm_program_out = vm_program_output(vm_out)
        if vm_code != native_code or vm_program_out != native_out or vm_program_out != expected_output:
            failures.append(
                f"{fixture}: expected ({expected_output!r}), VM ({vm_code}, {vm_program_out!r}) != native ({native_code}, {native_out!r})"
            )
        if vm_err != native_err:
            failures.append(f"{fixture}: backend stderr differs")
        print(f"{fixture.relative_to(ROOT)}: vm={vm_code} native={native_code} stdout={vm_program_out!r}")

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1
    print("VM/native parity passed for all fixtures.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
