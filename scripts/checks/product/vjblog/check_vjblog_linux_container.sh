#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
linux_npm_timeout_sec="${VJBLOG_LINUX_NPM_TIMEOUT_SEC:-120}"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-linux-container.XXXXXX")"
host_package_root="$work_root/vjblog"
host_client_root="$host_package_root/client"
linux_package_root="$work_root/linux-input"

cleanup() {
    rm -rf "$work_root"
}
trap cleanup EXIT INT TERM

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
rsync -a --delete --exclude 'node_modules/' --exclude 'client/dist/' \
    --exclude 'client/.cache/' --exclude '.vjbuild/' --exclude 'data/' \
    --exclude 'media/uploads/' --exclude 'media/derived/' \
    --exclude '.env' --exclude '.env.*' \
    "$repo_root/vjblog/" "$host_package_root/"
(cd "$host_client_root" && {
    if [[ ! -e node_modules ]]; then
        npm ci --no-audit --no-fund --fetch-timeout=5000 --fetch-retries=0
    fi
    npm run build >/dev/null
})
macos_hash="$(manifest_hash "$host_client_root/dist")"
printf 'vjblog_macos_client_dist_sha256=%s\n' "$macos_hash"

# Keep host dependencies out of the Linux container input. The container gets
# only this module's sanitized client source, its package-local environment
# loader, and installs its own dependencies. Vite and the same-origin server
# import that loader from the package sibling directory.
rm -rf "$host_client_root/node_modules"
mkdir -p "$linux_package_root/client" "$linux_package_root/scripts" "$linux_package_root/config"
rsync -a --delete --exclude 'node_modules/' --exclude 'dist/' \
    --exclude '.cache/' --exclude '.env' --exclude '.env.*' \
    "$host_client_root/" "$linux_package_root/client/"
cp "$host_package_root/scripts/env-file.mjs" "$linux_package_root/scripts/env-file.mjs"
cp "$host_package_root/config/oss-image-styles.json" "$linux_package_root/config/oss-image-styles.json"

printf '%s\n' '== Linux container client build ==' 
linux_output="$(docker run --rm \
    -v "$linux_package_root:/input:ro" \
    -e "VJBLOG_LINUX_NPM_TIMEOUT_SEC=$linux_npm_timeout_sec" \
    -w /tmp \
    node:22-bookworm \
    bash -lc '
      set -euo pipefail
      mkdir -p /tmp/vjblog-package
      cp -R /input/. /tmp/vjblog-package/
      cd /tmp/vjblog-package/client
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
