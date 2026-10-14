#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
vj_binary="${VJ_BIN:-${artifact_root:+$artifact_root/bin/vj}}"
if [[ -z "$vj_binary" || ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi

check_root="$(mktemp -d "$repo_root/.vj-package-cycle.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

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
cat >"$check_root/right.vj" <<'EOF'
export * from "./left.vj";
EOF

export VJ_ARTIFACT_ROOT="$artifact_root"
if "$vj_binary" check "$check_root/entry.vj" >"$check_root/stdout.log" 2>"$check_root/stderr.log"; then
    cat "$check_root/stdout.log"
    cat "$check_root/stderr.log" >&2
    echo "cyclic package unexpectedly passed complete checking" >&2
    exit 1
fi
if ! rg -q 'Circular dependency|Package namespace owner admission failed' "$check_root/stderr.log"; then
    cat "$check_root/stdout.log"
    cat "$check_root/stderr.log" >&2
    echo "cyclic package was rejected without a cycle-related diagnostic" >&2
    exit 1
fi
if rg -q 'UNEXPECTED_USER_EFFECT|Build Succeeded|Phase 3: Executing' \
    "$check_root/stdout.log" "$check_root/stderr.log"; then
    echo "cyclic package reached user-visible execution" >&2
    exit 1
fi

echo "package cycle rejection: PASS (cycle rejected before user effects)"
