#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
cd "$repo_root"

package_root="${VJBLOG_PACKAGE_ROOT:-$repo_root/vjblog}"
api_binary="${VJBLOG_API_BINARY:-$package_root/.vjbuild/api}"
migration_binary="${VJBLOG_MIGRATE_BINARY:-$(dirname "$api_binary")/migrate}"
vj_binary="${VJ_BIN:-${VJ_ARTIFACT_ROOT:-}/bin/vj}"
if [[ -z "${VJ_BIN:-}" && -z "${VJ_ARTIFACT_ROOT:-}" ]]; then
    if [[ -x "$package_root/runtime/bin/vj" ]]; then
        vj_binary="$package_root/runtime/bin/vj"
    else
        export VJ_ARTIFACT_ROOT="$(bash "$repo_root/scripts/lib/artifacts/resolve_root.sh")"
        vj_binary="$VJ_ARTIFACT_ROOT/bin/vj"
    fi
fi
if [[ "${1:-}" == "--build" ]]; then
    VJ_BIN="$vj_binary" VJBLOG_API_BINARY="$api_binary" VJBLOG_MIGRATE_BINARY="$migration_binary" \
        npm --prefix "$package_root" run build:api
fi
if [[ ! -f "$api_binary" || ! -f "$migration_binary" ]]; then
    echo "VJBlog native artifacts are missing." >&2
    echo "Build them once with: npm --prefix vjblog run build:api" >&2
    exit 2
fi
if [[ ! -x "$vj_binary" ]]; then
    echo "VJ runtime binary is missing: $vj_binary" >&2
    exit 2
fi

VJBLOG_API_BINARY="$api_binary" VJBLOG_MIGRATE_BINARY="$migration_binary" \
    VJBLOG_ARTIFACT_MANIFEST="${VJBLOG_ARTIFACT_MANIFEST:-$(dirname "$api_binary")/artifact-manifest.json}" \
    node "$package_root/scripts/artifact-manifest.mjs"

export VJ_ENV="${VJ_ENV:-development}"
export VJBLOG_ROOT="${VJBLOG_ROOT:-$repo_root/.tmp/vjblog-dev}"
mkdir -p "$VJBLOG_ROOT"
VJBLOG_ROOT="$(cd "$VJBLOG_ROOT" && pwd)"
export VJBLOG_PACKAGE_ROOT="$package_root"
export VJBLOG_HOST="${VJBLOG_HOST:-127.0.0.1}"
export VJBLOG_PORT="${VJBLOG_PORT:-3101}"
client_port="${VJBLOG_CLIENT_PORT:-5173}"
api_url="${VJBLOG_API_URL:-http://127.0.0.1:${VJBLOG_PORT}}"
startup_timeout="${VJBLOG_STARTUP_TIMEOUT_SECONDS:-30}"
health_poll_seconds="${VJBLOG_HEALTH_POLL_SECONDS:-0.05}"

api_pid=""
frontend_pid=""
worker_pid=""
oss_pid=""
cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$frontend_pid" ]] && kill -0 "$frontend_pid" 2>/dev/null; then
        kill "$frontend_pid" 2>/dev/null || true
    fi
    if [[ -n "$api_pid" ]] && kill -0 "$api_pid" 2>/dev/null; then
        kill "$api_pid" 2>/dev/null || true
    fi
    if [[ -n "$worker_pid" ]]; then
        kill "$worker_pid" 2>/dev/null || true
        wait "$worker_pid" 2>/dev/null || true
    fi
    if [[ -n "$oss_pid" ]]; then
        kill "$oss_pid" 2>/dev/null || true
        wait "$oss_pid" 2>/dev/null || true
    fi
    wait "$frontend_pid" 2>/dev/null || true
    wait "$api_pid" 2>/dev/null || true
}
shutdown() {
    cleanup
    exit 0
}
trap shutdown INT TERM
trap cleanup EXIT

echo "VJBlog native API: $api_url"
echo "VJBlog React client: http://localhost:$client_port"
echo "VJBlog API artifact: $api_binary"

if [[ "${1:-}" == "--build" || ! -f "$VJBLOG_ROOT/data/vjblog.db" ]]; then
    echo "Preparing the VJBlog schema"
    "$vj_binary" run "$migration_binary"
fi

if node "$package_root/scripts/oss-media-worker.mjs" --configured; then
    node "$package_root/scripts/oss-media-worker.mjs" &
    oss_pid=$!
elif [[ "$?" != "1" ]]; then
    exit 1
fi

start_api() {
    "$vj_binary" run "$api_binary" -- "$@" &
    api_pid=$!
}

start_api

api_ready="false"
startup_deadline=$((SECONDS + startup_timeout))
while (( SECONDS < startup_deadline )); do
    health_code="$(curl --silent --show-error --noproxy '*' --connect-timeout 0.1 --max-time 0.2 \
        -o /dev/null -w '%{http_code}' "$api_url/health" 2>/dev/null || true)"
    if [[ "$health_code" = "200" ]]; then
        api_ready="true"
        break
    fi
    if ! kill -0 "$api_pid" 2>/dev/null; then
        echo "VJBlog native API exited before readiness." >&2
        wait "$api_pid" || true
        exit 1
    fi
    sleep "$health_poll_seconds"
done

if [[ "$api_ready" != "true" ]]; then
    echo "VJBlog native API did not become ready within ${startup_timeout}s." >&2
    exit 1
fi

echo "VJBlog native API is ready; starting React Vite."
(
    cd "$VJBLOG_PACKAGE_ROOT/client"
    VJBLOG_API_URL="$api_url" exec node node_modules/vite/bin/vite.js --host 127.0.0.1 --port "$client_port" --strictPort
) &
frontend_pid=$!

if [[ "${1:-}" == "--build" ]]; then
    VJBLOG_WORKER_INTERVAL_MS="${VJBLOG_WORKER_INTERVAL_MS:-5000}" \
        "$vj_binary" run "$package_root/worker.vj" &
    worker_pid=$!
fi

while kill -0 "$api_pid" 2>/dev/null && kill -0 "$frontend_pid" 2>/dev/null &&
    { [[ -z "$oss_pid" ]] || kill -0 "$oss_pid" 2>/dev/null; } &&
    { [[ -z "$worker_pid" ]] || kill -0 "$worker_pid" 2>/dev/null; }; do
    sleep 1
done

echo "A VJBlog development process exited; stopping the remaining processes."
exit 1
