#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-nested-json-response-lowering.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

extract_function() {
    local name="$1"
    local input="$2"
    local output="$3"
    local function_line
    local function_end
    function_line="$(rg -n "^define .*${name}" "$input" | cut -d: -f1 | sed -n '1p')"
    function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$input")"
    if [[ -z "$function_line" || -z "$function_end" ]]; then
        echo "ERROR: $name LLVM function is missing or unterminated" >&2
        exit 1
    fi
    sed -n "${function_line},${function_end}p" "$input" >"$output"
}

positive_ir="$check_root/positive.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeNestedJsonResponseFieldContract.vj" \
    --emit llvm-ir --opt 2 -o "$positive_ir"
extract_function "main" "$positive_ir" "$check_root/positive-main.ll"
positive_main="$check_root/positive-main.ll"
if [[ "$(rg -c -F 'store i64 6, ptr' "$positive_main" || true)" != "1" ||
      "$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_fields' "$positive_main" || true)" != "1" ||
      "$(rg -c -F 'json.response.nested.object' "$positive_main" || true)" -lt 1 ]]; then
    echo "ERROR: static nested response fixture did not lower to one nested descriptor" >&2
    exit 1
fi
if rg -F '@vj_builtin_json_static_object_' "$positive_main" >/dev/null ||
   rg -F 'call i1 @vj_rt_http_response_frame_send_json(i64' "$positive_main" >/dev/null; then
    echo "ERROR: static nested response fixture still materializes a JSON wrapper" >&2
    exit 1
fi

negative_ir="$check_root/negative.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeDynamicNestedJsonResponseFallback.vj" \
    --emit llvm-ir --opt 2 -o "$negative_ir"
extract_function "main" "$negative_ir" "$check_root/negative-main.ll"
negative_main="$check_root/negative-main.ll"
if rg -F 'store i64 6, ptr' "$negative_main" >/dev/null ||
   ! rg -F 'call i1 @vj_rt_http_response_frame_send_json(i64' "$negative_main" >/dev/null ||
   ! rg -F '@vj_builtin_json_static_object_' "$negative_main" >/dev/null; then
    echo "ERROR: dynamic nested response fixture did not retain the generic fallback" >&2
    exit 1
fi

product_ir="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$product_ir"
extract_function "handlePostShow" "$product_ir" "$check_root/handlePostShow.ll"
product_handler="$check_root/handlePostShow.ll"
if [[ "$(rg -c -F 'store i64 6, ptr' "$product_handler" || true)" != "1" ||
      "$(rg -c -F 'call i1 @vj_rt_http_response_frame_send_json_fields_with_api_headers' "$product_handler" || true)" != "4" ||
      "$(rg -c -F 'json.response.nested.object' "$product_handler" || true)" -lt 1 ]]; then
    echo "ERROR: handlePostShow does not contain the expected nested response descriptor" >&2
    exit 1
fi
if rg -F '@vj_builtin_json_static_object_' "$product_handler" >/dev/null ||
   rg -F 'call i1 @vj_rt_http_response_frame_send_json(i64' "$product_handler" >/dev/null; then
    echo "ERROR: handlePostShow still materializes a JSON wrapper or uses the legacy JSON send" >&2
    exit 1
fi

echo "vjblog nested JSON response lowering: PASS (static descriptor, dynamic fallback, and handlePostShow)"
