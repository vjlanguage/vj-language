#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-fs-temp-file-checked-effects.XXXXXX")"
run_root="$check_root/run"
mkdir -p "$run_root"

binary="$VJ_ARTIFACT_ROOT/bin/vj"
positive="$repo_root/tests/misc/testStdFsTempFileCheckedEffectPropagation.vj"
negative="$repo_root/tests/bugs/testAsyncPublicFsTempFileCheckedResourceBlockingCallInvalid.vj"

positive_env=(
    "VJ_STDLIB_PATH=$repo_root/stdlib"
    "VJ_STDLIB_SEMANTIC_PACK=$check_root/missing.vjsi"
    "VJ_STDLIB_MODULE_PACK_DIR=$check_root/missing-pack"
)

VJ_RUN_CACHE_DIR="$run_root/positive-vm" env "${positive_env[@]}" \
    "$binary" run "$positive" >"$check_root/positive-vm.log" \
    2>"$check_root/positive-vm.stderr"

positive_native="$check_root/positive.native"
VJ_RUN_CACHE_DIR="$run_root/positive-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive" --emit exe --opt 2 -o "$positive_native" \
    >"$check_root/positive-native-build.log" \
    2>"$check_root/positive-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env "${positive_env[@]}" \
    "$positive_native" >"$check_root/positive-native.log" \
    2>"$check_root/positive-native.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-vm" env "${positive_env[@]}" \
    "$binary" run "$negative" >"$check_root/negative-vm.log" \
    2>"$check_root/negative-vm.stderr"; then
    echo "ERROR: VM accepted async fs tempFileChecked resource-consuming blocking call"
    exit 1
fi
rg -q "Blocking function cannot be called from an async function" \
    "$check_root/negative-vm.log" "$check_root/negative-vm.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-native-build" env "${positive_env[@]}" \
    "$binary" build "$negative" --emit exe --opt 2 -o "$check_root/negative.native" \
    >"$check_root/negative-native.log" \
    2>"$check_root/negative-native.stderr"; then
    echo "ERROR: native compiler accepted async fs tempFileChecked resource-consuming blocking call"
    exit 1
fi
rg -q "Blocking function cannot be called from an async function" \
    "$check_root/negative-native.log" "$check_root/negative-native.stderr"

echo "VJ std.fs tempFileChecked effect: VM/native positive and resource-consuming blocking negative PASS"
