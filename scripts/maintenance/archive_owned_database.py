#!/usr/bin/env python3
"""Authenticate a closed owned fixture database before releasing its plain copy."""
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import os
import stat
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'lib/maintenance'))
from repository_lock import repository_lock

MAX_BYTES = 67108864


def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1048576), b''):
            value.update(block)
    return value.hexdigest()


def archive_database(repository, owned_root, database, output, expected):
    repository = repository.resolve(strict=True)
    with repository_lock(repository):
        evidence = repository / 'docs/plan/evidence'
        if (owned_root.resolve(strict=True) != owned_root or owned_root == evidence or
                not owned_root.is_relative_to(evidence) or database.resolve(strict=True) != database or
                not database.is_relative_to(owned_root) or database.name != 'vjblog.db' or
                output.parent.resolve(strict=True) != output.parent or not output.is_relative_to(owned_root) or
                output.exists() or output.is_symlink()):
            raise ValueError('database archive requires a fresh canonical owned namespace')
        for directory in [database.parent, output.parent]:
            for parent in [directory, *directory.parents]:
                if parent == evidence:
                    break
                if (parent / 'payload-manifest.json').exists():
                    raise ValueError('sealed evidence cannot be retired')
        original = database.stat()
        if not stat.S_ISREG(original.st_mode) or original.st_nlink != 1 or not 0 < original.st_size <= MAX_BYTES:
            raise ValueError('database type,link count or archive budget differs')
        tracked = subprocess.run(['git', 'ls-files', '-z', '--', str(database.relative_to(repository))],
                                 cwd=repository, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if tracked.stdout or any(Path(str(database) + suffix).exists() for suffix in ('-wal', '-shm', '-journal')):
            raise ValueError('tracked database or live SQLite sidecar cannot be retired')
        if digest(database) != expected:
            raise ValueError('database generation changed before archive')
        with output.open('xb') as raw:
            with gzip.GzipFile(filename='', fileobj=raw, mode='wb', mtime=0) as compressed, database.open('rb') as source:
                for block in iter(lambda: source.read(1048576), b''):
                    compressed.write(block)
            raw.flush()
            os.fsync(raw.fileno())
        readback = hashlib.sha256(); expanded = 0
        with gzip.open(output, 'rb') as stream:
            for block in iter(lambda: stream.read(1048576), b''):
                expanded += len(block)
                if expanded > MAX_BYTES:
                    raise ValueError('database readback budget exceeded')
                readback.update(block)
        current = database.stat()
        generation = lambda value: (value.st_dev, value.st_ino, value.st_size, value.st_mtime_ns)
        if (expanded != original.st_size or readback.hexdigest() != expected or digest(database) != expected or
                generation(original) != generation(current) or current.st_nlink != 1 or
                database.resolve(strict=True) != database or
                any(Path(str(database) + suffix).exists() for suffix in ('-wal', '-shm', '-journal'))):
            raise ValueError('database generation or archive readback differs; plain copy retained')
        receipt = {'schema': 'vj.owned-database-archive/v1', 'source': str(database), 'path': str(output),
                   'plainBytes': expanded, 'plainSha256': expected, 'bytes': output.stat().st_size,
                   'sha256': digest(output), 'codec': 'gzip', 'readbackVerified': True}
        def sync_directory(directory):
            descriptor = os.open(directory, os.O_RDONLY)
            try:
                os.fsync(descriptor)
            finally:
                os.close(descriptor)
        sync_directory(output.parent)
        database.unlink()
        sync_directory(database.parent)
        return receipt


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repository', type=Path, required=True)
    parser.add_argument('--owned-root', type=Path, required=True)
    parser.add_argument('--database', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--expected-sha256', required=True)
    args = parser.parse_args()
    print(json.dumps(archive_database(args.repository, args.owned_root, args.database, args.output, args.expected_sha256)))
