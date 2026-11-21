"""Assemble the Linux VJ Blog standalone program and resource bundle."""

import argparse
from pathlib import Path
import struct


def record(name: str, path: Path) -> bytes:
    encoded = name.encode("utf-8")
    content = path.read_bytes()
    return struct.pack("<II", len(encoded), len(content)) + encoded + content


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    for path in ("runner", "programs", "frontend", "styles", "output"):
        parser.add_argument(path, type=Path)
    args = parser.parse_args()
    runner = args.runner.read_bytes()
    if runner[:4] != b"\x7fELF" or struct.unpack_from("<H", runner, 18)[0] != 62:
        parser.error("runner must be Linux x86_64 ELF")
    programs = [("serve", "api"), ("migrate", "migrate"), ("worker", "worker")]
    resources = [
        ("client/" + path.relative_to(args.frontend).as_posix(), path)
        for path in sorted(args.frontend.rglob("*")) if path.is_file()
    ]
    resources.append(("config/oss-image-styles.json", args.styles))
    payload = bytearray(b"VJBNDL\n\x01" + struct.pack("<II", len(programs), len(resources)))
    for name, entry in programs:
        payload.extend(record(name, args.programs / f"{entry}.vjp"))
    for name, path in resources:
        payload.extend(record(name, path))
    if len(payload) > 129 * 1024 * 1024:
        parser.error("application bundle exceeds the standalone runner limit")
    with args.output.open("xb") as stream:
        stream.write(runner)
        stream.write(payload)
        stream.write(b"VJEXE\r\n\x01" + struct.pack("<Q", len(payload)))
    args.output.chmod(0o755)


if __name__ == "__main__":
    main()
