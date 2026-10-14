#!/usr/bin/env python3
"""Wrap vj/*.h includes in extern \"C\" for wave4j codegen .cpp files."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CODEGEN = ROOT / "src" / "codegen"

WAVE4J_FILES = [
    "const_prop.cpp",
    "cse.cpp",
    "algebraic.cpp",
    "loop_opt.cpp",
    "lambda_opt.cpp",
    "escape.cpp",
    "pgo.cpp",
    "opt_pass.cpp",
    "bytecode_serial.cpp",
    "bytecode_verify.cpp",
    "linker.cpp",
    "native_codegen.cpp",
    "native_linker.cpp",
    "native_linker_lld.cpp",
    "linker_diagnostics.cpp",
    "object_file.cpp",
    "object_file_elf.cpp",
    "object_file_macho.cpp",
    "object_file_coff.cpp",
    "backend.cpp",
    "backend_targets.cpp",
    "monomorph.cpp",
]


def fix_file(path: Path) -> bool:
    text = path.read_text()
    if 'extern "C"' in text:
        return False

    lines = text.splitlines(keepends=True)
    vj_includes: list[str] = []
    rest_start = 0
    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.strip()
        if stripped.startswith("#include \"vj/"):
            vj_includes.append(line)
            i += 1
            continue
        if vj_includes and (stripped == "" or stripped.startswith("//") or stripped.startswith("/*") or stripped.startswith("*")):
            i += 1
            continue
        if vj_includes:
            rest_start = i
            break
        i += 1

    if not vj_includes:
        print(f"  skip (no vj includes): {path.name}")
        return False

    prefix = lines[: rest_start - len(vj_includes)] if rest_start else []
    # Recompute prefix: everything before first vj include
    first_vj = next(idx for idx, ln in enumerate(lines) if ln.strip().startswith('#include "vj/'))
    prefix = lines[:first_vj]
    suffix = lines[rest_start:]

    wrapped = prefix + ['extern "C" {\n'] + vj_includes + ["}\n", "\n"] + suffix
    path.write_text("".join(wrapped))
    print(f"  fixed: {path.name}")
    return True


def main() -> None:
    fixed = 0
    for name in WAVE4J_FILES:
        path = CODEGEN / name
        if not path.exists():
            print(f"  missing: {name}")
            continue
        if fix_file(path):
            fixed += 1
    print(f"Done: {fixed} files updated")


if __name__ == "__main__":
    main()
