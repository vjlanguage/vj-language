#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${VJ_ARTIFACT_ROOT:-}" ]]; then
    echo "VJ_ARTIFACT_ROOT is required" >&2
    exit 2
fi

fixture="tests/misc/testNativeOptimizedAggregateAbi.vj"
tmp_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-aggregate-abi.XXXXXX")"
trap 'rm -rf "$tmp_root"' EXIT

expected=$'1|0|0|0|0|0|0|0\n'
for opt_level in 1 2; do
    output="$tmp_root/optimized-o${opt_level}"
    "$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --opt "$opt_level" --emit exe -o "$output"
    actual="$($output)"
    if [[ "$actual"$'\n' != "$expected" ]]; then
        echo "optimized aggregate ABI regression at O${opt_level}" >&2
        printf 'expected: %q\nactual:   %q\n' "$expected" "$actual" >&2
        exit 1
    fi
done

echo "native optimized aggregate ABI: PASS"
