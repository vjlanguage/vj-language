#!/usr/bin/env bash
# Normalize a static archive for the active POSIX linker.
# On Linux, refresh the GNU archive symbol index. On macOS, repack the archive
# in Darwin format for Apple's linker.
# Zig's default archive format aligns members on two-byte boundaries. Apple's
# linker requires 64-bit Mach-O archive members to start on eight-byte
# boundaries. MRI ADDLIB preserves duplicate member names.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <static-archive>" >&2
    exit 64
fi

archive_path="$1"
if [ ! -f "$archive_path" ]; then
    echo "static archive not found: $archive_path" >&2
    exit 1
fi

zig_bin="${VJ_ZIG:-zig}"
command -v "$zig_bin" >/dev/null

if [ "$(uname -s)" != "Darwin" ]; then
    # GNU ld requires an archive symbol index. Zig can emit an archive
    # without one when the archive is materialized through an install step.
    "$zig_bin" ranlib "$archive_path"
    exit 0
fi

work_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-darwin-archive.XXXXXX")"
trap 'rm -rf "$work_root"' EXIT

repacked="$work_root/repacked.a"
archive_script="$work_root/repack.mri"
{
    printf 'CREATE %s\n' "$repacked"
    printf 'ADDLIB %s\n' "$archive_path"
    printf 'SAVE\nEND\n'
} > "$archive_script"

"$zig_bin" ar --format=darwin -M < "$archive_script"
"$zig_bin" ranlib "$repacked"
mv "$repacked" "$archive_path"
