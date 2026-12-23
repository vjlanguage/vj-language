#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 3 ]]; then
    printf 'Usage: %s AMD64_BUILD_ROOT REGISTRY_WEB_DIST OUTPUT.tar.gz\n' "$0" >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
compiler="$(cd "$1" && pwd)"
compiler_mount="$compiler"
frontend="$(cd "$2" && pwd)"
output_dir="$(cd "$(dirname "$3")" && pwd)"
output="$output_dir/$(basename "$3")"
image="${VJ_REGISTRY_UBUNTU_IMAGE:-ubuntu:24.04}"

test ! -e "$output"
test -f "$compiler/bin/vj"
test -f "$compiler/bin/vj-run"
test -f "$frontend/index.html"
scratch="$(mktemp -d "$output_dir/.vj-registry.XXXXXX")"
trap 'rm -rf -- "$scratch"' EXIT
stage="$scratch/handoff/vj-registry"
mkdir -p "$stage/bin" "$stage/program" "$stage/web" "$stage/deploy"
mkdir -p "$scratch/programs"
cp "$compiler/bin/vj-run" "$stage/bin/vj-run"
cp -R "$frontend/." "$stage/web/"
cp "$script_dir/deployment/DEPLOYMENT.md" "$scratch/handoff/DEPLOYMENT.md"
cp "$script_dir/deployment/nginx.conf" "$script_dir/deployment/vj-registry.service" \
    "$script_dir/deployment/registry.env.example" "$stage/deploy/"
cp "$repo_root/LICENSE" "$stage/LICENSE"

docker run --rm --platform linux/amd64 --network none --user "$(id -u):$(id -g)" \
    -v "$repo_root:/workspace:ro" -v "$compiler:$compiler_mount:ro" \
    -v "$scratch/programs:/program" -w /workspace -e VJ_ARTIFACT_ROOT="$compiler_mount" \
    "$image" sh -ec '
        test "$(uname -m)" = x86_64
        "$VJ_ARTIFACT_ROOT/bin/vj" build-info > /program/runtime-build-info.json
        "$VJ_ARTIFACT_ROOT/bin/vj" build --no-env /workspace/registry/api/server.vj --emit program -o /program/registry-api.vjp
    '
cp "$scratch/programs/registry-api.vjp" "$stage/program/registry-api.vjp"
python3 - "$repo_root" "$scratch/programs/runtime-build-info.json" "$scratch/handoff/BUILD-INFO.json" <<'PY'
import json
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

repository, runtime_path, output_path = map(Path, sys.argv[1:])
runtime = json.loads(runtime_path.read_text())
configuration = runtime.get("buildConfiguration", {})
if (runtime.get("schema") != "vj-build-info/v1"
        or configuration.get("target") != "linux-x86_64"
        or "gnu.2.35" not in configuration.get("targetTriple", "")
        or configuration.get("linkage") != "dynamic"):
    raise SystemExit("compiler root must be the dynamic linux-x86_64 glibc 2.35 release")
changed = bool(subprocess.check_output(
    ["git", "status", "--porcelain"],
    cwd=repository, text=True,
).strip())
output_path.write_text(json.dumps({
    "schema": "vj-registry-deployment-artifact/v1",
    "builtAtUtc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
    "sourceRevision": subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=repository, text=True,
    ).strip(),
    "sourceTreeModified": changed,
    "target": "linux-x86_64-gnu.2.35",
    "runtimeBuild": runtime,
}, indent=2) + "\n")
runtime_path.unlink()
PY

COPYFILE_DISABLE=1 tar -czf "$scratch/handoff.tar.gz" --no-xattrs -C "$scratch/handoff" \
    BUILD-INFO.json DEPLOYMENT.md vj-registry
python3 "$script_dir/check_artifact.py" "$scratch/handoff.tar.gz"
ln "$scratch/handoff.tar.gz" "$output"
printf '%s\n' "$output"
