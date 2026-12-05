#!/usr/bin/env bash
set -euo pipefail

zig_bin="${VJ_ZIG:-${ZIG:-zig}}"
arguments=()
for argument in "$@"; do
    if [[ "$argument" == "-stdlib=libc++" ]]; then
        continue
    fi
    arguments+=("$argument")
done

exec "$zig_bin" c++ "${arguments[@]}"
