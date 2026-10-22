#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <staged-macos-bundle>" >&2
    exit 2
fi
bundle="$1"
if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "error: macOS runtime diagnostics require a native macOS host" >&2
    exit 2
fi
if [[ ! -x "$bundle/bin/vj" ]]; then
    echo "error: expected staged VJ CLI under $bundle/bin" >&2
    exit 2
fi
if find "$bundle" -type f \( -name 'libvj_core.*' -o -name 'libvj_llvm_backend.*' -o -name 'libvj_network_backend.*' \) -print -quit | grep -q .; then
    echo "error: retired split runtime artifacts found in staged bundle" >&2
    exit 1
fi
otool -L "$bundle/bin/vj" | awk 'NR > 1 { print $1 }' | while read -r dep; do
    case "$dep" in
        /System/Library/*|/usr/lib/*) ;;
        *) echo "error: non-system dependency in unified vj: $dep" >&2; exit 1 ;;
    esac
done
echo "PASS: macOS staged unified runtime dependency diagnostics"
