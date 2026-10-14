#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"

artifact_configuration="${VJ_ARTIFACT_CONFIGURATION:-}"
if [[ -z "$artifact_configuration" && -n "${VJ_ARTIFACT_ROOT:-}" ]]; then
    artifact_namespace="${VJ_ARTIFACT_ROOT##*/}"
    artifact_configuration="${artifact_namespace%%-*}"
fi
artifact_configuration="${artifact_configuration:-Debug}"

case "$artifact_configuration" in
    Debug|ReleaseFast|ReleaseSafe|ReleaseSmall) ;;
    *)
        echo "Unsupported local VJ artifact configuration: $artifact_configuration" >&2
        exit 1
        ;;
esac

build_artifact() {
    "${ZIG:-zig}" build -Doptimize="$artifact_configuration"
}

if [[ "${VJBLOG_REBUILD:-0}" != "0" ]]; then
    echo "VJBlog: forcing $artifact_configuration host artifact rebuild (VJBLOG_REBUILD=${VJBLOG_REBUILD})" >&2
    build_artifact
fi

if artifact_root="$(VJ_ARTIFACT_CONFIGURATION="$artifact_configuration" \
    "$repo_root/scripts/lib/artifacts/resolve_root.sh")"; then
    printf '%s\n' "$artifact_root"
    exit 0
fi

echo "VJBlog: no $artifact_configuration host artifact found; building it once..." >&2
build_artifact
artifact_root="$(VJ_ARTIFACT_CONFIGURATION="$artifact_configuration" \
    "$repo_root/scripts/lib/artifacts/resolve_root.sh")"
printf '%s\n' "$artifact_root"
