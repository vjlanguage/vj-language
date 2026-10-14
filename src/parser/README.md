# VJ LL(*) Parser

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

The VJ product has one maintained parser algorithm: grammar-driven LL(*) with
memoization, adaptive prediction, and structured error recovery.

## Pipeline

```text
source -> lexer -> token stream -> LL(*) prediction -> grammar action -> AST
```

The parser is assembled from:

- `llstar_parser.cpp` — parser engine and rule execution;
- `grammar.cpp` and `vj_grammar*.cpp` — grammar and AST actions;
- `token_stream.cpp` — lookahead and token history;
- `dfa_state.cpp` — prediction cache and DFA support;
- `memo_table.cpp` — memoized rule results;
- `llstar_error_recovery.cpp` — diagnostics and recovery;
- `parser_session.cpp` — the typed `vj::parser::ParserSession` API used by all
  compiler and tooling consumers.

All compiler and tooling entry points use `vj::parser::ParserSession` from
`include/vj/parser/parser_session.hpp`. LL(*) is the only parser algorithm.
The legacy recursive-descent, hybrid, and C bridge interfaces are not part of
the source tree or build graph.

## Verification

```bash
zig build test_parser_session
zig build test_llstar_parser
zig build test_vj_language_contract
zig build
```
