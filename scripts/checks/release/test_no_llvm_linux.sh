#!/usr/bin/env bash
# Verify a target-native Linux stage built without the LLVM backend.
set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi
stage="$(cd "$1" && pwd)"
case "$stage" in
    *-linux-x86_64|*-linux-aarch64|*-linux-musl-x86_64|*-linux-musl-aarch64) ;;
    *) echo "expected a Linux release stage" >&2; exit 2 ;;
esac
"$stage/bin/vj" build-info | python3 -c 'import json,sys; assert json.load(sys.stdin)["buildConfiguration"]["llvmAvailable"] is False'
grep -Fxq 'capability llvm-backend disabled' "$stage/RUNTIME-DEPENDENCIES.txt"
test ! -e "$stage/libexec/vj-linker"
if find "$stage" -type f -iname '*llvm*' -print -quit | grep -q .; then
    echo "LLVM library found in no-LLVM release" >&2
    exit 1
fi
bash "$(dirname "$0")/check_release_stage_content_contract.sh" "$stage"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
copy="$work/$(basename "$stage")"
cp -R "$stage" "$copy"
sed '/^capability llvm-backend disabled$/d' "$copy/RUNTIME-DEPENDENCIES.txt" > "$work/inventory"
cp "$work/inventory" "$copy/RUNTIME-DEPENDENCIES.txt"
if bash "$(dirname "$0")/check_release_stage_content_contract.sh" "$copy" > "$work/rejection" 2>&1; then
    echo "release without linker or LLVM capability was accepted" >&2
    exit 1
fi
grep -Fq 'missing private linker' "$work/rejection"
VJ_ARTIFACT_ROOT="${VJ_ARTIFACT_ROOT:-/tmp/targets/release/test}" \
    bash "$(dirname "$0")/check_release_stage_tool_smoke.sh" "$stage"
echo "no-LLVM Linux release passed: $stage"
