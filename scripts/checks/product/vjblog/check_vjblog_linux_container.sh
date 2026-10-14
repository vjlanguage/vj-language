#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
client_root="$repo_root/vjblog/client"
linux_npm_timeout_sec="${VJBLOG_LINUX_NPM_TIMEOUT_SEC:-120}"

manifest_hash() {
    local directory="$1"
    (
        cd "$directory"
        find . -type f -print | sort | while IFS= read -r path; do
            shasum -a 256 "$path"
        done
    ) | shasum -a 256 | awk '{print $1}'
}

printf '%s\n' '== macOS client build =='
(cd "$client_root" && npm run build >/dev/null)
macos_hash="$(manifest_hash "$client_root/dist")"
printf 'vjblog_macos_client_dist_sha256=%s\n' "$macos_hash"

printf '%s\n' '== Linux container client build ==' 
linux_output="$(docker run --rm \
    -v "$repo_root:/input:ro" \
    -e "VJBLOG_LINUX_NPM_TIMEOUT_SEC=$linux_npm_timeout_sec" \
    -w /tmp \
    node:22-bookworm \
    bash -lc '
      set -euo pipefail
      cp -R /input/vjblog /tmp/vjblog
      cd /tmp/vjblog/client
      timeout "$VJBLOG_LINUX_NPM_TIMEOUT_SEC" \
        npm ci --ignore-scripts --no-audit --no-fund \
        --fetch-timeout=5000 --fetch-retries=0 >/dev/null
      npm run build >/dev/null
      (cd dist && find . -type f -print | sort | while IFS= read -r path; do sha256sum "$path"; done) | sha256sum | awk "{print \$1}"
    '
)"
linux_hash="$(printf '%s\n' "$linux_output" | tail -n 1)"
if [[ ! "$linux_hash" =~ ^[0-9a-f]{64}$ ]]; then
    printf 'invalid Linux container artifact hash: %s\n' "$linux_hash" >&2
    exit 1
fi
printf 'vjblog_linux_container_client_dist_sha256=%s\n' "$linux_hash"
printf '%s\n' 'vjblog_linux_container_status=OK'
