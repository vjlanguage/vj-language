#!/usr/bin/env python3
"""Write the tracked Markdown inventory, excluding vendor and evidence snapshots."""
import csv
import os
from pathlib import Path
import subprocess
import sys

root = Path.cwd()
target = Path(sys.argv[1])
paths = subprocess.check_output(["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--", "*.md"]).decode().split("\0")
selected = [
    path for path in paths
    if path and Path(path).is_file()
    and not ({"vendor", "third_party", "evidence"} & set(Path(path).parts))
]
with target.open("w", newline="") as stream:
    writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
    writer.writerow(("path", "bytes"))
    for path in sorted(selected):
        writer.writerow((path, os.path.getsize(root / path)))
