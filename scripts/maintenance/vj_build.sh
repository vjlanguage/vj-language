#!/usr/bin/env bash
set -euo pipefail

# Canonical guarded Zig build entrypoint for scripts that need to invoke a
# build directly. The Python owner provides the lock, process group, timeout,
# low-space watermark, priority, and post-build cleanup policy.

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo_root"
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
exec python3 "$repo_root/scripts/lib/maintenance/with_vj_build_lock.py" -- \
    python3 "$repo_root/scripts/build/dependencies/ensure_uwebsockets_output_query.py" -- \
    "$zig_bin" "${build_args[@]}"
