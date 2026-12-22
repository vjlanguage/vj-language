#!/usr/bin/env python3
"""Verify an extracted Rust VJ archive on its declared target."""

import argparse
import json
import os
from pathlib import Path, PurePosixPath
import platform
import re
import shutil
import struct
import subprocess
import tarfile
import tempfile


BASE = {"bin/vj", "bin/vj-run", "stdlib/stdlib.vjp", "VERSION", "LICENSE",
        "runtime-inventory.json"}
TARGETS = {
    ("Darwin", "arm64"): "aarch64-apple-darwin",
    ("Linux", "aarch64"): "aarch64-unknown-linux-gnu",
    ("Linux", "x86_64"): "x86_64-unknown-linux-gnu",
}


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def unpack(archive, destination, root):
    names = set()
    with tarfile.open(archive, "r:gz") as bundle:
        for member in bundle:
            path = PurePosixPath(member.name)
            require(path.parts and path.parts[0] == root
                    and ".." not in path.parts and not path.is_absolute()
                    and (member.isdir() or member.isfile()), f"Unexpected archive member {member.name}")
            require(path not in names, f"Duplicate archive member {member.name}")
            names.add(path)
            output = destination.joinpath(*path.parts)
            if member.isdir():
                output.mkdir(parents=True, exist_ok=True)
            else:
                output.parent.mkdir(parents=True, exist_ok=True)
                with bundle.extractfile(member) as source, output.open("xb") as file:
                    shutil.copyfileobj(source, file)
                output.chmod(member.mode & 0o755)
    return destination / root


def verify_files(bundle, target, version):
    inventory = json.loads((bundle / "runtime-inventory.json").read_text())
    require(inventory["engine"] == "rust" and inventory["target"] == target, "Wrong inventory target")
    licenses = {
        item for dependency in inventory["dependencies"]
        for item in dependency["licenseFiles"]
    }
    require(all(
        re.fullmatch(r"licenses/[^/]+/(?:LICEN[CS]E|COPYING|NOTICE|UNLICENSE)[^/]*",
                     item, re.IGNORECASE)
        and PurePosixPath(item).suffix.lower() in ("", ".md", ".txt")
        for item in licenses
    ), "Invalid inventory license path")
    files = {p.relative_to(bundle).as_posix() for p in bundle.rglob("*") if p.is_file()}
    expected = BASE | licenses
    require(files == expected == set(inventory["files"]), "Unexpected or missing runtime files")
    directories = {p.relative_to(bundle).as_posix() for p in bundle.rglob("*") if p.is_dir()}
    allowed_directories = {parent.as_posix() for name in expected
                           for parent in PurePosixPath(name).parents if parent.parts}
    require(directories == allowed_directories, "Unexpected runtime directories")
    require((bundle / "VERSION").read_text().strip() == version, "Wrong release version")
    with (bundle / "stdlib/stdlib.vjp").open("rb") as stdlib:
        require(stdlib.read(6) == b"VJRSTD", "Expected compiled Rust standard library")
    for binary in (bundle / "bin/vj", bundle / "bin/vj-run"):
        require(os.access(binary, os.X_OK), f"{binary.name} is not executable")
        with binary.open("rb") as executable:
            header = executable.read(20)
        if target.endswith("-darwin"):
            correct = header[:8] == b"\xcf\xfa\xed\xfe\x0c\0\0\x01"
        else:
            machine = 183 if target.startswith("aarch64") else 62
            correct = header.startswith(b"\x7fELF\x02\x01") and header[18:20] == struct.pack("<H", machine)
        require(correct, f"Wrong binary architecture for {binary.name}")


def smoke(bundle, app, checkout, version, target):
    app.mkdir()
    scratch = app / "tmp"
    scratch.mkdir()
    environment = {
        "PATH": os.defpath, "HOME": str(app), "TMPDIR": str(scratch),
        "XDG_CACHE_HOME": str(app / "cache"),
    }
    (app / "vj.json").write_text(
        '{"manifestVersion":1,"name":"release-smoke","version":"0.1.0",'
        '"entry":"main.vj","exports":{".":"main.vj"}}\n'
    )
    (app / "main.vj").write_text('''import { byteLen, callableName } from "std.string"

func releaseProbe() -> int {
    return 2
}

func main() -> int {
    let probe: any = releaseProbe
    if callableName(probe) != "releaseProbe" || callableName(42) != "<fn>" {
        return 1
    }
    return byteLen("vj") - releaseProbe()
}
''')
    prefix = []
    if platform.system() == "Darwin" and checkout is not None:
        prefix = ["sandbox-exec", "-D", f"CHECKOUT={checkout}", "-p",
                  '(version 1)(allow default)(deny file-read* (subpath (param "CHECKOUT")))']

    def run(binary, *arguments):
        return subprocess.check_output(prefix + [str(bundle / "bin" / binary), *arguments],
                                       cwd=app, env=environment,
                                       text=True, timeout=60)

    for binary in ("vj", "vj-run"):
        require(run(binary, "--version").strip() == f"vjlanguage {version}",
                f"Wrong runtime version from {binary}")
    info = json.loads(run("vj", "build-info"))
    require(info["schema"] == "vj-build-info/v1" and info["version"] == version
            and info["target"] == target and info["engine"] == "rust",
            "Wrong runtime build identity")
    print(json.dumps(info, sort_keys=True))
    run("vj", "run", "--no-env", "main.vj")
    run("vj", "build", "--no-env", "main.vj", "--emit", "program", "-o", "smoke.vjp")
    (app / "main.vj").unlink()
    (app / "vj.json").unlink()
    run("vj-run", "smoke.vjp")
    run("vj", "run", "--no-env", "smoke.vjp")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("target", choices=TARGETS.values())
    parser.add_argument("version")
    parser.add_argument("--checkout", type=Path)
    args = parser.parse_args()
    require(TARGETS.get((platform.system(), platform.machine())) == args.target,
            "Verifier host does not match Rust release target")
    checkout = args.checkout.resolve() if args.checkout is not None else next(
        (root for root in Path(__file__).resolve().parents
         if (root / "engine/rust/Cargo.toml").is_file()), None)
    if args.target.endswith("linux-gnu"):
        libc = os.confstr("CS_GNU_LIBC_VERSION")
        require(libc is not None and libc.startswith("glibc "), "Expected GNU libc verifier host")
        print(f"Verifier libc: {libc}", flush=True)
    else:
        print(f"Verifier macOS: {platform.mac_ver()[0]}", flush=True)
    root = f"vj-rust-{args.version}-{args.target}"
    require(args.archive.name == f"{root}.tar.gz", "Unexpected release archive name")
    with tempfile.TemporaryDirectory(prefix="rust-vj-verify-") as directory:
        work = Path(directory).resolve()
        require(checkout is None or not work.is_relative_to(checkout), "Verification directory is inside the checkout")
        bundle = unpack(args.archive, work, root)
        verify_files(bundle, args.target, args.version)
        smoke(bundle, work / "app", checkout, args.version, args.target)
    print(f"Rust release verified: {args.version} {args.target}")


if __name__ == "__main__":
    main()
