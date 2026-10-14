#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../../.." && pwd)"
VJ_BINARY="${VJ_VJ_BINARY:-$(./scripts/lib/artifacts/resolve_root.sh)/bin/vj}"
ARTIFACT_ROOT="${VJ_ARTIFACT_ROOT:-$(./scripts/lib/artifacts/resolve_root.sh)}"
RUN_CACHE="$(mktemp -d)"
WORK_DIR="$(mktemp -d)"
SOURCE_PACK_ROOT="$(mktemp -d)"

cd "$ROOT_DIR"
export VJ_STDLIB_SEMANTIC_PACK="$SOURCE_PACK_ROOT/missing.vjsi"
export VJ_STDLIB_MODULE_PACK_DIR="$SOURCE_PACK_ROOT/missing-pack"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testFsFlushResult.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testFsFlushResult.vj --emit exe \
    -o "$WORK_DIR/flush-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/flush-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testFsFlushResultInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testFsFlushResultInvalid.vj --emit exe \
    -o "$WORK_DIR/flush-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/flush-invalid-native.out"

echo "VJ fs flush Result VM-native matrix passed"
