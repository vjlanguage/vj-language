"""Authenticate lossless source capsules without granting runtime admission."""
from __future__ import annotations

import ctypes
import ctypes.util
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile
import zlib
from typing import Any

MAX_JSON = 2 * 1024 * 1024
MAX_MEMBER = 128 * 1024 * 1024
MAX_EXPANDED = 1024 * 1024 * 1024
MAX_PAYLOAD = 16 * 1024 * 1024
MAX_ENTRIES = 10000


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _pairs(rows: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in rows:
        require(key not in result, 'Duplicate capsule JSON key')
        result[key] = value
    return result


def decode(data: bytes) -> Any:
    require(len(data) <= MAX_JSON, 'Capsule JSON exceeds budget')
    def invalid(value: str) -> None:
        raise ValueError('Nonfinite capsule JSON value: ' + value)
    return json.loads(data, object_pairs_hook=_pairs, parse_constant=invalid)


def inventory(value: Any) -> dict[str, str]:
    require(isinstance(value, dict) and 0 < len(value) <= MAX_ENTRIES, 'Invalid capsule inventory')
    for name, digest in value.items():
        require(isinstance(name, str) and name.startswith('/') and not name.startswith('//') and
                str(PurePosixPath(name)) == name and len(PurePosixPath(name).parts) > 1 and
                all(part not in ('.', '..') for part in PurePosixPath(name).parts), 'Noncanonical source path')
        require(isinstance(digest, str) and re.fullmatch('[0-9a-f]{64}', digest) is not None,
                'Invalid source digest')
    return value


def generation(status: os.stat_result) -> tuple[int, ...]:
    return (status.st_dev, status.st_ino, status.st_size, status.st_mtime_ns, status.st_ctime_ns)


def regular(path: Path) -> None:
    require(path.is_absolute() and not path.is_symlink() and path.resolve(strict=True) == path and
            path.is_file(), 'Noncanonical capsule dependency')


def read_file(path: Path, limit: int) -> bytes:
    regular(path)
    with path.open('rb') as stream:
        before = os.fstat(stream.fileno())
        require(before.st_size <= limit, 'File exceeds byte budget')
        data = stream.read(limit + 1)
        require(len(data) <= limit and generation(before) == generation(os.fstat(stream.fileno())) ==
                generation(path.stat()), 'File generation changed')
    return data


def read_reference(reference: dict[str, Any], limit: int) -> bytes:
    require(isinstance(reference, dict) and set(reference) == {'path', 'sha256', 'bytes'}, 'Invalid byte reference')
    require(type(reference['bytes']) is int and 0 <= reference['bytes'] <= limit, 'Reference size exceeds budget')
    data = read_file(Path(reference['path']), limit)
    require(len(data) == reference['bytes'] and sha(data) == reference['sha256'], 'Reference bytes changed')
    return data


def gzip_frame(encoded: bytes, limit: int) -> bytes:
    decoder = zlib.decompressobj(31)
    result = decoder.decompress(encoded, limit + 1)
    require(len(result) <= limit and decoder.eof and not decoder.unused_data and
            not decoder.unconsumed_tail, 'Invalid, oversized or concatenated gzip frame')
    return result


class BoundedTarInfo(tarfile.TarInfo):
    @classmethod
    def frombuf(cls, buf, encoding, errors):
        member = super().frombuf(buf, encoding, errors)
        require(member.type in (tarfile.REGTYPE, tarfile.AREGTYPE, tarfile.XHDTYPE, tarfile.XGLTYPE),
                'Unsupported base tar member type')
        limit = 8192 if member.type in (tarfile.XHDTYPE, tarfile.XGLTYPE) else MAX_MEMBER
        require(0 <= member.size <= limit, 'Tar member metadata or data exceeds budget')
        return member


def read_base(base: dict[str, Any], wanted: set[str]) -> tuple[dict[str, str], dict[str, bytes], dict[str, int]]:
    """Verify every old member while retaining only requested dictionaries."""
    require(isinstance(base, dict) and set(base) == {'archive', 'inventory'}, 'Invalid base descriptor')
    expected = inventory(decode(read_reference(base['inventory'], MAX_JSON)))
    require(wanted <= set(expected), 'Requested dictionary is absent')
    expanded = gzip_frame(read_reference(base['archive'], MAX_MEMBER), MAX_EXPANDED)
    require(len(expanded) % 512 == 0, 'Misaligned tar bytes')
    selected: dict[str, bytes] = {}
    sizes: dict[str, int] = {}
    with tarfile.open(fileobj=io.BytesIO(expanded), mode='r:', tarinfo=BoundedTarInfo) as archive:
        for member in archive:
            name = '/' + member.name
            require(member.isfile() and name in expected and name not in sizes and
                    member.name == name.lstrip('/') and 0 <= member.size <= MAX_MEMBER,
                    'Invalid, duplicate or unexpected base member')
            source = archive.extractfile(member)
            require(source is not None, 'Missing archive member bytes')
            digest = hashlib.sha256()
            data = bytearray()
            count = 0
            while chunk := source.read(1024 * 1024):
                count += len(chunk)
                digest.update(chunk)
                if name in wanted:
                    data.extend(chunk)
            require(count == member.size and digest.hexdigest() == expected[name], 'Base member bytes differ')
            sizes[name] = count
            if name in wanted:
                selected[name] = bytes(data)
        cursor = archive.fileobj.tell()
        tail = expanded[cursor:]
        require(cursor >= 512 and expanded[cursor - 512:cursor] == bytes(512) and
                512 <= len(tail) <= 1024 * 1024 and not any(tail), 'Invalid tar end marker or tail')
    require(set(sizes) == set(expected), 'Base member population differs')
    return expected, selected, sizes


class Zstd:
    """Bounded single-frame decoding using the stable dictionary API."""

    def __init__(self, library: str | None = None):
        name = library or ctypes.util.find_library('zstd')
        require(bool(name), 'Zstandard decoder is unavailable')
        self.lib = ctypes.CDLL(name)
        signatures = {
            'ZSTD_createDCtx': (ctypes.c_void_p, []),
            'ZSTD_freeDCtx': (ctypes.c_size_t, [ctypes.c_void_p]),
            'ZSTD_isError': (ctypes.c_uint, [ctypes.c_size_t]),
            'ZSTD_getFrameContentSize': (ctypes.c_ulonglong, [ctypes.c_void_p, ctypes.c_size_t]),
            'ZSTD_findFrameCompressedSize': (ctypes.c_size_t, [ctypes.c_void_p, ctypes.c_size_t]),
            'ZSTD_decompress_usingDict': (ctypes.c_size_t, [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                                       ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]),
            'ZSTD_versionNumber': (ctypes.c_uint, []),
        }
        for function, (result, arguments) in signatures.items():
            method = getattr(self.lib, function)
            method.restype, method.argtypes = result, arguments

    def decompress(self, encoded: bytes, dictionary: bytes, size: int) -> bytes:
        require(type(size) is int and 0 <= size <= MAX_MEMBER and len(dictionary) <= MAX_MEMBER and
                len(encoded) <= MAX_PAYLOAD, 'Codec buffer exceeds budget')
        require(self.lib.ZSTD_getFrameContentSize(encoded, len(encoded)) == size and
                self.lib.ZSTD_findFrameCompressedSize(encoded, len(encoded)) == len(encoded),
                'Unexpected frame size or trailing frames')
        output = ctypes.create_string_buffer(size)
        context = self.lib.ZSTD_createDCtx()
        require(bool(context), 'Cannot allocate decoder context')
        try:
            count = self.lib.ZSTD_decompress_usingDict(context, output, size, encoded, len(encoded),
                                                      dictionary, len(dictionary))
            require(not self.lib.ZSTD_isError(count) and count == size, 'Zstandard dictionary decoding failed')
            return output.raw
        finally:
            self.lib.ZSTD_freeDCtx(context)


def verify(path: Path, expected: dict[str, str], library: str | None = None) -> dict[str, Any]:
    """Verify full reconstructed identity; this does not admit application execution."""
    regular(path)
    initial_descriptor = generation(path.stat())
    data = read_file(path, MAX_JSON)
    require(generation(path.stat()) == initial_descriptor, 'Capsule descriptor generation changed')
    capsule = decode(data)
    require(set(capsule) == {'schema', 'base', 'identities', 'overlays'} and
            capsule['schema'] == 'vj.input-capsule/v1', 'Unsupported capsule descriptor')
    current = inventory(capsule['identities'])
    require(current == inventory(expected), 'Current complete identity inventory differs')
    overlays = capsule['overlays']
    require(isinstance(overlays, dict), 'Invalid overlay map')
    dependencies = [capsule['base']['archive'], capsule['base']['inventory']] + [row['payload'] for row in overlays.values()]
    initial_generations = {str(path): initial_descriptor}
    for reference in dependencies:
        dependency = Path(reference['path'])
        regular(dependency)
        initial_generations[str(dependency)] = generation(dependency.stat())
    old = inventory(decode(read_reference(capsule['base']['inventory'], MAX_JSON)))
    differences = {name for name, digest in current.items() if old.get(name) != digest}
    require(set(overlays) == differences, 'Overlay population differs')
    wanted = {name for name, row in overlays.items() if row.get('encoding') == 'zstd-reference'}
    _, dictionaries, sizes = read_base(capsule['base'], wanted)
    decoded_bytes = sum(sizes[name] for name in current if name not in differences)
    codec = None
    for name, row in overlays.items():
        require(set(row) == {'encoding', 'payload', 'decodedBytes', 'sha256'} and
                row['sha256'] == current[name] and type(row['decodedBytes']) is int and
                0 <= row['decodedBytes'] <= MAX_MEMBER, 'Invalid overlay identity')
        payload_path = Path(row['payload']['path'])
        require(payload_path.resolve(strict=True).is_relative_to(path.parent), 'Overlay escaped capsule owner')
        encoded = read_reference(row['payload'], MAX_PAYLOAD)
        if row['encoding'] == 'gzip':
            result = gzip_frame(encoded, row['decodedBytes'])
            require(len(result) == row['decodedBytes'], 'Unexpected gzip overlay size')
        elif row['encoding'] == 'zstd-reference':
            codec = codec or Zstd(library)
            result = codec.decompress(encoded, dictionaries[name], row['decodedBytes'])
        else:
            raise ValueError('Unsupported overlay codec')
        require(sha(result) == current[name], 'Reconstructed current bytes differ')
        decoded_bytes += len(result)
        require(decoded_bytes <= MAX_EXPANDED, 'Current expanded bytes exceed budget')
    for reference in dependencies:
        read_reference(reference, MAX_MEMBER if reference is capsule['base']['archive'] else MAX_PAYLOAD)
    require(read_file(path, MAX_JSON) == data and
            all(generation(Path(name).stat()) == stamp for name, stamp in initial_generations.items()),
            'Capsule descriptor or dependency generation changed')
    return {'schema': capsule['schema'], 'entries': len(current), 'overlays': len(overlays),
            'expandedBytes': decoded_bytes, 'producerAdmission': False,
            'zstdVersion': codec.lib.ZSTD_versionNumber() if codec else None}
