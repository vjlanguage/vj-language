#!/usr/bin/env bash
# Reject Linux release stages that require a newer GLIBC than the published
# baseline, or contain a binary for the wrong target architecture.

set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <release-stage-root> <linux-x86_64|linux-aarch64>" >&2
    exit 2
fi

stage_root="$1"
target="$2"
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=../../build/tooling/release_linux_glibc_baseline.sh
source "$script_dir/../../build/tooling/release_linux_glibc_baseline.sh"
baseline="$(release_linux_glibc_baseline "$target")"

case "$target" in
    linux-x86_64) expected_machine='Advanced Micro Devices X86-64' ;;
    linux-aarch64) expected_machine='AArch64' ;;
    *) exit 2 ;;
esac

command -v readelf >/dev/null
test -d "$stage_root/bin"
test -d "$stage_root/lib"
test -x "$stage_root/libexec/vj-linker/bin/ld.lld"

check_artifact() {
    local artifact="$1"
    local machine
    machine="$(readelf -h "$artifact" | awk -F: '/Machine:/ { gsub(/^[[:space:]]+/, "", $2); print $2; exit }')"
    if [ "$machine" != "$expected_machine" ]; then
        echo "release artifact has wrong architecture for $target: $artifact ($machine)" >&2
        exit 1
    fi

    local versions max_version
    versions="$(readelf -W --version-info "$artifact" | awk '
        /Name: GLIBC_[0-9]/ {
            for (i = 1; i <= NF; ++i) {
                if ($i ~ /^GLIBC_[0-9]/) {
                    sub(/^GLIBC_/, "", $i)
                    print $i
                }
            }
        }
    ' | sort -u -V)"
    if [ -n "$versions" ]; then
        max_version="$(printf '%s\n' "$versions" | tail -n 1)"
        if [ "$(printf '%s\n%s\n' "$baseline" "$max_version" | sort -V | tail -n 1)" != "$baseline" ]; then
            echo "release artifact exceeds GLIBC_$baseline baseline: $artifact requires GLIBC_$max_version" >&2
            exit 1
        fi
    fi
}

while IFS= read -r artifact; do
    check_artifact "$artifact"
done < <(
    find "$stage_root/bin" -type f -perm -u+x -print
    find "$stage_root/lib" -type f -name '*.so*' -print
    find "$stage_root/libexec/vj-linker/bin" -type f -perm -u+x -print
    find "$stage_root/libexec/vj-linker/lib" -type f -name '*.so*' -print
)

echo "release Linux GLIBC baseline passed: $target <= GLIBC_$baseline"
