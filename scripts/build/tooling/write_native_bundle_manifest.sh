#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" -ne 6 ]]; then
    echo "usage: write_native_bundle_manifest.sh <manifest> <bundle> <vj> <native-link> <target> <source-entry>" >&2
    exit 2
fi

manifest="$1"
bundle="$2"
vj_binary="$3"
native_link="$4"
target="$5"
source_entry="$6"

for required in "$bundle" "$vj_binary" "$native_link" "$source_entry"; do
    if [[ ! -f "$required" ]]; then
        echo "native bundle manifest input is missing: $required" >&2
        exit 1
    fi
done

sha256_file() {
    if command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{print $1}'
    else
        sha256sum "$1" | awk '{print $1}'
    fi
}

mkdir -p "$(dirname "$manifest")"
temporary="${manifest}.tmp.$$"
trap 'rm -f "$temporary"' EXIT

{
    printf 'format=vj-native-bundle-manifest-v1\n'
    printf 'bundle=libvj_stdlib_native.o\n'
    printf 'bundle_sha256=%s\n' "$(sha256_file "$bundle")"
    printf 'source_entry=%s\n' "$source_entry"
    printf 'source_entry_sha256=%s\n' "$(sha256_file "$source_entry")"
    printf 'vj_version=%s\n' "$("$vj_binary" --version | awk 'NR == 1 { print; exit }')"
    printf 'target=%s\n' "$target"
    printf 'native_link_archive=libvj_native_link.a\n'
    printf 'native_link_archive_sha256=%s\n' "$(sha256_file "$native_link")"
} >"$temporary"
mv -f "$temporary" "$manifest"
trap - EXIT
