#!/usr/bin/env python3
"""Build the standard-library checked execution package for a native install.

The package is produced by the exact installed compiler image that consumes
it.  This keeps the executable identity and package identity aligned and
prevents ordinary ``vj run`` from rebuilding the standard library graph.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile


def public_modules(stdlib_root: Path, manifest: Path | None = None) -> tuple[str, ...]:
    """Use the release content contract as the sole public-module inventory."""
    manifest = manifest or Path(__file__).with_name("stage_manifest.sh")
    environment = {key: value for key, value in os.environ.items()
                   if key not in {"BASH_ENV", "ENV"}}
    result = subprocess.run(
        ["bash", "--noprofile", "--norc", "-c",
         'set -eu; source "$1"; printf "%s\\n" "${release_public_stdlib_files[@]}"',
         "stdlib-manifest", str(manifest.resolve(strict=True))],
        env=environment, check=True, capture_output=True, text=True,
    )
    modules: list[str] = []
    for entry in result.stdout.splitlines():
        match = re.fullmatch(r"std/([A-Za-z][A-Za-z0-9]*)\.vj", entry)
        if not match or match[1] in modules:
            raise ValueError("invalid or duplicate public standard-library entry: " + entry)
        source = stdlib_root / (match[1] + ".vj")
        if not source.is_file() or source.resolve().parent != stdlib_root.resolve():
            raise ValueError("missing or external public standard-library source: " + entry)
        modules.append(match[1])
    if not modules:
        raise ValueError("empty public standard-library inventory")
    return tuple(modules)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--stdlib-root", type=Path, required=True)
    parser.add_argument("--output-root", type=Path, required=True)
    args = parser.parse_args()

    binary = args.binary.resolve(strict=True)
    stdlib_root = args.stdlib_root.resolve(strict=True)
    output_root = args.output_root.resolve()
    if not binary.is_file() or not os.access(binary, os.X_OK):
        raise SystemExit("standard-library package producer is not executable")
    if not stdlib_root.is_dir():
        raise SystemExit("standard-library source root is missing")
    modules = public_modules(stdlib_root)
    output_dir = output_root / "stdlib"
    output_dir.mkdir(parents=True, exist_ok=True)
    # Do not let a package from a previous executable become an input while
    # the replacement package is being produced.
    for stale in (output_dir / "stdlib.vjp", output_dir / "stdlib.vjsi"):
        if stale.exists() or stale.is_symlink():
            stale.unlink()

    # Keep the generated entry inside the installed product root. The module
    # resolver treats the entry's containing tree as the package workspace;
    # placing it in an unrelated system temporary directory would bypass the
    # installed standard-library root even when VJ_STDLIB_PATH is set.
    with tempfile.TemporaryDirectory(prefix=".vj-stdlib-package-", dir=output_root) as temporary:
        temporary_root = Path(temporary)
        entry = temporary_root / "stdlibAggregateEntry.vj"
        # The shipped stdlib uses the module-default binding form (`import io
        # from "std.io"`). Wildcard imports are intentionally rejected by the
        # current language contract, so the package producer must use the same
        # ordinary import syntax that applications use.
        imports = "".join(f'import module{index} from "std.{name}"\n'
                          for index, name in enumerate(modules))
        entry.write_text(imports + "func main() -> void {}\n")
        aggregate = temporary_root / "stdlib.vjp"
        semantic = temporary_root / "stdlib.vjsi"
        environment = os.environ.copy()
        environment["VJ_PACKAGE_ALL_FUNCTIONS"] = "1"
        # Package outputs from an enclosing invocation are not inputs to this
        # build. The semantic-pack step receives its own aggregate below.
        for key in ("VJ_BYTECODE_AGGREGATE_OUTPUT", "VJ_STDLIB_SEMANTIC_PACK",
                    "VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT"):
            environment.pop(key, None)
        # Always give the producer the executable-owned stdlib root when the
        # installed bundle is complete.  The semantic loader otherwise falls
        # back to the current working directory and can admit a second
        # physical identity for the same `std.*` module family.
        installed_stdlib = binary.parent.parent / "cpp-runtime" / "stdlib" / "std"
        environment["VJ_STDLIB_PATH"] = str(
            installed_stdlib if installed_stdlib.is_dir() else stdlib_root
        )
        # The aggregate output variable is an input-discovery override for
        # application builds; it must not point at the file currently being
        # created by the aggregate producer.
        aggregate_environment = environment
        subprocess.run(
            [str(binary), "build", str(entry), "--emit", "program", "-o", str(aggregate)],
            cwd=str(output_root), env=aggregate_environment, check=True,
        )
        semantic_environment = environment | {
            "VJ_BYTECODE_AGGREGATE_OUTPUT": str(aggregate),
            "VJ_STDLIB_SEMANTIC_PACK": str(semantic),
        }
        subprocess.run(
            [str(binary), "build", str(entry), "--emit", "semantic-pack", "-o", str(semantic)],
            cwd=str(output_root), env=semantic_environment, check=True,
        )
        aggregate.replace(output_dir / "stdlib.vjp")
        semantic.replace(output_dir / "stdlib.vjsi")


if __name__ == "__main__":
    main()
