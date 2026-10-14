#!/usr/bin/env bash
# Replace Zig's macOS TSAN runtime dependency for a focused validation build.
# The default Zig 0.16 runtime is incompatible with recent dyld shared-cache
# initialization; this keeps the override explicit and test-only.
set -euo pipefail

core_library="${1:?missing core library}"
runtime_library="${2:?missing TSAN runtime library}"

if [[ ! -f "$core_library" ]]; then
    echo "ERROR: core library does not exist: $core_library" >&2
    exit 1
fi
if [[ ! -f "$runtime_library" ]]; then
    echo "ERROR: TSAN runtime does not exist: $runtime_library" >&2
    exit 1
fi

install_name_tool -change \
    '@rpath/libclang_rt.tsan_osx_dynamic.dylib' \
    "$runtime_library" \
    "$core_library"
