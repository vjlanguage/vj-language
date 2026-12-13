#!/usr/bin/env bash
# Exercise the public content boundary against an existing clean stage.
set -euo pipefail
check="$(dirname "$0")/check_binary_distribution.py"
python3 "$check" "$1"
root="$(mktemp -d)"
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/stdlib" "$root/lib"
cp "$1"/{LICENSE,LICENSE.quickjs-regexp,VERSION} "$root/"
cp "$1"/stdlib/stdlib.{vjp,vjsi} "$root/stdlib/"
python3 "$check" "$root"
for file in stdlib/io.vj impl.hpp tutorial.md .env code.zip lib/libsource.so; do
    echo 'private implementation' > "$root/$file"
    if python3 "$check" "$root"; then
        echo "accepted forbidden file $file" >&2
        exit 1
    fi
    rm "$root/$file"
done
ln -s ../LICENSE "$root/lib/libsource.so"
if python3 "$check" "$root"; then
    echo "accepted undeclared link" >&2
    exit 1
fi
