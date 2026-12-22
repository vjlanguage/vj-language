#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
output="${1:-$repo_root/dist/rust}"
case "$output" in
    /*) ;;
    *) output="$PWD/$output" ;;
esac
version="$(tr -d '\r\n' < "$repo_root/VERSION")"
cd "$repo_root/engine/rust"
target="$(rustc -vV | sed -n 's/^host: //p')"
case "$target" in
    aarch64-apple-darwin) export MACOSX_DEPLOYMENT_TARGET=13.3 ;;
    aarch64-unknown-linux-gnu|x86_64-unknown-linux-gnu) ;;
    *) printf 'Unsupported Rust release target: %s\n' "$target" >&2; exit 1 ;;
esac
if [[ "$target" != "${VJ_RUST_RELEASE_TARGET:-$target}" ]]; then
    printf 'Rust toolchain host %s differs from the requested release target %s\n' \
        "$target" "$VJ_RUST_RELEASE_TARGET" >&2
    exit 1
fi
mkdir -p "$output"
output="$(cd "$output" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/rust-vj-release.XXXXXXXX")"
archive_tmp=""
cleanup() {
    rm -rf "$work"
    if [[ -n "$archive_tmp" ]]; then
        rm -f "$archive_tmp"
    fi
}
trap cleanup EXIT
name="vj-rust-$version-$target"
bundle="$work/stage/$name"
mkdir -p "$bundle/"{bin,stdlib,licenses}

export VJ_RUST_DISTRIBUTION=1
# Use Cargo's artifact paths so wrappers and CARGO_TARGET_DIR are supported.
cargo build --locked --release --target "$target" --bin vj --bin vj-run --message-format=json-render-diagnostics |
    python3 -c '
import json, pathlib, shutil, sys
destination = pathlib.Path(sys.argv[1])
copied = set()
for line in sys.stdin:
    message = json.loads(line)
    executable = message.get("executable")
    name = message.get("target", {}).get("name")
    if executable and name in {"vj", "vj-run"}:
        shutil.copy2(executable, destination / name)
        copied.add(name)
if copied != {"vj", "vj-run"}:
    sys.exit("Cargo did not produce both release executables")
' "$bundle/bin"

"$bundle/bin/vj" build-stdlib "$repo_root/engine/vj/rust/std" "$bundle/stdlib/stdlib.vjp"
cp "$repo_root/VERSION" "$repo_root/LICENSE" "$bundle/"
cargo metadata --locked --format-version 1 --filter-platform "$target" |
    python3 "$repo_root/scripts/build/release/rust_release_inventory.py" "$bundle" "$target"

COPYFILE_DISABLE=1 tar -czf "$work/$name.tar.gz" -C "$work/stage" "$name"
python3 "$repo_root/scripts/checks/release/verify_rust_release.py" \
    "$work/$name.tar.gz" "$target" "$version"

archive_tmp="$(mktemp "$output/.$name.XXXXXXXX")"
cat "$work/$name.tar.gz" > "$archive_tmp"
chmod 644 "$archive_tmp"
mv "$archive_tmp" "$output/$name.tar.gz"
printf '%s\n' "$output/$name.tar.gz"
