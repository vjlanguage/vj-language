#!/usr/bin/env python3
"""Wrap vj/*.h includes in extern \"C\" for wave4kh runtime .cpp files."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / "src" / "runtime"

FILES = [
    "lazy_init.cpp",
    "cache_opt.cpp",
    "mem_compact.cpp",
    "obj_size.cpp",
    "types.cpp",
    "vj_native_runtime.cpp",
]


def fix_file(path: Path) -> bool:
    text = path.read_text()
    if 'extern "C"' in text:
        return False
    lines = text.splitlines(keepends=True)
    first_vj = next(
        (i for i, ln in enumerate(lines) if ln.strip().startswith('#include "vj/')),
        None,
    )
    if first_vj is None:
        first_vj = next(
            (i for i, ln in enumerate(lines) if ln.strip().startswith('#include "vj_native_runtime.h"')),
            None,
        )
    if first_vj is None:
        return False
    i = first_vj
    vj_includes: list[str] = []
    sys_includes: list[str] = []
    while i < len(lines) and lines[i].strip().startswith("#include"):
        if 'vj/' in lines[i] or 'vj_native_runtime.h' in lines[i]:
            vj_includes.append(lines[i])
        else:
            sys_includes.append(lines[i])
        i += 1
    prefix = lines[:first_vj]
    suffix = lines[i:]
    wrapped = (
        prefix
        + (['extern "C" {\n'] + vj_includes + ["}\n", "\n"] if vj_includes else [])
        + sys_includes
        + (["\n"] if sys_includes else [])
        + suffix
    )
    path.write_text("".join(wrapped))
    print(f"  fixed: {path.name}")
    return True


def main() -> None:
    for name in FILES:
        path = RT / name
        if path.exists():
            fix_file(path)


if __name__ == "__main__":
    main()
