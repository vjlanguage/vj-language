#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-json-int-string-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define .*listSummaryPayload' "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_line" || -z "$function_end" ]]; then
    echo "ERROR: listSummaryPayload LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/listSummaryPayload.ll"

function_ir="$check_root/listSummaryPayload.ll"
if [[ "$(rg -c -F 'call i1 @vj_builtin_json_static_object_set_int_string' "$function_ir")" != "4" ]]; then
    echo "ERROR: integer-to-string JSON fields do not use the direct native setter" >&2
    exit 1
fi
if rg -F 'vj_int_to_str' "$function_ir" >/dev/null || \
   rg -F 'vj_builtin_json_static_object_set_string' "$function_ir" >/dev/null; then
    echo "ERROR: integer-to-string JSON fields still materialize a VJ string" >&2
    exit 1
fi

detail_line="$(rg -n '^define .*handlePostShow' "$ir_file" | cut -d: -f1)"
detail_end="$(awk -v start="$detail_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$detail_line" || -z "$detail_end" ]]; then
    echo "ERROR: handlePostShow LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${detail_line},${detail_end}p" "$ir_file" >"$check_root/handlePostShow.ll"

detail_ir="$check_root/handlePostShow.ll"
if [[ "$(rg -c -F 'store i64 2, ptr' "$detail_ir" || true)" != "3" ]] || \
   rg -F 'vj_int_to_str' "$detail_ir" >/dev/null; then
    echo "ERROR: detail integer-string fields still cross the managed string boundary" >&2
    exit 1
fi

echo "vjblog integer-to-string JSON lowering: PASS"
