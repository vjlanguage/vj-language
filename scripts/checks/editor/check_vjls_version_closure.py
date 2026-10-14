#!/usr/bin/env python3
"""Verify compiler/native-server/VS Code compatibility identity closure."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path


def macro(text: str, name: str) -> str:
    match = re.search(rf"#define {name} (?:\"([^\"]+)\"|([^\s]+))", text)
    if not match:
        raise AssertionError(f"missing {name}")
    return match.group(1) or match.group(2)


def extension_constant(text: str, name: str) -> str:
    match = re.search(rf"const {name} =\s*(?:['\"]([^'\"]+)['\"]|(\d+))", text)
    if not match:
        raise AssertionError(f"missing extension constant {name}")
    return match.group(1) or match.group(2)


def main() -> int:
    if len(sys.argv) not in (2, 3):
        raise SystemExit("usage: check_vjls_version_closure.py <vjls> [extension-root]")
    root = Path(__file__).resolve().parents[3]
    extension_root = Path(sys.argv[2]) if len(sys.argv) == 3 else root / "vscode-vj"
    version_header = (root / "include/vj/version.hpp").read_text(encoding="utf-8")
    parser_header = (root / "include/vj/parser_config.hpp").read_text(encoding="utf-8")
    tooling_header = (root / "include/vj/language_tooling_version.hpp").read_text(encoding="utf-8")
    workflow_header = (root / "include/vj/workflow.hpp").read_text(encoding="utf-8")
    extension_source = (extension_root / "src/extension.ts").read_text(encoding="utf-8")
    package = __import__("json").loads((extension_root / "package.json").read_text(encoding="utf-8"))
    package_version = package.get("version")
    if not isinstance(package_version, str) or not re.fullmatch(r"\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?", package_version):
        raise AssertionError("VS Code extension package version is not semver")

    expected = {
        "language": macro(version_header, "VJ_VERSION_STRING"),
        "parser": macro(parser_header, "VJ_PARSER_VERSION_STRING"),
        "grammar": macro(tooling_header, "VJ_LSP_GRAMMAR_VERSION"),
        "server": macro(tooling_header, "VJ_LSP_SERVER_SCHEMA_VERSION"),
        "ast": macro(tooling_header, "VJ_AST_SCHEMA_VERSION"),
        "semantic": macro(tooling_header, "VJ_SEMANTIC_INDEX_VERSION"),
        "workflow": macro(workflow_header, "VJ_WORKFLOW_IR_ABI_VERSION").rstrip("uU"),
    }
    extension_names = {
        "language": "NATIVE_LANGUAGE_VERSION",
        "parser": "NATIVE_PARSER_VERSION",
        "grammar": "NATIVE_GRAMMAR_VERSION",
        "server": "NATIVE_SERVER_SCHEMA_VERSION",
        "ast": "NATIVE_AST_SCHEMA_VERSION",
        "semantic": "NATIVE_SEMANTIC_INDEX_VERSION",
        "workflow": "NATIVE_WORKFLOW_IR_VERSION",
    }
    for key, name in extension_names.items():
        actual = extension_constant(extension_source, name)
        if actual != expected[key]:
            raise AssertionError(f"extension {key}={actual!r} != compiler contract {expected[key]!r}")

    run = subprocess.run([sys.argv[1], "--version"], capture_output=True, text=True, check=False)
    assert run.returncode == 0, run.stderr
    line = run.stdout.strip()
    fields = dict(re.findall(r"(language|parser|grammar|ast|semantic|workflow-ir)=([^\s]+)", line))
    actual = {
        "language": fields.get("language"),
        "parser": fields.get("parser"),
        "grammar": fields.get("grammar"),
        "ast": fields.get("ast"),
        "semantic": fields.get("semantic"),
        "workflow": fields.get("workflow-ir"),
    }
    for key in ("language", "parser", "grammar", "ast", "semantic", "workflow"):
        if actual[key] != expected[key]:
            raise AssertionError(f"vjls {key}={actual[key]!r} != compiler contract {expected[key]!r}")
    print(f"vjls version closure: PASS (language={expected['language']}, extension={package_version})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
