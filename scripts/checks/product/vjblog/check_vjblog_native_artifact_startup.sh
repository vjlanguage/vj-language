#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
api_binary="${VJBLOG_API_BINARY:-$repo_root/vjblog/.vjbuild/api}"
migrate_binary="${VJBLOG_MIGRATE_BINARY:-$repo_root/vjblog/.vjbuild/migrate}"
vj_binary="${VJ_BIN:-${VJ_ARTIFACT_ROOT:-}/bin/vj}"
port="${VJBLOG_NATIVE_ARTIFACT_PORT:-39427}"

if [[ ! -f "$api_binary" ]]; then
    echo "VJBlog native API artifact is missing: $api_binary" >&2
    echo "Run: npm --prefix vjblog run build:api" >&2
    exit 1
fi
if [[ ! -f "$migrate_binary" ]]; then
    echo "VJBlog native migration artifact is missing: $migrate_binary" >&2
    echo "Run: npm --prefix vjblog run build:api" >&2
    exit 1
fi
if [[ ! -x "$vj_binary" ]]; then
    echo "VJ runtime binary is missing: $vj_binary" >&2
    exit 1
fi

run_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-native-artifact.XXXXXX")"
api_pid=""
cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$api_pid" ]] && kill -0 "$api_pid" 2>/dev/null; then
        kill -TERM "$api_pid" 2>/dev/null || true
        wait "$api_pid" 2>/dev/null || true
    fi
    rm -rf "$run_root"
}
trap cleanup INT TERM EXIT

runtime_root="$run_root/runtime"
mkdir -p "$runtime_root"

if ! VJ_ENV=development \
    VJBLOG_PACKAGE_ROOT="$repo_root/vjblog" \
    VJBLOG_ROOT="$runtime_root" \
    VJBLOG_JWT_ALLOW_EPHEMERAL=1 \
    "$vj_binary" run "$migrate_binary" >"$run_root/migrate.log" 2>&1; then
    cat "$run_root/migrate.log"
    echo "VJBlog native migration artifact failed; rebuild it with the selected VJ runtime" >&2
    exit 1
fi

VJ_ENV=development \
VJBLOG_PACKAGE_ROOT="$repo_root/vjblog" \
VJBLOG_ROOT="$runtime_root" \
VJBLOG_JWT_ALLOW_EPHEMERAL=1 \
VJBLOG_PORT="$port" \
"$vj_binary" run "$api_binary" >"$run_root/api.log" 2>&1 &
api_pid=$!

ready=false
for _attempt in {1..500}; do
    code="$(curl --silent --show-error --noproxy '*' --connect-timeout 0.05 \
        --max-time 0.2 -o /dev/null -w '%{http_code}' \
        "http://127.0.0.1:$port/health" || true)"
    if [[ "$code" = "200" ]]; then
        ready=true
        break
    fi
    if ! kill -0 "$api_pid" 2>/dev/null; then
        break
    fi
    sleep 0.01
done

if [[ "$ready" != "true" ]]; then
    sed -n '1,200p' "$run_root/api.log"
    echo "VJBlog native artifact did not become ready" >&2
    exit 1
fi

health="$(curl --silent --show-error --noproxy '*' "http://127.0.0.1:$port/health")"
printf '%s\n' "$health" | rg -F '"schema_ready":true' >/dev/null
if rg -n 'Phase 1:|Semantic analysis|Compiling to native|Module bytecode cache' "$run_root/api.log"; then
    echo "native artifact startup unexpectedly entered a compiler phase" >&2
    exit 1
fi

kill -TERM "$api_pid"
set +e
wait "$api_pid"
exit_code=$?
set -e
api_pid=""
if [[ "$exit_code" -ne 0 ]]; then
    sed -n '1,200p' "$run_root/api.log"
    echo "VJBlog native artifact did not exit cleanly after SIGTERM: $exit_code" >&2
    exit 1
fi

printf 'vjblog native artifact startup: PASS (ready, compiler-free, graceful shutdown)\n'
