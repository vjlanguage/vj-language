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
import subprocess
import tempfile


MODULES = (
    "env", "io", "json", "jsonValue", "httpRouter", "clock",
    "httpRouterTypes", "httpTypes", "string", "http", "fs", "db", "crypto",
)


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
        imports = "".join(f'import {name} from "std.{name}"\n' for name in MODULES)
        entry.write_text(imports + "func main() -> void {}\n")
        aggregate = temporary_root / "stdlib.vjp"
        semantic = temporary_root / "stdlib.vjsi"
        environment = os.environ.copy()
        environment["VJ_PACKAGE_ALL_FUNCTIONS"] = "1"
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
