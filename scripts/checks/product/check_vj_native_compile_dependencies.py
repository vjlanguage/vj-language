#!/usr/bin/env python3
"""Qualify ordinary native compilation dependency ownership, never performance."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
from typing import Any

import check_vj_source_package_authority as support
from check_vj_source_package_authority import digest, write_json

ROOT = Path(__file__).resolve().parents[3]
FIXTURES = {
    "main.cpp": '#include "shared.hpp"\n#include "generated.hpp"\n#include <precedence.hpp>\n#include <systemProbe.hpp>\n#if __has_include("optional.hpp")\n#include "optional.hpp"\n#else\n#define OPTIONAL 0\n#endif\n#if EXPECTED_NDEBUG != defined(NDEBUG)\n#error incorrect_assertion_policy\n#endif\nextern "C" int bodyValue();\nextern "C" int libraryValue();\nextern "C" int cValue(void);\nint main(){return bodyValue()+libraryValue()+cValue()+SHARED+GENERATED+PRECEDENCE+SYSTEM_PROBE+OPTIONAL+0;}\n',
    "body.cpp": '#include "private.hpp"\n#include "nested.hpp"\nextern "C" int bodyValue(){return PRIVATE+NESTED;}\n',
    "library.cpp": '#include "library.hpp"\n#include "shared.hpp"\nstatic_assert(PROBE_LIBRARY_MACRO==9);\nextern "C" int libraryValue(){return LIBRARY+SHARED;}\n',
    "cProbe.c": '_Static_assert(PROBE_SOURCE_MACRO>=7,"per-source flags required");\nint cValue(void){return _Generic(1,int:PROBE_SOURCE_MACRO-7,default:99);}\n',
    "private.hpp": '#define PRIVATE 11\n', "nested.hpp": '#include "leaf.hpp"\n',
    "leaf.hpp": '#define NESTED 0\n', "library.hpp": '#define LIBRARY 0\n',
    "shared.hpp": '#define SHARED 0\n', "generated.in": '#define GENERATED 0\n',
    "first/precedence.hpp": '#define PRECEDENCE 0\n',
    "second/precedence.hpp": '#define PRECEDENCE 99\n',
    "system/systemProbe.hpp": '#define SYSTEM_PROBE 0\n',
}


CASE_IDS = (
    "cold", "main-only", "private-header", "nested-header",
    "dependency-library-header", "shared-header", "generated-header", "source-flags",
    "system-header", "missing-header-created", "earlier-header-removed",
    "earlier-header-created", "unused-later-header", "unchanged", "fresh-final",
    "ReleaseSafe", "Debug", "ReleaseSmall",
)


def changed_object_roles(before: dict[str, tuple[int, int]],
                         after: dict[str, tuple[int, int]]) -> set[str]:
    """Include creation, removal, and replacement at an existing cache path."""
    return {Path(path).name.split("-")[0] for path in before.keys() | after.keys()
            if before.get(path) != after.get(path)}


def acquire(root: Path, evidence: Path) -> dict[str, Any]:
    evidence.mkdir(parents=True, exist_ok=False)
    source = evidence / "source"
    for name, text in FIXTURES.items():
        path = source / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    dependencies = [Path(__file__).resolve(), Path(support.__file__).resolve(),
                    root / "build/native_compile.zig", root / "build/host_link.zig",
                    root / "build/host_compile_probe.zig", root / "build/runtime.zig", root / "build/dependencies.zig", root / "build.zig",
                    root / "scripts/build/tooling/header_namespace.py", root / "scripts/build/tooling/macos_sdk_identity.py"]
    identities: dict[str, str] = {}
    report: dict[str, Any] = {"status": "running",
                              "cases": [{"id": label, "passed": None} for label in CASE_IDS],
                              "errors": [], "performance": "unknown", "nodeComparisons": "not run"}

    def save() -> None:
        write_json(evidence / "acquisition-state.json", report)

    def objects(cache: Path) -> dict[str, tuple[int, int]]:
        return {str(path): (path.stat().st_size, path.stat().st_mtime_ns)
                for path in cache.glob("o/*/*.o")
                if re.fullmatch(r"(?:main|body|cProbe|library)-[0-9a-f]+\.o", path.name)}

    def build(label: str, expected: int, flag: int = 7, mode: str = "ReleaseFast",
              cache: Path | None = None, only: set[str] | None = None, unchanged: bool = False) -> None:
        snapshot = evidence / label
        snapshot.mkdir()
        inputs = {str(path.relative_to(source)): digest(path) for path in source.rglob("*") if path.is_file()}
        for name in inputs:
            target = snapshot / "inputs" / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes((source / name).read_bytes())
        cache_path = cache or root / ".zig-cache"
        before = objects(cache_path)
        previous_binary = digest(evidence / "probe") if (evidence / "probe").exists() else None
        command = [str(root / "scripts/maintenance/vj_build.sh"), "test-host-compile-dependencies",
                   "-Dhost-compile-probe-root=" + str(source), f"-Dhost-compile-probe-flag={flag}", f"-Doptimize={mode}"]
        if cache:
            command += ["--cache-dir", str(cache)]
        record: dict[str, Any] = {"id": label, "command": command, "expectedExit": expected,
                                  "inputs": inputs, "buildExit": None, "actualExit": None, "passed": False}
        report["cases"][CASE_IDS.index(label)] = record
        write_json(snapshot / "objects-before.json", before)
        save()
        with (snapshot / "build.stdout").open("wb") as out, (snapshot / "build.stderr").open("wb") as err:
            result = subprocess.run(command, cwd=root, env=dict(os.environ, VJ_BUILD_AUTO_PRUNE="0"),
                                    stdout=out, stderr=err, check=False)
        record["buildExit"] = result.returncode
        if result.returncode != 0:
            raise RuntimeError(label + ": guarded build failed")
        try:
            result = subprocess.run([str(evidence / "probe")], capture_output=True, timeout=10, check=False)
        except subprocess.TimeoutExpired as error:
            (snapshot / "run.stdout").write_bytes(error.stdout or b"")
            (snapshot / "run.stderr").write_bytes(error.stderr or b"")
            raise RuntimeError(label + ": executable timed out") from error
        (snapshot / "run.stdout").write_bytes(result.stdout)
        (snapshot / "run.stderr").write_bytes(result.stderr)
        record.update(actualExit=result.returncode, sha256=digest(evidence / "probe"))
        shutil.copyfile(evidence / "probe", snapshot / "probe")
        after = objects(cache_path)
        write_json(snapshot / "objects-after.json", after)
        changed = changed_object_roles(before, after)
        record.update(changedObjectRoles=sorted(changed), objectStateUnchanged=before == after)
        final_inputs = {str(path.relative_to(source)): digest(path) for path in source.rglob("*") if path.is_file()}
        stable = inputs == final_inputs and all(digest(Path(path)) == identity for path, identity in identities.items())
        record["passed"] = (result.returncode == expected and not result.stdout and not result.stderr and stable
                            and (only is None or changed == only)
                            and (not unchanged or before == after and previous_binary == record["sha256"]))
        save()
        if not record["passed"]:
            raise RuntimeError(label + ": semantic, dependency, reuse or identity check failed")

    save()
    try:
        identities = {str(path): digest(path) for path in dependencies}
        for path in dependencies:
            destination = evidence / "inputs" / str(path).lstrip("/")
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(path.read_bytes())
        write_json(evidence / "identities.json", identities)
        build("cold", 11)
        (source / "main.cpp").write_text(FIXTURES["main.cpp"].replace("+OPTIONAL+0", "+OPTIONAL+1"))
        build("main-only", 12, only={"main"})
        (source / "private.hpp").write_text("#define PRIVATE 29\n")
        build("private-header", 30, only={"body"})
        (source / "leaf.hpp").write_text("#define NESTED 1\n")
        build("nested-header", 31, only={"body"})
        (source / "library.hpp").write_text("#define LIBRARY 2\n")
        build("dependency-library-header", 33, only={"library"})
        (source / "shared.hpp").write_text("#define SHARED 3\n")
        build("shared-header", 39, only={"main", "library"})
        (source / "generated.in").write_text("#define GENERATED 4\n")
        # Generated directory identity is part of every root-unit recipe.
        # Its content-addressed path changes even for units not opening its header.
        build("generated-header", 43, only={"main", "body", "cProbe"})
        build("source-flags", 44, flag=8, only={"cProbe"})
        (source / "system/systemProbe.hpp").write_text("#define SYSTEM_PROBE 1\n")
        build("system-header", 45, flag=8, only={"main"})
        (source / "optional.hpp").write_text("#define OPTIONAL 2\n")
        build("missing-header-created", 47, flag=8)
        (source / "first/precedence.hpp").unlink()
        build("earlier-header-removed", 146, flag=8)
        (source / "first/precedence.hpp").write_text("#define PRECEDENCE 7\n")
        build("earlier-header-created", 54, flag=8)
        (source / "second/precedence.hpp").write_text("#define PRECEDENCE 100\n")
        build("unused-later-header", 54, flag=8, unchanged=True)
        build("unchanged", 54, flag=8, unchanged=True)
        build("fresh-final", 54, flag=8, cache=evidence / "fresh-cache")
        for mode in ("ReleaseSafe", "Debug", "ReleaseSmall"):
            build(mode, 54, flag=8, mode=mode)
        report["status"] = "passed-scoped"
    except Exception as error:
        report["errors"].append(f"{type(error).__name__}: {error}")
        report["status"] = "failed"
    write_json(evidence / "acceptance.json", report)
    save()
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    result = acquire(args.root.resolve(strict=True), args.evidence.resolve())
    print(json.dumps(result))
    return 0 if result["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
