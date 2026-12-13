#!/usr/bin/env bash
# Verify a native macOS ARM64 stage built without the LLVM backend.
set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi
stage="$(cd "$1" && pwd)"
case "$stage" in
    *-macos-aarch64) ;;
    *) echo "expected a macOS ARM64 release stage" >&2; exit 2 ;;
esac
"$stage/bin/vj" build-info | python3 -c 'import json,sys; assert json.load(sys.stdin)["buildConfiguration"]["llvmAvailable"] is False'
grep -Fxq 'capability llvm-backend disabled' "$stage/RUNTIME-DEPENDENCIES.txt"
test ! -e "$stage/libexec/vj-linker"
if find "$stage" -type f -iname '*llvm*' -print -quit | grep -q .; then
    echo "LLVM library found in no-LLVM release" >&2
    exit 1
fi
bash "$(dirname "$0")/check_release_stage_content_contract.sh" "$stage"
VJ_ARTIFACT_ROOT="${VJ_ARTIFACT_ROOT:-/tmp/targets/release/test}" \
    bash "$(dirname "$0")/check_release_stage_tool_smoke.sh" "$stage"
echo "no-LLVM macOS release passed: $stage"
