#!/usr/bin/env python3
"""Ensure the standalone VJ Blog API does not pull the SSR/admin handler closure."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
ENTRY = ROOT / "vjblog" / "api.vj"
IMPORT_RE = re.compile(r'from\s+"([^"]+)"')
FORBIDDEN = (
    "vjblog/src/web/handlers.vj",
    "vjblog/src/web/routesPublic.vj",
    "vjblog/src/web/routesAdmin.vj",
    "vjblog/config/routes.vj",
)


def resolve_module(name: str) -> Path | None:
    if not name.startswith("vjblog/"):
        return None
    path = ROOT / name
    if path.suffix != ".vj":
        path = path.with_suffix(".vj")
    return path


def main() -> int:
    pending = [ENTRY]
    seen: set[Path] = set()
    failures: list[str] = []

    while pending:
        path = pending.pop()
        if path in seen:
            continue
        seen.add(path)
        if not path.is_file():
            failures.append(f"missing module: {path.relative_to(ROOT)}")
            continue
        relative = path.relative_to(ROOT).as_posix()
        if relative in FORBIDDEN or relative.startswith("vjblog/src/admin/"):
            failures.append(f"API closure imports forbidden module: {relative}")
        for imported in IMPORT_RE.findall(path.read_text(encoding="utf-8")):
            resolved = resolve_module(imported)
            if resolved is not None:
                pending.append(resolved)

    for required in (
        "vjblog/src/api/applicationRoutes.vj",
        "vjblog/src/api/httpPolicies.vj",
        "vjblog/src/db/schemaTyped.vj",
    ):
        if ROOT.joinpath(required).resolve() not in seen:
            failures.append(f"API-owned module is not in entry closure: {required}")

    if failures:
        print("status=FAILED")
        print("\n".join(failures))
        return 1

    print("status=OK")
    print(f"api.vj import closure modules={len(seen)}")
    print("current API, policy, and typed-schema owners are in the entry closure")
    return 0


if __name__ == "__main__":
    sys.exit(main())
