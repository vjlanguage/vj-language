#!/usr/bin/env python3
"""Verify vj start launches a validated portable app without the compiler."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/vjappLauncherFixture.vj"
PREPARED_SOURCE = ROOT / "tests/fixtures/runPreparedSelectionFixture.vj"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def output_of(result: subprocess.CompletedProcess[str]) -> str:
    return result.stdout + result.stderr


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = output_of(result)
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def write_manifest(bundle: Path, entry: str = "app.vjbc", kind: str = "portable-bytecode",
                   digest: str | None = None, runtime: str = "1.0.0-beta.1") -> None:
    if digest is None:
        digest = hashlib.sha256((bundle / entry).read_bytes()).hexdigest()
    (bundle / "manifest").write_text(
        "\n".join([
            "format=vjapp-1",
            f"entry_kind={kind}",
            f"runtime={runtime}",
            f"entry={entry}",
            f"entry_sha256={digest}",
            "",
        ]),
        encoding="utf-8",
    )


def trace_phases(path: Path) -> set[str]:
    return {json.loads(line)["phase"] for line in path.read_text(encoding="utf-8").splitlines() if line}


def require_rejected(binary: Path, bundle: Path, environment: dict[str, str], cwd: Path,
                    marker: str) -> None:
    result = run([str(binary), "start", str(bundle)], environment, cwd)
    output = output_of(result)
    if result.returncode == 0 or marker not in output:
        raise RuntimeError(f"invalid bundle was not rejected with {marker}: rc={result.returncode}\n{output}")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    server = Path(artifact_root) / "bin/vj-server"
    if not binary.is_file() or not server.is_file() or not SOURCE.is_file():
        raise SystemExit("VJ binary, vj-server, and launcher fixture are required")

    environment = dict(os.environ)
    environment["VJ_RUN_CACHE"] = "0"
    with tempfile.TemporaryDirectory(prefix="vj_vjapp_launcher_") as directory:
        root = Path(directory)
        entry = root / "entry.vjbc"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "bytecode", "--no-cache", "-o", str(entry)],
                environment, root),
            "portable app entry build",
        )
        bundle = root / "app.vjapp"
        bundle.mkdir()
        shutil.copy2(entry, bundle / "app.vjbc")
        entry.unlink()
        write_manifest(bundle)

        trace = root / "start.jsonl"
        start_environment = dict(environment)
        start_environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        started = require_success(run([str(binary), "start", str(bundle)], start_environment, root),
                                   "vj start portable app")
        if "VJAPP_START_OK" not in started or "source.parse" in started:
            raise RuntimeError(f"vj start did not run the packaged entry: {started}")
        phases = trace_phases(trace)
        compiler_phases = {"source.parse", "semantic.analysis", "ir.generate", "bytecode.generate"}
        if phases & compiler_phases:
            raise RuntimeError(f"vj start re-entered compiler phases: {sorted(phases & compiler_phases)}")
        if "process.main.entry" not in phases or "vm.load.module" not in phases:
            raise RuntimeError(f"vj-server startup trace is incomplete: {sorted(phases)}")

        tampered = root / "tampered.vjapp"
        shutil.copytree(bundle, tampered)
        (tampered / "app.vjbc").write_bytes((tampered / "app.vjbc").read_bytes() + b"tamper")
        require_rejected(binary, tampered, environment, root, "digest mismatch")
        traversal = root / "traversal.vjapp"
        shutil.copytree(bundle, traversal)
        write_manifest(traversal, entry="../entry.vjbc", digest="0" * 64)
        require_rejected(binary, traversal, environment, root, "invalid app.vjapp manifest")
        wrong_kind = root / "wrong-kind.vjapp"
        shutil.copytree(bundle, wrong_kind)
        write_manifest(wrong_kind, kind="native-executable")
        require_rejected(binary, wrong_kind, environment, root, "invalid app.vjapp manifest")

        prepared_source = root / "prepared.vj"
        shutil.copy2(PREPARED_SOURCE, prepared_source)
        prepared_image = root / "prepared.vjimg"
        prepared_environment = dict(environment)
        prepared_environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
        prepared_environment["VJ_STARTUP_STATE_GLOBALS"] = (
            f"{prepared_source.resolve()}::preparedValue"
        )
        require_success(
            run([str(binary), "build", str(prepared_source), "--emit",
                 "prepared-startup-image", "--no-cache", "-o", str(prepared_image)],
                prepared_environment, root),
            "prepared startup image build",
        )
        prepared_bundle = root / "prepared.vjapp"
        prepared_bundle.mkdir()
        shutil.copy2(prepared_image, prepared_bundle / "app.vjimg")
        write_manifest(prepared_bundle, entry="app.vjimg", kind="prepared-startup-image")
        prepared_trace = root / "prepared-start.jsonl"
        prepared_environment["VJ_STARTUP_TRACE_FILE"] = str(prepared_trace)
        prepared_output = require_success(
            run([str(binary), "start", str(prepared_bundle)], prepared_environment, root),
            "vj start prepared startup image",
        )
        if "PREPARED_MAIN" not in prepared_output or "SOURCE_MAIN" in prepared_output:
            raise RuntimeError(f"vjapp did not execute prepared startup handoff: {prepared_output}")
        prepared_phases = trace_phases(prepared_trace)
        if "module.initialize.skipped" not in prepared_phases or "deserialize-main" not in prepared_phases:
            raise RuntimeError(f"prepared vjapp restore trace is incomplete: {sorted(prepared_phases)}")
        if prepared_phases & compiler_phases:
            raise RuntimeError(f"prepared vjapp entered compiler phases: {sorted(prepared_phases & compiler_phases)}")

        prepared_wrong_extension = root / "prepared-wrong-extension.vjapp"
        shutil.copytree(prepared_bundle, prepared_wrong_extension)
        write_manifest(
            prepared_wrong_extension,
            entry="app.vjbc",
            kind="prepared-startup-image",
            digest=hashlib.sha256(
                (prepared_wrong_extension / "app.vjimg").read_bytes()
            ).hexdigest(),
        )
        require_rejected(binary, prepared_wrong_extension, prepared_environment, root,
                          "invalid app.vjapp manifest")

        native = root / "native"
        require_success(run([str(binary), "build", str(SOURCE), "--emit", "exe", "--no-cache", "-o", str(native)],
                            environment, root),
                        "native launcher control build")
        native_output = require_success(run([str(native)], environment, root),
                                        "native launcher control run")
        if "VJAPP_START_OK" not in native_output:
            raise RuntimeError(f"native semantic control diverged: {native_output}")

    print("VJ vjapp launcher: PASS (portable bytecode and prepared startup image entries, source-free vj-server handoff, digest/traversal/kind rejection, restore-order trace, native control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
