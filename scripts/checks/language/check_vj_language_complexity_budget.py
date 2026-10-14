#!/usr/bin/env python3
"""Check the frozen VJ language complexity budget against source inventories."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUDGET_PATH = ROOT / "docs/plan/vj-language-complexity-budget-2026-07-29.json"
LEXER_PATH = ROOT / "src/lexer/lexer.cpp"
TOKEN_PATH = ROOT / "include/vj/token.hpp"
GRAMMAR_PATH = ROOT / "include/vj/vj_grammar.hpp"
INVENTORY_PATH = ROOT / "docs/plan/vj-language-syntax-inventory-generated.md"
OPERATOR_MATRIX_PATH = ROOT / "docs/plan/vj-language-operator-capability-matrix.md"


def enum_members(text: str, prefix: str) -> set[str]:
    members = re.findall(rf"^\s*({re.escape(prefix)}[A-Z0-9_]+)\b", text, re.MULTILINE)
    return {member for member in members if not member.endswith("_COUNT")}


def check_equal(label: str, actual: set[str], declared: set[str], failures: list[str]) -> None:
    missing = sorted(declared - actual)
    unexpected = sorted(actual - declared)
    if missing:
        failures.append(f"{label} missing from source: {', '.join(missing)}")
    if unexpected:
        failures.append(f"{label} not declared in budget: {', '.join(unexpected)}")


def check_max(label: str, actual: int, maximum: int, failures: list[str]) -> None:
    if actual > maximum:
        failures.append(f"{label} exceeded: actual={actual} max={maximum}")


def main() -> int:
    budget = json.loads(BUDGET_PATH.read_text())
    budgets = budget["budgets"]
    failures: list[str] = []

    lexer_text = LEXER_PATH.read_text()
    token_text = TOKEN_PATH.read_text()
    grammar_text = GRAMMAR_PATH.read_text()
    inventory_text = INVENTORY_PATH.read_text()
    operator_text = OPERATOR_MATRIX_PATH.read_text()

    source_keywords = set(re.findall(r'\{"([A-Za-z_][A-Za-z0-9_]*)",\s*TokenType::KW_[A-Z0-9_]+\}', lexer_text))
    declared_keywords = set(budget["declared_lexer_keywords"])
    check_equal("lexer keywords", source_keywords, declared_keywords, failures)
    check_max("lexer keyword count", len(source_keywords), budgets["lexer_keyword_count"], failures)

    token_count = len(enum_members(token_text, "TOKEN_"))
    grammar_rule_count = len(enum_members(grammar_text, "RULE_"))
    operator_tokens = set(re.findall(r"^\| `((?:TOKEN_[A-Z0-9_]+))` \|", operator_text, re.MULTILINE))
    inventory_match = re.search(r"Total rows: (\d+)", inventory_text)
    inventory_rows = int(inventory_match.group(1)) if inventory_match else -1

    check_max("grammar token count", token_count, budgets["grammar_token_count"], failures)
    check_max("grammar rule count", grammar_rule_count, budgets["grammar_rule_count"], failures)
    check_max("operator-like token count", len(operator_tokens), budgets["operator_like_token_count"], failures)
    if inventory_rows < 0:
        failures.append("generated syntax inventory has no total row count")
    else:
        check_max("generated inventory row count", inventory_rows, budgets["generated_inventory_row_count"], failures)

    aliases = set(budget["declared_compatibility_aliases"])
    implicit_conversions = set(budget["declared_implicit_dynamic_conversions"])
    metaprogramming_layers = set(budget["declared_metaprogramming_layers"])
    check_max("compatibility alias count", len(aliases), budgets["compatibility_alias_count"], failures)
    check_max("implicit dynamic conversion count", len(implicit_conversions), budgets["implicit_dynamic_conversion_count"], failures)
    check_max("metaprogramming layer count", len(metaprogramming_layers), budgets["metaprogramming_layer_count"], failures)

    groups = budget["surface_groups"]
    seen: dict[str, str] = {}
    for group, items in groups.items():
        for item in items:
            previous = seen.get(item)
            if previous:
                failures.append(f"surface concept appears in both {previous} and {group}: {item}")
            seen[item] = group

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1

    print(f"VJ complexity budget: keywords={len(source_keywords)}/{budgets['lexer_keyword_count']}")
    print(f"VJ complexity budget: operators={len(operator_tokens)}/{budgets['operator_like_token_count']}")
    print(f"VJ complexity budget: grammar_tokens={token_count}/{budgets['grammar_token_count']} grammar_rules={grammar_rule_count}/{budgets['grammar_rule_count']}")
    print(f"VJ complexity budget: inventory_rows={inventory_rows}/{budgets['generated_inventory_row_count']} implicit_dynamic_conversions={len(implicit_conversions)}")
    print("VJ complexity budget: declared surface groups are disjoint and source growth is bounded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
