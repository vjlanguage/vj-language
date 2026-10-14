#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 2
fi

fixture="tests/misc/testNativeFixedStructSlots.vj"
tmp_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-fixed-struct.XXXXXX")"
trap 'rm -rf "$tmp_root"' EXIT

ir_file="$tmp_root/fixed-struct.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit llvm-ir --opt 0 -o "$ir_file"

rg -q 'define internal .*i64 @(".*sumPair"|sumPair)' "$ir_file"
function_line="$(rg -n '^define internal .*i64 @(".*sumPair"|sumPair)' "$ir_file" | cut -d: -f1)"
function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
sed -n "${function_line},${function_end}p" "$ir_file" > "$tmp_root/sumPair.ll"
rg -q 'alloca \{ i64, i64 \}' "$tmp_root/sumPair.ll"
rg -q 'extractvalue \{ i64, i64 \}' "$tmp_root/sumPair.ll"
if rg -q 'vj_rt_object_new_typed|vj_rt_object_set_field|vj_rt_object_get_field' "$tmp_root/sumPair.ll"; then
    echo "fixed struct fixture still crosses the managed object ABI" >&2
    exit 1
fi

binary="$tmp_root/fixed-struct"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 -o "$binary"
if [[ "$("$binary")" != "42" ]]; then
    echo "fixed struct native execution returned an unexpected result" >&2
    exit 1
fi

echo "native fixed struct slots: PASS"
