#!/usr/bin/env bash
# Run an archive smoke in the minimal runtime container, not the build image.

set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <release-version> <linux-target>" >&2
    exit 2
fi

release_version="$1"
target="$2"
# shellcheck source=/verify/release_linux_glibc_baseline.sh
source /verify/release_linux_glibc_baseline.sh
baseline="$(release_linux_glibc_baseline "$target")"
actual_glibc="$(getconf GNU_LIBC_VERSION | awk '{ print $2 }')"
if [ "$actual_glibc" != "$baseline" ]; then
    echo "clean runtime image glibc mismatch for $target: expected $baseline, got $actual_glibc" >&2
    exit 1
fi
test ! -e /workspace
for tool in zig llvm-config clang ld.lld; do
    if command -v "$tool" >/dev/null; then
        echo "clean runtime image unexpectedly provides $tool" >&2
        exit 1
    fi
done
if find /usr/lib -maxdepth 1 -type d -name 'llvm-*' -print -quit | grep -q .; then
    echo "clean runtime image unexpectedly provides a global LLVM installation" >&2
    exit 1
fi

archive="/release/$release_version/candidate/vj-$release_version-$target.tar.gz"
exec bash /verify/check_release_archive_clean_host_smoke.sh "$archive"
