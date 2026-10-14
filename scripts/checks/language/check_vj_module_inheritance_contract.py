#!/usr/bin/env python3
"""Run product-path checks for the module and inheritance keyword contract."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[3]


def run(label, command, expect_success=True):
    print(f"=== VJ module/inheritance contract: {label} ===")
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True)
    if result.stdout:
        sys.stdout.write(result.stdout)
    if result.stderr:
        sys.stderr.write(result.stderr)
    succeeded = result.returncode == 0
    if succeeded != expect_success:
        expected = "success" if expect_success else "rejection"
        raise SystemExit(
            f"VJ module/inheritance contract check failed: {label}; expected {expected}"
        )


def main():
    vj = str(Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj")
    fixture = "tests/misc/testNestedModuleThisReceiverContract.vj"

    run("VM nested module, visibility, and this receiver", [vj, "run", fixture])

    with tempfile.TemporaryDirectory(prefix="vj-module-inheritance-contract-") as temp_dir:
        output = str(Path(temp_dir) / "nested_module_receiver")
        run(
            "native nested module, visibility, and this receiver",
            [vj, "build", fixture, "-o", output, "--run"],
        )

    with tempfile.NamedTemporaryFile(
        mode="w", suffix=".vj", prefix="vj-invalid-super-", dir=ROOT, delete=False
    ) as source:
        source.write("func main() -> any { return super; }\nmain();\n")
        invalid_source = source.name
    try:
        run("reserved super expression rejection", [vj, "run", invalid_source], False)
    finally:
        Path(invalid_source).unlink(missing_ok=True)

    print("VJ module/inheritance product-path checks: passed")


if __name__ == "__main__":
    main()
