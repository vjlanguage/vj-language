"""Read the checked-in VJBlog route contract from its owner modules."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def routes(source_root: Path = ROOT) -> list[dict[str, str]]:
    result = []
    for source in sorted((source_root / "vjblog/src/api").glob("*Routes.vj")):
        for method, path in re.findall(
                r'Route\s*\{\s*method:\s*"([A-Z]+)"\s*,\s*pattern:\s*"([^"]+)"',
                source.read_text(encoding="utf-8")):
            result.append({"method": method, "path": path, "source": str(source.relative_to(source_root))})
    return result
