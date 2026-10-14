#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
log_dir="${HOME}/Library/Logs"
log_path="${log_dir}/vj-dev-resource-guard.log"
max_log_bytes=65536

mkdir -p "$log_dir"
if [[ -f "$log_path" ]]; then
    log_bytes="$(stat -f '%z' "$log_path" 2>/dev/null || printf '0')"
    if [[ "$log_bytes" -gt "$max_log_bytes" ]]; then
        mv "$log_path" "${log_path}.1"
    fi
fi

{
    printf '\n[%s] scheduled prune start\n' "$(date '+%Y-%m-%dT%H:%M:%S%z')"
    VJ_DEV_TMP_MAX_AGE_DAYS=-1 \
        /bin/bash "$repo_root/scripts/maintenance/vj_dev_resource_guard.sh" prune
    printf '[%s] scheduled prune exit=0\n' "$(date '+%Y-%m-%dT%H:%M:%S%z')"
} >>"$log_path" 2>&1
