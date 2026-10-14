#!/usr/bin/env python3
"""Verify the on-disk boundary between VJ cache and runnable artifacts."""

from __future__ import annotations

import os
from pathlib import Path
import platform
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/vmNativeParityWorkload.vj"
# The numeric magic constants are serialized little-endian by the canonical
# bytecode and startup-image writers.
BC_MAGIC = b"CJBV"
IMAGE_MAGIC = b"MIJV"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def require_output(output: str, label: str) -> None:
    if "alpha:1" not in output or "beta:2" not in output:
        raise RuntimeError(f"{label} did not preserve the fixture result:\n{output}")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    server = Path(artifact_root) / "bin/vj-server"
    if not binary.is_file() or not server.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and bin/vj-server are required")

    environment = dict(os.environ)
    environment.pop("VJ_RUN_CACHE", None)
    environment["VJ_RUN_AUTO_IMAGE"] = "0"
    environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
    environment["VJ_RUN_CACHE_DEBUG"] = "1"

    with tempfile.TemporaryDirectory(prefix="stage12_2_artifact_classes_") as directory:
        root = Path(directory)
        clean_cwd = root / "clean-cwd"
        clean_cwd.mkdir()
        source = root / "workload.vj"
        source.write_bytes(SOURCE.read_bytes())
        cache = root / "run-cache"
        environment["VJ_RUN_CACHE_DIR"] = str(cache)

        source_run = require_success(run([str(binary), "run", str(source)], environment, clean_cwd), "source cache run")
        require_output(source_run, "source cache run")
        manifests = sorted(cache.rglob("entry.manifest"))
        if len(manifests) != 1:
            raise RuntimeError(f"expected one development cache manifest, found {len(manifests)}")
        manifest = manifests[0]
        manifest_text = manifest.read_text(encoding="utf-8")
        if "artifact\tdevelopment-cache\n" not in manifest_text:
            raise RuntimeError("development cache manifest lacks its artifact class")
        if "cachemode\t" not in manifest_text:
            raise RuntimeError("development cache manifest lacks its cache layout")

        bytecode = root / "workload.vjbc"
        require_success(
            run([str(binary), "build", str(source), "--emit", "bytecode", "--no-cache", "-o", str(bytecode)], environment, clean_cwd),
            "bytecode artifact build",
        )
        startup_image = root / "workload.vjimg"
        require_success(
            run([str(binary), "build", str(source), "--emit", "startup-image", "--no-cache", "-o", str(startup_image)], environment, clean_cwd),
            "startup image build",
        )
        native = root / "workload-native"
        require_success(
            run([str(binary), "build", str(source), "--emit", "exe", "--no-cache", "-o", str(native)], environment, clean_cwd),
            "native artifact build",
        )

        if bytecode.read_bytes()[:4] != BC_MAGIC:
            raise RuntimeError("bytecode artifact does not carry the VJBC container identity")
        if startup_image.read_bytes()[:4] != IMAGE_MAGIC:
            raise RuntimeError("startup image does not carry the VJIM container identity")
        if bytecode.read_bytes()[:4] == startup_image.read_bytes()[:4]:
            raise RuntimeError("bytecode and startup image share an on-disk identity")
        native_magic = native.read_bytes()[:4]
        valid_native_magic = (
            native_magic in {b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf"}
            if platform.system() == "Darwin"
            else native_magic == b"\x7fELF"
        )
        if not valid_native_magic:
            raise RuntimeError(f"native artifact has an unexpected executable identity: {native_magic!r}")

        source.unlink()
        bytecode_run = require_success(run([str(binary), "run", str(bytecode)], environment, clean_cwd), "relocated bytecode run")
        require_output(bytecode_run, "relocated bytecode run")
        if "Parsing source" in bytecode_run or "Analyzing" in bytecode_run:
            raise RuntimeError("relocated bytecode entered source compilation")
        image_run = require_success(run([str(server), str(startup_image)], environment, clean_cwd), "startup image run")
        require_output(image_run, "startup image run")
        if "Parsing source" in image_run or "Analyzing" in image_run:
            raise RuntimeError("startup image entered source compilation")
        native_run = require_success(run([str(native)], environment, clean_cwd), "native artifact run")
        require_output(native_run, "native artifact run")

        source.write_bytes(SOURCE.read_bytes())
        manifest_text = manifest.read_text(encoding="utf-8")
        manifest.write_text(
            manifest_text.replace("artifact\tdevelopment-cache", "artifact\tstartup-image"),
            encoding="utf-8",
        )
        rejected_cache = require_success(run([str(binary), "run", str(source)], environment, clean_cwd), "wrong cache artifact class recovery")
        if "Cache hit (" in rejected_cache or "Reusing cached bytecode" in rejected_cache:
            raise RuntimeError("run cache accepted a manifest for a different artifact class")
        if "artifact kind mismatch" not in rejected_cache or "Parsing source file" not in rejected_cache:
            raise RuntimeError(f"wrong cache artifact class lacked an owning rejection:\n{rejected_cache}")

    print("VJ artifact class boundary: PASS (development cache, VJBC bytecode, VJIM startup image, and native executable)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
