#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../" && pwd)"
candidate_vj="${VJ_CANDIDATE_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-operations.XXXXXX")"
runtime_root="$work_root/runtime"
backup_parent="$work_root/backups"

cleanup() {
    rm -rf "$work_root"
}
trap cleanup EXIT

if [[ ! -x "$candidate_vj" ]]; then
    echo "candidate VJ binary is not executable: $candidate_vj" >&2
    exit 1
fi

VJ_ENV=test VJBLOG_ROOT="$runtime_root" "$candidate_vj" run "$repo_root/vjblog/migrate.vj"
VJ_ENV=test VJBLOG_ROOT="$runtime_root" "$candidate_vj" run "$repo_root/vjblog/api.vj"
sqlite3 "$runtime_root/data/vjblog.db" "INSERT OR REPLACE INTO site_settings (key, value) VALUES ('operations_recovery_probe', 'preserved');"
printf 'recovery-media' > "$runtime_root/media/uploads/operations-recovery.txt"

backup_output="$(bash "$repo_root/scripts/product/vjblog/vjblog_backup.sh" "$runtime_root" "$backup_parent")"
backup_dir="${backup_output#vjblog_backup=}"

rm -f "$runtime_root/data/vjblog.db" "$runtime_root/media/uploads/operations-recovery.txt"
bash "$repo_root/scripts/product/vjblog/vjblog_restore.sh" "$backup_dir" "$runtime_root"

test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT value FROM site_settings WHERE key='operations_recovery_probe';")" = "preserved"
test "$(cat "$runtime_root/media/uploads/operations-recovery.txt")" = "recovery-media"
printf 'vjblog_operations_recovery_status=OK\n'
