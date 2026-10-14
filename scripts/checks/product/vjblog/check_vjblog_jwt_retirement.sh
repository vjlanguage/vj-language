#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
set -euo pipefail

repo_root="$(cd "$artifact_script_dir/../../../../" && pwd)"
candidate_vj="${VJ_CANDIDATE_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-jwt-retirement.XXXXXX")"
runtime_root="$work_root/runtime"
backup_parent="$work_root/backups"
port="${VJBLOG_JWT_MIGRATION_PORT:-3427}"
base="http://127.0.0.1:$port"
log_file="$work_root/api.log"
api_pid=""

cleanup() {
    if [[ -n "$api_pid" ]]; then
        kill "$api_pid" 2>/dev/null || true
        wait "$api_pid" 2>/dev/null || true
    fi
    rm -rf "$work_root"
}
trap cleanup EXIT INT TERM

if [[ ! -x "$candidate_vj" ]]; then
    echo "candidate VJ binary is not executable: $candidate_vj" >&2
    exit 1
fi

readarray -t jwt_keypair < <(python3 - <<'PY'
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

private_key = Ed25519PrivateKey.generate()
public_key = private_key.public_key()
public = public_key.public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
seed = private_key.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
print(public.hex())
print((seed + public).hex())
PY
)
jwt_public_key="${jwt_keypair[0]}"
jwt_private_key="${jwt_keypair[1]}"

start_api() {
    (
        cd "$repo_root/vjblog"
        VJ_ENV=development VJBLOG_PACKAGE_ROOT="$repo_root/vjblog" VJBLOG_ROOT="$runtime_root" \
            VJBLOG_PORT="$port" \
            VJBLOG_JWT_PUBLIC_KEY_HEX="$jwt_public_key" VJBLOG_JWT_PRIVATE_KEY_HEX="$jwt_private_key" \
            "$candidate_vj" run api.vj
    ) >"$log_file" 2>&1 &
    api_pid=$!
}

run_migration() {
    (
        cd "$repo_root/vjblog"
        VJ_ENV=development VJBLOG_PACKAGE_ROOT="$repo_root/vjblog" VJBLOG_ROOT="$runtime_root" \
            VJBLOG_JWT_PUBLIC_KEY_HEX="$jwt_public_key" VJBLOG_JWT_PRIVATE_KEY_HEX="$jwt_private_key" \
            "$candidate_vj" run migrate.vj
    ) >"$work_root/migrate.log" 2>&1
    rg -F "VJBlog schema ready:" "$work_root/migrate.log"
}

wait_for_health() {
    for _ in $(seq 1 480); do
        if curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 2 "$base/health" >/dev/null 2>&1; then
            return 0
        fi
        sleep 0.25
    done
    cat "$log_file" >&2 || true
    return 1
}

assert_json_field() {
    local body="$1"
    local expression="$2"
    local label="$3"
    local value
    value="$(jq -r "$expression" <<<"$body")"
    if [[ "$value" == "null" || -z "$value" ]]; then
        echo "missing $label in response: $body" >&2
        exit 1
    fi
}

run_migration
start_api
wait_for_health

migration_body="$work_root/migration.json"
migration_code="$(curl --silent --show-error --noproxy '*' -o "$migration_body" -w '%{http_code}' \
    -X POST -H 'Cookie: vjblog_session=legacy' -H 'Content-Type: application/json' \
    "$base/api/auth/migrate-session")"
[[ "$migration_code" == "404" ]] || { cat "$migration_body" >&2; exit 1; }
[[ "$(jq -r '.error' "$migration_body")" == "not_found" ]] || { cat "$migration_body" >&2; exit 1; }

login_json="$(curl --silent --show-error --noproxy '*' -X POST \
    -H 'Content-Type: application/json' -d '{"username":"admin","password":"admin"}' \
    "$base/api/auth/login")"
assert_json_field "$login_json" '.access_token' "login access token"
login_refresh="$(jq -r '.refresh_token' <<<"$login_json")"
refresh_json="$(curl --silent --show-error --noproxy '*' -X POST \
    -H 'Content-Type: application/json' -d "{\"refresh_token\":\"$login_refresh\"}" \
    "$base/api/auth/refresh")"
assert_json_field "$refresh_json" '.access_token' "refreshed access token"
replacement_refresh="$(jq -r '.refresh_token' <<<"$refresh_json")"
logout_json="$(curl --silent --show-error --noproxy '*' -X POST \
    -H 'Content-Type: application/json' -d "{\"refresh_token\":\"$replacement_refresh\"}" \
    "$base/api/auth/logout")"
[[ "$(jq -r '.ok' <<<"$logout_json")" == "true" ]] || { echo "logout failed: $logout_json" >&2; exit 1; }

kill "$api_pid"
wait "$api_pid" 2>/dev/null || true
api_pid=""
backup_output="$(bash "$repo_root/scripts/product/vjblog/vjblog_backup.sh" "$runtime_root" "$backup_parent")"
backup_dir="${backup_output#vjblog_backup=}"
bash "$repo_root/scripts/product/vjblog/vjblog_restore.sh" "$backup_dir" "$runtime_root"

start_api
wait_for_health
restored_login="$(curl --silent --show-error --noproxy '*' -X POST \
    -H 'Content-Type: application/json' -d '{"username":"admin","password":"admin"}' \
    "$base/api/auth/login")"
assert_json_field "$restored_login" '.access_token' "post-restore login access token"
printf 'vjblog_jwt_migration_rehearsal_status=OK\n'
