#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-blocking-listener.XXXXXX")"
run_root="$check_root/run"
pack_root="$check_root/pack"
mkdir -p "$run_root" "$pack_root"

cleanup() {
    trap - INT TERM EXIT
    rm -rf "$check_root"
}
trap cleanup INT TERM EXIT

binary="$VJ_ARTIFACT_ROOT/bin/vj"
positive="$repo_root/tests/express/blockingListenerRoutePositive.vj"
negative="$repo_root/tests/express/blockingListenerRouteInvalid.vj"

positive_env=(
    "VJ_STDLIB_PATH=$repo_root/stdlib"
    "VJ_STDLIB_SEMANTIC_PACK=$pack_root/missing.vjsi"
    "VJ_STDLIB_MODULE_PACK_DIR=$pack_root/missing-pack"
)

VJ_RUN_CACHE_DIR="$run_root/positive-vm" env "${positive_env[@]}" \
    "$binary" run "$positive" >"$check_root/positive-vm.log" \
    2>"$check_root/positive-vm.stderr"

VJ_RUN_CACHE_DIR="$run_root/positive-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive" --emit exe --opt 2 -o "$check_root/positive.native" \
    >"$check_root/positive-native-build.log" \
    2>"$check_root/positive-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env "${positive_env[@]}" \
    "$check_root/positive.native" >"$check_root/positive-native.log" \
    2>"$check_root/positive-native.stderr"

for lane in vm native; do
    if [[ "$lane" == vm ]]; then
        if VJ_RUN_CACHE_DIR="$run_root/negative-vm" env "${positive_env[@]}" \
            "$binary" run "$negative" >"$check_root/negative-vm.log" \
            2>"$check_root/negative-vm.stderr"; then
            echo "ERROR: VM accepted a blocking synchronous listener handler" >&2
            exit 1
        fi
        log_files=("$check_root/negative-vm.log" "$check_root/negative-vm.stderr")
    else
        if VJ_RUN_CACHE_DIR="$run_root/negative-native-build" env "${positive_env[@]}" \
            "$binary" build "$negative" --emit exe --opt 2 -o "$check_root/negative.native" \
            >"$check_root/negative-native.log" \
            2>"$check_root/negative-native.stderr"; then
            echo "ERROR: native compiler accepted a blocking synchronous listener handler" >&2
            exit 1
        fi
        log_files=("$check_root/negative-native.log" "$check_root/negative-native.stderr")
    fi
    rg -q "Blocking function cannot be called from a synchronous listener handler" \
        "${log_files[@]}"
done

echo "VJ synchronous listener blocking effect: VM/native positive and negative PASS"
