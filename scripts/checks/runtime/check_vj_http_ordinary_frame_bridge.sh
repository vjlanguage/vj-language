#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-ordinary-frame-bridge.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/ordinary-frame-handler.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/express/ordinaryFrameHandler.vj" \
    --emit llvm-ir --opt 0 -o "$ir_file"

if ! rg -q '^define .*dynamicFrameHandler\(' "$ir_file"; then
    echo "ERROR: ordinary frame handler definition is missing" >&2
    exit 1
fi
if ! rg -q 'call void @vj_net_register_http_auto_handler\(ptr @dynamicFrameHandler, ptr @__vj_http_auto_text\.' "$ir_file"; then
    echo "ERROR: eligible ordinary Request/Response handler did not receive a frame sidecar" >&2
    exit 1
fi
if rg -q 'call void @vj_net_register_http_auto_handler\(ptr @aggregateOnlyHandler,' "$ir_file"; then
    echo "ERROR: handler with unsupported Response aggregate access was admitted to the frame sidecar" >&2
    exit 1
fi

echo "VJ ordinary HTTP frame bridge positive/negative codegen: PASS"
