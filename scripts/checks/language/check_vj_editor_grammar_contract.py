#!/usr/bin/env python3
"""Check the VS Code grammar against the lexer and canonical VJ operators."""

from pathlib import Path
import json
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
TM_PATH = ROOT / "vscode-vj/syntaxes/vj.tmLanguage.json"
CONFIG_PATH = ROOT / "vscode-vj/language-configuration.json"
SHARED_FIXTURE = ROOT / "tests/grammar/vscodeVjCanonical.vj"
LEXER_PATH = ROOT / "src/lexer/lexer.cpp"
TOKEN_PATH = ROOT / "src/lexer/token.cpp"

OPERATOR_NAMES = {
    "PLUS", "MINUS", "STAR", "SLASH", "MODULO", "POWER", "EQUAL",
    "NOT_EQUAL", "LESS", "GREATER", "LESS_EQUAL", "GREATER_EQUAL", "AND",
    "OR", "NOT", "BIT_AND", "BIT_OR", "BIT_XOR", "BIT_NOT", "LEFT_SHIFT",
    "RIGHT_SHIFT", "ASSIGN", "PLUS_ASSIGN", "MINUS_ASSIGN", "STAR_ASSIGN",
    "SLASH_ASSIGN", "MODULO_ASSIGN", "INCREMENT", "DECREMENT", "DOT",
    "DOT_DOT", "DOT_DOT_EQ", "ELLIPSIS", "ARROW", "FAT_ARROW", "SCOPE",
}


def walk_patterns(value):
    if isinstance(value, dict):
        if isinstance(value.get("match"), str):
            yield value.get("name", "<unnamed>"), value["match"]
        for child in value.values():
            yield from walk_patterns(child)
    elif isinstance(value, list):
        for child in value:
            yield from walk_patterns(child)


def main() -> int:
    failures = []
    tm_text = TM_PATH.read_text()
    tm = json.loads(tm_text)
    config = json.loads(CONFIG_PATH.read_text())
    lexer_text = LEXER_PATH.read_text()
    token_text = TOKEN_PATH.read_text()
    matches = list(walk_patterns(tm))
    textmate_patterns = [pattern for _, pattern in matches]

    keywords = re.findall(
        r'\{"([A-Za-z_][A-Za-z0-9_]*)",\s*TokenType::KW_[A-Z0-9_]+\}',
        lexer_text,
    )
    for keyword in keywords:
        matched = False
        for pattern in textmate_patterns:
            try:
                if re.search(pattern, keyword):
                    matched = True
                    break
            except re.error as error:
                failures.append(f"invalid TextMate regex {pattern!r}: {error}")
                break
        if not matched:
            failures.append(f"missing lexer keyword in TextMate grammar: {keyword}")

    operator_rows = dict(
        re.findall(
            r"case TokenType::([A-Z_]+):\s*return \"([^\"]*)\";",
            token_text,
        )
    )
    operator_literals = {
        operator_rows[name] for name in OPERATOR_NAMES if name in operator_rows
    }
    operator_patterns = [pattern for name, pattern in matches if "operator" in name]
    for literal in sorted(operator_literals, key=lambda item: (-len(item), item)):
        matched = False
        for pattern in operator_patterns:
            try:
                if re.search(pattern, literal):
                    matched = True
                    break
            except re.error as error:
                failures.append(f"invalid TextMate operator regex {pattern!r}: {error}")
                break
        if not matched:
            failures.append(f"missing lexer operator in TextMate grammar: {literal}")

    for name, pattern in matches:
        if "support.function" in name and re.search(r"\b_[A-Za-z0-9_]", pattern):
            failures.append(f"private builtin exposed by editor grammar: {name}")
        if "support.function" in name and re.search(r"\btypeof\b", pattern):
            failures.append("reserved typeof exposed as a public editor builtin")

    required_import_scopes = {
        "meta.import.selective.vj",
        "meta.import.vj",
    }
    present_scopes = {
        match.group(1)
        for match in re.finditer(r'"name":\s*"([^"]+)"', tm_text)
    }
    for scope in sorted(required_import_scopes - present_scopes):
        failures.append(f"missing canonical import grammar scope: {scope}")

    for legacy_marker in (
        "Import with alias:",
        "Import wildcard:",
        "Import default:",
        "Side-effect import:",
    ):
        if legacy_marker in tm_text:
            failures.append(f"legacy import form remains in editor grammar: {legacy_marker}")

    if not SHARED_FIXTURE.exists():
        failures.append(f"missing shared VJ editor grammar fixture: {SHARED_FIXTURE}")
    else:
        fixture = SHARED_FIXTURE.read_text()
        for marker in ("import std.math", "import {", "[1, 2, 3]", "Point {", "identity<int>"):
            if marker not in fixture:
                failures.append(f"shared grammar fixture missing canonical surface: {marker}")

    if config["comments"].get("blockComment") != ["/*", "*/"]:
        failures.append("language configuration has a non-canonical block comment pair")
    for pair in (("{", "}"), ("[", "]"), ("(", ")")):
        if list(pair) not in config.get("brackets", []):
            failures.append(f"language configuration missing bracket pair: {pair}")

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1

    print(f"VJ editor grammar: {len(keywords)} lexer keywords covered")
    print(f"VJ editor grammar: {len(operator_literals)} lexer operators covered")
    print("VJ editor grammar: canonical imports, public builtin boundary, and editor pairs covered")
    return 0


if __name__ == "__main__":
    sys.exit(main())
