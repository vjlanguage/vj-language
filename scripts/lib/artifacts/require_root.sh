#!/usr/bin/env bash
set -euo pipefail

# Sourced by scripts that consume build-produced artifacts. Non-empty is not
# sufficient: the caller must provide the complete canonical namespace.
: "${VJ_ARTIFACT_ROOT:?VJ_ARTIFACT_ROOT must name the isolated build namespace}"

case "$VJ_ARTIFACT_ROOT" in
    */targets/*/*) ;;
    *)
        echo "VJ_ARTIFACT_ROOT is not a canonical target/configuration namespace: $VJ_ARTIFACT_ROOT" >&2
        exit 1
        ;;
esac

case "$VJ_ARTIFACT_ROOT" in
    */zig-out/bin|*/zig-out/lib|*/zig-out/targets|*/zig-out/targets/*/bin|*/zig-out/targets/*/lib)
        echo "VJ_ARTIFACT_ROOT points at a shared product directory: $VJ_ARTIFACT_ROOT" >&2
        exit 1
        ;;
esac
