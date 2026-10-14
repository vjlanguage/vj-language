#!/usr/bin/env bash
# Write the canonical SHA-256 manifest for package-relative optional modules.

set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "usage: $0 <bundle-root> <module-name> [module-name...]" >&2
    exit 2
fi

bundle_root="$1"
shift
test -d "$bundle_root/lib/vj" || {
    echo "missing optional module directory: $bundle_root/lib/vj" >&2
    exit 1
}

manifest="$bundle_root/MODULES.sha256"
temporary_manifest="$manifest.tmp.$$"
trap 'rm -f "$temporary_manifest"' EXIT

for module in "$@"; do
    if [[ ! "$module" =~ ^[A-Za-z0-9._-]+$ ]]; then
            echo "invalid optional module name: $module" >&2
            exit 2
    fi
    # Optional backends are installed only when their build option is enabled.
    # The manifest records the modules that are actually present; a disabled
    # diagnostic backend must not block the core VJ release.
    test -f "$bundle_root/lib/vj/$module" || continue
done

if command -v shasum >/dev/null; then
    (
        cd "$bundle_root"
        for module in "$@"; do
            test -f "lib/vj/$module" || continue
            shasum -a 256 "lib/vj/$module"
        done
    ) > "$temporary_manifest"
elif command -v sha256sum >/dev/null; then
    (
        cd "$bundle_root"
        for module in "$@"; do
            test -f "lib/vj/$module" || continue
            sha256sum "lib/vj/$module"
        done
    ) > "$temporary_manifest"
else
    echo "need shasum or sha256sum to write optional module integrity manifest" >&2
    exit 1
fi

mv "$temporary_manifest" "$manifest"
