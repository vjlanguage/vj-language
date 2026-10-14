#!/usr/bin/env python3
"""Wave 4kr: unwrap cpp20 smoke-test gates; always register + wire into test aggregate."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

OPTION_NAMES = [
    "cpp20_test_framework",
    "cpp20_vm",
    "cpp20_runtime",
    "cpp20_ir",
]


def remove_options(text: str) -> str:
    for name in OPTION_NAMES:
        text = re.sub(
            rf"(?:^[ \t]*//[^\n]*\n)*"
            rf"^[ \t]*const {re.escape(name)} = b\.option\(bool, \"{re.escape(name)}\",\n"
            rf"^[ \t]*\"[^\"]*\"\) orelse (?:true|false);\n",
            "",
            text,
            flags=re.MULTILINE,
        )
    return text


def unwrap_if_blocks(text: str) -> str:
    for var in OPTION_NAMES:
        marker = f"if ({var}) {{"
        while True:
            start = text.find(marker)
            if start == -1:
                break
            body_start = start + len(marker)
            depth = 1
            i = body_start
            while i < len(text) and depth > 0:
                if text[i] == "{":
                    depth += 1
                elif text[i] == "}":
                    depth -= 1
                i += 1
            if depth != 0:
                raise SystemExit(f"unbalanced braces unwrapping {var}")
            body = text[body_start : i - 1]
            lines = body.split("\n")
            dedented = []
            for line in lines:
                if line.startswith("    "):
                    dedented.append(line[4:])
                else:
                    dedented.append(line)
            body = "\n".join(dedented).strip("\n")
            text = text[:start] + body + "\n" + text[i:]
    return text


def fix_usage_comments(text: str) -> str:
    replacements = [
        ("// Usage: zig build test-cpp20-vm -Dcpp20_vm=true", "// Usage: zig build test-cpp20-vm"),
        ("// Gate: -Dcpp20_runtime=true\n    // Usage: zig build test-cpp20-runtime -Dcpp20_runtime=true",
         "// Usage: zig build test-cpp20-runtime"),
        ("// Usage: zig build test-cpp20-test-framework -Dcpp20_test_framework=true",
         "// Usage: zig build test-cpp20-test-framework"),
        ("// Gate: -Dcpp20_ir=true   (does NOT participate in the main `zig build test`)\n    // Usage: zig build test-cpp20-ir -Dcpp20_ir=true",
         "// Usage: zig build test-cpp20-ir"),
    ]
    for old, new in replacements:
        text = text.replace(old, new)
    return text


def wire_test_aggregate(text: str) -> str:
    anchor = "        ir_cpp20_step.dependOn(&run_ir_cpp20.step);\n"
    if anchor not in text:
        raise SystemExit("ir_cpp20 anchor not found")
    injection = anchor + (
        "\n"
        "    // C++20 wrapper smoke tests (always built; part of zig build test)\n"
        "    test_step.dependOn(&run_sem_cpp20.step);\n"
        "    test_step.dependOn(&run_vm_cpp20.step);\n"
        "    test_step.dependOn(&run_runtime_cpp20.step);\n"
        "    test_step.dependOn(&run_tf_cpp20.step);\n"
        "    test_step.dependOn(&run_ir_cpp20.step);\n"
    )
    if "test_step.dependOn(&run_vm_cpp20.step)" in text:
        return text
    return text.replace(anchor, injection, 1)


def wrap_smoke_blocks(text: str) -> str:
    """Wrap each smoke section body in `{` `}` for consistent scoping (match semantic block)."""
    sections = [
        ("Phase 7: C++20 VM Wrapper Smoke Tests", "run_vm_cpp20"),
        ("Phase 8: C++20 GC/VM/Runtime RAII Wrappers", "run_runtime_cpp20"),
        ("Week 13: test.hpp / EXPECT_* smoke tests", "run_tf_cpp20"),
        ("Phase 9: ir_view.hpp wrapper smoke tests", "run_ir_cpp20"),
    ]
    for title_part, _ in sections:
        pat = rf"(    // =+\n    // {re.escape(title_part.split(':')[0])}[^\n]*\n(?:    //[^\n]*\n)*    // =+\n)"
        m = re.search(pat, text)
        if not m:
            continue
        # only wrap if not already `{` after header
        idx = m.end()
        if text[idx : idx + 4] == "    {":
            continue
        # find end: next section header or Phase 2 third-party
        end_markers = [
            "    // ========================================================================\n    // Phase",
            "    // ========================================================================\n    // Week",
            "    // ========================================================================\n    // Phase 2: Third-Party",
        ]
        end = len(text)
        for em in end_markers:
            pos = text.find(em, idx)
            if pos != -1:
                end = min(end, pos)
        block = text[idx:end].rstrip() + "\n"
        text = text[:idx] + "    {\n" + block + "    }\n\n" + text[end:].lstrip("\n")
    return text


def assert_clean(text: str) -> None:
    for name in OPTION_NAMES:
        if name in text:
            raise SystemExit(f"stale reference to {name}")
    for var in ["if (cpp20_vm)", "if (cpp20_runtime)", "if (cpp20_ir)", "if (cpp20_test_framework)"]:
        if var in text:
            raise SystemExit(f"stale gate {var}")


def main() -> None:
    text = BUILD.read_text()
    text = remove_options(text)
    text = unwrap_if_blocks(text)
    text = fix_usage_comments(text)
    text = wire_test_aggregate(text)
    assert_clean(text)
    BUILD.write_text(text)
    print(f"updated {BUILD}")


if __name__ == "__main__":
    main()
