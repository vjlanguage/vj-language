#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-json-response-fields-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define void @".*::handlePostsList"\(' "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_line" || -z "$function_end" ]]; then
    echo "ERROR: handlePostsList LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/handlePostsList.ll"

function_ir="$check_root/handlePostsList.ll"
field_send_count="$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_fields' "$function_ir" || true)"
api_header_field_send_count="$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_fields_with_api_headers' "$function_ir" || true)"
success_field_send_count="$(rg -c -e 'call i1 @vj_rt_http_response_frame_send_json_fields_with_api_headers\(i64 [^,]+, ptr [^,]+, i64 5\)' "$function_ir" || true)"
status_field_send_count="$(rg -c -e 'call i1 @vj_rt_http_response_frame_send_json_fields_with_api_headers_and_status\(i64 %1, i64 500, ptr [^,]+, i64 2\)' "$function_ir" || true)"
direct_db_row_stream_kind_count="$(rg -c -F 'store i64 9, ptr' "$function_ir" || true)"
if [[ "$field_send_count" != "4" || "$api_header_field_send_count" != "4" ||
      "$direct_db_row_stream_kind_count" != "1" ||
      "$success_field_send_count" != "1" || "$status_field_send_count" != "3" ]]; then
    echo "ERROR: handlePostsList does not contain the expected fused JSON response field sends and direct DB row stream kind" >&2
    exit 1
fi
if rg -F 'vj_builtin_json_static_object_' "$function_ir" >/dev/null || \
   rg -F 'vj_rt_http_response_frame_send_json(i64' "$function_ir" >/dev/null; then
    echo "ERROR: handlePostsList still materializes a JSON wrapper or uses the legacy JSON send" >&2
    exit 1
fi
if rg -F 'vj_string_equals' "$function_ir" >/dev/null; then
    echo "ERROR: typed database result control flow still crosses the managed string comparison boundary" >&2
    exit 1
fi
if rg -F 'vj_rt_http_response_frame_clone_with_api_headers' "$function_ir" >/dev/null; then
    echo "ERROR: handlePostsList still materializes an API-header Response clone" >&2
    exit 1
fi
if rg -F 'vj_rt_http_response_frame_clone_with_status' "$function_ir" >/dev/null; then
    echo "ERROR: handlePostsList still materializes a status Response clone" >&2
    exit 1
fi
argument_scope_begin_count="$(rg -c -F 'call void @vj_native_argument_scope_begin' "$function_ir" || true)"
argument_scope_end_count="$(rg -c -F 'call void @vj_native_argument_scope_end' "$function_ir" || true)"
if [[ "$argument_scope_begin_count" != "2" || "$argument_scope_end_count" != "2" ]]; then
    echo "ERROR: handlePostsList retains a response argument scope; only the two query scopes may remain" >&2
    exit 1
fi

async_body_line="$(rg -n '^define internal noundef i64 @".*::handlePostsListAsync\$asyncBody"\(' "$ir_file" | cut -d: -f1)"
async_body_end="$(awk -v start="$async_body_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$async_body_line" || -z "$async_body_end" ]]; then
    echo "ERROR: handlePostsListAsync$asyncBody LLVM function is missing or unterminated" >&2
    exit 1
fi
sed -n "${async_body_line},${async_body_end}p" "$ir_file" >"$check_root/handlePostsListAsync.asyncBody.ll"
if rg -F 'call .*publicSummaryPageResultFromRows' "$check_root/handlePostsListAsync.asyncBody.ll" >/dev/null; then
    echo "ERROR: async handlePostsList still retains a cross-function database result helper call" >&2
    exit 1
fi
async_field_send_count="$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_fields_with_api_headers' "$check_root/handlePostsListAsync.asyncBody.ll" || true)"
async_generic_send_count="$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_with_api_headers' "$check_root/handlePostsListAsync.asyncBody.ll" || true)"
async_static_object_count="$(rg -c -F 'call i64 @vj_builtin_json_static_object_new' "$check_root/handlePostsListAsync.asyncBody.ll" || true)"
if [[ "$async_field_send_count" != "8" || -n "$async_generic_send_count" || -n "$async_static_object_count" ]]; then
    echo "ERROR: async handlePostsList does not lower all response terminals to fused field sends" >&2
    exit 1
fi
echo "vjblog direct JSON response field lowering: PASS"
