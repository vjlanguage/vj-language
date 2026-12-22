#!/usr/bin/env python3
"""Check the public website, API, and official Markdown discovery chain."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import tarfile
from urllib.request import urlopen


DOCS = "https://vjlanguage.github.io/vj-docs/"
INDEX = DOCS + "llms.txt"


def fetch(url, content_type):
    with urlopen(url, timeout=15) as response:
        if response.status != 200 or response.headers.get_content_type() != content_type:
            raise ValueError(f"expected HTTP 200 {content_type} at {url}")
        return response.geturl(), response.read()


def check_markdown(url):
    final, body = fetch(url, "text/markdown")
    if final != url or not body.startswith(b"# "):
        raise ValueError(f"expected direct Markdown at {url}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--origin", default="https://vjlang.com")
    parser.add_argument("--package", type=Path, help="Compare live HTML and index with this website archive")
    args = parser.parse_args()
    origin = args.origin.rstrip("/")
    failures = []

    def check(name, verify):
        try:
            result = verify()
        except (OSError, ValueError) as error:
            failures.append(f"{name}: {error}")
            print(f"FAIL {failures[-1]}", flush=True)
        else:
            print(f"PASS {name}", flush=True)
            return result

    def archive_matches(relative, actual):
        if args.package:
            with tarfile.open(args.package, "r:gz") as archive:
                expected = archive.extractfile(f"vj-website/web/frontend/{relative}").read()
            if expected != actual:
                raise ValueError(f"body differs from packaged {relative}")

    def homepage():
        _, body = fetch(origin + "/", "text/html")
        if b'id="root"' not in body:
            raise ValueError("VJ public application root is missing")
        archive_matches("index.html", body)

    def health():
        _, body = fetch(origin + "/api/health", "application/json")
        if json.loads(body).get("ok") is not True:
            raise ValueError("API did not report healthy")

    def home_content(locale):
        _, body = fetch(origin + f"/api/public/pages/home/{locale}", "application/json")
        page = json.loads(body)
        if page.get("id") != "home" or page.get("locale") != locale or not page.get("hero"):
            raise ValueError(f"expected localized home content for {locale}")

    def canonical_index():
        final, body = fetch(INDEX, "text/plain")
        if final != INDEX:
            raise ValueError(f"unexpected canonical index location {final}")
        links = re.findall(r"(?m)^- \[[^\n]+\]\((" + re.escape(DOCS) + r"[^()\s]+\.md)\)$", body.decode())
        if not links or len(set(links)) != len(links):
            raise ValueError("missing or duplicate official Markdown links")
        return body, links

    def mirror():
        _, body = fetch(origin + "/llms.txt", "text/plain")
        if f"]({INDEX})".encode() not in body:
            raise ValueError("website index does not link to the canonical index")
        if official and body != official[0]:
            raise ValueError("website index differs from the canonical index")
        archive_matches("llms.txt", body)

    check("public homepage", homepage)
    check("API health", health)
    for locale in ("en", "zh"):
        check(f"public home API ({locale})", lambda: home_content(locale))
    official = check("canonical index", canonical_index)
    check("website /llms.txt", mirror)
    if official:
        _, urls = official

        def verify(url):
            try:
                check_markdown(url)
            except (OSError, ValueError) as error:
                return str(error)
            return None

        with ThreadPoolExecutor(max_workers=6) as pool:
            markdown_failures = [error for error in pool.map(verify, urls) if error]
        failures.extend(markdown_failures)
        for error in markdown_failures:
            print(f"FAIL {error}")
        print(f"Official Markdown: {len(urls) - len(markdown_failures)}/{len(urls)} directly readable")
    raise SystemExit(bool(failures))


if __name__ == "__main__":
    main()
