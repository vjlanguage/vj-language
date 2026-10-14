#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-request-frame-length.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define (internal )?void @".*api/transport.vj::apiRequestGuard"' "$ir_file" | cut -d: -f1)"
if [[ -z "$function_line" ]]; then
    echo "ERROR: apiRequestGuard definition is missing from LLVM IR" >&2
    exit 1
fi

function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_end" ]]; then
    echo "ERROR: apiRequestGuard LLVM function is unterminated" >&2
    exit 1
fi

sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/apiRequestGuard.ll"
rg '(tail )?call i64 @vj_rt_http_request_frame_get_field_length\(i64 %0, i64 4' \
    "$check_root/apiRequestGuard.ll" >/dev/null
if rg '(tail )?call i64 @vj_rt_http_request_frame_get_field\(i64 %0, i64 4' \
    "$check_root/apiRequestGuard.ll" >/dev/null; then
    echo "ERROR: apiRequestGuard still materializes Request.body for length-only access" >&2
    exit 1
fi

echo "vjblog request frame length lowering: PASS"
