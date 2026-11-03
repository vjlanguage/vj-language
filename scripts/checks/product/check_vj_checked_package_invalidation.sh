#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
vj_binary="${VJ_BIN:-${artifact_root:+$artifact_root/bin/vj}}"
evidence_dir="${VJ_INVALIDATION_EVIDENCE_DIR:-}"
if [[ -z "$vj_binary" || ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-checked-package-invalidation.XXXXXX")"
retain_and_cleanup() {
    local status=$?
    if [[ -n "$evidence_dir" ]]; then
        mkdir -p "$evidence_dir"
        cp -a "$check_root/." "$evidence_dir/"
        printf '%s\n' "$status" > "$evidence_dir/checker-exit-code"
    fi
    rm -rf "$check_root"
    return "$status"
}
trap retain_and_cleanup EXIT

# Own a complete fixture package independently of the read-only source checkout.
cat >"$check_root/vj.json" <<'MANIFEST'
{"manifestVersion":1,"name":"checked-invalidation-fixture","version":"1.0.0","entry":"entry.vj","exports":{}}
MANIFEST

cat >"$check_root/dep.vj" <<'EOF'
export let value: int = 1;
EOF
cat >"$check_root/entry.vj" <<'EOF'
import io from "std.io";
import { value } from "./dep.vj";
func main() -> int {
    if value == 1 { io.print("ONE"); }
    else if value == 2 { io.print("TWO"); }
    else { io.print("THREE"); }
    return 0;
}
EOF

# A legacy vj.lock is deliberately present before the first ordinary source
# execution. The cold source must still resolve from the explicit manifest.
cat >"$check_root/vj.lock" <<'EOF'
# legacy selector decoy; ordinary vj run must ignore this file
lockfile_version: 999

[[package]]
name = "dep"
version = "99.99.99"
source = "legacy://selector"
EOF
cp "$check_root/entry.vj" "$check_root/cold-entry.vj"

# Trace events establish the owner; program stdout is checked independently.
check_lane() {
    python3 - "$1" "$2" <<'PYCODE'
import json
import sys
from pathlib import Path

events = [json.loads(line) for line in Path(sys.argv[1]).read_text().splitlines()]
phases = {event.get("phase") for event in events}
source_phases = {"source.parse", "cpp.checked-graph-admission",
                 "cpp.checked-program-lowering", "cpp.checked-program-admission"}
digests = [event for event in events if event.get("phase") == "artifact.file-read.digest"]
if sys.argv[2] == "artifact":
    if phases & source_phases:
        raise SystemExit("valid artifact re-entered source checking or lowering")
    if not any(float(event.get("duration_ms", 0)) > 0 for event in digests):
        raise SystemExit("artifact did not perform digest validation")
else:
    if not {"source.parse", "cpp.checked-program-lowering"} <= phases:
        raise SystemExit("stale package did not enter source parsing and lowering")
    # Source lowering can authenticate executable dependencies such as stdlib.vjp.
    # Those digest events do not mean the application skipped source checking.
PYCODE
}
run_checked() {
    local entry="$1" expected="$2" lane="$3" tag="$4"
    VJ_STARTUP_TRACE_FILE="$check_root/$tag.trace" "$vj_binary" run "$entry" >"$check_root/$tag.log"
    if ! cmp -s "$check_root/$tag.log" <(printf '%s\n' "$expected"); then
        cat "$check_root/$tag.log"
        echo "unexpected program output for $tag" >&2
        exit 1
    fi
    check_lane "$check_root/$tag.trace" "$lane"
}

export VJ_ARTIFACT_ROOT="$artifact_root"
run_checked "$check_root/cold-entry.vj" ONE source lockfile-decoy-source
"$vj_binary" build "$check_root/entry.vj" --emit program -o "$check_root/entry.vjp" >"$check_root/build.log"
"$vj_binary" build "$check_root/entry.vj" --emit program --aot -o "$check_root/entry-aot.vjp" >"$check_root/aot-build.log"
run_checked "$check_root/entry.vj" ONE artifact first
run_checked "$check_root/entry.vj" ONE artifact adjacent
run_checked "$check_root/entry-aot.vjp" ONE artifact aot-first

# A legacy vj.lock must not become an implicit selector for explicit checked
# artifact execution either.
run_checked "$check_root/entry.vjp" ONE artifact lockfile-decoy-artifact

printf '%s\n' 'export let value: int = 2;' >"$check_root/dep.vj"
run_checked "$check_root/entry.vj" TWO source second
"$vj_binary" build "$check_root/entry.vj" --emit program -o "$check_root/entry-v2.vjp" >"$check_root/rebuild.log"
"$vj_binary" build "$check_root/entry.vj" --emit program --aot -o "$check_root/entry-aot-v2.vjp" >"$check_root/aot-rebuild.log"
run_checked "$check_root/entry-v2.vjp" TWO artifact artifact-v2
run_checked "$check_root/entry-aot-v2.vjp" TWO artifact artifact-aot-v2
run_checked "$check_root/entry-aot.vjp" ONE artifact aot-v1-again

printf '%s\n' 'export let value: int = 3;' >"$check_root/dep.vj"
run_checked "$check_root/entry.vj" THREE source third
run_checked "$check_root/entry-v2.vjp" TWO artifact artifact-v2-again
run_checked "$check_root/entry-aot-v2.vjp" TWO artifact artifact-aot-v2-again

if [[ -n "$evidence_dir" ]]; then
    mkdir -p "$evidence_dir"
    cp "$check_root"/*.vj "$check_root"/vj.json "$check_root"/*.vjp "$check_root"/*.trace "$check_root"/*.log "$evidence_dir/"
    python3 - "$evidence_dir" "$vj_binary" <<'PYCODE'
import hashlib
import json
import sys
from pathlib import Path

out = Path(sys.argv[1])
files = {}
for path in sorted(out.iterdir()):
    if path.is_file():
        files[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
(out / "acceptance.json").write_text(json.dumps({
    "schema": "checked-package-invalidation/v1",
    "status": "passed-vj-only",
    "nodeComparisons": "not run",
    "runtimeBinary": str(Path(sys.argv[2]).resolve()),
    "mutations": 2,
    "checks": ["stale source re-entered checking", "explicit program artifact remained immutable", "explicit AOT artifact remained immutable", "artifact digest admission", "legacy vj.lock decoy was ignored by source and explicit artifact execution"],
    "files": files,
}, indent=2) + "\n")
PYCODE
fi

echo "checked package invalidation: PASS (two mutations rejected stale packages; explicit program and AOT artifacts remained immutable)"
