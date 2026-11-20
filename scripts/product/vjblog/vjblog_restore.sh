#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: scripts/product/vjblog/vjblog_restore.sh <backup-directory> <runtime-root>" >&2
    exit 2
fi

backup_dir="$(cd "$1" && pwd -P)"
runtime_root="$2"
backup_db="$backup_dir/vjblog.db"
backup_files="$backup_dir/runtime-files.tar"

if [[ ! -f "$backup_db" || ! -f "$backup_files" ]]; then
    echo "backup directory must contain vjblog.db and runtime-files.tar: $backup_dir" >&2
    exit 1
fi
if [[ "$(sqlite3 "$backup_db" 'PRAGMA integrity_check;')" != "ok" ]]; then
    echo "SQLite integrity check failed for restore source" >&2
    exit 1
fi

mkdir -p "$runtime_root/data"
timestamp="$(date -u +%Y%m%dT%H%M%SZ)-$$"
database="$runtime_root/data/vjblog.db"
previous_database="$database.pre-restore-$timestamp"
replacement_database="$database.restore-$timestamp"
cp "$backup_db" "$replacement_database"

if [[ -e "$database" ]]; then
    mv "$database" "$previous_database"
fi
# SQLite discovers sidecars by the database path. Preserve them with the
# previous database so they can only be replayed against that generation.
for suffix in -wal -shm -journal; do
    if [[ -e "$database$suffix" ]]; then
        mv "$database$suffix" "$previous_database$suffix"
    fi
done
if [[ -e "$runtime_root/content" ]]; then
    mv "$runtime_root/content" "$runtime_root/content.pre-restore-$timestamp"
fi
if [[ -e "$runtime_root/media" ]]; then
    mv "$runtime_root/media" "$runtime_root/media.pre-restore-$timestamp"
fi

mv "$replacement_database" "$database"
tar -C "$runtime_root" -xf "$backup_files"

printf 'vjblog_restore_runtime_root=%s\n' "$(cd "$runtime_root" && pwd -P)"
