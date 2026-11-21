#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"

if [[ "${1:-}" == -h || "${1:-}" == --help ]]; then
    printf '%s\n' "Usage: scripts/build/tooling/release_aux_tools_validate.sh" \
        "Build the developer tools and verify their installed versions."
    exit 0
fi

cd "$repo_root"
exec scripts/maintenance/vj_build.sh check-aux-tools
