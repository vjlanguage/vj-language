#!/usr/bin/env python3
"""Package a release-bound snapshot of the official VJ Markdown documentation."""

import argparse
import concurrent.futures
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from urllib.parse import urlsplit
from urllib.request import urlopen


SOURCE = Path(__file__).resolve().parent
ROOT = SOURCE.parents[2]
DOCS = "https://vjlanguage.github.io/vj-docs/"
INDEX = DOCS + "llms.txt"
RELEASES = "https://github.com/vjlanguage/vj-language/releases/tag/"


def fetch(url):
    with urlopen(url, timeout=30) as response:
        if response.geturl() != url:
            raise ValueError(f"Documentation moved: {url} -> {response.geturl()}")
        return response.read().decode("utf-8")


def build_snapshot(release):
    pages = []
    seen = set()
    section = ""
    for line in fetch(INDEX).splitlines():
        if line.startswith("## "):
            section = line[3:]
        match = re.fullmatch(r"- \[(.+)\]\((https://[^ )]+\.md)\)", line)
        if not match:
            continue
        title, url = match.groups()
        path = urlsplit(url).path
        if not url.startswith(DOCS) or not re.fullmatch(r"/vj-docs/[a-zA-Z0-9/_-]+\.md", path):
            raise ValueError(f"Unexpected Markdown URL in official index: {url}")
        if url in seen:
            raise ValueError(f"Duplicate Markdown URL: {url}")
        seen.add(url)
        pages.append(dict(title=title, url=url, section=section))
    if not pages or DOCS + "api/index.md" not in seen:
        raise ValueError("Official index is missing the standard-library reference")
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        for page, markdown in zip(pages, pool.map(fetch, (page["url"] for page in pages))):
            if not markdown.startswith("# "):
                raise ValueError(f"Expected Markdown at {page['url']}")
            page["markdown"] = markdown
    api = next(page["markdown"] for page in pages if page["url"] == DOCS + "api/index.md")
    if f"bundled with {release}." not in api:
        raise ValueError(f"Official standard-library reference is not for {release}")
    return dict(release=release, indexUrl=INDEX, releaseUrl=RELEASES + release, pages=pages)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    release = (ROOT / "VERSION").read_text().strip()
    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?", release):
        raise ValueError(f"Invalid release: {release}")
    destination = output / f"vjlanguage-docs-mcp-{release[1:]}.tgz"
    if destination.exists():
        raise FileExistsError(destination)
    snapshot = build_snapshot(release)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="vj-docs-mcp-") as directory:
        stage = Path(directory)
        for name in ("server.mjs", "README.md"):
            shutil.copy2(SOURCE / name, stage)
        shutil.copy2(ROOT / "LICENSE", stage)
        manifest = json.loads((SOURCE / "package.json").read_text())
        manifest["version"] = release[1:]
        lock = json.loads((SOURCE / "package-lock.json").read_text())
        lock["version"] = lock["packages"][""]["version"] = release[1:]
        for name, value in (("package.json", manifest), ("npm-shrinkwrap.json", lock), ("docs.json", snapshot)):
            (stage / name).write_text(json.dumps(value, ensure_ascii=False) + "\n", encoding="utf-8")
        subprocess.run(["npm", "pack", "--ignore-scripts", "--pack-destination", str(output)], cwd=stage, check=True)
    print(f"{destination} ({len(snapshot['pages'])} Markdown documents, {release})")


if __name__ == "__main__":
    main()
