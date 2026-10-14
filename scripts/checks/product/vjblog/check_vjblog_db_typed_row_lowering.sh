#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-db-typed-row-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define .*::listPublicSummaryPageWithTotalResult"\(' "$ir_file" | \
    cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_line" || -z "$function_end" ]]; then
    echo "ERROR: typed listPublicSummaryPageWithTotalResult LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/listPublicSummaryPageWithTotalResult.ll"

function_ir="$check_root/listPublicSummaryPageWithTotalResult.ll"
if ! rg -F 'call i64 @vj_array_push_typed_db_row_direct' "$function_ir" >/dev/null; then
    echo "ERROR: database-backed typed row does not use the direct row-owner ABI" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_push_typed_db_row(' "$function_ir" >/dev/null; then
    echo "ERROR: proven typed database row path still uses the registry-validated row ABI" >&2
    exit 1
fi
if ! rg -F '@db.row.spec' "$function_ir" >/dev/null; then
    echo "ERROR: direct database row ABI has no static field specification" >&2
    exit 1
fi
if ! rg -F 'call i64 @vj_array_new_typed_db_rows_with_capacity(i64 %1)' "$function_ir" >/dev/null; then
    echo "ERROR: typed result array does not use the compact typed-row allocation with its bounded reserve" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_new_with_capacity(i64 %1)' "$function_ir" >/dev/null; then
    echo "ERROR: typed result array still uses generic value-slot allocation" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_reserve' "$function_ir" >/dev/null; then
    echo "ERROR: typed result array still crosses a separate reserve runtime boundary" >&2
    exit 1
fi
if rg -F 'call i64 @vj_array_new_sized(i64 0)' "$function_ir" >/dev/null; then
    echo "ERROR: typed result error paths still widen the array to a generic empty array" >&2
    exit 1
fi
if rg -F 'rowToPostSummary' "$function_ir" >/dev/null || \
   rg -F 'vj_native_db_get_str' "$function_ir" >/dev/null || \
   rg -F 'vj_int_to_str' "$function_ir" >/dev/null || \
   rg -F 'vj_array_push_typed_fields_raw' "$function_ir" >/dev/null; then
    echo "ERROR: database row lowering still materializes the intermediate typed row" >&2
    exit 1
fi
if rg -F 'vj_native_argument_scope_begin' "$function_ir" >/dev/null || \
   rg -F 'vj_native_argument_scope_end' "$function_ir" >/dev/null; then
    echo "ERROR: pure typed result constructor still carries an aggregate argument scope" >&2
    exit 1
fi

stream_function_line="$(rg -n '^define .*::handlePostsList"\(' "$ir_file" | \
    cut -d: -f1)"
stream_function_end="$(awk -v start="$stream_function_line" \
    'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$stream_function_line" || -z "$stream_function_end" ]]; then
    echo "ERROR: native handlePostsList LLVM function is missing or unterminated" >&2
    exit 1
fi

async_function_line="$(rg -n '^define .*::handlePostsListAsync\$asyncBody"\(' "$ir_file" | \
    cut -d: -f1)"
async_function_end="$(awk -v start="$async_function_line" \
    'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$async_function_line" || -z "$async_function_end" ]]; then
    echo "ERROR: native handlePostsListAsync LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${async_function_line},${async_function_end}p" "$ir_file" \
    >"$check_root/handlePostsListAsync.ll"
if ! rg -F 'store i64 9, ptr %json.response.field.kind' \
    "$check_root/handlePostsListAsync.ll" >/dev/null; then
    echo "ERROR: async response lowering did not preserve the direct typed-row stream field kind across the continuation slot" >&2
    exit 1
fi
async_stream_enables="$(rg -c 'call i64 @vj_array_enable_typed_db_row_stream\(' \
    "$check_root/handlePostsListAsync.ll" || true)"
if [[ "$async_stream_enables" -lt 2 ]]; then
    echo "ERROR: async typed result arrays are missing stream activation after continuation identity recovery" >&2
    exit 1
fi
sed -n "${stream_function_line},${stream_function_end}p" "$ir_file" \
    >"$check_root/handlePostsList.ll"

if ! awk '
    / = (tail )?call i64 @vj_array_new_typed_db_rows_with_capacity\(/ {
        pending = 1
        next
    }
    pending && / = (tail )?call i64 @vj_array_enable_typed_db_row_stream\(/ {
        pending = 0
        next
    }
    pending && /^[[:space:]]*%[^;]* = / {
        exit 1
    }
    END {
        if (pending) exit 1
    }
' "$check_root/handlePostsList.ll"; then
    echo "ERROR: native handler does not initialize each typed result stream immediately after allocation" >&2
    exit 1
fi

detail_function_line="$(rg -n '^define .*::handlePostShow"\(' "$ir_file" | cut -d: -f1)"
detail_function_end="$(awk -v start="$detail_function_line" \
    'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$detail_function_line" || -z "$detail_function_end" ]]; then
    echo "ERROR: native handlePostShow LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${detail_function_line},${detail_function_end}p" "$ir_file" \
    >"$check_root/handlePostShow.ll"

detail_function_ir="$check_root/handlePostShow.ll"
detail_allocations="$(rg -c 'call i64 @vj_array_new_typed_db_rows_with_capacity\(' \
    "$detail_function_ir" || true)"
detail_stream_enables="$(rg -c 'call i64 @vj_array_enable_typed_db_row_stream\(' \
    "$detail_function_ir" || true)"
if [[ "$detail_allocations" -ne 2 || "$detail_stream_enables" -ne 2 ]]; then
    echo "ERROR: native handlePostShow must initialize both taxonomy result streams" >&2
    exit 1
fi
if ! awk '
    / = (tail )?call i64 @vj_array_new_typed_db_rows_with_capacity\(/ {
        pending = 1
        next
    }
    pending && / = (tail )?call i64 @vj_array_enable_typed_db_row_stream\(/ {
        pending = 0
        next
    }
    pending && /^[[:space:]]*%[^;]* = / {
        exit 1
    }
    END {
        if (pending) exit 1
    }
' "$detail_function_ir"; then
    echo "ERROR: native handlePostShow does not initialize each taxonomy stream immediately after allocation" >&2
    exit 1
fi

detail_stream_fields="$(rg -c 'store i64 9, ptr .*json\.response\.field\.kind' \
    "$detail_function_ir" || true)"
if [[ "$detail_stream_fields" -lt 2 ]]; then
    echo "ERROR: native handlePostShow does not propagate the stream field kind to both nested taxonomy fields" >&2
    exit 1
fi

echo "vjblog direct database typed-row lowering: PASS"
