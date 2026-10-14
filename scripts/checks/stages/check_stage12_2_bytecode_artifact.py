#!/usr/bin/env python3

import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def crc32_like(payload: bytes) -> int:
    crc = 0xFFFFFFFF
    for byte in payload:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if crc & 1 else crc >> 1
    return (~crc) & 0xFFFFFFFF


def clean_runtime_environment(home: Path, cache: Path) -> dict[str, str]:
    environment = os.environ.copy()
    environment["HOME"] = str(home)
    environment["VJ_RUN_CACHE_DIR"] = str(cache)
    return environment


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1

    binary = Path(artifact_root) / "bin/vj"
    repo_root = Path(__file__).resolve().parents[3]
    source = repo_root / "examples/demos/hello.vj"
    if not binary.is_file():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_bytecode_artifact_") as temporary:
        root = Path(temporary)
        home = root / "home"
        cache = root / "cache"
        clean_cwd = root / "clean-cwd"
        home.mkdir()
        clean_cwd.mkdir()
        artifact = root / "hello.vjbc"
        environment = clean_runtime_environment(home, cache)

        build = subprocess.run(
            [str(binary), "build", str(source), "--emit", "bytecode", "-o", str(artifact), "--no-cache"],
            check=True,
            capture_output=True,
            text=True,
            env=environment,
            cwd=clean_cwd,
        )
        if not artifact.is_file() or artifact.stat().st_size == 0:
            raise RuntimeError("bytecode build did not produce a non-empty artifact")
        if "Wrote" not in build.stdout:
            raise RuntimeError("bytecode build did not report the published artifact")
        if cache.exists():
            raise RuntimeError("standalone bytecode build wrote mutable development cache state")
        if artifact.parent == cache or cache in artifact.parents:
            raise RuntimeError("standalone bytecode artifact was published inside the development cache")

        run = subprocess.run(
            [str(binary), "run", str(artifact)],
            check=True,
            capture_output=True,
            text=True,
            env=environment,
            cwd=clean_cwd,
        )
        forbidden_phases = ("Phase 1: Parsing", "Phase 2: Analyzing", "Module graph")
        if any(phase in run.stdout for phase in forbidden_phases):
            raise RuntimeError("direct bytecode execution unexpectedly entered source/module compilation")
        if "Unicode support" not in run.stdout:
            raise RuntimeError("direct bytecode execution did not execute the application")
        if cache.exists():
            raise RuntimeError("direct bytecode artifact startup wrote mutable development cache state")

        graph_artifact = root / "diamond.vjbc"
        source_tree = root / "source-tree"
        shutil.copytree(repo_root / "tests/module/workstream2", source_tree)
        graph_source = source_tree / "testModuleDiamondImport.vj"
        graph_build = subprocess.run(
            [str(binary), "build", str(graph_source), "--emit", "bytecode", "-o", str(graph_artifact), "--no-cache"],
            check=True,
            capture_output=True,
            text=True,
            env=environment,
            cwd=clean_cwd,
        )
        graph_payload = graph_artifact.read_bytes()
        required_fields = (
            b"schema\tvj.application-artifact.v3\n",
            b"abi\t",
            b"target\t",
            b"compiler\t",
            b"entry\t",
            b"entry-function\t",
            b"module-count\t5\n",
            b"module\t",
            b"dependency\t",
            b"dependency-fingerprint\t",
            b"stdlib\t",
        )
        if any(field not in graph_payload for field in required_fields):
            missing = [field.decode("utf-8", "replace") for field in required_fields if field not in graph_payload]
            raise RuntimeError(
                "linked bytecode artifact omitted required container identity fields: "
                f"{missing}"
            )
        if graph_payload.count(b"module\t") != 5 or graph_payload.count(b"dependency\t") != 4:
            raise RuntimeError("linked bytecode artifact did not preserve the complete module/dependency table")
        if cache.exists():
            raise RuntimeError("linked bytecode metadata build wrote mutable development cache state")
        shutil.rmtree(source_tree)
        relocated_artifact = root / "relocated" / "diamond.vjbc"
        relocated_artifact.parent.mkdir()
        relocated_artifact.write_bytes(graph_payload)
        graph_run = subprocess.run(
            [str(binary), "run", str(relocated_artifact)],
            check=False,
            capture_output=True,
            text=True,
            env=environment,
            cwd=clean_cwd,
        )
        if graph_run.returncode != 0 or any(phase in graph_run.stdout for phase in forbidden_phases):
            raise RuntimeError("metadata-bearing linked bytecode did not run directly without source compilation")
        if cache.exists():
            raise RuntimeError("metadata-bearing linked bytecode startup wrote mutable development cache state")

        manifest_fields = (
            ("schema", b"schema\t"),
            ("abi", b"abi\t"),
            ("target", b"target\t"),
            ("compiler", b"compiler\t"),
            ("entry", b"entry\t"),
            ("entry-function", b"entry-function\t"),
            ("module-count", b"module-count\t"),
            ("module", b"module\t"),
            ("dependency", b"dependency\t"),
            ("dependency-fingerprint", b"dependency-fingerprint\t"),
            ("stdlib", b"stdlib\t"),
        )
        for field_name, prefix in manifest_fields:
            offsets = []
            cursor = 0
            while True:
                offset = graph_payload.find(prefix, cursor)
                if offset < 0:
                    break
                offsets.append(offset)
                cursor = offset + len(prefix)
            if not offsets:
                raise RuntimeError(f"missing manifest field for corruption test: {field_name}")
            for ordinal, offset in enumerate(offsets):
                value_offset = offset + len(prefix)
                corrupted_payload = bytearray(graph_payload)
                corrupted_payload[value_offset] ^= 0x01
                corrupted_field = root / f"corrupt-{field_name}-{ordinal}.vjbc"
                corrupted_field.write_bytes(corrupted_payload)
                field_trace = root / f"corrupt-{field_name}-{ordinal}.jsonl"
                field_environment = dict(environment)
                field_environment["VJ_STARTUP_TRACE_FILE"] = str(field_trace)
                field_rejected = subprocess.run(
                    [str(binary), "run", str(corrupted_field)],
                    capture_output=True,
                    text=True,
                    env=field_environment,
                    cwd=clean_cwd,
                )
                if field_rejected.returncode == 0 or "checksum mismatch" not in field_rejected.stderr:
                    raise RuntimeError(
                        f"corrupted {field_name}[{ordinal}] manifest field was not rejected safely"
                    )
                if field_trace.exists():
                    field_phases = [
                        json.loads(line)["phase"]
                        for line in field_trace.read_text(encoding="utf-8").splitlines()
                        if line
                    ]
                    if any(phase in field_phases for phase in ("vm.create", "vm.load.module")):
                        raise RuntimeError(
                            f"corrupted {field_name}[{ordinal}] reached VM initialization: {field_phases}"
                        )

        stale = root / "stale-version.vjbc"
        payload = bytearray(artifact.read_bytes())
        payload[5] = (payload[5] + 1) & 0xFF
        payload[8:12] = struct.pack("<I", crc32_like(bytes(payload[12:])))
        stale.write_bytes(payload)
        invalid_trace = root / "invalid-artifact.jsonl"
        invalid_environment = dict(environment)
        invalid_environment["VJ_STARTUP_TRACE_FILE"] = str(invalid_trace)
        rejected = subprocess.run(
            [str(binary), "run", str(stale)],
            capture_output=True,
            text=True,
            env=invalid_environment,
            cwd=clean_cwd,
        )
        if (
            rejected.returncode == 0
            or "Failed to read linked application artifact" not in rejected.stderr
            or "version" not in rejected.stderr
            or "incompatible" not in rejected.stderr
        ):
            raise RuntimeError("incompatible bytecode version was not rejected safely")
        if invalid_trace.exists():
            invalid_phases = [
                json.loads(line)["phase"]
                for line in invalid_trace.read_text(encoding="utf-8").splitlines()
                if line
            ]
            if any(phase in invalid_phases for phase in ("vm.create", "vm.load.module")):
                raise RuntimeError(
                    f"incompatible bytecode reached VM initialization: {invalid_phases}"
                )

        corrupt = root / "corrupt-checksum.vjbc"
        corrupt_payload = bytearray(artifact.read_bytes())
        corrupt_payload[-1] ^= 0x01
        corrupt.write_bytes(corrupt_payload)
        checksum_trace = root / "checksum-corrupt-artifact.jsonl"
        checksum_environment = dict(environment)
        checksum_environment["VJ_STARTUP_TRACE_FILE"] = str(checksum_trace)
        checksum_rejected = subprocess.run(
            [str(binary), "run", str(corrupt)],
            capture_output=True,
            text=True,
            env=checksum_environment,
            cwd=clean_cwd,
        )
        if checksum_rejected.returncode == 0 or "checksum mismatch" not in checksum_rejected.stderr:
            raise RuntimeError("checksum-corrupt bytecode was not rejected with an actionable diagnostic")
        if checksum_trace.exists():
            checksum_phases = [
                json.loads(line)["phase"]
                for line in checksum_trace.read_text(encoding="utf-8").splitlines()
                if line
            ]
            if any(phase in checksum_phases for phase in ("vm.create", "vm.load.module")):
                raise RuntimeError(
                    f"checksum-corrupt bytecode reached VM initialization: {checksum_phases}"
                )

        print(
            "verified portable bytecode artifact startup from a clean cwd/HOME "
            "without source compilation and safe rejection of an incompatible version"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
