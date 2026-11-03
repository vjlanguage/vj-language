#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
vj_binary="${VJ_BIN:-${artifact_root:+$artifact_root/bin/vj}}"
evidence_dir="${VJ_CYCLE_EVIDENCE_DIR:-}"
if [[ -z "$vj_binary" || ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi

check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-package-cycle.XXXXXX")"
cleanup() {
    if [[ -n "$evidence_dir" ]]; then
        mkdir -p "$evidence_dir"
        cp "$check_root"/*.vj "$check_root"/vj.json "$check_root"/*.log "$evidence_dir"/
        python3 - "$evidence_dir" "$vj_binary" "$status" <<'PY'
import hashlib
import json
import pathlib
import sys

evidence = pathlib.Path(sys.argv[1])
binary = pathlib.Path(sys.argv[2])
status = int(sys.argv[3])
files = {}
for path in sorted(evidence.iterdir()):
    if path.is_file() and path.name != "acceptance.json":
        files[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
binary_digest = hashlib.sha256(binary.read_bytes()).hexdigest()
(evidence / "acceptance.json").write_text(json.dumps({
    "schema": "package-cycle-rejection/v1",
    "status": "passed-vj-only" if status == 0 else "failed",
    "nodeComparisons": {"state": "not-run", "reason": "replacement correctness gate is incomplete"},
    "admission": {
        "cycleRejected": status == 0,
        "beforeUserEffects": status == 0,
        "exitCode": status,
    },
    "binary": {"path": str(binary), "sha256": binary_digest},
    "files": files,
}, indent=2) + "\n")
PY
    fi
    rm -rf "$check_root"
}
trap cleanup EXIT

status=1

# Own a complete fixture package independently of the read-only source checkout.
cat >"$check_root/vj.json" <<'MANIFEST'
{"manifestVersion":1,"name":"package-cycle-fixture","version":"1.0.0","entry":"entry.vj","exports":{}}
MANIFEST

cat >"$check_root/entry.vj" <<'EOF'
import left from "./left.vj";
import io from "std.io";

func main() -> int {
    io.print("UNEXPECTED_USER_EFFECT");
    return left.unreachable();
}
EOF
cat >"$check_root/left.vj" <<'EOF'
export * from "./right.vj";
EOF
# First admit the same manifest/entry/import chain without a cycle so an
# unrelated package-schema or name-resolution error cannot pass this test.
cat >"$check_root/right.vj" <<'EOF'
export func unreachable() -> int { return 0; }
EOF
cp "$check_root/right.vj" "$check_root/rightAcyclic.vj"
export VJ_ARTIFACT_ROOT="$artifact_root"
if ! "$vj_binary" check "$check_root/entry.vj" >"$check_root/acyclic-stdout.log" 2>"$check_root/acyclic-stderr.log"; then
    cat "$check_root/acyclic-stderr.log" >&2
    echo "acyclic package control failed complete checking" >&2
    exit 1
fi

cat >"$check_root/right.vj" <<'EOF'
export * from "./left.vj";
EOF

if "$vj_binary" check "$check_root/entry.vj" >"$check_root/stdout.log" 2>"$check_root/stderr.log"; then
    cat "$check_root/stdout.log"
    cat "$check_root/stderr.log" >&2
    echo "cyclic package unexpectedly passed complete checking" >&2
    status=1
    exit 1
fi
if grep -Eq 'UNEXPECTED_USER_EFFECT|Build Succeeded|Phase 3: Executing' \
    "$check_root/stdout.log" "$check_root/stderr.log"; then
    echo "cyclic package reached user-visible execution" >&2
    status=1
    exit 1
fi
status=0
if ! grep -Eq 'Circular dependency|Package namespace owner admission failed|Package admission encountered an import cycle' "$check_root/stderr.log"; then
    cat "$check_root/stdout.log"
    cat "$check_root/stderr.log" >&2
    echo "cyclic package was rejected without a cycle-related diagnostic" >&2
    status=1
    exit 1
fi

echo "package cycle rejection: PASS (cycle rejected before user effects)"
