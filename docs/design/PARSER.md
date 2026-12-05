# VJ Parser Design

This page maps the selected C++ parser implementation. The
[`grammar.md`](grammar.md) page documents the executable grammar's source
owners.

## Parser owner

The C++ launcher creates `ParserSession` with a preprocessor. The session
delegates program, statement, expression, declaration, and type parsing to the
LL(*) parser. Grammar constructors register productions and actions.
[Launcher](../../src/main.cpp) · [Session API](../../include/vj/parser/parser_session.hpp) ·
[Session implementation](../../src/parser/parser_session.cpp) ·
[Grammar registration](../../src/parser/vj_grammar.cpp)

## Verification

The parser session tests cover program parsing, preprocessor expansion, and
typed diagnostics. The grammar contract and retired-parser checks are registered
in the language contract build steps.
[Session tests](../../tests/doctest/parser/test_parser_session.cpp) ·
[Language contract build steps](../../build/tests/lsp_contract.zig) ·
[Grammar contract](../../scripts/checks/language/check_vj_language_grammar_contract.py) ·
[Retired parser check](../../scripts/checks/language/check_vj_llstar_only_migration.py)
