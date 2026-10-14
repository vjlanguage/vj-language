#!/usr/bin/env bash
# Reject a stage whose checked-in runtime dependency inventory no longer matches.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

stage_root="$1"
repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
inventory="$stage_root/RUNTIME-DEPENDENCIES.txt"
test -f "$inventory"

expected="$(mktemp "${TMPDIR:-/tmp}/vj-release-dependency-inventory.XXXXXX")"
cleanup() {
    rm -f "$expected"
}
trap cleanup EXIT

bash "$repo_root/scripts/distribution/write_release_dependency_inventory.sh" "$stage_root" "$expected"
if ! cmp -s "$expected" "$inventory"; then
    echo "release runtime dependency inventory drifted: $stage_root" >&2
    diff -u "$inventory" "$expected" >&2 || true
    exit 1
fi

echo "release runtime dependency inventory passed: $stage_root"
