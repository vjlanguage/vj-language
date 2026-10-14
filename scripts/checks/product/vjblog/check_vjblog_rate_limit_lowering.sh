#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    echo "ERROR: VJ_ARTIFACT_ROOT must point to a built VJ artifact" >&2
    exit 1
fi

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-rate-limit.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

ir_file="$check_root/api.ll"
"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$repo_root/vjblog/api.vj" \
    --emit llvm-ir --opt 2 -o "$ir_file"

function_line="$(rg -n '^define (internal )?void @".*api/transport.vj::apiRequestGuard"' "$ir_file" | cut -d: -f1)"
if [[ -z "$function_line" ]]; then
    echo "ERROR: apiRequestGuard definition is missing from LLVM IR" >&2
    exit 1
fi

function_end="$(awk -v start="$function_line" 'NR > start && /^}/ { print NR; exit }' "$ir_file")"
if [[ -z "$function_end" ]]; then
    echo "ERROR: apiRequestGuard LLVM function is unterminated" >&2
    exit 1
fi

sed -n "${function_line},${function_end}p" "$ir_file" >"$check_root/apiRequestGuard.ll"
for symbol in vj_net_rate_limit_exceeded vj_net_rate_limit_reset vj_net_rate_limit_check; do
    rg -F "call " "$check_root/apiRequestGuard.ll" | rg -F "@$symbol(" >/dev/null
done

for wrapper in checkRateLimit isRateLimitExceeded getRateLimitReset; do
    if rg -F "middlewareCore.vj::$wrapper" "$check_root/apiRequestGuard.ll" >/dev/null; then
        echo "ERROR: apiRequestGuard still calls the managed $wrapper wrapper" >&2
        exit 1
    fi
done

echo "vjblog rate-limit native lowering: PASS"
