# VJ grammar authority

The executable grammar is registered by `build/runtime.zig` from the rule IDs in [`vj_grammar.hpp`](../../include/vj/vj_grammar.hpp), constructors in [`src/parser/vj_grammar.cpp`](../../src/parser/vj_grammar.cpp) and its `vj_grammar_*.cpp` modules, then consumed by the default LL(*) parser in [`llstar_parser.cpp`](../../src/parser/llstar_parser.cpp).

[`check_vj_language_grammar_contract.py`](../../scripts/checks/language/check_vj_language_grammar_contract.py), run by `zig build test-vj-grammar-contract`, checks token/rule inventory references, rule constructors and registrations, EBNF symbol integrity, selected grammar/action contracts, operator classification, and generated syntax inventory. It does **not** compare every production body with the executable grammar. Use the [generated syntax inventory](../plan/vj-language-syntax-inventory-generated.md) for token and rule coverage and the [operator capability matrix](../plan/vj-language-operator-capability-matrix.md) for operator status and precedence. Neither generated table specifies complete production bodies.

For user-facing syntax and examples, see the [language reference](../reference/language-reference.md). Parser and editor grammars are separate consumers; their contract checks do not make either document an executable source of truth.
