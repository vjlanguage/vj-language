#!/usr/bin/env python3
"""Post-conversion C++ fixes for Wave 4h parser files."""
from __future__ import annotations

import re
from pathlib import Path

PARSER = Path(__file__).resolve().parents[3] / "src" / "parser"

# arena_alloc without static_cast (assignment)
ARENA_ASSIGN = re.compile(
    r"^(\s*)([\w\->\[\]\*]+)\s*=\s*arena_alloc\((.+)\);\s*$"
)

# {0} zero-init -> {}
ZERO_INIT = re.compile(r"=\s*\{0\};")

# token_history[i] address-of fix
TOKEN_HISTORY = re.compile(
    r"Token\* token = &parser->token_history\[i\];"
)


def fix_file(path: Path) -> bool:
    text = path.read_text()
    orig = text

    text = TOKEN_HISTORY.sub("Token* token = parser->token_history[i];", text)
    text = ZERO_INIT.sub("= {};", text)

    lines = text.split("\n")
    out: list[str] = []
    for line in lines:
        if "static_cast" in line or "dfa_state.cpp" in str(path):
            out.append(line)
            continue
        m = ARENA_ASSIGN.match(line)
        if m and "static_cast" not in line:
            indent, lhs, args = m.group(1), m.group(2), m.group(3)
            out.append(f"{indent}{lhs} = static_cast<{lhs.strip().split()[-1] if ' ' in lhs.strip() else 'auto'}>(arena_alloc({args}));")
            # Better: use decltype pattern for pointer lhs
            lhs_expr = lhs.strip()
            if lhs_expr.startswith("*"):
                # *children = ... -> ASTNode**
                out[-1] = f"{indent}{lhs} = static_cast<ASTNode**>(arena_alloc({args}));"
            else:
                out[-1] = f"{indent}{lhs} = static_cast<decltype({lhs})>(arena_alloc({args}));"
        else:
            out.append(line)
    text = "\n".join(out)

    # Operator precedence warnings in vj_grammar_actions
    text = text.replace(
        """                if (token && (token->type >= TOKEN_PLUS && token->type <= TOKEN_MODULO ||
                              token->type >= TOKEN_EQUAL && token->type <= TOKEN_GREATER_EQUAL)) {""",
        """                if (token && ((token->type >= TOKEN_PLUS && token->type <= TOKEN_MODULO) ||
                              (token->type >= TOKEN_EQUAL && token->type <= TOKEN_GREATER_EQUAL))) {""",
    )

    if text != orig:
        path.write_text(text)
        print(f"fixed {path.name}")
        return True
    return False


def main() -> None:
    for path in sorted(PARSER.glob("*.cpp")):
        if path.name in {
            "memo_table.cpp", "dfa_state.cpp", "parse_state.cpp", "token_stream.cpp",
            "parser_config.cpp", "parser_comments.cpp",
            "expression.cpp", "statement.cpp", "parser.cpp", "ast.cpp",
            "ast_clone.cpp", "ast_mutate.cpp", "ast_visualizer.cpp",
        }:
            continue
        fix_file(path)


if __name__ == "__main__":
    main()
