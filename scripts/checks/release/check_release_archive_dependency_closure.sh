#!/usr/bin/env bash
# Validate dynamic-link dependency closure from an extracted formal archive.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-archive.tar.gz>" >&2
    exit 2
fi

archive_path="$1"
if [ ! -f "$archive_path" ]; then
    echo "release archive does not exist: $archive_path" >&2
    exit 1
fi

case "$archive_path" in
    *.tar.gz) ;;
    *)
        echo "release archive must use the .tar.gz format: $archive_path" >&2
        exit 1
        ;;
esac

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
extract_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-archive-closure.XXXXXX")"
cleanup() {
    rm -rf "$extract_root"
}
trap cleanup EXIT

bundle_name="$(tar -tzf "$archive_path" | awk -F/ 'NR == 1 { print $1 }')"
if [ -z "$bundle_name" ]; then
    echo "release archive has no bundle root: $archive_path" >&2
    exit 1
fi
if ! tar -tzf "$archive_path" | awk -F/ -v bundle_name="$bundle_name" '$1 != bundle_name { exit 1 }'; then
    echo "release archive has multiple bundle roots: $archive_path" >&2
    exit 1
fi

tar -C "$extract_root" -xzf "$archive_path"
bundle_root="$extract_root/$bundle_name"
if [ ! -d "$bundle_root" ]; then
    echo "release archive did not extract bundle root $bundle_name" >&2
    exit 1
fi

bash "$repo_root/scripts/checks/release/check_release_stage_dependency_closure.sh" "$bundle_root"
bash "$repo_root/scripts/checks/release/check_release_stage_dependency_inventory.sh" "$bundle_root"
echo "release archive dependency closure passed: $archive_path"
