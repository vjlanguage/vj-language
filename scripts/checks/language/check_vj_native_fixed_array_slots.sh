#!/usr/bin/env bash
set -euo pipefail

: "${VJ_ARTIFACT_ROOT:?VJ_ARTIFACT_ROOT must point to the VJ artifact root}"

fixture="tests/misc/testNativeFixedArraySlots.vj"
tmp_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-fixed-array.XXXXXX")"
trap 'rm -rf "$tmp_root"' EXIT
ir_file="$tmp_root/fixed-array.ll"
binary_file="$tmp_root/fixed-array"

"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit llvm-ir --opt 0 -o "$ir_file"
function_line="$(rg -n '^define internal .*i64 @(\".*selectValue\"|selectValue)\(' "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
sum_body="$tmp_root/selectValue.ll"
sed -n "${function_line},${function_end}p" "$ir_file" >"$sum_body"

rg -q '\[2 x i64\]' "$sum_body"
rg -q 'fixed.array.dynamic.element' "$sum_body"
rg -q 'fixed.array.index.in.bounds' "$sum_body"
if rg -q 'vj_array_(new_sized|get_at|set|len)' "$sum_body"; then
    echo "native fixed array slots: managed array ABI found in sumValues" >&2
    exit 1
fi
fallback_line="$(rg -n '^define internal .*i64 @(\".*dynamicFallback\"|dynamicFallback)\(' "$ir_file" | cut -d: -f1)"
fallback_end="$(awk -v start="$fallback_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
test -n "$fallback_line" -a -n "$fallback_end"
sed -n "${fallback_line},${fallback_end}p" "$ir_file" >"$tmp_root/dynamicFallback.ll"
rg -q 'call i64 @vj_array_get_at\(i64' "$tmp_root/dynamicFallback.ll"

"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 -o "$binary_file"
test "$("$binary_file")" = "22"

echo "native fixed array slots: PASS"
