#!/usr/bin/env python3
"""Fix build.zig addCSourceFiles blocks that mix .cpp with c11 flags."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"


def fix_blocks(text: str) -> str:
  out: list[str] = []
  i = 0
  lines = text.splitlines(keepends=True)
  while i < len(lines):
    line = lines[i]
    if ".addCSourceFiles(.{" in line and i + 2 < len(lines):
      start = i
      block: list[str] = [line]
      i += 1
      depth = line.count("{") - line.count("}")
      while i < len(lines) and depth > 0:
        block.append(lines[i])
        depth += lines[i].count("{") - lines[i].count("}")
        i += 1
      chunk = "".join(block)
      if ".cpp" in chunk and (
          ".flags = getPlatformFlags(target.result)" in chunk
          or ".flags = c_flags" in chunk
      ):
        chunk = chunk.replace(
            ".flags = getPlatformFlags(target.result)",
            ".flags = cpp_flags",
        )
        # Only replace c_flags on blocks that are exclusively project cpp (+ vendor c)
        if ".cpp" in chunk and "tests/" not in chunk and ".flags = c_flags" in chunk:
          chunk = chunk.replace(".flags = c_flags", ".flags = cpp_flags")
        if ".cpp" in chunk and "linkSystemLibrary" not in chunk:
          chunk = chunk.replace(
              "});\n",
              "});\n    $EXE.linkSystemLibrary(\"c++\");\n".replace(
                  "$EXE", re.search(r"(\w+)\.addCSourceFiles", chunk).group(1)
              ),
              1,
          )
      out.append(chunk)
      continue
    out.append(line)
    i += 1
  return "".join(out)


def fix_docgen(text: str) -> str:
  text = text.replace(
      """    if (use_cpp_docgen) {
        inline for (docgen_engine_modules) |mod| {
            test_docgen_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})),
                .flags = cpp_flags,
            });
        }
        test_docgen_exe.linkSystemLibrary("c++");
    }else {
        inline for (docgen_engine_modules) |mod| {
            test_docgen_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})),
                .flags = getPlatformFlags(target.result),
            });
        }
    }""",
      "    addCompilerCoreDocgen(b, test_docgen_exe, cpp_flags, false);",
  )
  text = text.replace(
      """    if (use_cpp_docgen) {
        inline for (docgen_all_modules) |mod| {
            vjdoc_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})),
                .flags = cpp_flags,
            });
        }
        vjdoc_exe.linkSystemLibrary("c++");
    }else {
        inline for (docgen_all_modules) |mod| {
            vjdoc_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})),
                .flags = getPlatformFlags(target.result),
            });
        }
    }""",
      "    addCompilerCoreDocgen(b, vjdoc_exe, cpp_flags, true);",
  )
  text = text.replace(
      """    if (use_cpp_repl) {
        inline for (repl_modules) |mod| {
            test_repl_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/repl/{s}.cpp", .{mod})),
                .flags = cpp_flags,
            });
        }
        test_repl_exe.linkSystemLibrary("c++");
    }else {
        inline for (repl_modules) |mod| {
            test_repl_exe.addCSourceFile(.{
                .file = b.path(b.fmt("src/repl/{s}.cpp", .{mod})),
                .flags = c_flags,
            });
        }
    }""",
      "    addCompilerCoreRepl(b, test_repl_exe, cpp_flags);",
  )
  text = text.replace(
      """    if (use_cpp_package) {
        vjpm_exe.addCSourceFile(.{
            .file = b.path("src/package/package.cpp"),
            .flags = cpp_flags,
        });
        vjpm_exe.linkSystemLibrary("c++");
    }""",
      """    vjpm_exe.addCSourceFile(.{
            .file = b.path("src/package/vjpm.cpp"),
            .flags = cpp_flags,
        });
    vjpm_exe.addCSourceFile(.{
            .file = b.path("src/package/package.cpp"),
            .flags = cpp_flags,
        });
    vjpm_exe.linkSystemLibrary("c++");""",
  )
  return text


def main() -> None:
  text = BUILD.read_text()
  text = fix_docgen(text)
  text = fix_blocks(text)
  BUILD.write_text(text)
  print("fixed mixed flags in build.zig")


if __name__ == "__main__":
  main()
