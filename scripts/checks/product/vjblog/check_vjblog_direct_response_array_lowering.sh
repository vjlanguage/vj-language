#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-direct-response-array-lowering.XXXXXX")"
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

count_matches() {
    local pattern="$1"
    local input="$2"
    local count
    count="$(rg -c -F "$pattern" "$input" || true)"
    printf '%s\n' "${count:-0}"
}

positive_ir="$check_root/positive.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeDirectResponseArrayContract.vj" \
    --emit llvm-ir --opt 2 -o "$positive_ir"
extract_function "main" "$positive_ir" "$check_root/positive-main.ll"
positive_main="$check_root/positive-main.ll"
if [[ "$(count_matches 'store i64 7, ptr' "$positive_main")" != "1" ||
      "$(count_matches 'call i1 @vj_rt_http_response_frame_send_json_fields' "$positive_main")" != "1" ]]; then
    echo "ERROR: empty response array was not lowered to one direct response-array field" >&2
    exit 1
fi
if rg -F 'store i64 3, ptr' "$positive_main" >/dev/null ||
   rg -F '@vj_builtin_json_static_object_' "$positive_main" >/dev/null ||
   rg -F 'call i1 @vj_rt_http_response_frame_send_json(i64' "$positive_main" >/dev/null; then
    echo "ERROR: empty response array retained a generic response-array or JSON wrapper path" >&2
    exit 1
fi

negative_ir="$check_root/negative.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeDirectResponseArrayFallback.vj" \
    --emit llvm-ir --opt 2 -o "$negative_ir"
extract_function "main" "$negative_ir" "$check_root/negative-main.ll"
negative_main="$check_root/negative-main.ll"
if rg -F 'store i64 7, ptr' "$negative_main" >/dev/null ||
   ! rg -F 'store i64 3, ptr' "$negative_main" >/dev/null ||
   ! rg -F 'track_returned_value(i64 %arr' "$negative_main" >/dev/null; then
    echo "ERROR: non-empty dynamic response array did not retain the general array kind" >&2
    exit 1
fi

tracker_ir="$check_root/tracker.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeDirectResponseArrayTrackerElision.vj" \
    --emit llvm-ir --opt 2 -o "$tracker_ir"
extract_function "main" "$tracker_ir" "$check_root/tracker-main.ll"
tracker_main="$check_root/tracker-main.ll"
if [[ "$(count_matches 'store i64 7, ptr' "$tracker_main")" != "1" ||
      "$(count_matches 'track_returned_value(i64 %"%t5")' "$tracker_main")" != "1" ]]; then
    echo "ERROR: response-only array tracker proof did not reach the expected lowered shape" >&2
    exit 1
fi
if rg -F 'track_returned_value(i64 %arr' "$tracker_main" >/dev/null; then
    echo "ERROR: response-only array retained a producer aggregate tracker" >&2
    exit 1
fi

postsend_ir="$check_root/postsend.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache \
    "$repo_root/tests/misc/testNativeResponseArrayPostSendUse.vj" \
    --emit llvm-ir --opt 2 -o "$postsend_ir"
extract_function "main" "$postsend_ir" "$check_root/postsend-main.ll"
postsend_main="$check_root/postsend-main.ll"
if [[ "$(count_matches 'store i64 3, ptr' "$postsend_main")" != "3" ]] ||
   rg -F 'store i64 7, ptr' "$postsend_main" >/dev/null ||
   rg -F 'store i64 4, ptr' "$postsend_main" >/dev/null ||
   rg -F '@vj_builtin_json_static_object_' "$postsend_main" >/dev/null ||
   rg -F 'call i1 @vj_rt_http_response_frame_send_json(i64' "$postsend_main" >/dev/null; then
    echo "ERROR: post-send array uses must retain ordinary array fields without JSON wrappers" >&2
    exit 1
fi

product_ir="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$product_ir"
extract_function "handlePostShow" "$product_ir" "$check_root/handlePostShow.ll"
product_handler="$check_root/handlePostShow.ll"
if [[ "$(count_matches 'store i64 4, ptr' "$product_handler")" != "2" ||
      "$(count_matches 'store i64 3, ptr' "$product_handler")" != "0" ||
      "$(count_matches 'call void @vj_native_track_returned_value' "$product_handler")" != "0" ]]; then
    echo "ERROR: handlePostShow taxonomy arrays did not use two direct typed-array fields" >&2
    exit 1
fi

echo "vjblog direct response-array lowering: PASS (empty proof, dynamic fallback, tracker elision, post-send borrowing, and handlePostShow typed arrays)"
