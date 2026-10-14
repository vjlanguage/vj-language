#!/usr/bin/env bash
set -euo pipefail

# Zig 0.16's Darwin libc++ snapshot uses the INFINITY macro in its random
# conversion helper, but does not include the C header that defines it. LLVM's
# current libc++ implementation uses numeric_limits::infinity() instead.
# Backport that source-level fix into a disposable Zig-lib overlay so VJ source
# and the host Zig installation remain untouched.

zig_bin="${1:-${ZIG:-zig}}"
if [[ "$(uname -s)" != "Darwin" ]]; then
    exit 0
fi

zig_root="$($zig_bin env | awk -F '\"' '/\.lib_dir = / {print $2; exit}')"
zig_version="$($zig_bin version)"
if [[ "$zig_version" != 0.16.* ]]; then
    exit 0
fi

overlay="${2:-$(mktemp -d "${TMPDIR:-/tmp}/vj-zig-libcxx.XXXXXX")}"
mkdir -p "$overlay"
for entry in "$zig_root"/*; do
    name="$(basename "$entry")"
    if [[ "$name" == libcxx ]]; then
        continue
    fi
    if [[ ! -e "$overlay/$name" && ! -L "$overlay/$name" ]]; then
        ln -s "$entry" "$overlay/$name"
    fi
done
header="$overlay/libcxx/include/__random/clamp_to_integral.h"
if [[ ! -f "$header" ]] || grep -Fq 'INFINITY' "$header"; then
    rm -rf "$overlay/libcxx"
    cp -R "$zig_root/libcxx" "$overlay/libcxx"
    chmod -R u+w "$overlay/libcxx"
fi
if grep -Fq 'static_cast<_RealT>(__max_val), INFINITY' "$header"; then
    perl -0pi -e 's/static_cast<_RealT>\(__max_val\), INFINITY/static_cast<_RealT>(__max_val), std::numeric_limits<_RealT>::infinity()/' "$header"
fi
if grep -Fq 'INFINITY' "$header"; then
    rm -rf "$overlay"
    printf '%s\n' "error: Zig libc++ clamp_to_integral.h still depends on INFINITY; source layout changed" >&2
    exit 1
fi

printf '%s\n' "$overlay"
