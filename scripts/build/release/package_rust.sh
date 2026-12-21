#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
output="${1:-$repo_root/dist/rust}"
mkdir -p "$output"
output="$(cd "$output" && pwd)"
work="$(mktemp -d /tmp/vj-rust-release.XXXXXXXX)"
archive_tmp=""
cleanup() {
    rm -rf "$work"
    if [[ -n "$archive_tmp" ]]; then
        rm -f "$archive_tmp"
    fi
}
trap cleanup EXIT
version="$(tr -d '\r\n' < "$repo_root/VERSION")"
cd "$repo_root/engine/rust"
target="$(rustc -vV | sed -n 's/^host: //p')"
name="vj-rust-$version-$target"
bundle="$work/stage/$name"
mkdir -p "$bundle/"{bin,stdlib,licenses}

export VJ_RUST_DISTRIBUTION=1
# Use Cargo's artifact paths so wrappers and CARGO_TARGET_DIR are supported.
cargo build --locked --release --bin vj --bin vj-run --message-format=json-render-diagnostics |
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
mkdir "$work/extracted" "$work/app"
tar -xzf "$work/$name.tar.gz" -C "$work/extracted"
bin="$work/extracted/$name/bin"
cd "$work/app"
export HOME="$work/app"
cat > vj.json <<'MANIFEST'
{"manifestVersion":1,"name":"release-smoke","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}
MANIFEST
cat > main.vj <<'SOURCE'
import { byteLen, callableName } from "std.string"

func releaseProbe() -> int {
    return 2
}

func main() -> int {
    let probe: any = releaseProbe
    if callableName(probe) != "releaseProbe" || callableName(42) != "<fn>" {
        return 1
    }
    return byteLen("vj") - releaseProbe()
}
SOURCE
run_extracted() {
    if [[ "$target" == *-apple-darwin ]]; then
        sandbox-exec -D "CHECKOUT=$repo_root" -p             '(version 1)(allow default)(deny file-read* (subpath (param "CHECKOUT")))' "$@"
    else
        "$@"
    fi
}
run_extracted "$bin/vj" build-info
run_extracted "$bin/vj" run --no-env main.vj
run_extracted "$bin/vj" build --no-env main.vj --emit program -o smoke.vjp
rm main.vj vj.json
run_extracted "$bin/vj-run" smoke.vjp
run_extracted "$bin/vj" run --no-env smoke.vjp

archive_tmp="$(mktemp "$output/.$name.XXXXXXXX")"
cat "$work/$name.tar.gz" > "$archive_tmp"
chmod 644 "$archive_tmp"
mv "$archive_tmp" "$output/$name.tar.gz"
printf '%s\n' "$output/$name.tar.gz"
