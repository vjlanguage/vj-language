#!/usr/bin/env python3
"""Archive and release untracked GA experiment metrics after producers stop."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
METRICS = Path('docs/plan/metrics')


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def untracked(root: Path) -> list[Path]:
    result = subprocess.run(['git', '-C', str(root), 'ls-files', '--others', '-z', '--', str(METRICS)], check=True, stdout=subprocess.PIPE)
    paths = [Path(os.fsdecode(p)) for p in result.stdout.split(b'\0') if p]
    for path in paths:
        full = root / path
        if full.is_symlink() or not full.is_file() or any(p.is_symlink() for p in full.parents if p != root and p.is_relative_to(root)):
            raise ValueError(f'unsafe or non-regular candidate: {path}')
    return sorted(paths)


def snapshot(root: Path, paths: list[Path]) -> list[dict]:
    return [{'path': p.as_posix(), 'bytes': (root / p).stat().st_size, 'sha256': digest(root / p)} for p in paths]


def verify(archive: Path, entries: list[dict]) -> None:
    expected = {entry['path']: entry for entry in entries}
    seen = set()
    with tarfile.open(archive, 'r:gz') as tar:
        for member in tar:
            if not member.isfile() or member.name not in expected or member.name in seen:
                raise ValueError(f'unexpected archive member: {member.name}')
            seen.add(member.name)
            stream = tar.extractfile(member)
            if stream is None:
                raise ValueError(f'unreadable archive member: {member.name}')
            h = hashlib.sha256()
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                h.update(block)
            entry = expected[member.name]
            if member.size != entry['bytes'] or h.hexdigest() != entry['sha256']:
                raise ValueError(f'archive mismatch: {member.name}')
    if seen != set(expected):
        raise ValueError('archive is incomplete')


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive-dir', type=Path, required=True, help='new archive directory outside this repository')
    parser.add_argument('--apply', action='store_true', help='create verified archive and release source files')
    parser.add_argument('--ga-complete', action='store_true', help='attest that GA is complete')
    parser.add_argument('--producers-stopped', action='store_true', help='attest that all metrics producers and consumers have stopped')
    args = parser.parse_args()
    archive_dir = args.archive_dir.expanduser().resolve()
    if archive_dir == ROOT or archive_dir.is_relative_to(ROOT):
        raise ValueError('archive directory must be outside the repository')
    paths = untracked(ROOT)
    entries = snapshot(ROOT, paths)
    print(json.dumps({'dryRun': not args.apply, 'archiveDir': str(archive_dir), 'fileCount': len(entries), 'bytes': sum(e['bytes'] for e in entries), 'files': entries}, indent=2), flush=True)
    if not args.apply or not paths:
        return 0
    if not args.ga_complete or not args.producers_stopped:
        raise ValueError('--apply requires --ga-complete and --producers-stopped')
    archive_dir.mkdir(parents=True, exist_ok=False)
    archive = archive_dir / 'metrics.tar.gz'
    manifest = archive_dir / 'manifest.json'
    with tempfile.NamedTemporaryFile(dir=archive_dir, prefix='.metrics-', delete=False) as tmp:
        temporary = Path(tmp.name)
    try:
        with tarfile.open(temporary, 'w:gz') as tar:
            for path in paths:
                tar.add(ROOT / path, arcname=path.as_posix(), recursive=False)
        verify(temporary, entries)
        if untracked(ROOT) != paths or snapshot(ROOT, paths) != entries:
            raise ValueError('source or Git status changed during archive; nothing released')
        temporary.replace(archive)
        manifest.write_text(json.dumps({'schema': 'vj-ga-metrics-archive/v1', 'createdUnix': time.time(), 'repository': str(ROOT), 'archive': archive.name, 'archiveSha256': digest(archive), 'entries': entries}, indent=2) + '\n')
        verify(archive, entries)
        # Recheck source bytes immediately before removal; producers and Git
        # operations must remain stopped for the entire execution.
        for entry in entries:
            path = Path(entry['path'])
            if snapshot(ROOT, [path]) != [entry]:
                raise ValueError(f'candidate changed before release: {path}; archive retained')
            (ROOT / path).unlink()
        print(json.dumps({'released': len(entries), 'archive': str(archive), 'manifest': str(manifest)}))
    finally:
        temporary.unlink(missing_ok=True)
    return 0


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.CalledProcessError, tarfile.TarError) as exc:
        print(f'cleanup_ga_metrics: {exc}', file=sys.stderr)
        raise SystemExit(2)
