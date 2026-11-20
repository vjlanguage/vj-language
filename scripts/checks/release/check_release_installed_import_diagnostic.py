#!/usr/bin/env python3
"""Verify a rejected package import with the installed standard-library pack."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


CASES = {
    "unexported-subpath": ("provider/private", True),
    "undeclared-dependency": ("provider/public", False),
}


def write_manifest(directory: Path, manifest: dict) -> None:
    directory.mkdir()
    (directory / "vj.json").write_text(json.dumps(manifest), encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bundle", type=Path)
    parser.add_argument("case", choices=CASES)
    args = parser.parse_args()
    bundle = args.bundle.resolve(strict=True)
    binary = (bundle / "bin/vj").resolve(strict=True)
    for name in ("stdlib.vjp", "stdlib.vjsi"):
        if not (bundle / "stdlib" / name).is_file():
            parser.error(f"missing installed package {name}")

    specifier, declared = CASES[args.case]
    with tempfile.TemporaryDirectory(prefix="vj-installed-import-") as temporary:
        root = Path(temporary).resolve()
        workspace = root / "workspace"
        app = workspace / "app"
        provider = workspace / "provider"
        write_manifest(workspace, {"manifestVersion": 1, "workspace": {"members": ["app", "provider"]}})
        write_manifest(app, {
            "manifestVersion": 1,
            "name": "app",
            "version": "1.0.0",
            "entry": "main.vj",
            "exports": {".": "main.vj"},
            "dependencies": {"provider": {"path": "../provider"}} if declared else {},
        })
        write_manifest(provider, {
            "manifestVersion": 1,
            "name": "provider",
            "version": "1.0.0",
            "entry": "public.vj",
            "exports": {".": "public.vj", "./public": "public.vj"},
        })
        for name in ("public", "private"):
            (provider / f"{name}.vj").write_text(
                "export func value() -> int { return 42; }\n", encoding="utf-8"
            )
        entry = app / "main.vj"
        entry.write_text(
            f'import {{ value }} from "{specifier}"\n'
            'import io from "std.io"\n'
            'func main() -> int { io.print("ENTRY_RAN"); return value(); }\n',
            encoding="utf-8",
        )
        paths = {name: root / name for name in ("home", "tmp", "cache", "config")}
        for path in paths.values():
            path.mkdir()
        trace = root / "startup.jsonl"
        env = {
            "PATH": "/usr/bin:/bin",
            "HOME": str(paths["home"]),
            "TMPDIR": str(paths["tmp"]),
            "XDG_CACHE_HOME": str(paths["cache"]),
            "XDG_CONFIG_HOME": str(paths["config"]),
            "VJ_RUN_CACHE_DIR": str(paths["cache"]),
            "VJ_RUN_USE_ADJACENT_ARTIFACT": "0",
            "VJ_STARTUP_TRACE_FILE": str(trace),
            "LC_ALL": "C",
            "TZ": "UTC",
        }
        run = subprocess.run(
            [str(binary), "run", "--no-env", str(entry)],
            cwd=root, env=env, capture_output=True, text=True, timeout=30,
        )
        expected = f"Error: package discovery failed: Package discovery could not resolve import: {specifier}\n"
        if run.returncode != 1 or run.stdout or run.stderr != expected:
            raise SystemExit(
                f"{args.case}: expected package discovery rejection before execution. "
                f"Exit {run.returncode}, stdout {run.stdout!r}, stderr {run.stderr!r}"
            )
        if not trace.is_file() or not any(
            json.loads(line).get("phase") == "module.semantic-pack.authenticate"
            for line in trace.read_text(encoding="utf-8").splitlines()
        ):
            raise SystemExit(f"{args.case}: the installed semantic pack was not exercised")
    print(f"installed import diagnostic passed ({args.case})")


if __name__ == "__main__":
    main()
