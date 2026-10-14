#!/usr/bin/env python3
"""Verify relocatable startup state and fail-closed non-relocatable values."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupPreparedFixture.vj"
ARRAY_SOURCE = ROOT / "tests/fixtures/startupArrayState.vj"
GRAPH_SOURCE = ROOT / "tests/fixtures/startupGraphState.vj"
TYPED_SOURCE = ROOT / "tests/fixtures/startupTypedState.vj"
CALLABLE_SOURCE = ROOT / "tests/fixtures/startupCallableState.vj"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if (not binary.is_file() or not SOURCE.is_file() or not ARRAY_SOURCE.is_file()
            or not GRAPH_SOURCE.is_file() or not TYPED_SOURCE.is_file()
            or not CALLABLE_SOURCE.is_file()):
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and startup state fixtures are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"

    with tempfile.TemporaryDirectory(prefix="vj_relocatable_state_") as directory:
        root = Path(directory)
        image = root / "primitive.vjimg"
        prepared = run(
            [str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
            environment,
            root,
        )
        require_success(prepared, "primitive state preparation")
        restored = require_success(run([str(binary), "run", str(image)], environment, root), "primitive state restore")
        if "42" not in restored or "source-main" in restored:
            raise RuntimeError(f"primitive state did not restore through deserialize-main:\n{restored}")

        array_environment = environment.copy()
        array_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{ARRAY_SOURCE.resolve()}::preparedState"
        array_image = root / "array.vjimg"
        require_success(
            run([str(binary), "build", str(ARRAY_SOURCE), "--emit", "prepared-startup-image", "-o", str(array_image)],
                array_environment, root),
            "array state preparation",
        )
        array_restored = require_success(
            run([str(binary), "run", str(array_image)], array_environment, root),
            "array state restore",
        )
        if "41" not in array_restored or "prepared" not in array_restored or "source-main" in array_restored:
            raise RuntimeError(f"array state did not restore through deserialize-main:\n{array_restored}")

        graph_environment = environment.copy()
        graph_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{GRAPH_SOURCE.resolve()}::preparedState"
        graph_image = root / "graph.vjimg"
        require_success(
            run([str(binary), "build", str(GRAPH_SOURCE), "--emit", "prepared-startup-image", "-o", str(graph_image)],
                graph_environment, root),
            "graph state preparation",
        )
        graph_restored = require_success(
            run([str(binary), "run", str(graph_image)], graph_environment, root),
            "graph state restore",
        )
        if "7" not in graph_restored or "8" not in graph_restored or "source-main" in graph_restored:
            raise RuntimeError(f"graph state did not restore nested heap values through deserialize-main:\n{graph_restored}")

        typed_environment = environment.copy()
        typed_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{TYPED_SOURCE.resolve()}::preparedState"
        typed_image = root / "typed.vjimg"
        require_success(
            run([str(binary), "build", str(TYPED_SOURCE), "--emit", "prepared-startup-image", "-o", str(typed_image)],
                typed_environment, root),
            "typed state preparation",
        )
        typed_restored = require_success(
            run([str(binary), "run", str(typed_image)], typed_environment, root),
            "typed state restore",
        )
        if "43" not in typed_restored or "source-main" in typed_restored:
            raise RuntimeError(f"typed state did not restore through deserialize-main:\n{typed_restored}")

        callable_environment = environment.copy()
        callable_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{CALLABLE_SOURCE.resolve()}::preparedCallback"
        callable_image = root / "callable.vjimg"
        require_success(
            run([str(binary), "build", str(CALLABLE_SOURCE), "--emit", "prepared-startup-image", "-o", str(callable_image)],
                callable_environment, root),
            "callable state preparation",
        )
        callable_restored = require_success(
            run([str(binary), "run", str(callable_image)], callable_environment, root),
            "callable state restore",
        )
        if "44" not in callable_restored or "source-main" in callable_restored:
            raise RuntimeError(f"callable state did not restore through deserialize-main:\n{callable_restored}")

        cases = {
            "boxed-int": ("mut badState = null;", "badState = 140737488355328;"),
        }
        for name, (declaration, preparation) in cases.items():
            source = root / f"{name}.vj"
            source.write_text(
                f"{declaration}\n\nfunc __vj_prepare() {{ {preparation} }}\nfunc main() {{}}\n"
                "func __vj_deserialize_main() {}\n",
                encoding="utf-8",
            )
            invalid_environment = environment.copy()
            invalid_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{source.resolve()}::badState"
            invalid_image = root / f"invalid-{name}.vjimg"
            rejected = run(
                [str(binary), "build", str(source), "--emit", "prepared-startup-image", "-o", str(invalid_image)],
                invalid_environment,
                root,
            )
            output = rejected.stdout + rejected.stderr
            if rejected.returncode == 0 or invalid_image.exists():
                raise RuntimeError(f"non-relocatable {name} state was published:\n{output}")

    print("VJ relocatable startup state: PASS (primitive, array, nested graph, typed-object and callable restore, boxed-value rejection)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
