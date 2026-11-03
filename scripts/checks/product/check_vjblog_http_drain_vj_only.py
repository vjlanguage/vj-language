#!/usr/bin/env python3
"""Qualify VJ-only Blog drain and client-cancellation behavior."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_vj_service_correctness import Process, require, write_json
from check_vjblog_http_drain import CASES, observe


ROOT = Path(__file__).resolve().parents[3]


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--artifact-root", type=Path,
                        help="installed target root used to resolve its checked stdlib providers")
    parser.add_argument("--seed", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, seed, output = args.binary.resolve(), args.seed.resolve(), args.evidence.resolve()
    artifact_root = (args.artifact_root or binary.parent.parent).resolve()
    require(binary.is_file(), "missing VJ binary")
    require(artifact_root.is_dir(), "missing VJ artifact root")
    require(seed.is_dir(), "missing Blog runtime seed")
    output.mkdir(parents=True, exist_ok=False)
    report = {"status": "acquiring", "scope": "VJ-only", "nodeComparisons": "not run", "pairs": {}}
    programs = {"source": ROOT / "vjblog/api.vj"}
    generated: dict[str, str] = {}
    try:
        for lane in ("program", "aot"):
            artifact = output / (lane + ".vjp")
            command = [str(binary), "build", str(programs["source"]), "--emit", "program"]
            if lane == "aot":
                command.append("--aot")
            command.extend(["-o", str(artifact)])
            with Process(output / (lane + "-build"), command,
                         {"VJ_ARTIFACT_ROOT": str(artifact_root),
                          "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog")}) as build:
                build.finish(120)
            programs[lane] = artifact
            for item in artifact.parent.glob(artifact.name + "*"):
                if item.is_file():
                    generated[str(item)] = digest(item)
            write_json(output / "generated-inputs.json", generated)
        for lane in ("source", "program", "aot"):
            for case in CASES:
                directory = output / lane / case / "vj"
                observed = observe("vj", directory, binary, "", seed, programs[lane], lane, case, gate=None)
                report["pairs"][lane + "/" + case] = {"status": "passed-scoped", "effects": observed}
                write_json(output / "acceptance.json", report)
        require(all(digest(Path(name)) == sha for name, sha in generated.items()), "generated artifact changed")
        report.update(status="passed-vj-only", cases=len(report["pairs"]), inputStability="verified")
    except BaseException as error:
        report.update(status="failed", error=repr(error))
        raise
    finally:
        write_json(output / "acceptance.json", report)
    print(json.dumps(report))


if __name__ == "__main__":
    main()
