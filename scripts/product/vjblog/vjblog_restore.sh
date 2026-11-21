#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 2 || $# -gt 4 || ( $# -ge 3 && "$3" != "--with-oss" ) || ( $# -eq 4 && "$4" != "--private-acl" ) ]]; then
    echo "Usage: scripts/product/vjblog/vjblog_restore.sh <backup-directory> <runtime-root> [--with-oss [--private-acl]]" >&2
    exit 2
fi

with_oss="${3:-}"
private_acl="${4:-}"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd -P)"
content_export="$repo_root/vjblog/scripts/content-export.mjs"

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
stage="$(mktemp -d "$runtime_root/.restore-XXXXXX")"
trap 'rm -rf "$stage"' EXIT
cp "$backup_db" "$stage/vjblog.db"
if ! tar -C "$stage" -xf "$backup_files"; then
    echo "Could not extract the VJ Blog runtime archive: $backup_files" >&2
    exit 1
fi

if [[ "$with_oss" == "--with-oss" ]]; then
    if [[ ! -s "$backup_dir/oss-content.json" || ! -s "$backup_dir/oss-backup-id" ]]; then
        echo "Backup has no completed OSS snapshot: $backup_dir" >&2
        exit 1
    fi
    backup_id="$(cat "$backup_dir/oss-backup-id")"
    node "$content_export" restore-oss "$backup_dir/oss-content.json" "$backup_id" ${private_acl:+"$private_acl"}
    node "$content_export" verify-oss "$backup_dir/oss-content.json" "$backup_id" ${private_acl:+"$private_acl"}
fi

timestamp="$(date -u +%Y%m%dT%H%M%SZ)-$$"
database="$runtime_root/data/vjblog.db"
previous_database="$database.pre-restore-$timestamp"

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

mv "$stage/vjblog.db" "$database"
for directory in content media; do
    if [[ -e "$stage/$directory" ]]; then
        mv "$stage/$directory" "$runtime_root/$directory"
    fi
done

printf 'vjblog_restore_runtime_root=%s\n' "$(cd "$runtime_root" && pwd -P)"
