#!/usr/bin/env bash
# Verify that every shipped Linux executable and shared library uses musl ABI.

set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <release-stage-root> <linux-musl-x86_64|linux-musl-aarch64>" >&2
    exit 2
fi

stage_root="$1"
target="$2"
case "$target" in
    linux-musl-x86_64)
        expected_machine='Advanced Micro Devices X86-64'
        expected_loader='/lib/ld-musl-x86_64.so.1'
        ;;
    linux-musl-aarch64)
        expected_machine='AArch64'
        expected_loader='/lib/ld-musl-aarch64.so.1'
        ;;
    *) echo "unsupported musl release target: $target" >&2; exit 2 ;;
esac

command -v readelf >/dev/null
test -x "$stage_root/bin/vj"

check_artifact() {
    local artifact="$1"
    local machine interpreter needed
    machine="$(readelf -h "$artifact" | awk -F: '/Machine:/ { gsub(/^[[:space:]]+/, "", $2); print $2; exit }')"
    if [ "$machine" != "$expected_machine" ]; then
        echo "release artifact has wrong architecture for $target: $artifact ($machine)" >&2
        exit 1
    fi

    interpreter="$(readelf -W -l "$artifact" | sed -n 's/.*Requesting program interpreter: \(.*\)]/\1/p')"
    if [ -n "$interpreter" ] && [ "$interpreter" != "$expected_loader" ]; then
        echo "release artifact has non-musl interpreter for $target: $artifact ($interpreter)" >&2
        exit 1
    fi

    needed="$(readelf -W -d "$artifact" 2>/dev/null | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p')"
    if printf '%s\n' "$needed" | grep -E '^(ld-linux[^/]*|libc\.so\.6|libm\.so\.6|libpthread\.so\.0|libdl\.so\.2)$' >/dev/null; then
        echo "release artifact depends on glibc for $target: $artifact" >&2
        exit 1
    fi

    # GLIBC_* labels can appear in ELF files that run under musl; the
    # interpreter and direct shared-library names establish the runtime ABI.
}

while IFS= read -r artifact; do
    check_artifact "$artifact"
done < <(
    find "$stage_root/bin" -type f -perm -u+x -print
    find "$stage_root/lib" -type f -name '*.so*' -print
    if [ -d "$stage_root/libexec/vj-linker" ]; then
        find "$stage_root/libexec/vj-linker/bin" -type f -perm -u+x -print
        find "$stage_root/libexec/vj-linker/lib" -type f -name '*.so*' -print
    fi
)

echo "release Linux musl ABI passed: $target"
