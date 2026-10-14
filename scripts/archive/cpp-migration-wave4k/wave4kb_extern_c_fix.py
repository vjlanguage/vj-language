#!/usr/bin/env python3
"""Wrap vj/*.h includes in extern \"C\" for wave4kb VM core .cpp files."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VM = ROOT / "src" / "vm"

FILES = ["stack.cpp", "value.cpp", "shape.cpp", "callframe.cpp"]


def fix_file(path: Path) -> bool:
    text = path.read_text()
    if 'extern "C"' in text:
        return False
    lines = text.splitlines(keepends=True)
    vj_includes: list[str] = []
    first_vj = next(
        (i for i, ln in enumerate(lines) if ln.strip().startswith('#include "vj/')),
        None,
    )
    if first_vj is None:
        return False
    i = first_vj
    while i < len(lines) and lines[i].strip().startswith('#include "vj/'):
        vj_includes.append(lines[i])
        i += 1
    rest_start = i
    prefix = lines[:first_vj]
    suffix = lines[rest_start:]
    wrapped = prefix + ['extern "C" {\n'] + vj_includes + ["}\n", "\n"] + suffix
    path.write_text("".join(wrapped))
    print(f"  fixed: {path.name}")
    return True


def main() -> None:
    for name in FILES:
        path = VM / name
        if path.exists():
            fix_file(path)


if __name__ == "__main__":
    main()
