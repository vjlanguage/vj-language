# VJ Parser Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## C++ parser entry point

The C++ launcher creates a `ParserSession` with a preprocessor. The session
calls the LL(*) parser for programs, statements, expressions, declarations,
and types. The grammar constructors define the productions and their actions.
[Launcher](../../src/main.cpp) · [Session](../../src/parser/parser_session.cpp) ·
[Grammar registration](../../src/parser/vj_grammar.cpp)

## Verification

The parser session tests cover program parsing, preprocessor expansion, and
typed diagnostics. The language contract gate includes a scan for retired
parser APIs and dependencies.
[Session tests](../../tests/doctest/parser/test_parser_session.cpp) ·
[Language contract build steps](../../build/tests/lsp_contract.zig) ·
[Retired parser check](../../scripts/checks/language/check_vj_llstar_only_migration.py)
