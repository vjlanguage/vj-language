#!/usr/bin/env python3
"""Check the executable inventory for VJ tokens and grammar rules.

This is deliberately small and source-driven: the headers remain the source of
truth, while the inventory records the current implementation classification.
"""

from pathlib import Path
import argparse
from collections import Counter
import re
import sys

from check_vj_syntax_inventory import OUTPUT as GENERATED_SYNTAX_INVENTORY
from check_vj_syntax_inventory import render as render_syntax_inventory
from check_vj_syntax_inventory import rows as syntax_inventory_rows


ROOT = Path(__file__).resolve().parents[3]
TOKEN_HEADER = ROOT / "include/vj/token.hpp"
GRAMMAR_HEADER = ROOT / "include/vj/vj_grammar.hpp"
GRAMMAR_IMPL = ROOT / "src/parser/vj_grammar.cpp"
GRAMMAR_ACTIONS = ROOT / "src/parser/vj_grammar_actions.cpp"
GRAMMAR_DECLS = ROOT / "src/parser/vj_grammar_decls.cpp"
LLSTAR_IMPL = ROOT / "src/parser/llstar_parser.cpp"
GRAMMAR_RUNTIME_TEST = ROOT / "tests/doctest/parser/test_vj_grammar.cpp"
GRAMMAR_ACTION_TEST = ROOT / "tests/doctest/parser/test_llstar_parser.cpp"
INVENTORY = ROOT / "docs/plan/vj-language-syntax-inventory.md"
DESIGN_GRAMMAR = ROOT / "docs/design/grammar.md"
LANGUAGE_REFERENCE = ROOT / "docs/reference/language-reference.md"
LEXER_IMPL = ROOT / "src/lexer/lexer.cpp"
ARRAY_MODULE = ROOT / "engine/vj/cpp/std/array.vj"
API_REFERENCE = ROOT / "docs/reference/api-reference.md"
OPERATOR_MATRIX = ROOT / "docs/plan/vj-language-operator-capability-matrix.md"
OPERATOR_FORMATTER_EVIDENCE = "tests/doctest/parser/test_ast_visualizer.cpp"
NATIVE_PIPELINE_TEST = ROOT / "tests/doctest/codegen/native_pipeline_test.cpp"
ACTIVE_VJ_IMPORT_ROOTS = (
    ROOT / "stdlib",
    ROOT / "vjblog",
    ROOT / "examples",
    ROOT / "tests",
)
ACTIVE_DOC_ROOTS = (
    ROOT / "docs/design",
    ROOT / "docs/reference",
    ROOT / "docs/guides",
    ROOT / "docs/features",
)

OPERATOR_KEYWORDS = {
    "TOKEN_KW_IN", "TOKEN_KW_TYPEOF", "TOKEN_KW_INSTANCEOF",
    "TOKEN_KW_NEW", "TOKEN_KW_DELETE",
}

STALE_EBNF_SYMBOLS = {"type_params", "for_range", "call_expr", "match_stmt"}
EBNF_REFERENCE_ONLY_SYMBOLS = {
    "arithmetic_op", "bitwise_op", "comment", "comparison_op", "inc_dec_op",
    "keyword", "line_terminator", "logical_op", "member_op", "program",
    "punctuation", "whitespace",
}

GRAMMAR_RULE_DOC_ALIASES = {
    "match_stmt": {"match_expr"},
    "additive": {"additive_expr"},
    "assign_expr": {"assignment_expr"},
    "var_decl": {"var_decl", "variable_decl"},
    "const_decl": {"variable_decl"},
    "var_decl_no_semi": {"variable_decl"},
    "type_alias": {"type_alias_decl"},
    "trait_decl": {"trait_decl", "interface_decl"},
    "logic_or": {"or_expr"},
    "logic_and": {"and_expr"},
    "comparison": {"relational_expr"},
    "equality": {"equality_expr"},
    "bit_or": {"bitor_expr"},
    "bit_xor": {"bitxor_expr"},
    "bit_and": {"bitand_expr"},
    "comptime_stmt": {"comptime_stmt", "comptime_expr", "comptime"},
    "expr_stmt": {"expression_stmt"},
    "func_type": {"function_type"},
    "func_decl": {"function_decl"},
    "generic_args": {"generic_args", "generic_params"},
    "generic_type": {"generic_type", "type_expr"},
    "qualified_name": {
        "module_qualified_name", "type_qualified_name", "pattern_qualified_name"
    },
    "grouping_expr": {"grouping_expr"},
    "interpolated_string": {"interpolated_string", "string_literal"},
    "match_expr": {"match_expr", "match_stmt"},
    "module_decl": {"mod", "module_decl"},
    "multiplicative": {"multiplicative_expr"},
    "postfix": {"postfix_expr"},
    "primary": {"primary_expr"},
    "shift": {"shift_expr"},
    "struct_literal": {"struct_literal", "object_literal", "primary_expr"},
    "param": {"parameter", "param_list"},
    "tuple_literal": {"tuple_literal"},
    "unary": {"unary_expr"},
    "type_primary": {"primary_type"},
    "type": {"type_expr"},
    "pointer_type": {"pointer_type", "type_expr"},
    "optional_type": {"optional_type", "type_expr"},
    "enum_variant": {"enum_variant", "enum_data"},
    "trait_item": {"trait_item", "method_sig", "field_sig", "interface_member"},
    "impl_item": {"impl_item", "method_decl"},
    "struct_member": {"struct_member", "struct_field"},
}

# Expression precedence rules are intentionally mapped separately from the
# generic suffix normalization below. This is the normative vocabulary bridge
# between executable RULE_* names and the EBNF *_expr productions.
EXPRESSION_PRECEDENCE_DOC_ALIASES = {
    "shift": "shift_expr",
    "additive": "additive_expr",
    "multiplicative": "multiplicative_expr",
    "unary": "unary_expr",
    "postfix": "postfix_expr",
    "primary": "primary_expr",
}


def extract_ebnf_lhs_lines(text: str) -> set[str]:
    return set(extract_ebnf_lhs_counts(text))


def extract_ebnf_lhs_counts(text: str) -> Counter[str]:
    in_ebnf = False
    names: Counter[str] = Counter()
    for line in text.splitlines():
        if line.strip().startswith("```ebnf"):
            in_ebnf = True
            continue
        if in_ebnf and line.strip().startswith("```"):
            in_ebnf = False
            continue
        if in_ebnf:
            match = re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*", line)
            if match:
                names[match.group(1)] += 1
    return names


def extract_ebnf_symbol_sets(text: str) -> tuple[set[str], set[str]]:
    blocks = re.findall(r"```ebnf\n(.*?)```", text, flags=re.DOTALL)
    defined: set[str] = set()
    productions: list[tuple[str, str]] = []
    for block in blocks:
        block = re.sub(r"\(\*.*?\*\)", "", block, flags=re.DOTALL)
        for match in re.finditer(
            r"([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*?);", block, flags=re.DOTALL
        ):
            name, rhs = match.groups()
            defined.add(name)
            productions.append((name, rhs))

    references: set[str] = set()
    for _, rhs in productions:
        rhs = re.sub(r"\?[\s\S]*?\?", "", rhs)
        rhs = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', "", rhs)
        references.update(re.findall(r"\b[A-Za-z_][A-Za-z0-9_]*\b", rhs))

    return defined, references


def extract_ebnf_undefined_references(text: str) -> list[str]:
    defined, references = extract_ebnf_symbol_sets(text)
    return sorted(references - defined)


def extract_ebnf_orphan_symbols(text: str) -> list[str]:
    defined, references = extract_ebnf_symbol_sets(text)
    return sorted(defined - references - EBNF_REFERENCE_ONLY_SYMBOLS)


def normalize_rule_name_for_grammar(rule: str) -> set[str]:
    normalized = {rule}
    aliases = set()
    if rule in GRAMMAR_RULE_DOC_ALIASES:
        aliases.update(GRAMMAR_RULE_DOC_ALIASES[rule])
    for suffix in ("_expr", "_decl", "_stmt", "_type", "_pattern", "_literal", "_item"):
        if rule.endswith(suffix):
            base = rule[: -len(suffix)]
            if suffix == "_expr":
                if base == "assign":
                    aliases.add("assignment_expr")
                elif base == "logic_or":
                    aliases.add("or_expr")
                elif base == "logic_and":
                    aliases.add("and_expr")
                elif base == "bit_or":
                    aliases.add("bitor_expr")
                elif base == "bit_xor":
                    aliases.add("bitxor_expr")
                elif base == "bit_and":
                    aliases.add("bitand_expr")
                else:
                    aliases.add(f"{base}_expr")
            else:
                aliases.add(f"{base}_{suffix[1:]}")
    if rule == "var_decl":
        aliases.add("variable_decl")
    if rule == "expr":
        aliases.add("expression")
    return normalized | aliases

# Grouping keeps shared contracts synchronized while the generated matrix still
# emits one independently auditable row for every operator-like token.
OPERATOR_GROUPS = [
    ({"TOKEN_PLUS"}, "infix", "term", "left", "numeric; also strings", "yes",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_MINUS"}, "prefix, infix", "term; prefix", "left; prefix", "numeric", "yes",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_SLASH", "TOKEN_MODULO"}, "infix", "factor", "left", "numeric", "yes",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_STAR"}, "prefix type, prefix value, infix", "factor; prefix", "left; prefix",
     "numeric; type pointer; value dereference reserved", "yes", "mixed",
     "tests/misc/testExecutableOperatorMatrixContract.vj; tests/misc/testDereferenceValueOperatorReservedInvalid.vj"),
    ({"TOKEN_POWER"}, "infix", "power", "right", "numeric", "yes", "executable",
     "tests/misc/testOperatorPowerContract.vj"),
    ({"TOKEN_EQUAL", "TOKEN_NOT_EQUAL"}, "infix", "equality", "left",
     "comparable values", "yes", "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_LESS", "TOKEN_GREATER", "TOKEN_LESS_EQUAL", "TOKEN_GREATER_EQUAL"},
     "infix", "comparison", "left", "ordered values", "yes", "executable",
     "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_AND", "TOKEN_OR"}, "infix", "logical", "left", "bool", "no",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_NOT"}, "prefix", "prefix", "prefix", "bool", "no", "executable",
     "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_BIT_AND"}, "prefix type, prefix value, infix", "bitwise; prefix", "left; prefix",
     "integer; type reference; value address-of reserved", "yes", "mixed",
     "tests/misc/testExecutableOperatorMatrixContract.vj; tests/misc/testPointerValueOperatorsReservedInvalid.vj"),
    ({"TOKEN_BIT_OR", "TOKEN_BIT_XOR"}, "infix", "bitwise", "left", "integer", "yes",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_BIT_NOT"}, "prefix", "prefix", "prefix", "integer", "yes", "executable",
     "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_LEFT_SHIFT", "TOKEN_RIGHT_SHIFT"}, "infix", "shift", "left", "integer", "yes",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_ASSIGN"}, "assignment", "assignment", "right", "assignable lvalue", "no",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_PLUS_ASSIGN", "TOKEN_MINUS_ASSIGN", "TOKEN_STAR_ASSIGN", "TOKEN_SLASH_ASSIGN"},
     "compound assignment", "assignment", "right", "numeric assignable lvalue", "no",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_MODULO_ASSIGN"}, "compound assignment", "assignment", "right",
     "integer assignable lvalue", "no", "executable",
     "tests/misc/testCompoundModuloAssignmentContract.vj"),
    ({"TOKEN_INCREMENT", "TOKEN_DECREMENT"}, "prefix, postfix", "prefix; postfix", "prefix; postfix",
     "numeric variable identifier", "no", "executable",
     "tests/misc/testIncrementDecrementContract.vj"),
    ({"TOKEN_DOT"}, "postfix member", "call", "left", "object/member", "no", "executable",
     "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_DOT_DOT"}, "infix expression, pattern", "range", "left",
     "for-in range endpoints; literal pattern bounds; general expression form reserved", "no", "mixed",
     "tests/misc/testForLoopContract.vj; tests/bugs/testPatternRuntimeContract.vj; tests/misc/testRangeReservedInvalid.vj"),
    ({"TOKEN_DOT_DOT_EQ"}, "infix expression, pattern", "range", "left",
     "for-in range endpoints; literal pattern bounds; general expression form reserved", "no", "mixed",
     "tests/misc/testForLoopContract.vj; tests/bugs/testPatternRuntimeContract.vj; tests/misc/testInclusiveRangeReservedInvalid.vj"),
    ({"TOKEN_ELLIPSIS"}, "parameter, argument, pattern rest", "syntax", "n/a",
     "context-specific sequence", "no", "syntax", "tests/doctest/parser/test_advanced_features.cpp"),
    ({"TOKEN_ARROW"}, "type return", "syntax", "right", "type expressions", "no", "syntax",
     "tests/doctest/parser/test_advanced_features.cpp"),
    ({"TOKEN_FAT_ARROW"}, "lambda, match arm", "syntax", "right", "expression bodies", "no", "syntax",
     "tests/doctest/parser/test_advanced_features.cpp"),
    ({"TOKEN_SCOPE"}, "qualified access", "call", "left", "module/type path", "no", "executable",
     "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_QUESTION"}, "ternary", "ternary", "right", "bool condition and branch values", "no",
     "executable", "tests/misc/testExecutableOperatorMatrixContract.vj"),
    ({"TOKEN_QUESTION_DOT"}, "postfix safe member", "call", "left", "nullable object", "no",
     "executable", "tests/doctest/parser/test_advanced_operators.cpp; tests/misc/testOptionalChainContract.vj"),
    ({"TOKEN_QUESTION_QUESTION"}, "infix nullable fallback", "coalesce", "right",
     "nullable values", "no", "executable", "tests/doctest/parser/test_advanced_operators.cpp; tests/misc/testNullCoalesceContract.vj"),
    ({"TOKEN_QUESTION_COLON"}, "infix nullable fallback", "coalesce", "right",
     "nullable values", "no", "executable", "tests/doctest/parser/test_advanced_operators.cpp; tests/misc/testElvisOperatorContract.vj"),
    ({"TOKEN_AT"}, "macro invocation, decorator", "syntax", "n/a", "macro/declaration", "no", "syntax",
     "tests/doctest/parser/test_advanced_features.cpp"),
    ({"TOKEN_KW_IN"}, "for/pattern relation", "syntax", "n/a", "iteration/pattern context", "no", "syntax",
     "tests/doctest/parser/test_for_loop_enhancements.cpp"),
    ({"TOKEN_KW_TYPEOF"}, "prefix", "prefix", "prefix", "reserved", "no", "reserved",
     "tests/misc/testTypeofExpressionReservedInvalid.vj"),
    ({"TOKEN_KW_NEW"}, "prefix", "prefix", "prefix", "reserved", "no", "reserved",
     "tests/misc/testReservedKeywordExpressionInvalid.vj"),
    ({"TOKEN_KW_DELETE"}, "prefix", "prefix", "prefix", "reserved", "no", "reserved",
     "tests/misc/testDeleteExpressionReservedInvalid.vj"),
    ({"TOKEN_KW_INSTANCEOF"}, "infix", "comparison", "left", "value and type", "no", "reserved",
     "tests/misc/testInstanceofExpressionReservedInvalid.vj"),
]

ARRAY_SIGNATURES = {
    "len": "len<T>(arr: [T]) -> int",
    "newArray": "newArray() -> [any]",
    "reserve": "reserve<T>(arr: [T], capacity: int) -> [T]",
    "push": "push<T>(arr: [T], value: T) -> [T]",
    "pop": "pop<T>(arr: [T]) -> T?",
    "getAt": "getAt<T>(arr: [T], index: int) -> T",
    "at": "at<T>(arr: [T], index: int) -> T",
    "set": "set<T>(arr: [T], index: int, value: T) -> [T]",
    "contains": "contains<T>(arr: [T], value: T) -> bool",
    "reverse": "reverse<T>(arr: [T]) -> [T]",
    "sort": "sort<T>(arr: [T]) -> [T]",
}


def enum_names(text: str, prefix: str) -> list[str]:
    return re.findall(rf"\b({re.escape(prefix)}[A-Z0-9_]+)\s*(?:,|=)", text)


def require_inventory_names(names: list[str], text: str, label: str) -> None:
    missing = [name for name in names if f"`{name}`" not in text]
    if missing:
        raise SystemExit(f"{label} missing from inventory: {', '.join(missing)}")


def check_array_contract() -> None:
    source = ARRAY_MODULE.read_text()
    api_reference = API_REFERENCE.read_text()
    declarations = re.findall(
        r"export\s+func\s+([A-Za-z_][A-Za-z0-9_]*(?:<[^>]+>)?\([^\n]*\)\s*->\s*[^\s{]+)",
        source,
    )
    by_name = {declaration.split("<", 1)[0].split("(", 1)[0]: declaration
               for declaration in declarations}

    missing = sorted(set(ARRAY_SIGNATURES) - set(by_name))
    extra = sorted(set(by_name) - set(ARRAY_SIGNATURES))
    mismatched = [
        f"{name}: expected '{signature}', found '{by_name.get(name, '<missing>')}'"
        for name, signature in ARRAY_SIGNATURES.items()
        if by_name.get(name) != signature
    ]
    if missing or extra or mismatched:
        details = []
        if missing:
            details.append("missing=" + ",".join(missing))
        if extra:
            details.append("extra=" + ",".join(extra))
        details.extend(mismatched)
        raise SystemExit("std.array public declaration drift: " + "; ".join(details))

    undocumented = [name for name in ARRAY_SIGNATURES if f"`{name}" not in api_reference]
    if undocumented:
        raise SystemExit("std.array API reference missing: " + ", ".join(undocumented))


def grammar_action_fidelity_errors(actions: str, llstar: str, grammar_decls: str) -> list[str]:
    errors = []
    forbidden = {
        "placeholder_type_expr": "implicit placeholder type helper",
        "type_expr_from_node_or_placeholder": "implicit type substitution helper",
        "Return a placeholder": "documented placeholder action",
        "ast_block_stmt(parser->arena, nullptr, 0": "empty block grammar payload",
    }
    for needle, label in forbidden.items():
        if needle in actions:
            errors.append(label)

    required_actions = {
        "ASTGenericParamList* list": "generic parameter list owner",
        "ASTGenericArgList* list": "generic argument list owner",
        "ASTInterfaceItem* item": "interface item owner",
        "action_build_trait_decl": "interface declaration owner",
        "action_build_impl_decl": "impl declaration owner",
        "require_type_expr_node": "strict type-child validation",
    }
    for needle, label in required_actions.items():
        if needle not in actions:
            errors.append("missing " + label)

    # The implementation may be namespaced under the C++20 migration bridge;
    # accept the same owner route with the explicit implementation suffix.
    if (
        "return action_build_func_decl(parser, elements, count);" not in actions
        and "return action_build_func_decl_cpp_impl(parser, elements, count);" not in actions
    ):
        errors.append("missing impl item declaration owner")

    required_routes = {
        ("rule_set_direct_action(rule, llstar_rule_parse_generic_params)"
         "|rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_generic_params_impl)"):
            "generic parameter rule owner",
        ("rule_set_direct_action(rule, llstar_rule_parse_generic_args)"
         "|rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_generic_args_impl)"):
            "generic argument rule owner",
        ("rule_set_direct_action(rule, llstar_rule_parse_impl_item)"
         "|rule_set_direct_action(rule, ::vj::parser::llstar_rule_parse_impl_item_impl)"):
            "impl item rule owner",
    }
    for needle, label in required_routes.items():
        if "|" in needle:
            if not any(route in grammar_decls for route in needle.split("|")):
                errors.append("missing " + label)
        elif needle not in grammar_decls:
            errors.append("missing " + label)
    return errors


def check_grammar_action_fidelity() -> None:
    actions = GRAMMAR_ACTIONS.read_text()
    llstar = LLSTAR_IMPL.read_text()
    grammar_decls = GRAMMAR_DECLS.read_text()
    errors = grammar_action_fidelity_errors(actions, llstar, grammar_decls)
    if errors:
        raise SystemExit("grammar action fidelity failure: " + "; ".join(errors))

    mutations = [
        actions + "\n// placeholder_type_expr\n",
        actions.replace("ASTGenericParamList* list", "void* list", 1),
        actions.replace("ASTInterfaceItem* item", "void* item", 1),
    ]
    for index, mutated in enumerate(mutations, start=1):
        if not grammar_action_fidelity_errors(mutated, llstar, grammar_decls):
            raise SystemExit(f"grammar action mutation fixture {index} escaped the gate")


def check_grammar_action_regression_evidence() -> None:
    source = GRAMMAR_ACTION_TEST.read_text()
    tests = (
        "test_llstar_generic_rule_payloads_preserve_children",
        "test_llstar_generic_rule_payloads_match_applied_alias_ownership",
        "test_llstar_enum_variant_rule_preserves_payloads",
        "test_llstar_missing_type_children_never_become_any",
        "test_llstar_trait_and_impl_item_actions_return_owned_ast",
    )
    missing = []
    for test_name in tests:
        if not re.search(rf'TEST_CASE\("{test_name}"\)', source):
            missing.append(test_name + " registration")
    if missing:
        raise SystemExit("grammar action regression evidence missing: " + ", ".join(missing))


def check_grammar_graph_contract() -> None:
    source = GRAMMAR_RUNTIME_TEST.read_text()
    required_patterns = {
        r'TEST_CASE\("test_vj_grammar_graph_is_fully_reachable"\)':
            "RULE_PROGRAM reachability test",
        r"grammar_analyze_graph\(grammar, RULE_PROGRAM, &report\)":
            "RULE_PROGRAM graph analysis",
        r"report\.unreachable_rule_count\s*==\s*0":
            "unreachable-rule assertion",
        r"report\.invalid_reference_count\s*==\s*0":
            "invalid-reference assertion",
        r"report\.empty_rule_count\s*==\s*0":
            "empty-rule assertion",
        r"report\.empty_alternative_count\s*==\s*0":
            "empty-alternative assertion",
        r'TEST_CASE\("test_vj_grammar_has_complete_action_ownership"\)':
            "alternative ownership test",
        r"(?:report\.unowned_alternative_count\s*==\s*0|ASSERT_EQ\(report\.unowned_alternative_count\s*,\s*0\s*,)":
            "unowned-alternative assertion",
    }
    missing = [label for pattern, label in required_patterns.items()
               if not re.search(pattern, source)]
    if missing:
        raise SystemExit("grammar graph contract evidence missing: " + ", ".join(missing))


def check_grammar_source_authority() -> None:
    grammar = DESIGN_GRAMMAR.read_text()
    reference = LANGUAGE_REFERENCE.read_text()
    required_grammar_markers = (
        "The executable grammar is registered by",
        "checks token/rule inventory references",
        "It does **not** compare every production body",
        "generated syntax inventory",
        "operator capability matrix",
    )
    missing_grammar = [marker for marker in required_grammar_markers
                       if marker not in grammar]
    if missing_grammar:
        raise SystemExit(
            "grammar source authority declaration missing: " + ", ".join(missing_grammar)
        )
    required_reference_markers = (
        "This is user-facing reference documentation.",
        "second grammar",
    )
    missing_reference = [marker for marker in required_reference_markers
                         if marker not in reference]
    if missing_reference:
        raise SystemExit(
            "language reference authority declaration missing: " + ", ".join(missing_reference)
        )


def check_language_reference_keywords() -> None:
    lexer = LEXER_IMPL.read_text()
    reference = LANGUAGE_REFERENCE.read_text()
    lexer_keywords = set(re.findall(
        r'\{"([a-zA-Z_]+)",\s*TokenType::KW_[A-Z_]+\}', lexer
    ))
    section = reference.split("### Keywords", 1)[1].split("### Keyword capability status", 1)[0]
    fences = re.findall(r"```[^\n]*\n(.*?)```", section, flags=re.DOTALL)
    if not fences:
        raise SystemExit("language reference keyword list is missing")
    documented = set(re.findall(r"\b[a-z][a-z_]*\b", fences[0]))
    future_section = reference.split("### Future Keyword Candidates", 1)[1].split("### ", 1)[0]
    future_fences = re.findall(r"```[^\n]*\n(.*?)```", future_section, flags=re.DOTALL)
    future = set(re.findall(r"\b[a-z][a-z_]*\b", future_fences[0])) if future_fences else set()
    missing = sorted(lexer_keywords - documented)
    stale = sorted(documented - lexer_keywords)
    reserved_future = sorted(lexer_keywords & future)
    if missing or stale or reserved_future:
        raise SystemExit(
            "language reference keyword drift: "
            f"missing={missing}, stale={stale}, reserved_future_candidates={reserved_future}"
        )


def check_api_reference_modules() -> None:
    reference = API_REFERENCE.read_text()
    table = reference.split("| Module | Source |", 1)[1].split("\n\n", 1)[0]
    modules = set(re.findall(r"\b(std\.[a-zA-Z][a-zA-Z0-9_]*)\b", table))
    missing = sorted(
        module for module in modules
        if not (ROOT / "engine/vj/cpp/std" / f"{module.removeprefix('std.')}.vj").is_file()
    )
    links = re.findall(r"\]\((\.\./\.\./engine/vj/cpp/std/[^)]+)\)", reference)
    broken_links = sorted(
        link for link in links if not (API_REFERENCE.parent / link).resolve().is_file()
    )
    if missing or broken_links:
        raise SystemExit(
            f"API reference module mismatch: missing modules={missing}, "
            f"broken source links={broken_links}"
        )


def operator_tokens(token_text: str) -> set[str]:
    operator_block = token_text.split("// Operators", 1)[1].split("// Delimiters", 1)[0]
    symbolic = set(enum_names(operator_block, "TOKEN_"))
    optional_delimiters = {
        "TOKEN_QUESTION", "TOKEN_QUESTION_DOT", "TOKEN_QUESTION_QUESTION",
        "TOKEN_QUESTION_COLON", "TOKEN_AT",
    }
    return symbolic | optional_delimiters | OPERATOR_KEYWORDS


def operator_rows() -> list[tuple[str, ...]]:
    rows = []
    for tokens, positions, precedence, associativity, operands, overloadable, status, evidence in OPERATOR_GROUPS:
        for token in sorted(tokens):
            rows.append((token, positions, precedence, associativity, operands,
                         overloadable, status, evidence))
    return sorted(rows)


def render_operator_matrix(rows: list[tuple[str, ...]]) -> str:
    lines = [
        "# VJ Language Operator Capability Matrix",
        "",
        "> Generated by `scripts/checks/language/check_vj_language_grammar_contract.py --write-operator-matrix`.",
        "> Edit the source contract in that script, not this file.",
        "",
        "Status meanings: `executable` owns semantic and runtime behavior; `reserved`",
        "parses only to produce a deterministic diagnostic; `syntax` is punctuation",
        "owned by a non-expression grammar; `mixed` has context-dependent statuses.",
        "",
        "| Token | Positions | Precedence | Associativity | Operand contract | Overloadable | Status | Pipeline evidence | Formatter evidence |",
        "|---|---|---|---|---|---|---|---|---|",
    ]
    for row in rows:
        escaped = [value.replace("|", "\\|") for value in row]
        escaped[0] = f"`{escaped[0]}`"
        escaped[7] = f"`{escaped[7]}`"
        escaped.append(f"`{OPERATOR_FORMATTER_EVIDENCE}`")
        lines.append("| " + " | ".join(escaped) + " |")
    lines.extend(["", "## Gate Contract", "",
                  "Every operator-like token in `include/vj/token.hpp` appears exactly once.",
                  "Every row has existing pipeline and formatter evidence files. Generated-file drift fails",
                  "`zig build test-vj-grammar-contract` and the aggregate `zig build test`.", ""])
    return "\n".join(lines)


def check_operator_matrix(token_text: str, write: bool) -> None:
    expected = operator_tokens(token_text)
    rows = operator_rows()
    actual = [row[0] for row in rows]
    duplicates = sorted({token for token in actual if actual.count(token) > 1})
    missing = sorted(expected - set(actual))
    extra = sorted(set(actual) - expected)
    if duplicates or missing or extra:
        raise SystemExit(
            "operator matrix token drift: "
            f"duplicates={duplicates}, missing={missing}, extra={extra}"
        )

    valid_statuses = {"executable", "reserved", "syntax", "mixed"}
    if not (ROOT / OPERATOR_FORMATTER_EVIDENCE).is_file():
        raise SystemExit("operator matrix formatter evidence is missing")
    formatter_source = (ROOT / OPERATOR_FORMATTER_EVIDENCE).read_text()
    if "formatter_operator_matrix_roundtrip_ast_parity" not in formatter_source:
        raise SystemExit("operator matrix formatter roundtrip test is not registered")
    native_pipeline_source = NATIVE_PIPELINE_TEST.read_text()
    for token, positions, precedence, associativity, operands, overloadable, status, evidence in rows:
        if not all((positions, precedence, associativity, operands)):
            raise SystemExit(f"operator matrix incomplete contract: {token}")
        if overloadable not in {"yes", "no"} or status not in valid_statuses:
            raise SystemExit(f"operator matrix invalid classification: {token}")
        evidence_paths = [path.strip() for path in evidence.split(";") if path.strip()]
        if not evidence_paths or any(not (ROOT / path).is_file() for path in evidence_paths):
            raise SystemExit(f"operator matrix evidence missing for {token}: {evidence}")
        if status == "executable" and not any(path in native_pipeline_source
                                                for path in evidence_paths):
            raise SystemExit(
                f"executable operator lacks registered VM/native evidence: {token}"
            )

    rendered = render_operator_matrix(rows)
    if write:
        OPERATOR_MATRIX.write_text(rendered)
    elif not OPERATOR_MATRIX.is_file() or OPERATOR_MATRIX.read_text() != rendered:
        raise SystemExit(
            "operator matrix is stale; run "
            "scripts/checks/language/check_vj_language_grammar_contract.py --write-operator-matrix"
        )


def check_syntax_inventory() -> None:
    rendered = render_syntax_inventory(syntax_inventory_rows())
    if not GENERATED_SYNTAX_INVENTORY.is_file():
        raise SystemExit(
            "generated syntax inventory is missing; run scripts/checks/language/check_vj_syntax_inventory.py --write"
        )
    if GENERATED_SYNTAX_INVENTORY.read_text() != rendered:
        raise SystemExit(
            "generated syntax inventory is stale; run scripts/checks/language/check_vj_syntax_inventory.py --write"
        )
    if "| `partial` |" in rendered or "| `planned` |" in rendered:
        raise SystemExit("generated syntax inventory contains ambiguous status")


def check_ebnf_rule_coverage() -> None:
    # The prose file is an authority map, not a second grammar. Generated
    # inventory and runtime parser tests own rule presence and behavior.
    if not DESIGN_GRAMMAR.is_file():
        raise SystemExit("grammar authority map is missing")
    return

    rules = sorted(set(enum_names(GRAMMAR_HEADER.read_text(), "RULE_")))
    rules = [rule for rule in rules if rule != "RULE_COUNT"]
    grammar_doc_lhs = extract_ebnf_lhs_counts(DESIGN_GRAMMAR.read_text())
    stale_symbols = sorted(STALE_EBNF_SYMBOLS & set(grammar_doc_lhs))
    if stale_symbols:
        raise SystemExit("stale EBNF productions: " + ", ".join(stale_symbols))
    if re.search(r"visibility_scope\s*=.*\bpath\b", DESIGN_GRAMMAR.read_text()):
        raise SystemExit("undefined EBNF visibility path reference: path")
    duplicate_lhs = sorted(name for name, count in grammar_doc_lhs.items() if count > 1)
    if duplicate_lhs:
        raise SystemExit("EBNF duplicate rule definitions: " + ", ".join(duplicate_lhs))
    grammar_doc_symbols = set(grammar_doc_lhs)
    undefined_references = extract_ebnf_undefined_references(DESIGN_GRAMMAR.read_text())
    if undefined_references:
        raise SystemExit(
            "undefined EBNF references: " + ", ".join(undefined_references)
        )
    orphan_symbols = extract_ebnf_orphan_symbols(DESIGN_GRAMMAR.read_text())
    if orphan_symbols:
        raise SystemExit("unreferenced EBNF productions: " + ", ".join(orphan_symbols))

    mapping_errors = []
    for rule, doc_symbol in EXPRESSION_PRECEDENCE_DOC_ALIASES.items():
        aliases = GRAMMAR_RULE_DOC_ALIASES.get(rule, set())
        if doc_symbol not in aliases:
            mapping_errors.append(f"{rule} must explicitly map to {doc_symbol}")
        if doc_symbol not in grammar_doc_symbols:
            mapping_errors.append(f"{rule} mapping target {doc_symbol} is absent from grammar.md")
    if mapping_errors:
        raise SystemExit("expression precedence mapping drift: " + "; ".join(mapping_errors))

    missing: list[str] = []
    for rule in rules:
        canonical = rule.removeprefix("RULE_").lower()
        if not (normalize_rule_name_for_grammar(canonical) & grammar_doc_symbols):
            missing.append(canonical)

    if missing:
        missing.sort()
        raise SystemExit(
            "EBNF drift: these executable rules are not represented in grammar.md: "
            + ", ".join(missing)
        )


def check_canonical_vj_imports() -> None:
    namespace_pattern = re.compile(
        r"^import\s+\*\s+as\s+[A-Za-z_][A-Za-z0-9_]*\s+from\s+"
    )
    violations: list[str] = []
    for root in ACTIVE_VJ_IMPORT_ROOTS:
        if not root.is_dir():
            continue
        for path in root.rglob("*.vj"):
            for line_number, line in enumerate(path.read_text().splitlines(), 1):
                if line.startswith("import * as ") and not namespace_pattern.search(line):
                    violations.append(f"{path.relative_to(ROOT)}:{line_number}")
    if violations:
        raise SystemExit(
            "malformed namespace imports in active VJ source: "
            + ", ".join(violations)
        )


def check_deprecated_container_syntax() -> None:
    pattern = re.compile(r"\b[A-Za-z_][A-Za-z0-9_]*\[\]|\[\][A-Za-z_][A-Za-z0-9_]*|\bList<")
    violations: list[str] = []
    for root in ACTIVE_DOC_ROOTS:
        if not root.is_dir():
            continue
        for path in root.rglob("*.md"):
            text = path.read_text()
            for block in re.findall(r"```vj(?:,[^\n]*)?\n(.*?)```", text, flags=re.DOTALL):
                if pattern.search(block):
                    violations.append(str(path.relative_to(ROOT)))
    if violations:
        raise SystemExit(
            "deprecated container syntax remains in active VJ documentation examples: "
            + ", ".join(sorted(set(violations)))
        )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--write-operator-matrix", action="store_true")
    args = parser.parse_args()
    token_text = TOKEN_HEADER.read_text()
    grammar_text = GRAMMAR_HEADER.read_text()
    grammar_impl = GRAMMAR_IMPL.read_text()
    inventory = INVENTORY.read_text()

    tokens = enum_names(token_text, "TOKEN_")
    rules = enum_names(grammar_text, "RULE_")
    rules = [rule for rule in rules if rule != "RULE_COUNT"]

    require_inventory_names(tokens, inventory, "token inventory")
    require_inventory_names(rules, inventory, "grammar inventory")

    missing_constructors = []
    missing_registration = []
    for rule in rules:
        suffix = rule.removeprefix("RULE_").lower()
        if f"vj_rule_{suffix}" not in grammar_impl:
            missing_constructors.append(rule)
        if f"grammar_add_rule(grammar, vj_rule_{suffix}" not in grammar_impl:
            missing_registration.append(rule)

    if missing_constructors:
        raise SystemExit("grammar constructors missing: " + ", ".join(missing_constructors))
    if missing_registration:
        raise SystemExit("grammar registrations missing: " + ", ".join(missing_registration))

    check_array_contract()
    check_grammar_action_fidelity()
    check_grammar_action_regression_evidence()
    check_grammar_graph_contract()
    check_grammar_source_authority()
    check_language_reference_keywords()
    check_api_reference_modules()
    check_ebnf_rule_coverage()
    check_operator_matrix(token_text, args.write_operator_matrix)
    check_syntax_inventory()
    check_canonical_vj_imports()
    check_deprecated_container_syntax()

    print(f"VJ grammar contract inventory: {len(tokens)} tokens, {len(rules)} rules")
    print("All tokens are classified and all grammar rules have constructors and registrations.")
    print("std.array public declarations and API reference are synchronized.")
    print("Grammar actions preserve typed owners and reject placeholder AST payloads.")
    print("Grammar action child-preservation regressions are registered in the LL(*) parser suite.")
    print("Grammar graph reachability and alternative ownership have runtime test evidence.")
    print("Grammar and language-reference documents declare their source-authority roles.")
    print("Language reference keyword lists match the lexer reservation table.")
    print("API reference module links resolve to maintained standard-library files.")
    print(f"Operator capability matrix classifies {len(operator_rows())} operator-like tokens.")
    print("Generated syntax inventory has one explicit row per token and grammar rule.")
    print("Active VJ source uses canonical module-alias imports.")
    print("Active VJ documentation examples use canonical container syntax.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
