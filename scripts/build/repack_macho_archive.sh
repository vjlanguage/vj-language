#!/bin/sh
set -eu

archive="$1"
work="$(mktemp -d "${TMPDIR:-/tmp}/vj-archive.XXXXXX")"
trap 'rm -rf "$work"' EXIT INT TERM

cd "$work"
/usr/bin/ar -x "$archive"
chmod u+rw ./*.o
/usr/bin/ar -rcs "$archive.repacked" ./*.o
mv "$archive.repacked" "$archive"
