#!/usr/bin/env python3
"""Acquire the current ARM64 Blog concurrency correctness packet only."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sqlite3
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PROFILES = ("public-read", "admin-read", "category-edit", "post-edit")


def sha(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def fixture(stage: Path, profile: str, seed: Path, node: Path) -> Path:
    target = stage / "fixtures" / (profile + ".json")
    target.parent.mkdir(parents=True, exist_ok=True)
    seed_target = stage / "fixtures" / (profile + "-seed.db")
    if not seed_target.exists():
        shutil.copy2(seed, seed_target)
        subprocess.run([str(node), "--input-type=module", "-e",
                        "import { seedResponseFixture } from './scripts/benchmarks/vjblog_response_contract.mjs'; await seedResponseFixture(process.argv[1]);",
                        str(seed_target)], cwd=ROOT, check=True, timeout=60)
    auth = None
    if profile != "public-read":
        password = "vjblog-fixture-admin-read" if profile == "admin-read" else "vjblog-fixture-bulk-edit"
        subprocess.run([str(node), "--input-type=module", "-e",
                        "import { DatabaseSync } from 'node:sqlite'; import bcrypt from './benchmarks/http/node_modules/bcryptjs/index.js'; const db=new DatabaseSync(process.argv[1]); db.prepare(\"UPDATE users SET password_hash=?, is_active=1, auth_version=0 WHERE username='admin'\").run(bcrypt.hashSync(process.argv[2], 10)); db.close();",
                        str(seed_target), password], cwd=ROOT, check=True, timeout=60)
        db = sqlite3.connect(seed_target)
        try:
            row = db.execute("SELECT password_hash, role FROM users WHERE username='admin'").fetchone()
            if row is None or row[1] != "admin":
                raise RuntimeError("admin fixture credential is missing")
            auth = {"username": "admin", "passwordHash": row[0], "purpose": "isolated correctness fixture"}
        finally:
            db.close()
    value = {
        "schema": "vj.fixed-blog-fixture/v1",
        "profile": profile,
        "producerSha256": sha(Path(os.environ["VJ_BINARY"])),
        "fullGateSha256": None,
        "sourceArchiveSha256": sha(seed_target),
        "seed": {"path": str(seed_target.resolve()), "sha256": sha(seed_target), "bytes": seed_target.stat().st_size},
        "authentication": auth,
    }
    target.write_text(json.dumps(value, indent=2) + "\n")
    return target


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--profile", choices=PROFILES, required=True)
    parser.add_argument("--package-root", type=Path, default=ROOT / "vjblog")
    args = parser.parse_args()
    stage = args.stage.resolve()
    stage.mkdir(parents=True, exist_ok=True)
    os.environ["VJ_BINARY"] = str(args.binary.resolve())
    package_root = args.package_root.resolve(strict=True)
    if not (package_root / "api.vj").is_file() or not (package_root / "vj.json").is_file():
        raise RuntimeError("Blog package inputs are missing")
    seed = (package_root / "data/vjblog.db").resolve()
    if not seed.is_file() or seed.is_symlink():
        raise RuntimeError("canonical Blog seed is unavailable")
    for profile in (args.profile,):
        output = stage / profile / "results.json"
        parent = stage / "products" / profile
        if output.exists() or parent.exists() or (stage / "fixtures" / (profile + "-seed.db")).exists():
            raise RuntimeError("profile acquisition already exists")
        env = os.environ.copy()
        env.update({
            "PATH": str(args.node.resolve().parent) + ":/usr/sbin:/usr/bin:/bin",
            "VJ_BINARY": str(args.binary.resolve()),
            "BENCHMARK_MODE": "correctness",
            "BENCHMARK_WORKLOAD_PROFILE": profile,
            "BENCHMARK_OUTPUT": str(output),
            "BENCHMARK_RUN_ROOT_PARENT": str(parent),
            "BENCHMARK_REQUESTS": "8192",
            "BENCHMARK_ROUNDS": "1",
            "BENCHMARK_CONCURRENCIES": "1,16",
            "BENCHMARK_PROMOTION_PRELOAD_MS": "0",
            "BENCHMARK_FIXTURE_MANIFEST": str(fixture(stage, profile, seed, args.node.resolve())),
            "BENCHMARK_BLOG_PACKAGE_ROOT": str(package_root),
            "VJ_ENV": "development",
        })
        collector = ROOT / "scripts/benchmarks/run_vjblog_api_baseline.mjs"
        subprocess.run([str(args.node.resolve()), str(collector)], cwd=ROOT, env=env, check=True, timeout=1800)
    print(json.dumps({"stage": str(stage), "profile": args.profile, "performance": "not acquired"}))


if __name__ == "__main__":
    main()
