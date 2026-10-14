#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-immutable-mutation.XXXXXX")"
pack_root="$check_root/pack"
run_root="$check_root/run"
mkdir -p "$pack_root" "$run_root"

binary="$VJ_ARTIFACT_ROOT/bin/vj"
stdlib_path="$repo_root/stdlib"
positive="$repo_root/tests/express/testImmutableMutationMarkers.vj"

positive_env=(
    "VJ_STDLIB_PATH=$stdlib_path"
    "VJ_STDLIB_SEMANTIC_PACK=$pack_root/missing.vjsi"
    "VJ_STDLIB_MODULE_PACK_DIR=$pack_root/missing-pack"
)

VJ_RUN_CACHE_DIR="$run_root/positive-vm" env "${positive_env[@]}" \
    "$binary" run "$positive" >"$check_root/positive-vm.log" 2>"$check_root/positive-vm.stderr"

positive_native="$check_root/positive.native"
VJ_RUN_CACHE_DIR="$run_root/positive-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive" --emit exe --opt 2 -o "$positive_native" \
    >"$check_root/positive-native-build.log" 2>"$check_root/positive-native-build.stderr"
VJ_RUN_CACHE_DIR="$run_root/positive-native-run" env "${positive_env[@]}" \
    "$positive_native" >"$check_root/positive-native.log" 2>"$check_root/positive-native.stderr"

negative_fixtures=(
    "$repo_root/tests/bugs/testConstMutationInvalid.vj|Cannot assign to immutable binding"
    "$repo_root/tests/bugs/testLetMutationInvalid.vj|Cannot assign to immutable binding"
    "$repo_root/tests/bugs/testImmutableFieldMutationInvalid.vj|Cannot assign to immutable binding"
    "$repo_root/tests/misc/testReadonlyStructFieldMutationInvalid.vj|Cannot assign to readonly field"
)

for fixture_spec in "${negative_fixtures[@]}"; do
    fixture="${fixture_spec%%|*}"
    expected="${fixture_spec#*|}"
    name="$(basename "$fixture")"
    native_log="$check_root/$name.native.log"
    native_stderr="$check_root/$name.native.stderr"
    vm_log="$check_root/$name.vm.log"
    vm_stderr="$check_root/$name.vm.stderr"

    if VJ_RUN_CACHE_DIR="$run_root/$name-native" env "${positive_env[@]}" \
        "$binary" build "$fixture" --emit exe --opt 2 -o "$check_root/$name.native" \
        >"$native_log" 2>"$native_stderr"; then
        echo "ERROR: native compiler accepted $name"
        exit 1
    fi
    rg -q "$expected" "$native_log" "$native_stderr"

    if VJ_RUN_CACHE_DIR="$run_root/$name-vm" env "${positive_env[@]}" \
        "$binary" run "$fixture" >"$vm_log" 2>"$vm_stderr"; then
        echo "ERROR: VM compiler accepted $name"
        exit 1
    fi
    rg -q "$expected" "$vm_log" "$vm_stderr"
done

echo "VJ immutable-by-default/mutation markers: VM/native positive and negative PASS"
