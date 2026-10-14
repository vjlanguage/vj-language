# VJ Parser Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Maintained
**Algorithm:** LL(*) only
**Implementation:** C++20

## Contract

Every product parser entry point uses the same grammar-driven LL(*) engine:

```text
VJ source
  -> lexer
  -> token stream with lookahead
  -> LL(*) prediction and memoization
  -> grammar actions
  -> canonical AST
```

There is no recursive-descent backend and no hybrid coordinator. The public
bridge retains `ParserBackend` only as a product contract, whose sole value is
`PARSER_LLSTAR`; requests for another backend cannot compile because no such
backend is defined.

## Implementation surface

| Area | Implementation |
|---|---|
| Parser engine | `src/parser/llstar_parser.cpp` |
| Grammar | `src/parser/grammar.cpp`, `src/parser/vj_grammar*.cpp` |
| Lookahead | `src/parser/token_stream.cpp`, `src/parser/dfa_state.cpp` |
| Memoization | `src/parser/memo_table.cpp` |
| Recovery | `src/parser/llstar_error_recovery.cpp` |
| Product bridge | `src/parser/parser_bridge.cpp` |
| Public contract | `include/vj/parser_bridge.h`, `include/vj/llstar_parser.hpp` |

## Required invariants

- Product targets link only the LL(*) parser sources.
- AST construction and diagnostics come from the LL(*) grammar path.
- Parser tools use `parser_interface_create_default` or an explicit
  `PARSER_LLSTAR` request.
- Parser tests assert LL(*) behavior directly; there is no RD comparison test.

## Verification

```bash
zig build test_parser_bridge
zig build test_llstar_parser
zig build test_vj_language_contract
zig build
```
