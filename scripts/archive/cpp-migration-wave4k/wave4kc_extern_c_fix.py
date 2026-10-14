#!/usr/bin/env python3
"""Wrap vj/*.h includes in extern \"C\" for wave4kc VM .cpp files."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VM = ROOT / "src" / "vm"

FILES = [
    "deopt.cpp",
    "osr.cpp",
    "speculation.cpp",
    "jit.cpp",
    "tier_manager.cpp",
    "jit_optimized.cpp",
    "fast_interp.cpp",
    "compile_opt.cpp",
    "vm.cpp",
    "interpreter.cpp",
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
        # also wrap relative includes like "../utils/"
        first_inc = next(
            (i for i, ln in enumerate(lines) if ln.strip().startswith("#include ")),
            None,
        )
        if first_inc is None:
            return False
        i = first_inc
        includes: list[str] = []
        while i < len(lines) and lines[i].strip().startswith("#include"):
            includes.append(lines[i])
            i += 1
        prefix = lines[:first_inc]
        suffix = lines[i:]
        wrapped = prefix + ['extern "C" {\n'] + includes + ["}\n", "\n"] + suffix
        path.write_text("".join(wrapped))
        print(f"  fixed: {path.name}")
        return True
    i = first_vj
    vj_includes: list[str] = []
    while i < len(lines) and (
        lines[i].strip().startswith('#include "vj/')
        or lines[i].strip().startswith('#include "../')
    ):
        vj_includes.append(lines[i])
        i += 1
    prefix = lines[:first_vj]
    suffix = lines[i:]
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
