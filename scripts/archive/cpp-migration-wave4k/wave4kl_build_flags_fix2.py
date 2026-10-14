#!/usr/bin/env python3
"""Force cpp_flags on any addCSourceFiles block listing .cpp files."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"


def main() -> None:
    text = BUILD.read_text()
    pattern = re.compile(
        r"(\w+)\.addCSourceFiles\(\.\{\s*\.files = &\.\{([^}]*)\},\s*\.flags = (getPlatformFlags\(target\.result\)|c_flags),\s*\}\);",
        re.S,
    )

    def repl(m: re.Match[str]) -> str:
        body = m.group(2)
        if ".cpp" not in body:
            return m.group(0)
        exe = m.group(1)
        chunk = m.group(0)
        chunk = chunk.replace(
            ".flags = getPlatformFlags(target.result)",
            ".flags = cpp_flags",
        )
        chunk = chunk.replace(".flags = c_flags", ".flags = cpp_flags")
        if f"{exe}.linkSystemLibrary" not in text[text.find(chunk): text.find(chunk) + 500]:
            chunk = chunk.replace("});", "});\n    " + exe + '.linkSystemLibrary("c++");', 1)
        return chunk

    text = pattern.sub(repl, text)
    BUILD.write_text(text)
    print("updated cpp flags in addCSourceFiles blocks")


if __name__ == "__main__":
    main()
