#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-query-positive-int-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define .*handlePostsList' "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_line" || -z "$function_end" ]]; then
    echo "ERROR: handlePostsList LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/handlePostsList.ll"

positive_count="$(rg -c -F 'call i64 @vj_rt_http_request_frame_get_query_positive_int' \
    "$check_root/handlePostsList.ll" || true)"
if (( positive_count < 4 )); then
    echo "ERROR: handlePostsList does not lower both numeric query reads to the typed frame accessor" >&2
    exit 1
fi
if rg -F 'call ptr @vj_rt_http_request_frame_get_query' "$check_root/handlePostsList.ll" >/dev/null || \
   rg -F 'call i64 @vj_string_trim' "$check_root/handlePostsList.ll" >/dev/null || \
   rg -F 'call i64 @vj_str_len' "$check_root/handlePostsList.ll" >/dev/null; then
    echo "ERROR: handlePostsList still materializes query strings for page selection" >&2
    exit 1
fi

echo "vjblog positive query integer lowering: PASS"
