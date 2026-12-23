"""Reject unapproved files in public VJ language distributions."""
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])
repo = Path(__file__).resolve().parents[3]
metadata = {"VERSION": repo / "VERSION", "LICENSE": repo / "LICENSE",
            "LICENSE.quickjs-regexp": repo / "src/vendor/quickjs-regexp/LICENSE"}
packages = {"stdlib/stdlib.vjp": b"VJCP", "stdlib/stdlib.vjsi": b"VJSEMPK1"}
linker = "libexec/vj-linker"
directories = {"bin", "lib", "lib/vj", "stdlib", "libexec", linker, f"{linker}/bin",
               f"{linker}/lib", f"{linker}/sysroot", f"{linker}/sysroot/lib"}
native = re.compile(
    r"bin/vj(?:-run|pm)?|libexec/vj-linker/bin/ld(?:64)?\.lld|"
    r"(?:lib(?:/vj)?|libexec/vj-linker/(?:sysroot/)?lib)/"
    r"(?:lib[\w.+-]+\.(?:a|dylib|so(?:\.\d+)*)|S?crt\w*\.o)"
)
for name, source in metadata.items():
    if (root / name).read_bytes() != source.read_bytes():
        sys.exit(f"Invalid release metadata: {name}")
for name, magic in packages.items():
    with (root / name).open("rb") as stream:
        if stream.read(len(magic)) != magic:
            sys.exit(f"Invalid binary package: {name}")
for path in root.rglob("*"):
    name = path.relative_to(root).as_posix()
    if path.is_symlink():
        if (native.fullmatch(name) and name.startswith(f"{linker}/sysroot/lib/")
                and path.readlink() == Path("libc.so") and path.is_file()):
            continue
    elif path.is_dir() and name in directories:
        continue
    elif path.is_file():
        if name in metadata or name in packages or name in {"MODULES.sha256", "RUNTIME-DEPENDENCIES.txt"}:
            continue
        if native.fullmatch(name):
            with path.open("rb") as stream:
                if stream.read(8).startswith((b"\x7fELF", b"\xcf\xfa\xed\xfe", b"!<arch>\n")):
                    continue
    sys.exit(f"Forbidden release entry: {name}")
