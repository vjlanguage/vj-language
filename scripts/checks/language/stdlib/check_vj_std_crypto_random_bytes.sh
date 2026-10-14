#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.6: crypto.randomBytes (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.crypto randomBytes (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdCryptoRandomBytes.vj)"
echo "$vm_out" | grep -q "CRYPTO_RANDOM_BYTES_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-crypto-rb.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.crypto randomBytes (native) ==="
"$vj_bin" build tests/misc/testStdCryptoRandomBytes.vj -o "$smoke_root/std_crypto_rb"
native_out="$("$smoke_root/std_crypto_rb")"
echo "$native_out" | grep -q "CRYPTO_RANDOM_BYTES_OK"

echo "VJ std.crypto randomBytes: VM and native evidence passed"
