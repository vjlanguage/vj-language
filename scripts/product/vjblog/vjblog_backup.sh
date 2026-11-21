#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd -P)"
content_export="$repo_root/vjblog/scripts/content-export.mjs"

if [[ "${1:-}" == "--resume-oss" ]]; then
    if [[ $# -lt 2 || $# -gt 3 || ( $# -eq 3 && "$3" != "--private-acl" ) ]]; then
        echo "Usage: scripts/product/vjblog/vjblog_backup.sh --resume-oss <backup-directory> [--private-acl]" >&2
        exit 2
    fi
    backup_dir="$(cd "$2" && pwd -P)"
    private_acl="${3:-}"
    if [[ ! -s "$backup_dir/oss-content.json" || ! -s "$backup_dir/vjblog.db" || ! -s "$backup_dir/runtime-files.tar" ]]; then
        echo "Backup directory lacks a database, runtime archive, or OSS manifest: $backup_dir" >&2
        exit 1
    fi
    if [[ -e "$backup_dir/oss-backup-id" ]]; then
        echo "OSS backup is already complete: $backup_dir" >&2
        exit 1
    fi
    if [[ "$(sqlite3 -readonly "$backup_dir/vjblog.db" 'PRAGMA integrity_check;')" != "ok" ]]; then
        echo "SQLite integrity check failed for backup resume" >&2
        exit 1
    fi
    if ! tar -tf "$backup_dir/runtime-files.tar" > /dev/null; then
        echo "Could not read the VJ Blog runtime archive: $backup_dir/runtime-files.tar" >&2
        exit 1
    fi
    backup_id="$(printf '%s' "${backup_dir##*/}" | tr '[:upper:]' '[:lower:]')"
    node "$content_export" backup-oss "$backup_dir/oss-content.json" "$backup_id" --resume ${private_acl:+"$private_acl"} > "$backup_dir/oss-backup-report.json" || {
        echo "OSS backup failed. See $backup_dir/oss-backup-report.json" >&2
        exit 1
    }
    printf '%s\n' "$backup_id" > "$backup_dir/oss-backup-id"
    printf 'vjblog_backup=%s\n' "$backup_dir"
    exit
fi

if [[ $# -lt 2 || $# -gt 4 || ( $# -ge 3 && "$3" != "--with-oss" ) || ( $# -eq 4 && "$4" != "--private-acl" ) ]]; then
    echo "Usage: scripts/product/vjblog/vjblog_backup.sh <runtime-root> <backup-directory> [--with-oss [--private-acl]]" >&2
    exit 2
fi

with_oss="${3:-}"
private_acl="${4:-}"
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

if [[ "$with_oss" == "--with-oss" ]]; then
    backup_id="$(printf '%s' "${backup_dir##*/}" | tr '[:upper:]' '[:lower:]')"
    node "$content_export" export-db "$backup_dir/vjblog.db" > "$backup_dir/oss-content.json"
    node "$content_export" backup-oss "$backup_dir/oss-content.json" "$backup_id" ${private_acl:+"$private_acl"} > "$backup_dir/oss-backup-report.json" || {
        echo "OSS backup failed. See $backup_dir/oss-backup-report.json" >&2
        exit 1
    }
    printf '%s\n' "$backup_id" > "$backup_dir/oss-backup-id"
fi

printf 'vjblog_backup=%s\n' "$backup_dir"
