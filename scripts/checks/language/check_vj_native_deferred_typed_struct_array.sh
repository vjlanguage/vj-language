#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 2
fi

fixture="tests/misc/testNativeDeferredTypedStructArray.vj"
tmp_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-deferred-struct.XXXXXX")"
trap 'rm -rf "$tmp_root"' EXIT

ir_file="$tmp_root/deferred-struct.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit llvm-ir --opt 2 -o "$ir_file"
rg -q 'call i64 @vj_array_push_typed_fields' "$ir_file"
if rg -q 'call i64 @vj_rt_object_new_typed_init_fields.*2674163718' "$ir_file" &&
   rg -q 'define internal i64 @main' "$ir_file"; then
    main_line="$(rg -n '^define (internal )?i64 @main' "$ir_file" | cut -d: -f1)"
    main_end="$(awk -v start="$main_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
    sed -n "${main_line},${main_end}p" "$ir_file" > "$tmp_root/main.ll"
    if rg -q 'call i64 @vj_rt_object_new_typed_init_fields.*2674163718' "$tmp_root/main.ll"; then
        echo "deferred typed struct still materializes the Item in main" >&2
        exit 1
    fi
fi

binary="$tmp_root/deferred-struct"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 -o "$binary"
set +e
"$binary"
status=$?
set -e
if [[ "$status" -ne 42 ]]; then
    echo "deferred typed struct native execution returned $status, expected 42" >&2
    exit 1
fi

echo "native deferred typed struct array: PASS"
