#!/usr/bin/env bash
set -euo pipefail

# Canonical guarded Zig build entrypoint for scripts that need to invoke a
# build directly. The Python owner provides the lock, process group, timeout,
# low-space watermark, priority, and post-build cleanup policy.

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo_root"
if [[ "${1:-}" == "--vj-cache-env-loaded" ]]; then
    shift
else
    exec python3 "$repo_root/scripts/maintenance/vj_build_cache_env.py" "$repo_root/scripts/maintenance/vj_build.sh" "$@"
fi
zig_bin="${ZIG:-zig}"
build_args=(build)
step_args=()
after_step_separator=false
for arg in "$@"; do
    if [[ "$arg" == "--" && "$after_step_separator" == false ]]; then
        after_step_separator=true
        continue
    fi
    if [[ "$after_step_separator" == true ]]; then
        step_args+=("$arg")
    else
        build_args+=("$arg")
    fi
done
if [[ "$(uname -s)" == "Darwin" ]]; then
    tsan_enabled=false
    tsan_runtime_configured=false
    for arg in "$@"; do
        case "$arg" in
            -Dtsan=true|-Dtsan) tsan_enabled=true ;;
            -Dtsan=false) tsan_enabled=false ;;
            -Dtsan_runtime_path=*) tsan_runtime_configured=true ;;
        esac
    done
    if [[ "$tsan_enabled" == true && "$tsan_runtime_configured" == false ]]; then
        tsan_runtime="$(xcrun clang++ -print-file-name=libclang_rt.tsan_osx_dynamic.dylib)"
        if [[ -f "$tsan_runtime" ]]; then
            build_args+=("-Dtsan_runtime_path=$tsan_runtime")
        fi
    fi
fi
if [[ "$after_step_separator" == true ]]; then
    build_args+=(-- "${step_args[@]}")
fi
cache_identity="$(python3 "$repo_root/scripts/maintenance/resolve_vj_build_cache.py" -- "$zig_bin" "${build_args[@]}")"
IFS=$'\t' read -r target_triple target_cache_key local_cache_root global_cache_root local_cache_base global_cache_base temporary_cache_root <<<"$cache_identity"
export ZIG_LOCAL_CACHE_DIR="$local_cache_root"
export ZIG_GLOBAL_CACHE_DIR="$global_cache_root"
export VJ_ZIG_LOCAL_CACHE_BASE_DIR="$local_cache_base"
export VJ_ZIG_GLOBAL_CACHE_BASE_DIR="$global_cache_base"
export VJ_ZIG_CACHE_IDENTITY="$target_cache_key"
export VJ_ZIG_TARGET_TRIPLE="$target_triple"
export VJ_ZIG_CACHE_MODE="${VJ_ZIG_CACHE_MODE:-persistent}"
if [[ -n "$temporary_cache_root" ]]; then
    export VJ_ZIG_CACHE_TEMP_ROOT="$temporary_cache_root"
else
    unset VJ_ZIG_CACHE_TEMP_ROOT
fi
printf 'Target identity: %s\n' "$target_triple"
printf 'Target cache key: %s\n' "$target_cache_key"
printf 'Cache mode: %s\n' "$VJ_ZIG_CACHE_MODE"
printf 'Target local cache: %s\n' "$ZIG_LOCAL_CACHE_DIR"
printf 'Target global cache: %s\n' "$ZIG_GLOBAL_CACHE_DIR"
exec python3 "$repo_root/scripts/lib/maintenance/with_vj_build_lock.py" -- \
    python3 "$repo_root/scripts/build/dependencies/ensure_uwebsockets_output_query.py" -- \
    "$zig_bin" "${build_args[@]}"
