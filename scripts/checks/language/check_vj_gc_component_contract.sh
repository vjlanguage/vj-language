#!/usr/bin/env bash
set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
artifact_root="$VJ_ARTIFACT_ROOT"
vj_binary="${VJ_BIN:-$artifact_root/bin/vj}"
stdlib_root="$repo_root/engine/stdlib"
fixture="$repo_root/tests/misc/testGcComponentProductContract.vj"

if [[ ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi

check_root="$(mktemp -d "$repo_root/.vj-gc-component-contract.XXXXXX")"
cleanup() { rm -rf "$check_root"; }
trap cleanup EXIT

cat >"$check_root/stdlibEntry.vj" <<'EOF'
import * as gc from "std.gc"
import * as io from "std.io"
import * as string from "std.string"

func main() -> void {
}
EOF

export VJ_STDLIB_PATH="$stdlib_root"
"$vj_binary" build "$check_root/stdlibEntry.vj" --emit program -o "$check_root/stdlib.vjp" \
    >"$check_root/aggregate-build.log"
export VJ_STDLIB_SEMANTIC_PACK="$check_root/stdlib.vjsi"
export VJ_BYTECODE_AGGREGATE_OUTPUT="$check_root/stdlib.vjp"
"$vj_binary" build "$check_root/stdlibEntry.vj" --emit semantic-pack -o "$VJ_STDLIB_SEMANTIC_PACK" \
    >"$check_root/pack.log"

# The interface pack is a static import owner until the checked graph can link
# its aggregate executable owner. Keep that boundary explicit and test it
# without silently falling back to source bodies.
"$vj_binary" check "$fixture" >"$check_root/pack-check.log"

# Keep this focused contract on its own authenticated aggregate. A developer
# artifact root may also contain a package produced for a different module
# closure; selecting it implicitly would test the wrong package boundary.
unset VJ_STDLIB_SEMANTIC_PACK VJ_BYTECODE_AGGREGATE_OUTPUT VJ_STDLIB_BYTECODE_AGGREGATE
export VJ_DISABLE_INSTALLED_PACKAGES=1

"$vj_binary" run "$fixture" >"$check_root/source.log"
"$vj_binary" build "$fixture" --emit program -o "$check_root/gc.vjp" \
    >"$check_root/artifact-build.log"
"$vj_binary" run "$check_root/gc.vjp" >"$check_root/artifact.log"

unset VJ_DISABLE_INSTALLED_PACKAGES

for log in "$check_root/source.log" "$check_root/artifact.log"; do
    for marker in GC_METRIC_INVALID=-1 GC_METRIC_HEAP=0 GC_REPORT_SIZE=446 GC_COMPONENT_PRODUCT_OK; do
        if ! rg -q "$marker" "$log"; then
            cat "$log"
            echo "GC component contract missing marker: $marker" >&2
            exit 1
        fi
    done
done

echo "VJ GC component source/artifact contract: PASS"
