#!/bin/sh
set -eu

archive="$1"
output="$2"
case "$archive" in
    /*) ;;
    *) archive="$PWD/$archive" ;;
esac
if [ ! -f "$archive" ]; then
    echo "static archive does not exist: $archive" >&2
    exit 1
fi
work="$(mktemp -d "${TMPDIR:-/tmp}/vj-archive.XXXXXX")"
trap 'rm -rf "$work"' EXIT INT TERM

cd "$work"
/usr/bin/ar -x "$archive"
chmod u+rw ./*.o
/usr/bin/ar -rcs "$archive.repacked" ./*.o
mv "$archive.repacked" "$archive"
cp "$archive" "$output"
