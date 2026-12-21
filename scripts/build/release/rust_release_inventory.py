"""Write the Rust release inventory and admit only runtime deliverables."""

import json
from pathlib import Path
import shutil
import sys


def main():
    bundle = Path(sys.argv[1])
    target = sys.argv[2]
    metadata = json.load(sys.stdin)
    packages = {package["id"]: package for package in metadata["packages"]}
    nodes = {node["id"]: node for node in metadata["resolve"]["nodes"]}
    root = metadata["resolve"]["root"]
    pending = [root]
    runtime = set()
    while pending:
        package_id = pending.pop()
        if package_id in runtime:
            continue
        runtime.add(package_id)
        pending.extend(
            dependency["pkg"]
            for dependency in nodes[package_id]["deps"]
            if any(kind["kind"] is None for kind in dependency["dep_kinds"])
        )

    expected = {"bin/vj", "bin/vj-run", "stdlib/stdlib.vjp", "VERSION", "LICENSE"}
    dependencies = []
    for package_id in sorted(runtime - {root}):
        package = packages[package_id]
        crate = Path(package["manifest_path"]).parent
        license_paths = {
            path
            for path in crate.iterdir()
            if path.is_file() and path.name.upper().startswith(
                ("LICENSE", "LICENCE", "COPYING", "NOTICE", "UNLICENSE")
            )
            and path.suffix.lower() in ("", ".txt", ".md")
        }
        if package["license_file"]:
            license_paths.add(crate / package["license_file"])
        if not license_paths and not package["license"]:
            raise SystemExit(f"Missing license metadata for {package['name']}")
        licenses = []
        for path in sorted(license_paths):
            relative = Path("licenses") / f"{package['name']}-{package['version']}" / path.name
            destination = bundle / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, destination)
            licenses.append(relative.as_posix())
            expected.add(relative.as_posix())
        dependencies.append({
            "name": package["name"],
            "version": package["version"],
            "license": package["license"],
            "licenseFiles": licenses,
        })
    inventory = "runtime-inventory.json"
    expected.add(inventory)
    (bundle / inventory).write_text(json.dumps({
        "engine": "rust",
        "target": target,
        "files": sorted(expected),
        "dependencies": dependencies,
    }, indent=2) + "\n", encoding="utf-8")
    actual = {path.relative_to(bundle).as_posix() for path in bundle.rglob("*") if path.is_file()}
    if actual != expected or any(path.is_symlink() for path in bundle.rglob("*")):
        raise SystemExit(f"Unexpected release contents: {sorted(actual ^ expected)}")


if __name__ == "__main__":
    main()
