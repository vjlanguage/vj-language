#!/usr/bin/env python3
"""Generate an SPDX 2.3 JSON SBOM for one staged VJ release archive."""

import argparse
import hashlib
import json
import re
from datetime import datetime, timezone
from pathlib import Path


COMPONENTS = {
    "vj": ("VJ Language", "Apache-2.0", "https://github.com/vjlanguage/vj"),
    "llvm": ("LLVM", "Apache-2.0 WITH LLVM-exception", "https://github.com/llvm/llvm-project"),
    "libsodium": ("libsodium", "ISC", "https://github.com/jedisct1/libsodium"),
    "cmark": ("cmark-gfm", "BSD-2-Clause", "https://github.com/github/cmark-gfm"),
    "zstd": ("zstd", "BSD-3-Clause", "https://github.com/facebook/zstd"),
    "libuv": ("libuv", "MIT", "https://github.com/libuv/libuv"),
    "libbsd": ("libbsd", "BSD-2-Clause", "https://libbsd.freedesktop.org/"),
    "libedit": ("libedit", "BSD-3-Clause", "https://www.thrysoee.dk/editline/"),
    "libffi": ("libffi", "MIT", "https://github.com/libffi/libffi"),
    "gcc-runtime": ("GCC Runtime Library", "GPL-3.0-only WITH GCC-exception-3.1", "https://gcc.gnu.org/"),
    "icu": ("ICU", "ICU", "https://github.com/unicode-org/icu"),
    "xz": ("XZ Utils", "0BSD", "https://github.com/tukaani-project/xz"),
    "libmd": ("libmd", "BSD-2-Clause", "https://libbsd.freedesktop.org/wiki/"),
    "ncurses": ("ncurses", "MIT", "https://invisible-island.net/ncurses/"),
    "libxml2": ("libxml2", "MIT", "https://gitlab.gnome.org/GNOME/libxml2"),
    "zlib": ("zlib", "Zlib", "https://zlib.net/"),
}


def component_key(relative_path: str) -> str:
    name = Path(relative_path).name
    if name.startswith("libLLVM"):
        return "llvm"
    if name.startswith("libsodium"):
        return "libsodium"
    if name.startswith("libcmark"):
        return "cmark"
    if name.startswith("libzstd"):
        return "zstd"
    if name == "libvj_libuv.a":
        return "libuv"
    if name == "libnet_backend.a":
        # This is VJ's private uWebSockets/libuv provider archive. Keep its
        # SPDX ownership with the project.
        return "vj"
    if name.startswith("libbsd"):
        return "libbsd"
    if name.startswith("libedit"):
        return "libedit"
    if name.startswith("libffi"):
        return "libffi"
    if name.startswith("libgcc") or name.startswith("libstdc++"):
        return "gcc-runtime"
    if name.startswith("libicu"):
        return "icu"
    if name.startswith("liblzma"):
        return "xz"
    if name.startswith("libmd"):
        return "libmd"
    if name.startswith("libtinfo"):
        return "ncurses"
    if name.startswith("libxml2"):
        return "libxml2"
    if name == "libz.so.1":
        return "zlib"
    return "vj"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def component_version(key: str, version: str, files: list[str]) -> str:
    if key == "vj":
        return version
    for name in files:
        match = re.search(r"(?:LLVM[-.]|\.so\.|\.dylib$)([0-9][0-9A-Za-z._-]*)", name)
        if match:
            return match.group(1)
    return "NOASSERTION"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bundle", required=True, type=Path)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    bundle = args.bundle.resolve()
    version = (bundle / "VERSION").read_text(encoding="utf-8").strip()
    files = sorted(path for path in bundle.rglob("*") if path.is_file())
    grouped: dict[str, list[str]] = {}
    for path in files:
        relative = path.relative_to(bundle).as_posix()
        grouped.setdefault(component_key(relative), []).append(relative)

    packages = []
    for key in sorted(grouped):
        name, license_id, provenance = COMPONENTS[key]
        packages.append({
            "SPDXID": f"SPDXRef-Package-{key}",
            "name": name,
            "versionInfo": component_version(key, version, grouped[key]),
            "downloadLocation": provenance,
            "licenseConcluded": license_id,
            "licenseDeclared": license_id,
            "copyrightText": "NOASSERTION",
            "supplier": "NOASSERTION",
            "originator": "NOASSERTION",
        })

    document = {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": f"vj-{version}-{args.target}",
        "documentNamespace": f"https://github.com/vjlanguage/vj/sbom/{version}/{args.target}/{sha256(args.archive)}",
        "creationInfo": {
            "created": datetime.now(timezone.utc).replace(microsecond=0).isoformat(),
            "creators": ["Tool: vj-release-sbom-generator"],
        },
        "packages": packages,
        "files": [],
        "relationships": [{"spdxElementId": "SPDXRef-DOCUMENT", "relationshipType": "DESCRIBES", "relatedSpdxElement": "SPDXRef-Package-vj"}],
        "annotations": [{
            "annotationDate": datetime.now(timezone.utc).replace(microsecond=0).isoformat(),
            "annotationType": "OTHER",
            "annotator": "Tool: vj-release-sbom-generator",
            "comment": f"Archive SHA256: {sha256(args.archive)}; target: {args.target}; provenance is the upstream project for each bundled component.",
        }],
    }
    for path in files:
        relative = path.relative_to(bundle).as_posix()
        key = component_key(relative)
        file_id = "SPDXRef-File-" + hashlib.sha256(relative.encode()).hexdigest()[:16]
        document["files"].append({
            "SPDXID": file_id,
            "fileName": f"./{relative}",
            "checksums": [{"algorithm": "SHA256", "checksumValue": sha256(path)}],
            "licenseConcluded": COMPONENTS[key][1],
            "licenseInfoInFiles": [COMPONENTS[key][1]],
            "copyrightText": "NOASSERTION",
        })
        document["relationships"].append({"spdxElementId": f"SPDXRef-Package-{key}", "relationshipType": "CONTAINS", "relatedSpdxElement": file_id})

    for key in sorted(grouped):
        if key != "vj":
            document["relationships"].append({"spdxElementId": "SPDXRef-Package-vj", "relationshipType": "DEPENDS_ON", "relatedSpdxElement": f"SPDXRef-Package-{key}"})

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(document, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"wrote SPDX SBOM: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
