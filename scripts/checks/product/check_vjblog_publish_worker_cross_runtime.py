#!/usr/bin/env python3
"""Compare the real VJBlog publish-worker loop across VJ and Node lanes."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import subprocess
import tempfile
import time
from typing import Any

ROOT = Path(__file__).resolve().parents[3]
NODE_WORKER = ROOT / "benchmarks/http/nodeVjblogPublishWorker.mjs"
MIGRATE = ROOT / "vjblog/migrate.vj"
WORKER = ROOT / "vjblog/worker.vj"


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path: Path, value: Any) -> None:
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")


def run_checked(command: list[str], cwd: Path, env: dict[str, str], timeout: float = 120) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(command, cwd=cwd, env=env, text=True,
                            capture_output=True, timeout=timeout, check=False)
    if result.returncode != 0:
        raise RuntimeError(f"command failed ({result.returncode}): {' '.join(command)}\n{result.stderr}")
    return result


def make_seed(binary: Path, root: Path) -> Path:
    root.mkdir(parents=True)
    env = dict(os.environ)
    env.update({"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "test",
                "VJBLOG_ROOT": str(root), "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog")})
    run_checked([str(binary), "run", str(MIGRATE)], ROOT, env)
    database = root / "data/vjblog.db"
    with sqlite3.connect(database) as db:
        db.execute("UPDATE posts SET status='scheduled', published_at='2000-01-01 00:00:00' WHERE slug='hello-vjblog'")
        db.commit()
    return database


def run_worker(owner: str, lane: str, binary: Path, root: Path, output: Path,
               program: Path | None, node: str | None) -> dict[str, Any]:
    env = dict(os.environ)
    env.update({"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "test",
                "VJBLOG_ROOT": str(root), "VJBLOG_PACKAGE_ROOT": str(ROOT / "vjblog"),
                "VJBLOG_WORKER_INTERVAL_MS": "1000"})
    if owner == "vj":
        command = [str(binary), "run", str(program or WORKER)]
    else:
        command = [node or "node", str(NODE_WORKER)]
    started = time.monotonic()
    with (output / f"{owner}.stdout").open("w") as stdout, (output / f"{owner}.stderr").open("w") as stderr:
        process = subprocess.Popen(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr, text=True)
        published_ms: float | None = None
        deadline = started + 15
        while time.monotonic() < deadline:
            with sqlite3.connect(root / "data/vjblog.db") as db:
                status = db.execute("SELECT status FROM posts WHERE slug='hello-vjblog'").fetchone()[0]
            if status == "published":
                published_ms = (time.monotonic() - started) * 1000
                break
            if process.poll() is not None:
                break
            time.sleep(0.05)
        if published_ms is None:
            process.kill()
            process.wait(timeout=5)
            raise RuntimeError(f"{owner} {lane} worker did not publish within 15 seconds")
        process.send_signal(signal.SIGTERM)
        try:
            exit_code = process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)
            raise RuntimeError(f"{owner} {lane} worker did not shut down after SIGTERM")
        stopped_ms = (time.monotonic() - started) * 1000
    with sqlite3.connect(root / "data/vjblog.db") as db:
        final = db.execute("SELECT status, published_at FROM posts WHERE slug='hello-vjblog'").fetchone()
    return {"published": final[0] == "published", "publishedAt": final[1],
            "publishedMs": published_ms, "processLifetimeMs": stopped_ms,
            "exitCode": exit_code, "command": command}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--node", default="node")
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary = args.vj.resolve(strict=True)
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=False)
    producer = digest(binary)
    lanes: dict[str, Any] = {}
    with tempfile.TemporaryDirectory(prefix="vjblog-publish-cross-runtime-") as work:
        work_root = Path(work)
        for lane in ("source", "program", "aot"):
            lane_dir = evidence / lane
            lane_dir.mkdir()
            (lane_dir / "vj").mkdir()
            (lane_dir / "node").mkdir()
            vj_root = work_root / f"vj-{lane}"
            node_root = work_root / f"node-{lane}"
            make_seed(binary, vj_root)
            shutil.copytree(vj_root, node_root)
            program = None
            if lane != "source":
                program = lane_dir / ("program.vjp" if lane == "program" else "aot.vjp")
                command = [str(binary), "build", str(WORKER), "--emit", "program", "-o", str(program)]
                if lane == "aot":
                    command.insert(-2, "--aot")
                run_checked(command, ROOT, {"VJ_ARTIFACT_ROOT": str(binary.parent.parent), "VJ_ENV": "test"})
            vj = run_worker("vj", lane, binary, vj_root, lane_dir / "vj", program, None)
            node = run_worker("node", lane, binary, node_root, lane_dir / "node", None, args.node)
            lanes[lane] = {"vj": vj, "node": node,
                           "matchingEffects": vj["published"] and node["published"] and vj["publishedAt"] == node["publishedAt"],
                           "timingContract": (0 < vj["publishedMs"] <= 15000 and 0 < node["publishedMs"] <= 15000 and
                                               vj["processLifetimeMs"] >= vj["publishedMs"] and node["processLifetimeMs"] >= node["publishedMs"]),
                           "programSha256": digest(program) if program else None}
    passed = all(item["matchingEffects"] and item["timingContract"] and
                 item["vj"]["exitCode"] == 0 and item["node"]["exitCode"] == 0 for item in lanes.values())
    result = {"schema": "vjblog-publish-worker-cross-runtime/v1", "status": "passed-scoped" if passed else "failed",
              "producerSha256": producer, "lanes": lanes, "lanesPassed": sum(1 for item in lanes.values() if item["matchingEffects"] and item["timingContract"]),
              "nodeComparisons": "acquired", "performanceAcceptance": "unknown"}
    write_json(evidence / "result.json", result)
    write_json(evidence / "acquisition.json", {"schema": "vjblog-publish-worker-cross-runtime-acquisition/v1",
                                                "producerSha256": producer, "resultSha256": digest(evidence / "result.json")})
    print(json.dumps({"status": result["status"], "lanesPassed": result["lanesPassed"]}))
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
