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
sqlite3 "$runtime_root/data/vjblog.db" <<'SQL'
INSERT INTO media(storage_path, original_name, mime_type, size_bytes)
VALUES ('/media/oss/operations/recovery.png', 'recovery.png', 'image/png', 9);
INSERT INTO media_storage(media_id, provider, object_key)
SELECT id, 'oss', 'operations/recovery.png' FROM media WHERE storage_path='/media/oss/operations/recovery.png';
UPDATE posts SET cover_media_id=(SELECT id FROM media WHERE storage_path='/media/oss/operations/recovery.png'),
    status='scheduled', published_at='2000-01-02 03:04:05'
WHERE slug='hello-vjblog';
UPDATE posts SET status='scheduled', published_at='2999-01-01 00:00:00' WHERE slug='scheduled-example';
SQL

backup_output="$(bash "$repo_root/scripts/product/vjblog/vjblog_backup.sh" "$runtime_root" "$backup_parent")"
backup_dir="${backup_output#vjblog_backup=}"

broken_backup="$work_root/broken-backup"
mkdir "$broken_backup"
cp "$backup_dir/vjblog.db" "$broken_backup/vjblog.db"
printf 'invalid archive' > "$broken_backup/runtime-files.tar"
printf '{}\n' > "$broken_backup/oss-content.json"
if bash "$repo_root/scripts/product/vjblog/vjblog_backup.sh" --resume-oss "$broken_backup"; then
    echo "Backup resume accepted a corrupt runtime archive" >&2
    exit 1
fi
test ! -e "$broken_backup/oss-backup-report.json"
test ! -e "$broken_backup/oss-backup-id"

broken_database_backup="$work_root/broken-database-backup"
mkdir "$broken_database_backup"
cp "$backup_dir/runtime-files.tar" "$broken_database_backup/runtime-files.tar"
printf '{}\n' > "$broken_database_backup/oss-content.json"
printf 'invalid database' > "$broken_database_backup/vjblog.db"
if bash "$repo_root/scripts/product/vjblog/vjblog_backup.sh" --resume-oss "$broken_database_backup"; then
    echo "Backup resume accepted a corrupt database" >&2
    exit 1
fi
test ! -e "$broken_database_backup/oss-backup-report.json"
test ! -e "$broken_database_backup/oss-backup-id"

sqlite3 "$runtime_root/data/vjblog.db" "UPDATE site_settings SET value='current' WHERE key='operations_recovery_probe';"
printf 'current-media' > "$runtime_root/media/uploads/operations-recovery.txt"
if bash "$repo_root/scripts/product/vjblog/vjblog_restore.sh" "$broken_backup" "$runtime_root"; then
    echo "Restore accepted a corrupt runtime archive" >&2
    exit 1
fi
test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT value FROM site_settings WHERE key='operations_recovery_probe';")" = "current"
test "$(cat "$runtime_root/media/uploads/operations-recovery.txt")" = "current-media"

rm -f "$runtime_root/data/vjblog.db" "$runtime_root/media/uploads/operations-recovery.txt"
bash "$repo_root/scripts/product/vjblog/vjblog_restore.sh" "$backup_dir" "$runtime_root"

test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT value FROM site_settings WHERE key='operations_recovery_probe';")" = "preserved"
test "$(cat "$runtime_root/media/uploads/operations-recovery.txt")" = "recovery-media"
test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT media.storage_path || '|' || media_storage.object_key FROM posts JOIN media ON media.id=posts.cover_media_id JOIN media_storage ON media_storage.media_id=media.id WHERE posts.slug='hello-vjblog' AND media_storage.provider='oss';")" = "/media/oss/operations/recovery.png|operations/recovery.png"

VJ_ENV=test VJBLOG_ROOT="$runtime_root" VJBLOG_WORKER_INTERVAL_MS="" "$candidate_vj" run "$repo_root/vjblog/worker.vj"
test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT status || '|' || published_at FROM posts WHERE slug='hello-vjblog';")" = "published|2000-01-02 03:04:05"
test "$(sqlite3 "$runtime_root/data/vjblog.db" "SELECT status FROM posts WHERE slug='scheduled-example';")" = "scheduled"
second_pass="$(VJ_ENV=test VJBLOG_ROOT="$runtime_root" VJBLOG_WORKER_INTERVAL_MS="" "$candidate_vj" run "$repo_root/vjblog/worker.vj")"
case "$second_pass" in
    *'"published_count":0'*) ;;
    *) printf '%s\n' "$second_pass" >&2; exit 1 ;;
esac
printf 'vjblog_recovery_local_media=restored\n'
printf 'vjblog_recovery_oss_reference=restored\n'
printf 'vjblog_recovery_scheduled_publication=verified\n'
printf 'vjblog_operations_recovery_status=OK\n'
