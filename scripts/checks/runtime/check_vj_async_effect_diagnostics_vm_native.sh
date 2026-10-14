#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-async-effects.XXXXXX")"
run_root="$check_root/run"
mkdir -p "$run_root"

binary="$VJ_ARTIFACT_ROOT/bin/vj"
positive="$repo_root/tests/misc/testAsyncEffectMetadata.vj"
positive_process="$repo_root/tests/misc/testStdProcessEffectPropagation.vj"
positive_time="$repo_root/tests/misc/testStdTimeEffectPropagation.vj"
negative="$repo_root/tests/bugs/testAsyncBlockingCallInvalid.vj"

positive_env=(
    "VJ_STDLIB_PATH=$repo_root/stdlib"
    "VJ_STDLIB_SEMANTIC_PACK=$check_root/missing.vjsi"
    "VJ_STDLIB_MODULE_PACK_DIR=$check_root/missing-pack"
    "VJ_RUN_AUTO_IMAGE=0"
    "VJ_RUN_USE_ADJACENT_ARTIFACT=0"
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

VJ_RUN_CACHE_DIR="$run_root/positive-process-vm" env "${positive_env[@]}" \
    "$binary" run "$positive_process" >"$check_root/positive-process-vm.log" \
    2>"$check_root/positive-process-vm.stderr"

VJ_RUN_CACHE_DIR="$run_root/positive-time-vm" env "${positive_env[@]}" \
    "$binary" run "$positive_time" >"$check_root/positive-time-vm.log" \
    2>"$check_root/positive-time-vm.stderr"

positive_process_native="$check_root/positive-process.native"
VJ_RUN_CACHE_DIR="$run_root/positive-process-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive_process" --emit exe --opt 2 -o "$positive_process_native" \
    >"$check_root/positive-process-native-build.log" \
    2>"$check_root/positive-process-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env "${positive_env[@]}" \
    "$positive_process_native" >"$check_root/positive-process-native.log" \
    2>"$check_root/positive-process-native.stderr"

positive_time_native="$check_root/positive-time.native"
VJ_RUN_CACHE_DIR="$run_root/positive-time-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive_time" --emit exe --opt 2 -o "$positive_time_native" \
    >"$check_root/positive-time-native-build.log" \
    2>"$check_root/positive-time-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env "${positive_env[@]}" \
    "$positive_time_native" >"$check_root/positive-time-native.log" \
    2>"$check_root/positive-time-native.stderr"

negative_public="$repo_root/tests/bugs/testAsyncPublicProcessBlockingCallInvalid.vj"
negative_public_time="$repo_root/tests/bugs/testAsyncPublicTimeBlockingCallInvalid.vj"

for negative_case in "$negative" "$negative_public" "$negative_public_time"; do
    case_name="$(basename "$negative_case" .vj)"
    if VJ_RUN_CACHE_DIR="$run_root/${case_name}-vm" env "${positive_env[@]}" \
        "$binary" run "$negative_case" >"$check_root/${case_name}-vm.log" \
        2>"$check_root/${case_name}-vm.stderr"; then
        echo "ERROR: VM accepted async blocking call in $case_name"
        exit 1
    fi
    rg -q "Blocking function cannot be called from an async function" \
        "$check_root/${case_name}-vm.log" "$check_root/${case_name}-vm.stderr"

    if VJ_RUN_CACHE_DIR="$run_root/${case_name}-native-build" env "${positive_env[@]}" \
        "$binary" build "$negative_case" --emit exe --opt 2 -o "$check_root/${case_name}.native" \
        >"$check_root/${case_name}-native.log" \
        2>"$check_root/${case_name}-native.stderr"; then
        echo "ERROR: native compiler accepted async blocking call in $case_name"
        exit 1
    fi
    rg -q "Blocking function cannot be called from an async function" \
        "$check_root/${case_name}-native.log" "$check_root/${case_name}-native.stderr"
done

echo "VJ async effect diagnostics: VM/native positive and blocking negative PASS"
