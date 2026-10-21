#!/usr/bin/env python3
"""Check equivalent host-effect failure propagation for Node and VJ lanes."""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import tempfile
from pathlib import Path


def run(command: list[str], env: dict[str, str], cwd: Path) -> dict[str, object]:
    completed = subprocess.run(command, cwd=cwd, env=env, text=True,
                               capture_output=True, check=False)
    return {
        "exitCode": completed.returncode,
        "stdout": completed.stdout,
        "stderr": completed.stderr,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[3]
    args.output.mkdir(parents=True, exist_ok=True)

    # Keep imports explicit so the fixture exercises the normal host boundary.
    vj_source = """import env from \"std.env\"
import fs from \"std.fs\"
import string from \"std.string\"

async func main() -> int {
    mut root = string.trim(env.get(\"VJBLOG_ROOT\"));
    root = fs.absolutePath(root);
    let target = string.concat(root, \"/host-effects\");
    if !(await fs.createDirectoryAsync(target)) { return 1; }
    return 2;
}
"""
    node_source = """import fs from 'node:fs/promises';
const root = process.env.VJBLOG_ROOT;
try {
  await fs.mkdir(`${root}/host-effects`);
  process.stdout.write(JSON.stringify({status:'unexpected-success'}));
  process.exitCode = 2;
} catch (error) {
  process.stdout.write(JSON.stringify({status:'expected-failure', code:error.code}));
  process.exitCode = 1;
}
"""

    with tempfile.TemporaryDirectory(prefix="vj-host-effect-failure-") as temp:
        root = Path(temp)
        source = root / "hostEffectFailure.vj"
        node = root / "hostEffectFailure.mjs"
        source.write_text(vj_source)
        node.write_text(node_source)
        records: dict[str, object] = {}

        def lane_env(lane_root: Path) -> dict[str, str]:
            env = os.environ.copy()
            env.update({"VJ_ENV": "test", "VJBLOG_ROOT": str(lane_root)})
            return env

        node_root = root / "node-root"
        node_root.write_text("root-file")
        node_result = run(["node", str(node)], lane_env(node_root), repo)
        records["node"] = {**node_result, "rootIsFile": node_root.is_file(),
                            "childExists": (node_root / "host-effects").exists()}

        for lane in ("source", "program", "aot"):
            lane_root = root / f"{lane}-root"
            lane_root.write_text("root-file")
            command = [str(args.vj), "run", str(source)]
            if lane != "source":
                artifact = root / f"{lane}.vjp"
                build = [str(args.vj), "build", str(source), "--emit", "program"]
                if lane == "aot":
                    build.append("--aot")
                build.extend(["-o", str(artifact)])
                build_result = run(build, lane_env(lane_root), repo)
                if build_result["exitCode"] != 0:
                    raise RuntimeError(f"{lane} build failed: {build_result}")
                command = [str(args.vj), "run", str(artifact)]
            result = run(command, lane_env(lane_root), repo)
            records[lane] = {**result, "rootIsFile": lane_root.is_file(),
                             "childExists": (lane_root / "host-effects").exists()}

    expected = lambda record: record["exitCode"] != 0 and record["rootIsFile"] and not record["childExists"]
    passed = all(expected(records[lane]) for lane in ("node", "source", "program", "aot"))
    output = {
        "schema": "vj.host-effect-failure-equivalence.v1",
        "status": "passed" if passed else "failed",
        "scope": "current producer host-effect mkdir failure",
        "producerSha256": subprocess.check_output(["shasum", "-a", "256", str(args.vj)], text=True).split()[0],
        "lanes": ["source", "program", "aot"],
        "nodeComparisons": "correctness-only",
        "performance": "unknown",
        "records": records,
    }
    (args.output / "result.json").write_text(json.dumps(output, indent=2) + "\n")
    print(json.dumps({"status": output["status"], "lanes": 3,
                      "nodeEquivalent": passed, "performance": "unknown"}))
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
