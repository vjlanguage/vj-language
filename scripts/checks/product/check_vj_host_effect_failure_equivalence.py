#!/usr/bin/env python3
"""Retain ordinary source/program/AOT host-effect failure observations."""
from __future__ import annotations

import argparse
import json
import hashlib
import errno
import stat
import shutil
from pathlib import Path
from typing import Any

from check_vj_service_correctness import Process, acquisition_inputs, digest, require, write_json
from correctness_admission import qualify_gate

FAILURE_MARKER = "VJ_HOST_EFFECT_FAILURE_BEGIN\n"

def expected_failure(record: dict[str, Any]) -> bool:
    """A controlled mkdir failure must not be confused with success or a crash."""
    before, after = record.get("rootBefore"), record.get("rootAfter")
    diagnostics = {"vj": f"[component-http] filesystem_native_operation_failed:_{errno.ENOTDIR}\n"
                         f"Error: filesystem native operation failed: {errno.ENOTDIR}\n",
                   "node": "ENOTDIR\n"}
    return (type(record.get("exitCode")) is int and record["exitCode"] == 1 and
            record.get("rootIsFile") is True and record.get("childExists") is False and
            record.get("stdout") == FAILURE_MARKER and record.get("owner") in diagnostics and
            record.get("stderr") == diagnostics[record["owner"]] and
            isinstance(before, dict) and before == after and
            set(before) == {"device", "inode", "mode", "bytesSha256"} and
            all(type(before[key]) is int for key in ("device", "inode", "mode")) and
            stat.S_ISREG(before["mode"]) and
            before["bytesSha256"] == hashlib.sha256(b"root-file").hexdigest())


def fingerprint(path: Path) -> dict[str, Any]:
    """Preserve the original file identity and bytes across the failed effect."""
    observed = path.lstat()
    return {"device":observed.st_dev, "inode":observed.st_ino, "mode":observed.st_mode,
            "bytesSha256":digest(path)}


def capture(directory: Path, command: list[str], environment: dict[str, str], expected_exit: int) -> dict[str, Any]:
    """Retain output and verified process retirement even for expected failures."""
    with Process(directory, command, environment) as process:
        process.finish(120, expected_exit=expected_exit)
    return {"exitCode": expected_exit, "stdout": (directory / "stdout").read_text(),
            "stderr": (directory / "stderr").read_text()}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--vj-only", action="store_true")
    parser.add_argument("--gate", type=Path)
    args = parser.parse_args()
    binary, output = args.vj.resolve(strict=True), args.output.resolve()
    require(args.vj_only or args.gate is not None, "--gate is required unless --vj-only is selected")
    if not args.vj_only:
        qualify_gate(args.gate.resolve(), binary)
    output.mkdir(parents=True, exist_ok=False)
    vj_source = """import env from \"std.env\"
import fs from \"std.fs\"
import string from \"std.string\"
import io from \"std.io\"

async func main() -> int {
    mut root = string.trim(env.get(\"VJBLOG_ROOT\"));
    root = fs.absolutePath(root);
    let target = string.concat(root, \"/host-effects\");
    io.print("VJ_HOST_EFFECT_FAILURE_BEGIN");
    await fs.createDirectoryAsync(target);
    return 2;
}
"""
    node_source = """import fs from 'node:fs/promises';
const root = process.env.VJBLOG_ROOT;
process.stdout.write('VJ_HOST_EFFECT_FAILURE_BEGIN\\n');
try {
  await fs.mkdir(`${root}/host-effects`);
  process.stdout.write(JSON.stringify({status:'unexpected-success'}));
  process.exitCode = 2;
} catch (error) {
  process.stderr.write(`${error.code}\\n`);
  process.exitCode = 1;
}
"""

    source = output / "hostEffectFailure.vj"
    source.write_text(vj_source)
    inputs = acquisition_inputs(binary)
    inputs.update({str(source): digest(source), str(Path(__file__).resolve()): digest(Path(__file__).resolve())})
    node_binary = None
    node = output / "hostEffectFailure.mjs"
    if not args.vj_only:
        selected = shutil.which("node")
        require(selected is not None, "Node executable is missing")
        node_binary = Path(selected).resolve(strict=True)
        with binary.open("rb") as stream:
            vj_header = stream.read(20)
        with node_binary.open("rb") as stream:
            node_header = stream.read(20)
        require(vj_header[:4] == node_header[:4] == b"\x7fELF" and
                vj_header[4:6] == node_header[4:6] == bytes((2, 1)) and
                vj_header[18:20] == node_header[18:20],
                "paired host-effect acquisition requires matching Linux64 instruction-set architectures")
        node.write_text(node_source)
        inputs.update({str(node_binary): digest(node_binary), str(node): digest(node),
                       str(args.gate.resolve()): digest(args.gate.resolve())})
    write_json(output / "inputs.json", inputs)
    generated: dict[str, str] = {}
    records: dict[str, Any] = {}
    report: dict[str, Any] = {"schema":"vj.host-effect-failure-equivalence.v1", "status":"acquiring",
                              "producerSha256":digest(binary), "nodeComparisons":"not run" if args.vj_only else "correctness-only",
                              "performance":"unknown", "records":records}
    try:
        owners = ["source", "program", "aot"] if args.vj_only else ["node", "source", "program", "aot"]
        for lane in owners:
            lane_root = output / (lane + "-root")
            lane_root.write_text("root-file")
            before = fingerprint(lane_root)
            environment = {"VJ_ENV":"test", "VJBLOG_ROOT":str(lane_root),
                           "VJ_ARTIFACT_ROOT":str(binary.parent.parent)}
            if lane == "node":
                qualify_gate(args.gate.resolve(), binary)
                command = [str(node_binary), str(node)]
            else:
                program = source
                if lane != "source":
                    program = output / (lane + ".vjp")
                    build = [str(binary), "build", str(source), "--emit", "program"]
                    if lane == "aot":
                        build.append("--aot")
                    build.extend(["-o", str(program)])
                    capture(output / "build" / lane, build, environment, 0)
                    generated[str(program)] = digest(program)
                command = [str(binary), "run", str(program)]
            record = capture(output / lane / "process", command, environment, 1)
            record["owner"] = "node" if lane == "node" else "vj"
            record.update(rootIsFile=lane_root.is_file(), childExists=(lane_root / "host-effects").exists())
            record.update(rootBefore=before, rootAfter=fingerprint(lane_root))
            require(expected_failure(record), "host-effect failure outcome differs: " + lane)
            records[lane] = record
            write_json(output / (lane + ".json"), record)
        require(all(digest(Path(name)) == expected for name, expected in inputs.items()), "host-effect inputs changed")
        require(all(digest(Path(name)) == expected for name, expected in generated.items()), "host-effect artifact changed")
        report.update(status="passed", lanes=["source","program","aot"])
    except BaseException as error:
        report.update(status="failed", error=repr(error))
        raise
    finally:
        write_json(output / "generated-inputs.json", generated)
        write_json(output / "result.json", report)
    print(json.dumps({"status":report["status"], "lanes":3, "nodeComparisons":report["nodeComparisons"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
