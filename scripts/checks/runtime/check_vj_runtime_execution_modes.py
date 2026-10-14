#!/usr/bin/env python3
"""Executable contract for the current VJ Runtime execution modes."""

from __future__ import annotations

import os
import json
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import re
from pathlib import Path


def run(command: list[str], *, env: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=env, text=True, capture_output=True)


def require_cache_file(cache_dir: Path, suffix: str, label: str) -> None:
    matches = sorted(path for path in cache_dir.rglob(f"*{suffix}") if path.is_file())
    if not matches:
        raise RuntimeError(f"{label} did not write {suffix} under {cache_dir}")


def require_cache_absent(cache_dir: Path, label: str) -> None:
    if cache_dir.exists():
        contents = sorted(str(path.relative_to(cache_dir)) for path in cache_dir.rglob("*") if path.is_file())
        raise RuntimeError(f"{label} wrote mutable cache under {cache_dir}: {contents}")


def trace_phases(trace: Path, required: set[str], label: str) -> set[str]:
    records = [
        json.loads(line)
        for line in trace.read_text(encoding="utf-8").splitlines()
        if line.strip()
    ]
    phases = {record.get("phase") for record in records}
    missing = required - phases
    if missing:
        raise RuntimeError(f"{label} trace is missing phases: {sorted(missing)}")
    if any(record.get("schema") != "vj.startup.v1" for record in records):
        raise RuntimeError(f"{label} trace contains an unknown schema")
    if any(not isinstance(record.get("duration_ms"), (int, float)) for record in records):
        raise RuntimeError(f"{label} trace contains a non-numeric duration")
    return phases


def compiler_process_proof(binary: Path, source: Path, cwd: Path, environment: dict[str, str]) -> None:
    socket_path = Path("/tmp") / f"vj-mode-compiler-{os.getpid()}.sock"
    socket_path.unlink(missing_ok=True)
    service = subprocess.Popen(
        [str(binary), "compiler-service", str(source), "--socket", str(socket_path)],
        cwd=cwd,
        env=environment,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        deadline = time.monotonic() + 10
        ready_line = ""
        while time.monotonic() < deadline:
            if service.poll() is not None:
                stdout, stderr = service.communicate()
                raise RuntimeError(f"compiler-service exited before ready:\n{stdout}\n{stderr}")
            if service.stdout is not None:
                ready_line = service.stdout.readline() if socket_path.exists() else ""
            if "compiler-service ready" in ready_line:
                break
            time.sleep(0.05)
        else:
            raise RuntimeError("compiler-service did not become ready")

        process = run(["ps", "-p", str(service.pid), "-o", "command="], env=environment, cwd=cwd)
        if process.returncode != 0 or "compiler-service" not in process.stdout:
            raise RuntimeError(f"compiler-service process identity was not observable: {process.stdout}")
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
            client.settimeout(2)
            client.connect(str(socket_path))
            client.sendall(b"quit\n")
            if not client.recv(128).startswith(b"quit\tok"):
                raise RuntimeError("compiler-service did not acknowledge quit")
    finally:
        if service.poll() is None:
            service.terminate()
        service.wait(timeout=5)
        socket_path.unlink(missing_ok=True)


def main() -> int:
    repo = Path(__file__).resolve().parents[3]
    configured_binary = os.environ.get("VJ_BINARY", "")
    binary = Path(configured_binary) if configured_binary else Path()
    if not configured_binary:
        artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
        if artifact_root:
            binary = Path(artifact_root) / "bin" / "vj"
            configured_binary = str(binary)
    if not configured_binary:
        candidates = sorted(repo.glob("zig-out/targets/*/Debug-*/bin/vj"))
        if not candidates:
            print("execution modes: VJ_BINARY or VJ_ARTIFACT_ROOT is required", file=sys.stderr)
            return 1
        binary = candidates[-1]
    binary = binary.resolve()
    if not binary.is_file():
        print(f"execution modes: missing VJ binary: {binary}", file=sys.stderr)
        return 1

    base_env = os.environ.copy()
    source_template = repo / "tests/misc/testVmNativeParityCore.vj"
    server_binary = binary.with_name("vj-server")
    if not server_binary.is_file():
        print(f"execution modes: missing vj-server binary: {server_binary}", file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory(prefix="vj-runtime-execution-modes.") as raw_dir:
        temp_dir = Path(raw_dir)
        source = temp_dir / source_template.name
        shutil.copyfile(source_template, source)
        source_trace = temp_dir / "source-startup.jsonl"
        source_env = base_env.copy()
        source_env["VJ_RUN_CACHE"] = "0"
        source_env["VJ_STARTUP_TRACE_FILE"] = str(source_trace)

        vm = run([str(binary), "run", str(source)], env=source_env, cwd=repo)
        if vm.returncode != 0 or "2" not in vm.stdout or "4" not in vm.stdout:
            print(f"VM run contract failed:\nstdout={vm.stdout}\nstderr={vm.stderr}", file=sys.stderr)
            return 1
        try:
            source_phases = trace_phases(
                source_trace,
                {
                    "startup.begin",
                    "source.parse",
                    "semantic.analysis",
                    "ir.generate",
                    "bytecode.generate",
                    "vm.create",
                    "vm.load.entry",
                    "vm.execute.begin",
                    "vm.execute.end",
                    "startup.end",
                },
                "source run",
            )
        except (RuntimeError, json.JSONDecodeError) as error:
            print(str(error), file=sys.stderr)
            return 1

        compiler_process_proof(binary, source, temp_dir, base_env)

        run_cache = temp_dir / "run-cache"
        cached_run_env = base_env.copy()
        cached_run_env["VJ_RUN_CACHE"] = "1"
        cached_run_env["VJ_RUN_CACHE_DIR"] = str(run_cache)
        # The preceding source run intentionally disables the run cache, but
        # it still publishes the valid adjacent linked image.  Keep this
        # assertion on the compiler-cache lane; otherwise the artifact
        # selector returns before the cache writer is exercised.
        cached_run_env["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        cached_run = run([str(binary), "run", str(source)], env=cached_run_env, cwd=temp_dir)
        if cached_run.returncode != 0 or "2" not in cached_run.stdout or "4" not in cached_run.stdout:
            print(f"run cache writer contract failed:\nstdout={cached_run.stdout}\nstderr={cached_run.stderr}", file=sys.stderr)
            return 1
        try:
            require_cache_file(run_cache, ".vjbc", "source run")
            require_cache_file(run_cache, ".manifest", "source run")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        manifests = sorted(run_cache.rglob("*.manifest"))
        manifest = next(
            (path for path in manifests if "cacheabi\t" in path.read_text(encoding="utf-8")),
            None,
        )
        if manifest is None:
            print(f"run cache has no entry manifest: {run_cache}", file=sys.stderr)
            return 1
        manifest_text = manifest.read_text(encoding="utf-8")
        manifest.write_text(re.sub(r"cacheabi\t\d+", "cacheabi\t0", manifest_text, count=1), encoding="utf-8")
        invalidated_cache_env = cached_run_env.copy()
        invalidated_cache_env["VJ_RUN_CACHE_DEBUG"] = "1"
        invalidated_cache_run = run([str(binary), "run", str(source)], env=invalidated_cache_env, cwd=temp_dir)
        if (
            invalidated_cache_run.returncode != 0
            or "2" not in invalidated_cache_run.stdout
            or "4" not in invalidated_cache_run.stdout
            or "cache ABI mismatch" not in invalidated_cache_run.stderr
        ):
            print(
                f"invalid cache ABI was not rebuilt:\nstdout={invalidated_cache_run.stdout}\nstderr={invalidated_cache_run.stderr}",
                file=sys.stderr,
            )
            return 1

        original_source = source.read_text(encoding="utf-8")
        changed_source = original_source.replace("print(matched);", "print(matched + 10);", 1)
        if changed_source == original_source:
            print("source invalidation fixture could not change the output", file=sys.stderr)
            return 1
        source.write_text(changed_source, encoding="utf-8")
        changed_source_run = run([str(binary), "run", str(source)], env=invalidated_cache_env, cwd=temp_dir)
        if (
            changed_source_run.returncode != 0
            or "12" not in changed_source_run.stdout
            or "4" not in changed_source_run.stdout
            or not any(
                reason in changed_source_run.stderr
                for reason in ("dep mismatch", "source fingerprint mismatch")
            )
        ):
            print(
                f"changed source did not invalidate the run cache:\nstdout={changed_source_run.stdout}\nstderr={changed_source_run.stderr}",
                file=sys.stderr,
            )
            return 1
        source.write_text(original_source, encoding="utf-8")

        bytecode = temp_dir / "modeFixture.vjbc"
        bytecode_build = run(
            [str(binary), "build", str(source), "--emit", "bytecode", "--no-cache", "-o", str(bytecode)],
            env=base_env,
            cwd=repo,
        )
        if bytecode_build.returncode != 0 or not bytecode.is_file():
            print(f"bytecode build contract failed:\nstdout={bytecode_build.stdout}\nstderr={bytecode_build.stderr}", file=sys.stderr)
            return 1

        build_cache = temp_dir / "build-cache"
        build_env = base_env.copy()
        build_env["VJ_CACHE"] = str(build_cache)
        native = temp_dir / "modeFixture.native"
        build = run(
            [str(binary), "build", str(source), "--emit", "exe", "-o", str(native)],
            env=build_env,
            cwd=temp_dir,
        )
        if build.returncode != 0 or not native.is_file():
            print(f"native build contract failed:\nstdout={build.stdout}\nstderr={build.stderr}", file=sys.stderr)
            return 1
        try:
            require_cache_file(build_cache, ".object.*", "native build")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        changed_native = temp_dir / "changedModeFixture.native"
        source.write_text(changed_source, encoding="utf-8")
        changed_native_build = run(
            [str(binary), "build", str(source), "--emit", "exe", "-o", str(changed_native)],
            env=build_env,
            cwd=temp_dir,
        )
        source.write_text(original_source, encoding="utf-8")
        if changed_native_build.returncode != 0 or not changed_native.is_file():
            print(
                f"native cache invalidation build failed:\nstdout={changed_native_build.stdout}\nstderr={changed_native_build.stderr}",
                file=sys.stderr,
            )
            return 1
        changed_native_run = run([str(changed_native)], env=base_env, cwd=temp_dir)
        if changed_native_run.returncode != 0 or "12" not in changed_native_run.stdout or "4" not in changed_native_run.stdout:
            print(
                f"native cache fingerprint was stale:\nstdout={changed_native_run.stdout}\nstderr={changed_native_run.stderr}",
                file=sys.stderr,
            )
            return 1

        no_cache_root = temp_dir / "no-cache-build"
        no_cache_native = temp_dir / "noCache.native"
        no_cache_env = base_env.copy()
        no_cache_env["VJ_CACHE"] = str(no_cache_root)
        no_cache_build = run(
            [str(binary), "build", str(source), "--emit", "exe", "--no-cache", "-o", str(no_cache_native)],
            env=no_cache_env,
            cwd=temp_dir,
        )
        if no_cache_build.returncode != 0 or not no_cache_native.is_file():
            print(
                f"--no-cache build contract failed:\nstdout={no_cache_build.stdout}\nstderr={no_cache_build.stderr}",
                file=sys.stderr,
            )
            return 1
        try:
            require_cache_absent(no_cache_root, "--no-cache build")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        invalid_bytecode = temp_dir / "invalid.vjbc"
        invalid_bytecode_bytes = bytearray(bytecode.read_bytes())
        invalid_bytecode_bytes[-1] ^= 1
        invalid_bytecode.write_bytes(invalid_bytecode_bytes)
        invalid_bytecode_run = run([str(binary), "run", str(invalid_bytecode)], env=base_env, cwd=temp_dir)
        if invalid_bytecode_run.returncode == 0:
            print(
                f"corrupt bytecode was accepted:\nstdout={invalid_bytecode_run.stdout}\nstderr={invalid_bytecode_run.stderr}",
                file=sys.stderr,
            )
            return 1

        startup_image = source.with_suffix(".vjimg")
        startup_image_build = run(
            [str(binary), "build", str(source), "--emit", "startup-image", "--no-cache", "-o", str(startup_image)],
            env=base_env,
            cwd=repo,
        )
        if startup_image_build.returncode != 0 or not startup_image.is_file():
            print(
                f"startup image build contract failed:\nstdout={startup_image_build.stdout}\nstderr={startup_image_build.stderr}",
                file=sys.stderr,
            )
            return 1
        image_trace = temp_dir / "startup-image.jsonl"
        image_env = base_env.copy()
        image_env["VJ_STARTUP_TRACE_FILE"] = str(image_trace)
        valid_image_run = run([str(server_binary), str(startup_image)], env=image_env, cwd=temp_dir)
        if valid_image_run.returncode != 0 or "2" not in valid_image_run.stdout or "4" not in valid_image_run.stdout:
            print(
                f"valid startup image was not accepted:\nstdout={valid_image_run.stdout}\nstderr={valid_image_run.stderr}",
                file=sys.stderr,
            )
            return 1
        try:
            trace_phases(
                image_trace,
                {
                    "startup.begin",
                    "process.main.entry",
                    "artifact.load",
                    "vm.create",
                    "vm.load.module",
                    "module.initialize",
                    "top-level.begin",
                    "top-level.run",
                    "startup.end",
                },
                "startup image",
            )
        except (RuntimeError, json.JSONDecodeError) as error:
            print(str(error), file=sys.stderr)
            return 1
        source_image_run = run([str(binary), "run", str(source)], env=base_env, cwd=temp_dir)
        source_image_output = source_image_run.stdout + source_image_run.stderr
        if (
            source_image_run.returncode != 0
            or "2" not in source_image_output
            or "4" not in source_image_output
            or "Linked image:" not in source_image_output
            or "Phase 1: Parsing source file" in source_image_output
        ):
            print(
                f"adjacent startup image was not selected by source run:\n{source_image_output}",
                file=sys.stderr,
            )
            return 1
        invalid_image = temp_dir / "invalid.vjimg"
        invalid_image_bytes = bytearray(startup_image.read_bytes())
        invalid_image_bytes[-1] ^= 1
        invalid_image.write_bytes(invalid_image_bytes)
        invalid_image_run = run([str(server_binary), str(invalid_image)], env=base_env, cwd=temp_dir)
        if invalid_image_run.returncode == 0:
            print(
                f"corrupt startup image was accepted:\nstdout={invalid_image_run.stdout}\nstderr={invalid_image_run.stderr}",
                file=sys.stderr,
            )
            return 1

        invalid_prepare = run(
            [
                str(binary),
                "build",
                str(source),
                "--emit",
                "prepared-startup-image",
                "--no-cache",
                "-o",
                str(temp_dir / "invalid.vjimg"),
            ],
            env=base_env,
            cwd=repo,
        )
        if invalid_prepare.returncode == 0 or "requires non-empty" not in invalid_prepare.stderr:
            print(
                f"invalid prepare contract was not rejected:\nstdout={invalid_prepare.stdout}\nstderr={invalid_prepare.stderr}",
                file=sys.stderr,
            )
            return 1

        source.unlink()

        read_only_dir = temp_dir / "read-only-startup"
        read_only_dir.mkdir()
        read_only_bytecode = read_only_dir / bytecode.name
        read_only_native = read_only_dir / native.name
        shutil.copy2(bytecode, read_only_bytecode)
        shutil.copy2(native, read_only_native)
        read_only_run_cache = read_only_dir / "run-cache"
        read_only_build_cache = read_only_dir / "build-cache"
        artifact_trace = read_only_dir / "artifact-startup.jsonl"
        artifact_env = base_env.copy()
        artifact_env["VJ_STARTUP_TRACE_FILE"] = str(artifact_trace)
        artifact_env["VJ_RUN_CACHE"] = "1"
        artifact_env["VJ_RUN_CACHE_DIR"] = str(read_only_run_cache)
        artifact_env["VJ_CACHE"] = str(read_only_build_cache)
        artifact_run = run([str(binary), "run", str(read_only_bytecode)], env=artifact_env, cwd=read_only_dir)
        if artifact_run.returncode != 0 or "2" not in artifact_run.stdout or "4" not in artifact_run.stdout:
            print(f"artifact startup contract failed:\nstdout={artifact_run.stdout}\nstderr={artifact_run.stderr}", file=sys.stderr)
            return 1
        try:
            artifact_phases = trace_phases(
                artifact_trace,
                {
                    "startup.begin",
                    "vm.execute.begin",
                    "artifact.load",
                    "vm.create",
                    "vm.load.module",
                    "module.initialize",
                    "top-level.begin",
                    "top-level.run",
                    "vm.execute.end",
                    "startup.end",
                },
                "artifact run",
            )
        except (RuntimeError, json.JSONDecodeError) as error:
            print(str(error), file=sys.stderr)
            return 1
        if artifact_phases & {"source.parse", "semantic.analysis", "ir.generate", "bytecode.generate"}:
            print(f"artifact startup re-entered compiler phases: {sorted(artifact_phases)}", file=sys.stderr)
            return 1
        try:
            require_cache_absent(read_only_run_cache, "artifact run")
            require_cache_absent(read_only_build_cache, "artifact run")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        native_trace = read_only_dir / "native-startup.jsonl"
        native_env = base_env.copy()
        native_env["VJ_STARTUP_TRACE_FILE"] = str(native_trace)
        native_env["VJ_RUN_CACHE"] = "1"
        native_env["VJ_RUN_CACHE_DIR"] = str(read_only_run_cache)
        native_env["VJ_CACHE"] = str(read_only_build_cache)
        native_run = run([str(read_only_native)], env=native_env, cwd=read_only_dir)
        if native_run.returncode != 0 or "2" not in native_run.stdout or "4" not in native_run.stdout:
            print(
                f"native execution contract failed:\nstdout={native_run.stdout}\nstderr={native_run.stderr}",
                file=sys.stderr,
            )
            return 1
        try:
            trace_phases(
                native_trace,
                {
                    "startup.begin",
                    "native.process.begin",
                    "native.runtime.init",
                    "native.process.end",
                    "startup.end",
                },
                "native startup",
            )
        except (RuntimeError, json.JSONDecodeError) as error:
            print(str(error), file=sys.stderr)
            return 1
        try:
            require_cache_absent(read_only_run_cache, "native startup")
            require_cache_absent(read_only_build_cache, "native startup")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        server_trace = read_only_dir / "server-startup.jsonl"
        server_env = base_env.copy()
        server_env["VJ_STARTUP_TRACE_FILE"] = str(server_trace)
        server_env["VJ_RUN_CACHE"] = "1"
        server_env["VJ_RUN_CACHE_DIR"] = str(read_only_run_cache)
        server_env["VJ_CACHE"] = str(read_only_build_cache)
        server_run = run([str(server_binary), str(read_only_bytecode)], env=server_env, cwd=read_only_dir)
        if server_run.returncode != 0 or "2" not in server_run.stdout or "4" not in server_run.stdout:
            print(f"vj-server startup contract failed:\nstdout={server_run.stdout}\nstderr={server_run.stderr}", file=sys.stderr)
            return 1
        try:
            server_phases = trace_phases(
                server_trace,
                {
                    "startup.begin",
                    "process.main.entry",
                    "artifact.load",
                    "vm.create",
                    "vm.load.module",
                    "module.initialize",
                    "top-level.begin",
                    "top-level.run",
                    "startup.end",
                },
                "vj-server startup",
            )
        except (RuntimeError, json.JSONDecodeError) as error:
            print(str(error), file=sys.stderr)
            return 1
        if server_phases & {"source.parse", "semantic.analysis", "ir.generate", "bytecode.generate"}:
            print(f"vj-server startup re-entered compiler phases: {sorted(server_phases)}", file=sys.stderr)
            return 1
        try:
            require_cache_absent(read_only_run_cache, "vj-server startup")
            require_cache_absent(read_only_build_cache, "vj-server startup")
        except RuntimeError as error:
            print(str(error), file=sys.stderr)
            return 1

        for unsupported in ("prepare", "start", "native"):
            rejected = run([str(binary), unsupported], env=base_env, cwd=repo)
            rejected_by_dispatch = "Unknown command" in rejected.stderr
            rejected_by_usage = unsupported == "start" and "Usage: vj start" in rejected.stderr
            if rejected.returncode == 0 or not (rejected_by_dispatch or rejected_by_usage):
                print(
                    f"unsupported mode was not rejected: {unsupported}\n"
                    f"exit={rejected.returncode}\nstdout={rejected.stdout}\nstderr={rejected.stderr}",
                    file=sys.stderr,
                )
                return 1

    print("vj runtime execution modes: PASS (run/compiler-service/build cache writers; artifact/native/server read-only startup)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
