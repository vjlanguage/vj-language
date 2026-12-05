#!/usr/bin/env python3
"""Inventory Markdown claim units and record conservative disposition candidates."""
import csv
from pathlib import Path
import re
import subprocess
import sys


root = Path.cwd()
heading = re.compile(r"^\s{0,3}#{1,6}\s+(.*)$")
bullet = re.compile(r"^\s*(?:[-+*]|\d+[.)])\s+")
navigation_bullet = re.compile(r"^\s*(?:[-+*]|\d+[.)])\s+\[[^\]]+\]\([^)]+\)\s*$")
# Standalone links are navigation metadata; local-link checks own their targets.
scope_marker = re.compile(r"<!-- VJ-DOC-SCOPE:.*?-->")
fence = re.compile(r"^\s*(\`{3,}|~{3,})(.*)$")
behavior = re.compile(
    r"\b(?:must|shall|requires?|rejects?|returns?|always|never|exactly|at most|at least|"
    r"is illegal|is invalid|invariant|may only|cannot)\b", re.I
)
rationale = re.compile(
    r"\b(?:trade-?off|rationale|historical|measured|measurement|tradeoff|"
    r"benchmark|propos(?:ed|al)|recommend|evidence|open question|decision question)\b", re.I
)
lineslots = re.compile(r"(?<=[.!?])\s+(?=[A-Z\`])")
codepath = re.compile(r"\`((?:src|engine|stdlib|build|tests|include|scripts|vjblog)/[^ \`]+)\`")
structural_label = re.compile(r"(?:Owners and probes|Owners and focused fixtures):")


def in_scope(name):
    path = Path(name)
    if {"vendor", "third_party", "evidence"} & set(path.parts):
        return False
    return name.startswith(("docs/design/", "docs/specs/", "docs/reference/")) or bool(
        re.search(r"architecture|specification|(?:^|/)specs?/", name, re.I)
    )


def segments(lines):
    section = ""
    block = []
    opening = None
    for number, line in enumerate(lines, 1):
        match = fence.match(line)
        if opening:
            block.append((number, line))
            if match and match[1].startswith(opening):
                yield section, "example", block
                block = []
                opening = None
            continue
        title = heading.match(line)
        if match or title or not line.strip() or bullet.match(line) or line.startswith("|"):
            if block:
                yield section, "prose", block
                block = []
        has_continuation = number < len(lines) and re.match(r"^\s{2,}\S", lines[number])
        if navigation_bullet.match(line) and not has_continuation:
            continue
        if match:
            opening = match[1]
            block = [(number, line)]
        elif title:
            section = title[1]
        elif line.startswith("|"):
            if not re.fullmatch(r"[| :\-]+", line):
                yield section, "table row", [(number, line)]
        elif line.strip():
            block.append((number, line))
    if block:
        yield section, "example" if opening else "prose", block


def classify(claim, section, kind):
    refs = [path for path in codepath.findall(claim) if (root / path).is_file()]
    if kind == "example":
        return "judgment", "Keep as an example candidate until its interface and applicability are checked.", refs
    if rationale.search(claim):
        return "judgment", "Check scope, design rationale or provenance before retaining or condensing.", refs
    if behavior.search(claim):
        return "enforceable", "Candidate invariant. Identify the owning interface and require a distinguishing probe.", refs
    if refs and re.search(r"\b(?:located|defined|implements|file|contains|see)\b", claim, re.I):
        return "judgment", "Source or test pointer, not proof of a duplicated claim. Keep only when the reference helps locate the owner.", refs
    if behavior.search(section):
        return "enforceable", "Candidate behavior under a normative heading. Verify intended scope and owner.", refs
    return "judgment", "Preserve pending owner review for intended semantics, rationale or historical applicability.", refs


def main() -> None:
    target = Path(sys.argv[1])
    paths = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--", "*.md"]
    ).decode().split("\0")
    with target.open("w", newline="") as stream:
        out = csv.writer(stream, delimiter="\t", lineterminator="\n")
        out.writerow(("path", "start", "end", "section", "unit", "candidate", "basis", "existing_path_references", "claim"))
        for name in sorted(name for name in paths if name and in_scope(name) and (root / name).is_file()):
            lines = (root / name).read_text(encoding="utf-8").splitlines()
            for section, kind, block in segments(lines):
                content = scope_marker.sub("", " ".join(line.strip() for _, line in block)).strip()
                if not content:
                    continue
                if structural_label.fullmatch(content):
                    continue
                for claim in lineslots.split(content) if kind == "prose" else [content]:
                    classification, reason, refs = classify(claim, section, kind)
                    out.writerow((name, block[0][0], block[-1][0], section, kind, classification,
                                  reason, ", ".join(refs), claim))


if __name__ == "__main__":
    main()
