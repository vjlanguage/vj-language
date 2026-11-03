#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must name the target-specific artifact root" >&2
    exit 2
fi
artifact_root="$VJ_ARTIFACT_ROOT"
compiler="$artifact_root/bin/vj"
check_root="$(mktemp -d /private/tmp/vjblog-static-literal-lowering.XXXXXX)"
trap 'rm -rf "$check_root"' EXIT

if [[ ! -x "$compiler" ]]; then
    echo "ERROR: VJ compiler artifact is unavailable: $compiler" >&2
    exit 1
fi

"$compiler" build --no-cache "$repo_root/vjblog/api.vj" --emit llvm-ir --opt 2 \
    -o "$check_root/api.ll"

start="$(rg -n '^define .*listSummaryPayload' "$check_root/api.ll" | awk -F: 'NR == 1 { print $1 }')"
if [[ -z "$start" ]]; then
    echo "ERROR: listSummaryPayload is absent from emitted LLVM IR" >&2
    exit 1
fi
end="$(awk -v start="$start" 'NR > start && /^}/ { print NR; exit }' "$check_root/api.ll")"
body_file="$check_root/list-summary-payload.ll"
sed -n "${start},${end}p" "$check_root/api.ll" > "$body_file"

if rg -q 'vj_string_from_bytes' "$body_file"; then
    echo "ERROR: static string literal still calls vj_string_from_bytes in listSummaryPayload" >&2
    exit 1
fi
if ! rg -q '@str\.literal' "$body_file"; then
    echo "ERROR: listSummaryPayload does not reference a read-only native string literal" >&2
    exit 1
fi

echo "PASS: static string literals use read-only native artifact storage"
