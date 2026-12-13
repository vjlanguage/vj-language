"""Mount the compiler where its checked stdlib records the source modules."""

import json
import sys
from pathlib import Path


root = Path(sys.argv[1])
with (root / "CPP-BUILD.json").open() as manifest:
    target = Path(json.load(manifest)["contentRoot"])
if not target.is_absolute() or target == Path("/"):
    raise SystemExit(f"Invalid compiler contentRoot in {root / 'CPP-BUILD.json'}")
print(target)
