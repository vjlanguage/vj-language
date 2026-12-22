#!/usr/bin/env python3
"""Build the independently installable VJ Skills archive."""

import argparse
from pathlib import Path
import re
import tarfile
from tempfile import TemporaryDirectory


SOURCE = Path(__file__).resolve().parent
ROOT = SOURCE.parents[2]
SKILLS = ("vj-development", "vj-editor-debugging")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    output = parser.parse_args().output.resolve()
    release = (ROOT / "VERSION").read_text().strip()
    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?", release):
        raise ValueError(f"Invalid release: {release}")
    name = f"vj-skills-{release}"
    output.mkdir(parents=True, exist_ok=True)
    destination = output / f"{name}.tar.gz"
    with TemporaryDirectory(prefix="vj-skills-") as directory:
        version = Path(directory) / "VERSION"
        version.write_text(release + "\n")
        with tarfile.open(destination, "x:gz") as archive:
            archive.add(version, f"{name}/VERSION")
            archive.add(SOURCE / "README.md", f"{name}/README.md")
            archive.add(ROOT / "LICENSE", f"{name}/LICENSE")
            for skill in SKILLS:
                archive.add(SOURCE / skill / "SKILL.md", f"{name}/{skill}/SKILL.md")
                archive.add(version, f"{name}/{skill}/VERSION")
    print(destination)


if __name__ == "__main__":
    main()
