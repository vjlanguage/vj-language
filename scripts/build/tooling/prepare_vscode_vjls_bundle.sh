#!/usr/bin/env bash
set -euo pipefail

script_dir=$(cd "$(dirname "$0")" && pwd)
repo_root=$(cd "$script_dir/../../../" && pwd)
extension_root="$repo_root/vscode-vj"

# The maintained TypeScript language server is the only bundled backend. A
# native vjls is a separately built, user-selected executable and must never
# leak into the VSIX through a stale build directory.
rm -f \
  "$extension_root/bin/vjls" \
  "$extension_root/bin/vjfmt" \
  "$extension_root/bin/vjls.exe" \
  "$extension_root/bin/vjfmt.exe" \
  "$extension_root/lib/libvj_core.dylib" \
  "$extension_root/lib/libvj_core.so"
echo "prepared VSIX TypeScript backend; native runtime omitted"
