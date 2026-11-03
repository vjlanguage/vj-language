#!/usr/bin/env python3
"""Verify the opt-in machine-readable VJ startup trace contract."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import signal
import socket
import subprocess
import sys
import tempfile
import time


REQUIRED_PHASES = {
    "startup.begin",
    "vm.execute.begin",
    "vm.execute.end",
    "listener.ready",
    "startup.end",
}

COLD_CACHE_REQUIRED_PHASES = {
    "startup.begin",
    "vm.execute.begin",
    "listener.ready",
    "vm.execute.end",
    "startup.end",
}

COLD_CACHE_FORBIDDEN_PHASES = {
    "module.cache.build",
    "module.cache.refresh",
    "bytecode.relink",
}

COMPILER_PHASES = {
    "source.parse",
    "semantic.analysis",
    "ir.generate",
    "bytecode.generate",
}

CPP_COMPONENT_COMPILER_PHASES = {
    "cpp.checked-program-lowering",
    "cpp.checked-program-admission",
}

PACK_PHASES = {
    "module.pack.materialize",
    "module.split-image.load",
    "vm.load.dependencies",
}

IMAGE_PHASES = {
    "artifact.execution-image-decode",
    "cpp.restore.value-layouts",
    "cpp.restore.function-descriptors",
}
ARTIFACT_LOAD_PHASES = {
    "artifact.file-read",
    "artifact.execution-image-decode",
}


def read_trace(path: Path, required_phases: set[str]) -> None:
    records = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    phases = {record.get("phase") for record in records}
    missing = required_phases - phases
    if missing:
        raise RuntimeError(f"startup trace is missing phases: {sorted(missing)}")
    if any(record.get("schema") != "vj.startup.v1" for record in records):
        raise RuntimeError("startup trace contains an unknown schema")
    for record in records:
        if record.get("kind") == "metric":
            if not isinstance(record.get("value"), int):
                raise RuntimeError("startup trace contains a metric without an integer value")
        elif not isinstance(record.get("duration_ms"), (int, float)):
            raise RuntimeError("startup trace contains a non-numeric duration")


def run_fixture(binary: Path, source: Path, environment: dict[str, str], cwd: Path) -> str:
    result = subprocess.run(
        [str(binary), "run", str(source)],
        check=False,
        capture_output=True,
        text=True,
        env=environment,
        cwd=cwd,
    )
    if result.returncode != 0:
        raise RuntimeError(f"VJ startup trace fixture failed:\n{result.stdout}\n{result.stderr}")
    return result.stdout + result.stderr


def run_server_fixture(
    command: list[str],
    environment: dict[str, str],
    cwd: Path,
    trace: Path,
    readiness_phase: str,
) -> str:
    """Run a long-lived server until startup is observable, then shut it down."""
    process = subprocess.Popen(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=environment,
        cwd=cwd,
    )
    deadline = time.monotonic() + 300.0
    ready = False
    while time.monotonic() < deadline:
        if trace.is_file():
            try:
                phases = {
                    json.loads(line).get("phase")
                    for line in trace.read_text(encoding="utf-8").splitlines()
                    if line.strip()
                }
            except (OSError, json.JSONDecodeError):
                phases = set()
            if readiness_phase in phases:
                ready = True
                process.send_signal(signal.SIGTERM)
                break
        if process.poll() is not None:
            break
        time.sleep(0.05)

    if not ready:
        if process.poll() is None:
            process.kill()
        stdout, stderr = process.communicate(timeout=10.0)
        raise RuntimeError(
            f"server fixture did not reach {readiness_phase}:\n{stdout}\n{stderr}"
        )

    try:
        stdout, stderr = process.communicate(timeout=15.0)
    except subprocess.TimeoutExpired:
        process.kill()
        stdout, stderr = process.communicate(timeout=10.0)
        raise RuntimeError(f"server fixture did not stop cleanly:\n{stdout}\n{stderr}")
    if process.returncode not in (0, -signal.SIGTERM, -signal.SIGINT):
        raise RuntimeError(f"server fixture failed:\n{stdout}\n{stderr}")
    return stdout + stderr


def reserve_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", 0))
        return int(listener.getsockname()[1])


def wait_for_prewarm_completion(cache_dir: Path) -> None:
    deadline = time.monotonic() + 15.0
    while list(cache_dir.glob("*/.prewarm.lock")) and time.monotonic() < deadline:
        time.sleep(0.05)
    remaining = list(cache_dir.glob("*/.prewarm.lock"))
    if remaining:
        raise RuntimeError(f"module-cache prewarm did not finish: {remaining}")


def verify_content_addressed_invalidation(
    binary: Path, temporary: Path, environment: dict[str, str]
) -> None:
    source = temporary / "cacheIdentity.vj"
    cache_dir = temporary / "identity-cache"
    source.write_text(
        'import io from "std.io"\nfunc main() { io.print("cache-v1"); }\n',
        encoding="utf-8",
    )
    identity_environment = environment.copy()
    identity_environment["VJ_RUN_CACHE"] = "1"
    identity_environment["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    # This fixture measures the persistent run-cache identity contract. An
    # adjacent linked image is a valid faster startup path, but it would
    # intercept the second invocation and hide whether the run cache itself
    # was accepted.
    identity_environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"

    first = subprocess.run(
        [str(binary), "run", str(source)],
        check=False,
        capture_output=True,
        text=True,
        env=identity_environment,
        cwd=temporary,
    )
    if first.returncode != 0 or "cache-v1" not in first.stdout:
        raise RuntimeError(f"initial cache identity run failed:\n{first.stdout}\n{first.stderr}")
    # The first direct run may intentionally detach module-cache production so
    # foreground startup is not blocked. Synchronize the audit with that
    # publication boundary before asserting the next run is warm.
    wait_for_prewarm_completion(cache_dir)

    warm = subprocess.run(
        [str(binary), "run", str(source)],
        check=False,
        capture_output=True,
        text=True,
        env=identity_environment,
        cwd=temporary,
    )
    if warm.returncode != 0 or "cache-v1" not in warm.stdout:
        raise RuntimeError(f"warm identity run missed:\n{warm.stdout}\n{warm.stderr}")

    original_stat = source.stat()
    source.write_text(
        'import io from "std.io"\nfunc main() { io.print("cache-v2"); }\n',
        encoding="utf-8",
    )
    os.utime(source, ns=(original_stat.st_atime_ns, original_stat.st_mtime_ns))
    invalidated = subprocess.run(
        [str(binary), "run", str(source)],
        check=False,
        capture_output=True,
        text=True,
        env=identity_environment,
        cwd=temporary,
    )
    if invalidated.returncode != 0:
        raise RuntimeError(
            f"content-addressed invalidation run failed:\n"
            f"{invalidated.stdout}\n{invalidated.stderr}"
        )
    if "cache-v2" not in invalidated.stdout or "Cache hit" in invalidated.stdout:
        raise RuntimeError(
            "run cache reused stale bytecode after a same-size, same-mtime source change:\n"
            f"{invalidated.stdout}\n{invalidated.stderr}"
        )


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1

    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(artifact_root) / "bin/vj"
    source = repo_root / "vjblog/tests/integration/testAsyncRouteHttpServer.vj"
    if not binary.is_file():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="vj_startup_trace_", dir=repo_root) as temporary:
        trace = Path(temporary) / "startup.jsonl"
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE"] = "0"
        environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        environment["VJ_STDLIB_PATH"] = str(repo_root / "engine/stdlib")
        environment["VJBLOG_PORT"] = str(reserve_port())
        run_server_fixture(
            [str(binary), "run", str(source)],
            environment,
            Path(temporary),
            trace,
            "listener.ready",
        )

        read_trace(trace, REQUIRED_PHASES)
        initial_phases = {
            json.loads(line).get("phase")
            for line in trace.read_text(encoding="utf-8").splitlines()
        }
        if not (
            COMPILER_PHASES <= initial_phases
            or CPP_COMPONENT_COMPILER_PHASES <= initial_phases
            or PACK_PHASES <= initial_phases
            or IMAGE_PHASES <= initial_phases
        ):
            raise RuntimeError(
                "initial startup used neither the source compiler, installed module pack, nor validated image: "
                f"{sorted(initial_phases)}"
            )
        # A source-cold entry may legitimately restore checked images for
        # stdlib/package dependencies while compiling the entry package.  The
        # image phases are therefore not an entry-lane discriminator here;
        # artifact startup is classified by the dedicated checked-artifact
        # run below, which rejects every compiler phase.  Treating dependency
        # image restoration as proof that the source entry was skipped caused
        # a false failure on the current unified package loader.

        cache_dir = Path(temporary) / "run-cache"
        cold_trace = Path(temporary) / "cold-cache.jsonl"
        cold_environment = environment.copy()
        cold_environment["VJ_RUN_CACHE"] = "1"
        cold_environment["VJ_RUN_CACHE_DIR"] = str(cache_dir)
        cold_environment["VJ_STARTUP_TRACE_FILE"] = str(cold_trace)
        cold_environment["VJBLOG_PORT"] = str(reserve_port())
        cold_output = run_server_fixture(
            [str(binary), "run", str(source)],
            cold_environment,
            Path(temporary),
            cold_trace,
            "listener.ready",
        )
        read_trace(cold_trace, COLD_CACHE_REQUIRED_PHASES)
        cold_phases = {
            json.loads(line).get("phase")
            for line in cold_trace.read_text(encoding="utf-8").splitlines()
        }
        cold_compile_path = {"ir.generate", "bytecode.generate"}
        cold_cpp_component_path = CPP_COMPONENT_COMPILER_PHASES
        cold_pack_path = PACK_PHASES
        cold_image_path = IMAGE_PHASES
        if not (
            cold_compile_path <= cold_phases
            or cold_cpp_component_path <= cold_phases
            or cold_pack_path <= cold_phases
            or cold_image_path <= cold_phases
        ):
            raise RuntimeError(
                "cold startup used neither the entry compiler, installed module pack, nor validated image: "
                f"{sorted(cold_phases)}"
            )
        if cold_compile_path <= cold_phases or cold_cpp_component_path <= cold_phases:
            if not {"source.parse", "semantic.analysis"} <= cold_phases:
                raise RuntimeError(
                    "cold compiler startup omitted its source compilation phases: "
                    f"{sorted(cold_phases)}"
                )
        elif {"source.parse", "semantic.analysis"} & cold_phases:
            raise RuntimeError(
                "artifact startup unexpectedly entered source compilation: "
                f"{sorted(cold_phases)}"
            )
        if cold_pack_path <= cold_phases:
            if "module.aggregate.relink" in cold_phases:
                raise RuntimeError("installed split-image startup re-entered the bytecode linker")
            pack_summary = re.search(r"rebuilt=(\d+), reused=(\d+)", cold_output)
            if (
                pack_summary is None
                or int(pack_summary.group(1)) != 1
                or int(pack_summary.group(2)) == 0
            ):
                raise RuntimeError(
                    "installed module pack did not reuse dependencies and rebuild only the entry:\n"
                    + cold_output
                )
        if cold_phases & COLD_CACHE_FORBIDDEN_PHASES:
            raise RuntimeError(
                "cold entry-cache startup synchronously built the incremental module graph: "
                f"{sorted(cold_phases & COLD_CACHE_FORBIDDEN_PHASES)}"
            )

        checked_artifact = Path(temporary) / "checked-startup.vjp"
        artifact_build = subprocess.run(
            [
                str(binary),
                "build",
                str(source),
                "--emit",
                "program",
                "-o",
                str(checked_artifact),
            ],
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            cwd=repo_root,
        )
        if artifact_build.returncode != 0:
            raise RuntimeError(
                f"checked startup artifact build failed:\n"
                f"{artifact_build.stdout}\n{artifact_build.stderr}"
            )

        warm_trace = Path(temporary) / "warm-artifact.jsonl"
        warm_environment = environment.copy()
        warm_environment["VJ_STARTUP_TRACE_FILE"] = str(warm_trace)
        warm_environment["VJBLOG_PORT"] = str(reserve_port())
        warm_output = run_server_fixture(
            [str(binary), "run", str(checked_artifact)],
            warm_environment,
            Path(temporary),
            warm_trace,
            "listener.ready",
        )
        read_trace(
            warm_trace,
            {
                "startup.begin",
                "vm.execute.begin",
                "listener.ready",
                "vm.execute.end",
                "startup.end",
            },
        )
        warm_phases = {
            json.loads(line).get("phase")
            for line in warm_trace.read_text(encoding="utf-8").splitlines()
        }
        if not (warm_phases & ARTIFACT_LOAD_PHASES):
            raise RuntimeError(
                "checked artifact startup did not expose artifact loading: "
                f"{sorted(warm_phases)}"
            )
        if warm_phases & (COMPILER_PHASES | CPP_COMPONENT_COMPILER_PHASES):
            raise RuntimeError(
                "checked artifact startup unexpectedly entered compiler phases: "
                f"{sorted(warm_phases & (COMPILER_PHASES | CPP_COMPONENT_COMPILER_PHASES))}"
            )

        verify_content_addressed_invalidation(binary, Path(temporary), environment)

    print("verified component VM and checked-artifact startup JSONL traces without enabling formatter tests")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
