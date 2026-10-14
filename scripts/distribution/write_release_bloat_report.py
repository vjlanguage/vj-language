#!/usr/bin/env python3
"""Write a reproducible size, dependency, symbol, and loader report for a VJ stage."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path
from typing import Any


TOOLS = ("vj", "vjc", "vjbuild", "vjfmt", "vjdoc")
TRACE_COMMANDS = ("run", "workflow", "build", "debug", "profile")


def run(
    command: list[str],
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    input_text: str | None = None,
) -> dict[str, Any]:
    try:
        input_options: dict[str, Any] = (
            {"stdin": subprocess.DEVNULL}
            if input_text is None
            else {"input": input_text}
        )
        completed = subprocess.run(
            command,
            cwd=cwd,
            env=env,
            text=True,
            capture_output=True,
            timeout=180,
            check=False,
            **input_options,
        )
    except (OSError, subprocess.TimeoutExpired) as error:
        return {"command": command, "error": str(error)}
    return {
        "command": command,
        "returncode": completed.returncode,
        "stdout": completed.stdout,
        "stderr": completed.stderr,
    }


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def classify(relative: str) -> str:
    name = Path(relative).name
    if relative.startswith("bin/"):
        return "stable-cli"
    if relative.startswith("libexec/vj-linker/"):
        return "private-linker"
    if name.startswith("libvj_core."):
        return "core"
    if name.startswith("libvj_llvm_backend."):
        return "native-codegen-backend"
    if name.startswith("libvj_debug_backend."):
        return "debug-backend"
    if name.startswith("libvj_profiler_backend."):
        return "profiler-backend"
    if name.startswith("libLLVM") or name.startswith("libicu"):
        return "llvm-runtime"
    if name.startswith("libnet_backend"):
        return "network-static-input"
    if name.startswith("libvj_native_link"):
        return "native-link-static-input"
    if name == "libvj_stdlib_native.o":
        return "native-stdlib-input"
    if relative.startswith("stdlib/"):
        return "public-stdlib"
    if relative.startswith("docs/"):
        return "documentation"
    if name.endswith((".debug", ".dSYM")) or ".dSYM/" in relative:
        return "debug-information"
    if relative in {"MANIFEST", "RUNTIME-DEPENDENCIES.txt", "VERSION", "VERSION-NOTES.md", "CHANGELOG.md"}:
        return "release-metadata"
    return "other"


def is_binary(path: Path) -> bool:
    return path.is_file() and (os.access(path, os.X_OK) or path.suffix in {".dylib", ".so"} or ".so." in path.name)


def tool_output(command: list[str]) -> list[str]:
    result = run(command)
    if "error" in result:
        return [f"ERROR: {result['error']}"]
    if result["returncode"] != 0:
        return [f"ERROR: exit {result['returncode']}", *result["stderr"].splitlines()]
    return result["stdout"].splitlines()


def inspect_binary(path: Path, stage: Path, system: str) -> dict[str, Any]:
    relative = path.relative_to(stage).as_posix()
    report: dict[str, Any] = {
        "path": relative,
        "bytes": path.stat().st_size,
        "category": classify(relative),
        "file": tool_output(["file", "-b", str(path)]),
    }
    if system == "Darwin":
        report["dynamic_dependencies"] = tool_output(["otool", "-L", str(path)])
        report["segments"] = tool_output(["size", "-m", str(path)])
        report["largest_defined_symbols"] = tool_output(["nm", "-S", "-size-sort", str(path)])[-20:]
        report["debug_sections"] = ["macOS debug sections require a dSYM payload; dSYM bytes are classified separately"]
    else:
        report["dynamic_dependencies"] = tool_output(["readelf", "-dW", str(path)])
        report["segments"] = tool_output(["size", "-A", str(path)])
        report["largest_defined_symbols"] = tool_output(["nm", "-S", "--size-sort", "--defined-only", str(path)])[-20:]
        sections = tool_output(["readelf", "-SW", str(path)])
        report["debug_sections"] = [line for line in sections if ".debug" in line]
    return report


def capture_loader_traces(stage: Path, target: str) -> dict[str, Any]:
    vj = stage / "bin" / "vj"
    if not vj.is_file():
        return {"error": f"missing {vj}"}
    with tempfile.TemporaryDirectory(prefix="vj-bloat-trace-") as temporary:
        root = Path(temporary)
        (root / "app.vj").write_text("func main() -> int { return 0; }\n", encoding="utf-8")
        (root / "workflow.vj").write_text(
            "func taskOne() { println(\"trace:task\"); }\n"
            "func release() { taskOne; }\n",
            encoding="utf-8",
        )
        environment = {
            "HOME": str(root / "home"),
            "PATH": "/nonexistent",
            "VJ_CACHE": str(root / "cache"),
            "VJ_USE_SYSTEM_LINKER": "1",
            "VJ_ZIG": "/nonexistent/zig",
            "ZIG_GLOBAL_CACHE_DIR": "/nonexistent/zig-cache",
        }
        debug_trace = root / "debug-backend.trace"
        profiler_trace = root / "profiler-backend.trace"
        environment["VJ_DEBUG_BACKEND_TRACE_FILE"] = str(debug_trace)
        environment["VJ_PROFILER_BACKEND_TRACE_FILE"] = str(profiler_trace)
        (root / "home").mkdir()
        if platform.system() == "Darwin":
            environment["DYLD_PRINT_LIBRARIES"] = "1"
        else:
            environment["LD_DEBUG"] = "libs"
        commands = {
            "run": [str(vj), "run", "app.vj"],
            "workflow": [str(vj), "run", "--workflow", "release", "workflow.vj"],
            "build": [str(vj), "build", "app.vj", "-o", "native-app"],
            "profile": [str(vj), "profile", "app.vj", "--format", "json"],
        }
        traces = {name: run(command, env=environment, cwd=root) for name, command in commands.items()}
        traces["debug"] = run(
            [str(vj), "debug", "app.vj"],
            env=environment,
            cwd=root,
            input_text='{"seq":1,"type":"request","command":"disconnect","arguments":{}}\n',
        )
        traces["debug_backend_trace"] = (
            debug_trace.read_text(encoding="utf-8").splitlines() if debug_trace.exists() else []
        )
        traces["profiler_backend_trace"] = (
            profiler_trace.read_text(encoding="utf-8").splitlines() if profiler_trace.exists() else []
        )
    traces["target"] = target
    return traces


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bundle", required=True, type=Path)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--capture-loader-traces", action="store_true")
    arguments = parser.parse_args()

    stage = arguments.bundle.resolve()
    if not (stage / "bin").is_dir() or not (stage / "lib").is_dir() or not (stage / "libexec/vj-linker").is_dir():
        raise SystemExit(f"not a formal VJ release stage: {stage}")
    system = platform.system()
    files = []
    category_bytes: dict[str, int] = defaultdict(int)
    hashes: dict[str, list[dict[str, Any]]] = defaultdict(list)
    debug_bytes = 0
    for path in sorted(item for item in stage.rglob("*") if item.is_file()):
        relative = path.relative_to(stage).as_posix()
        size = path.stat().st_size
        category = classify(relative)
        digest = sha256(path)
        item = {"path": relative, "bytes": size, "category": category, "sha256": digest}
        files.append(item)
        category_bytes[category] += size
        hashes[digest].append(item)
        if category == "debug-information":
            debug_bytes += size

    duplicate_groups = []
    duplicate_bytes = 0
    for digest, entries in sorted(hashes.items()):
        if len(entries) > 1:
            bytes_per_file = entries[0]["bytes"]
            duplicate_bytes += bytes_per_file * (len(entries) - 1)
            duplicate_groups.append({"sha256": digest, "bytes_per_file": bytes_per_file, "paths": [entry["path"] for entry in entries]})

    artifacts = [path for path in sorted(stage.rglob("*")) if is_binary(path)]
    report: dict[str, Any] = {
        "schema": 1,
        "target": arguments.target,
        "host_system": system,
        "bundle": stage.name,
        "unpacked_bytes": sum(item["bytes"] for item in files),
        "archive_bytes": arguments.archive.stat().st_size if arguments.archive else None,
        "category_bytes": dict(sorted(category_bytes.items())),
        "debug_information_bytes": debug_bytes,
        "duplicate_file_bytes": duplicate_bytes,
        "duplicate_file_groups": duplicate_groups,
        "largest_files": sorted(files, key=lambda item: item["bytes"], reverse=True)[:40],
        "files": files,
        "binary_artifacts": [inspect_binary(path, stage, system) for path in artifacts],
        "runtime_dependency_inventory": (stage / "RUNTIME-DEPENDENCIES.txt").read_text(encoding="utf-8").splitlines(),
        "stable_tools": [tool for tool in TOOLS if (stage / "bin" / tool).is_file()],
    }
    if arguments.capture_loader_traces:
        report["loader_traces"] = capture_loader_traces(stage, arguments.target)
    arguments.output.parent.mkdir(parents=True, exist_ok=True)
    arguments.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"wrote release bloat report: {arguments.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
