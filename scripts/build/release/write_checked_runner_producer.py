#!/usr/bin/env python3
"""Embed the paired CLI's checked-program producer identity."""

import hashlib
from pathlib import Path
import struct
import sys


ELF_HEADER = struct.Struct("<16sHHIQQQIHHHHHH")
PROGRAM_HEADER = struct.Struct("<IIQQQQQQ")
PT_LOAD = 1
MACH_HEADER = struct.Struct("<8I")
LOAD_COMMAND = struct.Struct("<2I")
MH_MAGIC_64 = 0xFEEDFACF
LC_UUID = 0x1B


def macho_producer_identity(executable: bytes) -> bytes:
    _, _, _, _, count, size, _, _ = MACH_HEADER.unpack_from(executable)
    end = MACH_HEADER.size + size
    if size <= 4 * 1024 * 1024 and end <= len(executable):
        offset = MACH_HEADER.size
        for _ in range(count):
            if end - offset < LOAD_COMMAND.size:
                break
            command, length = LOAD_COMMAND.unpack_from(executable, offset)
            if length < LOAD_COMMAND.size or length % 4 or length > end - offset:
                break
            if command == LC_UUID and length >= LOAD_COMMAND.size + 16:
                start = offset + LOAD_COMMAND.size
                return hashlib.sha256(b"vj-macho-uuid/v1" + executable[start:start + 16]).digest()
            offset += length
    return hashlib.sha256(executable).digest()


def producer_identity(executable: bytes) -> bytes:
    """Match checked_artifact_producer_identity for supported linked images."""
    if len(executable) >= MACH_HEADER.size and int.from_bytes(executable[:4], "little") == MH_MAGIC_64:
        return macho_producer_identity(executable)
    header = executable[:ELF_HEADER.size]
    if len(header) != ELF_HEADER.size:
        raise ValueError("truncated paired compiler ELF header")
    fields = ELF_HEADER.unpack(header)
    identity, _, machine, _, _, table_offset, _, _, _, record_size, records, *_ = fields
    if (identity[:6] != b"\x7fELF\x02\x01" or machine not in (62, 183)
            or record_size != PROGRAM_HEADER.size or not 0 < records <= 4096):
        raise ValueError("paired compiler must be a Linux amd64 or arm64 ELF64 executable")
    table = executable[table_offset:table_offset + record_size * records]
    if len(table) != record_size * records:
        raise ValueError("truncated paired compiler program header table")

    digest = hashlib.sha256(b"vj-elf-load-image/v1")
    digest.update(header)
    digest.update(table)
    load_found = False
    for segment_type, _, file_offset, _, _, file_size, _, _ in PROGRAM_HEADER.iter_unpack(table):
        if segment_type != PT_LOAD:
            continue
        if file_offset + file_size > len(executable):
            raise ValueError("invalid paired compiler load segment")
        digest.update(memoryview(executable)[file_offset:file_offset + file_size])
        load_found = True
    if not load_found:
        raise ValueError("paired compiler has no loadable segments")
    return digest.digest()


def main() -> None:
    executable, output = map(Path, sys.argv[1:])
    identity = ", ".join(f"0x{byte:02x}" for byte in producer_identity(executable.read_bytes()))
    output.write_text(
        "#pragma once\n#include <array>\n#include <cstdint>\n"
        "const std::array<std::uint8_t, 32>& vj_run_paired_producer() noexcept {\n"
        f"    static constexpr std::array<std::uint8_t, 32> identity{{{identity}}};\n"
        "    return identity;\n}\n",
        encoding="ascii",
    )


if __name__ == "__main__":
    main()
