#!/usr/bin/env bash
set -euo pipefail

script_dir=$(cd "$(dirname "$0")" && pwd)
repo_root=$(cd "$script_dir/../../../" && pwd)
extension_root="$repo_root/vscode-vj"

# The TypeScript server is bundled with its canonical standalone formatter.
# A native language server and its runtime libraries remain separate.
rm -f \
  "$extension_root/bin/vjls" \
  "$extension_root/bin/vjfmt" \
  "$extension_root/bin/vjls.exe" \
  "$extension_root/bin/vjfmt.exe" \
  "$extension_root/lib/libvj_core.dylib" \
  "$extension_root/lib/libvj_core.so"
build_log="$(mktemp)"
trap 'rm -f "$build_log"' EXIT
"$repo_root/scripts/maintenance/vj_build.sh" vjfmt -Dllvm=false -Doptimize=ReleaseFast 2>&1 | tee "$build_log"
artifact_root="$(sed -n 's/^Artifact root: //p' "$build_log" | tail -n 1)"
test -n "$artifact_root"
mkdir -p "$extension_root/bin"
case "$artifact_root" in
  /*) ;;
  *) artifact_root="$repo_root/$artifact_root" ;;
esac
install -m 755 "$artifact_root/bin/vjfmt" "$extension_root/bin/vjfmt"
echo "prepared VSIX TypeScript backend with standalone vjfmt"
