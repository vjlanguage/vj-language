#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: scripts/product/vjblog/vjblog_backup.sh <runtime-root> <backup-directory>" >&2
    exit 2
fi

runtime_root="$(cd "$1" && pwd -P)"
backup_parent="$(mkdir -p "$2" && cd "$2" && pwd -P)"
database="$runtime_root/data/vjblog.db"

if [[ ! -f "$database" ]]; then
    echo "vjblog database does not exist: $database" >&2
    exit 1
fi

timestamp="$(date -u +%Y%m%dT%H%M%SZ)"
backup_dir="$backup_parent/vjblog-$timestamp"
if [[ -e "$backup_dir" ]]; then
    echo "backup destination already exists: $backup_dir" >&2
    exit 1
fi

mkdir -p "$backup_dir"
sqlite3 "$database" ".backup '$backup_dir/vjblog.db'"
if [[ "$(sqlite3 "$backup_dir/vjblog.db" 'PRAGMA integrity_check;')" != "ok" ]]; then
    echo "SQLite integrity check failed for backup" >&2
    exit 1
fi

set --
for directory in content media; do
    if [[ -e "$runtime_root/$directory" ]]; then
        set -- "$@" "$directory"
    fi
done
tar -C "$runtime_root" -cf "$backup_dir/runtime-files.tar" -T /dev/null "$@"
{
    echo "runtime_root=$runtime_root"
    echo "created_at_utc=$timestamp"
    echo "database=vjblog.db"
    echo "runtime_files=runtime-files.tar"
    shasum -a 256 "$backup_dir/vjblog.db" "$backup_dir/runtime-files.tar"
} > "$backup_dir/manifest.txt"

printf 'vjblog_backup=%s\n' "$backup_dir"
