"""Allowlisted command environment records and authenticated journal redaction.

Historical producers remain immutable evidence. New producers must call
environment_record rather than serialize an inherited process environment.
"""
import hashlib
import json
import os
import re
from pathlib import Path


def environment_record(environment):
    """Record execution selectors only; never record arbitrary inherited values."""
    exact = {'PATH', 'HOME', 'TMPDIR', 'LANG', 'LC_ALL', 'TZ', 'NODE_OPTIONS',
             'NODE_PATH', 'LD_PRELOAD', 'LD_LIBRARY_PATH', 'SDKROOT',
             'MACOSX_DEPLOYMENT_TARGET'}
    forbidden = re.compile(r'TOKEN|SECRET|PASSWORD|CREDENTIAL|AUTH|API_KEY|PRIVATE_KEY', re.I)
    return {key: value for key, value in environment.items()
            if not forbidden.search(key) and
            (key in exact or key.startswith(('VJ', 'BENCHMARK_', 'DYLD_')))}


def redact_journals(repo, paths, private_root):
    """Preserve exact originals privately before substituting safe public JSON.

    Original seals remain unchanged. The replacement manifest bridges their
    original byte identities to the new public records; it is not a new score.
    """
    from cryptography.hazmat.primitives.ciphers.aead import AESGCM
    repo = repo.resolve()
    private_root = private_root.resolve()
    if private_root.is_relative_to(repo):
        raise ValueError('Private custody must be outside the repository')
    def sync_directory(path):
        descriptor = os.open(path, os.O_RDONLY)
        try:
            os.fsync(descriptor)
        finally:
            os.close(descriptor)
    def save_manifest(path, value):
        temporary = path.with_name(path.name + '.pending')
        with temporary.open('x') as stream:
            os.chmod(temporary, 0o600)
            stream.write(json.dumps(value, indent=2) + '\n')
            stream.flush()
            os.fsync(stream.fileno())
        temporary.replace(path)
        sync_directory(path.parent)
    private_root.mkdir(mode=0o700, parents=True, exist_ok=False)
    private_root.chmod(0o700)
    sync_directory(private_root.parent)
    key = AESGCM.generate_key(bit_length=256)
    key_path = private_root / 'key.bin'
    with key_path.open('xb') as stream:
        os.chmod(key_path, 0o600)
        stream.write(key)
        stream.flush()
        os.fsync(stream.fileno())
    cipher = AESGCM(key)
    rows = []
    pending = []
    def sha(data):
        return hashlib.sha256(data).hexdigest()
    def rewrite(value):
        if isinstance(value, dict):
            return {k: environment_record(v) if k == 'environment' and isinstance(v, dict)
                    else rewrite(v) for k, v in value.items()}
        if isinstance(value, list):
            return [rewrite(item) for item in value]
        return value
    for index, path in enumerate(paths):
        path = path.resolve()
        relative = str(path.relative_to(repo.resolve()))
        original = path.read_bytes()
        replacement = (json.dumps(rewrite(json.loads(original)), indent=2) + '\n').encode()
        nonce = os.urandom(12)
        associated = relative.encode()
        encrypted = nonce + cipher.encrypt(nonce, original, associated)
        archive = private_root / (str(index) + '.aesgcm')
        with archive.open('xb') as stream:
            os.chmod(archive, 0o600)
            stream.write(encrypted)
            stream.flush()
            os.fsync(stream.fileno())
        stored = archive.read_bytes()
        if cipher.decrypt(stored[:12], stored[12:], associated) != original:
            raise RuntimeError('Private archive verification failed')
        rows.append(dict(path=relative, originalSha256=sha(original),
                         originalBytes=len(original), publicSha256=sha(replacement),
                         publicBytes=len(replacement), encryptedSha256=sha(stored),
                         encryptedArchive=str(archive), substituted=False))
        pending.append((path, original, replacement))
    manifest = dict(schemaVersion=1, status='verified private originals; public substitutions pending',
                    privateKey=str(key_path), algorithm='AES-256-GCM',
                    associatedData='repository-relative path in UTF-8', records=rows)
    private_manifest = private_root / 'manifest.json'
    save_manifest(private_manifest, manifest)
    for index, (path, original, replacement) in enumerate(pending):
        if path.read_bytes() != original:
            raise RuntimeError('Journal changed during preservation')
        temporary = path.with_name(path.name + '.redaction-pending')
        with temporary.open('xb') as stream:
            stream.write(replacement)
            stream.flush()
            os.fsync(stream.fileno())
        temporary.replace(path)
        sync_directory(path.parent)
        if path.read_bytes() != replacement:
            raise RuntimeError('Public substitution verification failed')
        rows[index]['substituted'] = True
        save_manifest(private_manifest, manifest)
    manifest['status'] = 'complete; authenticated originals retained privately; public journals allowlisted'
    save_manifest(private_manifest, manifest)
    return manifest
