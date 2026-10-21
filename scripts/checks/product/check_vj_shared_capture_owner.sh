#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_binary="${VJ_BIN:-${VJ_ARTIFACT_ROOT:+$VJ_ARTIFACT_ROOT/bin/vj}}"
if [[ -z "$vj_binary" || ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-shared-capture-owner.XXXXXX")"
trap 'rm -rf "$check_root"' EXIT
entry="$repo_root/tests/integration/sharedCaptureOwner/entry.vj"
export VJ_RUN_USE_ADJACENT_ARTIFACT=0 VJ_RUN_CACHE=0
printf 'SHARED_CAPTURE_OWNER_PASS\n' >"$check_root/expected"
"$vj_binary" run "$entry" >"$check_root/source.stdout"
cmp "$check_root/expected" "$check_root/source.stdout"
"$vj_binary" build "$entry" --emit program -o "$check_root/capture.program" >"$check_root/build.stdout"
"$vj_binary" run "$check_root/capture.program" >"$check_root/artifact.stdout"
cmp "$check_root/expected" "$check_root/artifact.stdout"
"$vj_binary" run "$entry" --aot >"$check_root/aot-source.stdout"
cmp "$check_root/expected" "$check_root/aot-source.stdout"
"$vj_binary" build "$entry" --emit program --aot -o "$check_root/capture-aot.program" >"$check_root/aot-build.stdout"
"$vj_binary" run "$check_root/capture-aot.program" >"$check_root/aot-artifact.stdout"
cmp "$check_root/expected" "$check_root/aot-artifact.stdout"
echo "shared capture owner: PASS (source/artifact and optional AOT source/artifact; 300 validated rounds each)"
