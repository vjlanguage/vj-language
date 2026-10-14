#!/usr/bin/env python3
"""Exercise linked startup-image header identities and fail-closed loading."""

from __future__ import annotations

import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/vmNativeParityWorkload.vj"
HEADER_SIZE = 104


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def reject_before_vm(server: Path, image: Path, environment: dict[str, str], cwd: Path, label: str) -> None:
    result = run([str(server), str(image)], environment, cwd)
    output = result.stdout + result.stderr
    if result.returncode == 0 or "vm.create" in output or "Run Succeeded" in output:
        raise RuntimeError(f"{label} was accepted past image validation:\n{output}")


def rewrite_header_crc(data: bytearray) -> None:
    struct.pack_into("<I", data, 92, 0)
    struct.pack_into("<I", data, 92, zlib.crc32(data[:HEADER_SIZE]) & 0xFFFFFFFF)


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    server = Path(artifact_root) / "bin/vj-server"
    if not binary.is_file() or not server.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and bin/vj-server are required")

    environment = dict(os.environ)
    with tempfile.TemporaryDirectory(prefix="vj_startup_header_fields_") as directory:
        root = Path(directory)
        clean_cwd = root / "clean-cwd"
        clean_cwd.mkdir()
        image = root / "workload.vjimg"
        require_success(
            run(
                [str(binary), "build", str(SOURCE), "--emit", "startup-image", "--no-cache", "-o", str(image)],
                environment,
                clean_cwd,
            ),
            "linked startup-image build",
        )
        data = bytearray(image.read_bytes())
        if len(data) <= HEADER_SIZE:
            raise RuntimeError("linked startup image has no payload")
        if struct.unpack_from("<IHH", data) != (0x564A494D, 3, HEADER_SIZE):
            raise RuntimeError("linked startup image header identity is not v3")
        valid = run([str(server), str(image)], environment, clean_cwd)
        valid_output = require_success(valid, "valid linked startup-image run")
        if "alpha:1" not in valid_output or "beta:2" not in valid_output:
            raise RuntimeError(f"valid linked startup image changed fixture output:\n{valid_output}")

        mutations: dict[str, tuple[int, bytes]] = {
            "endian": (8, bytes([0])),
            "word-size": (9, bytes([4])),
            "runtime-abi": (12, bytes([data[12] ^ 1])),
            "stdlib-abi": (16, bytes([data[16] ^ 1])),
            "capability-mask": (20, bytes([data[20] ^ 1])),
            "target": (32, b"X"),
            "module-fingerprint": (64, bytes([data[64] ^ 1])),
            "payload-checksum": (88, bytes([data[88] ^ 1])),
            "header-checksum": (92, bytes([data[92] ^ 1])),
        }
        for label, (offset, replacement) in mutations.items():
            mutated = bytearray(data)
            mutated[offset : offset + len(replacement)] = replacement
            if label != "header-checksum":
                rewrite_header_crc(mutated)
            candidate = root / f"invalid-{label}.vjimg"
            candidate.write_bytes(mutated)
            reject_before_vm(server, candidate, environment, clean_cwd, label)

    print("VJ startup-image header fields: PASS (v3 identity fields and nine pre-VM rejection cases)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
