#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-db-params-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define .*db/repositories/posts.vj::listPublicSummaryPageWithTotalResult' \
    "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_line" || -z "$function_end" ]]; then
    echo "ERROR: typed listPublicSummaryPageWithTotalResult LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/listPublicSummaryPageWithTotalResult.ll"

if ! rg -F 'call i64 @vj_native_db_query_params_i64_pair' \
    "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: typed two-integer queryParams call is not lowered to the native pair ABI" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_new_sized(i64 2)' \
    "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: two-integer queryParams still allocates a managed array" >&2
    exit 1
fi
if rg -F 'pack.any.' "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: two-integer queryParams still boxes its integer parameters" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_set' "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: two-integer queryParams still writes a managed parameter array" >&2
    exit 1
fi

echo "vjblog typed database parameter lowering: PASS"
