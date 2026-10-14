#!/usr/bin/env python3
"""Migrate executable examples from private runtime builtins to public std modules."""

from __future__ import annotations

import argparse
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

MODULES = {
    "json": {
        "import": 'import * as json from "std.json";\n',
        "calls": {
            "_json_parse": "json.parse",
            "_json_is_valid": "json.isValid",
            "_json_stringify": "json.stringify",
            "_json_pretty": "json.pretty",
            "_json_get": "json.get",
            "_json_get_int": "json.getInt",
            "_json_set": "json.set",
            "_json_has": "json.has",
            "_json_keys": "json.keys",
            "_json_values": "json.values",
            "_json_remove": "json.remove",
            "_json_length": "json.length",
            "_json_type": "json.typeOf",
            "_json_merge": "json.merge",
            "_json_array_get": "json.arrayGet",
            "_json_array_push": "json.arrayPush",
        },
    },
    "time": {
        "import": 'import * as time from "std.time";\n',
        "calls": {
            "_time_now": "time.now",
            "_time_epoch": "time.now",
            "_time_year": "time.year",
            "_time_month": "time.month",
            "_time_day": "time.day",
            "_time_hour": "time.hour",
            "_time_minute": "time.minute",
            "_time_second": "time.second",
            "_time_format": "time.format",
            "_time_sleep": "time.sleep",
        },
    },
    "fs": {
        "import": 'import * as fs from "std.fs";\n',
        "calls": {
            "_fs_write_file": "fs.write",
            "_fs_read_file": "fs.read",
            "_fs_exists": "fs.exists",
            "_fs_append_file": "fs.append",
            "_fs_file_size": "fs.fileSize",
            "_fs_is_file": "fs.isFile",
            "_fs_is_dir": "fs.isDir",
            "_fs_mkdir": "fs.mkdir",
            "_fs_copy_file": "fs.copyFile",
            "_fs_cwd": "fs.cwd",
            "_fs_read_dir": "fs.listDir",
            "_fs_rename": "fs.rename",
            "_fs_remove": "fs.delete",
        },
    },
    "collections": {
        "import": 'import * as collections from "std.collections";\n',
        "calls": {
            "_map_new": "collections.mapNew",
            "_map_set": "collections.mapSet",
            "_map_get": "collections.mapGet",
            "_map_has": "collections.mapHas",
            "_map_remove": "collections.mapRemove",
            "_map_size": "collections.mapSize",
            "_map_keys": "collections.mapKeys",
            "_map_values": "collections.mapValues",
            "_map_clear": "collections.mapClear",
            "_map_free": "collections.mapFree",
            "_set_new": "collections.setNew",
            "_set_add": "collections.setAdd",
            "_set_has": "collections.setHas",
            "_set_remove": "collections.setRemove",
            "_set_size": "collections.setSize",
            "_set_values": "collections.setValues",
            "_set_clear": "collections.setClear",
            "_set_free": "collections.setFree",
            "_vec_new": "collections.vecNew",
            "_vec_push": "collections.vecPush",
            "_vec_pop": "collections.vecPop",
            "_vec_get": "collections.vecGet",
            "_vec_set": "collections.vecSet",
            "_vec_size": "collections.vecSize",
            "_vec_remove": "collections.vecRemove",
            "_vec_clear": "collections.vecClear",
            "_vec_contains": "collections.vecContains",
            "_vec_capacity": "collections.vecCapacity",
            "_vec_free": "collections.vecFree",
        },
    },
}


def migrate(path: Path) -> str | None:
    original = path.read_text()
    updated = original
    imports: list[str] = []

    for module in MODULES.values():
        used = False
        for private_name, public_name in sorted(
            module["calls"].items(), key=lambda item: len(item[0]), reverse=True
        ):
            if private_name in updated:
                updated = updated.replace(private_name, public_name)
                used = True
        module_import = module["import"]
        if used and module_import.strip() not in updated:
            imports.append(module_import)

    if imports:
        updated = "".join(imports) + "\n" + updated
    return updated if updated != original else None


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--write", action="store_true", help="write changes instead of reporting")
    args = parser.parse_args()

    changed = 0
    for path in sorted((ROOT / "examples").rglob("*.vj")):
        updated = migrate(path)
        if updated is None:
            continue
        changed += 1
        print(path.relative_to(ROOT))
        if args.write:
            path.write_text(updated)

    print(f"{changed} file(s) {'changed' if args.write else 'would change'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
