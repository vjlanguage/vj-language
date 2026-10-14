#!/usr/bin/env python3
"""Reject cached native artifacts when only the selected LLVM provider changes."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main() -> None:
    artifact = Path(os.environ["VJ_ARTIFACT_ROOT"]).resolve()
    binary = artifact / "bin/vj"
    providers = list(artifact.rglob("libvj_llvm_backend.dylib"))
    if not providers:
        providers = list(artifact.rglob("libvj_llvm_backend.so"))
    if len(providers) != 1:
        raise RuntimeError(f"Expected one LLVM provider, found {providers}")
    with tempfile.TemporaryDirectory(prefix="vj-backend-cache-") as directory:
        root = Path(directory)
        provider = root / providers[0].name
        shutil.copy2(providers[0], provider)
        source = root / "backendIdentity.vj"
        source.write_text('func main() -> int { println("backend identity passed"); return 0; }\n')
        output = root / "app"
        env = dict(os.environ, VJ_LLVM_BACKEND_PATH=str(provider), VJ_CACHE=str(root / "cache"))
        command = [str(binary), "build", str(source), "--emit", "exe", "--opt", "0", "-o", str(output)]

        def build() -> subprocess.CompletedProcess[str]:
            return subprocess.run(command, cwd=Path(__file__).resolve().parents[3], env=env,
                                  capture_output=True, text=True, timeout=180)

        cold = build()
        if cold.returncode:
            raise RuntimeError(f"Cold build failed: {cold.stdout}\n{cold.stderr}")
        manifest = Path(str(output) + ".vjmanifest")
        original_manifest = manifest.read_bytes()
        original_mtime = output.stat().st_mtime_ns
        warm = build()
        if warm.returncode or output.stat().st_mtime_ns != original_mtime:
            raise RuntimeError(f"Unchanged provider did not reuse artifact: {warm.stdout}\n{warm.stderr}")
        # Change bytes at the SAME selected path; CLI, sources and output stay fixed.
        provider.write_bytes(b"invalid LLVM provider for cache identity regression\n")
        invalid = build()
        if invalid.returncode == 0:
            raise RuntimeError(f"Changed provider incorrectly reused cached native artifact: {invalid.stdout}")
        if manifest.read_bytes() != original_manifest:
            raise RuntimeError("Failed rebuild replaced the last successful manifest")
        provider.unlink()
        missing = build()
        if missing.returncode == 0:
            raise RuntimeError(f"Missing provider incorrectly reused cached artifact: {missing.stdout}")
        shutil.copy2(providers[0], provider)
        restored = build()
        if restored.returncode or output.stat().st_mtime_ns != original_mtime:
            raise RuntimeError(f"Restored provider did not reuse original artifact: {restored.stdout}\n{restored.stderr}")
        executed = subprocess.run([str(output)], capture_output=True, text=True, timeout=15)
        if executed.returncode or "backend identity passed" not in executed.stdout:
            raise RuntimeError(f"Cached artifact execution failed: {executed.stdout}\n{executed.stderr}")
    print("Native LLVM provider cache identity: PASS (cold, warm, same-path mutation, missing, restore, execution)")


if __name__ == "__main__":
    main()
