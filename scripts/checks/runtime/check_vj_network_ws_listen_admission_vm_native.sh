#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "$0")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(VJ_ARTIFACT_CONFIGURATION=Debug "$root_dir/scripts/lib/artifacts/resolve_root.sh")}"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-ws-listen-admission.XXXXXX")"
cleanup() {
    rm -rf "$run_root"
}
trap cleanup EXIT INT TERM

cd "$root_dir"
export VJ_ARTIFACT_ROOT="$artifact_root"
export VJ_STDLIB_PATH="$root_dir/engine/vj/cpp/std"
export VJ_STDLIB_SEMANTIC_PACK="$run_root/missing.vjsi"
export VJ_STDLIB_MODULE_PACK_DIR="$run_root/missing-pack"
export VJ_RUN_CACHE_DIR="$run_root/cache"

"$artifact_root/bin/vj" run tests/misc/testWebSocketListenAdmission.vj \
    >"$run_root/vm.log" || { cat "$run_root/vm.log"; exit 1; }
"$artifact_root/bin/vj" build tests/misc/testWebSocketListenAdmission.vj \
    --emit exe -o "$run_root/ws-native" >"$run_root/build.log" || {
    cat "$run_root/build.log"
    exit 1
}
"$run_root/ws-native" >"$run_root/native.log" || {
    cat "$run_root/native.log"
    exit 1
}

echo "VJ network WS listen admission: VM/native positive and negative PASS"
