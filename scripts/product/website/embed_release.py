"""Assemble the website API and static files into a Linux standalone runner."""

import argparse
from pathlib import Path
import struct


def record(name: str, path: Path) -> bytes:
    encoded = name.encode("utf-8")
    content = path.read_bytes()
    return struct.pack("<II", len(encoded), len(content)) + encoded + content


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path)
    parser.add_argument("program", type=Path)
    parser.add_argument("frontend", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    runner = args.runner.read_bytes()
    if runner[:4] != b"\x7fELF" or struct.unpack_from("<H", runner, 18)[0] != 62:
        parser.error("runner must be a Linux x86_64 ELF")
    public = args.frontend / "frontend"
    admin = args.frontend / "admin"
    if not (public / "index.html").is_file() or not (admin / "index.html").is_file():
        parser.error("frontend must contain separate frontend/index.html and admin/index.html entry points")
    resources = []
    for name, directory in (("frontend", public), ("admin", admin)):
        resources.extend(
            (f"web/{name}/" + path.relative_to(directory).as_posix(), path)
            for path in sorted(directory.rglob("*")) if path.is_file()
        )
    payload = bytearray(b"VJBNDL\n\x01" + struct.pack("<II", 1, len(resources)))
    payload.extend(record("serve", args.program))
    for name, path in resources:
        payload.extend(record(name, path))
    if len(payload) > 129 * 1024 * 1024:
        parser.error("website bundle exceeds the standalone runner limit")
    with args.output.open("xb") as stream:
        stream.write(runner)
        stream.write(payload)
        stream.write(b"VJEXE\r\n\x01" + struct.pack("<Q", len(payload)))
    args.output.chmod(0o755)


if __name__ == "__main__":
    main()
