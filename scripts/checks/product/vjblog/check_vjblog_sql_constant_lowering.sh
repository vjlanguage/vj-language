#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-sql-constant-lowering.XXXXXX")"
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

concat_count="$(rg -F -c 'call ptr @vj_string_concat' \
    "$check_root/listPublicSummaryPageWithTotalResult.ll" || true)"
if [[ "$concat_count" -ne 0 ]]; then
    echo "ERROR: constant SQL construction still emits vj_string_concat ($concat_count calls)" >&2
    exit 1
fi

if ! rg -F 'call i64 @vj_native_db_query_params_i64_pair' \
    "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: listPublicSummaryPageWithTotalResult has no direct native database query" >&2
    exit 1
fi

if ! rg '@str\.literal\.[0-9]+' \
    "$check_root/listPublicSummaryPageWithTotalResult.ll" >/dev/null; then
    echo "ERROR: listPublicSummaryPageWithTotalResult does not reference static SQL storage" >&2
    exit 1
fi
if ! rg '^@str\.literal\.[0-9]+ = private constant \{ i64, \[677 x i8\] \} \{ i64 676,' \
    "$ir_file" | rg -F 'SELECT posts.id, posts.title, posts.slug' >/dev/null; then
    echo "ERROR: static SQL storage did not preserve the expected 676-byte literal" >&2
    exit 1
fi

echo "vjblog constant SQL lowering: PASS (static native storage)"
