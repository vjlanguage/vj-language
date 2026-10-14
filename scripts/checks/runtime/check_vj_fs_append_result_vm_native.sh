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
    "$VJ_BINARY" run tests/misc/testFsAppendResult.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testFsAppendResult.vj --emit exe \
    -o "$WORK_DIR/append-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/append-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testFsAppendResultInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testFsAppendResultInvalid.vj --emit exe \
    -o "$WORK_DIR/append-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/append-invalid-native.out"

echo "VJ fs append Result VM-native matrix passed"
