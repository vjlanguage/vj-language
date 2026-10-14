#!/usr/bin/env bash
set -euo pipefail

# Workflow native corpus scripts consume only the complete build namespace.
# Keep this as a separate owner helper so corpus scripts cannot silently fall
# back to the historical shared zig-out/bin or zig-out/lib paths. Existing
# corpus entry points may pass either the namespace itself or its `bin/vj`
# executable as their first argument; both are explicit namespace selection.
if [[ -z "${VJ_ARTIFACT_ROOT:-}" && "$#" -gt 0 ]]; then
    case "$1" in
        */bin/vj|*/bin/vj.exe)
            VJ_ARTIFACT_ROOT="${1%/bin/*}"
            export VJ_ARTIFACT_ROOT
            ;;
        */targets/*/*)
            VJ_ARTIFACT_ROOT="$1"
            export VJ_ARTIFACT_ROOT
            ;;
    esac
fi
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/require_root.sh"
