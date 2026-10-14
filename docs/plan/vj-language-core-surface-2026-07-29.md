# VJ Core Language Surface Classification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Status:** Frozen for `VJLANG-FOUNDATION-002`  
**Authority:** Product-level classification layered over the machine-generated
syntax inventory and operator capability matrix.

The machine-generated inventory answers whether a token, grammar rule, or AST
kind has an implementation owner. This document answers a different question:
which implemented surfaces belong to the simple VJ core, which are advanced
language features, which belong in libraries, and which must remain reserved or
deferred. It does not replace executable grammar status.

## 1. Classification rules

| Class | Meaning |
| --- | --- |
| `core` | A normal VJ program should be able to use it without opting into an advanced model. |
| `advanced` | An implemented language capability with a higher learning or semantic cost; it must remain narrowly specified. |
| `compatibility` | An existing spelling retained for migration or contextual naming; it must not create a second semantic model. |
| `library` | Product capability owned by the standard library/runtime, not by new language syntax. |
| `reserved` | Lexed or recognized only to produce a stable diagnostic; it is not a usable feature. |
| `deferred` | A proposed capability with no current product contract; it must not appear as implemented. |

## 2. Core language

### Control and values

`if`, `else`, `elif`, `while`, `for`, `in`, `break`, `continue`, `return`,
`match`, `let`, `let mut`, `const`, literals, interpolation, arrays, tuples,
open `object` values, grouping, lambdas, calls, indexing, member access,
assignment, arithmetic, comparison, logical operators, nullability,
`?.`, `??`, `?:`, and `defer`.

These are the default vocabulary for ordinary product code. Their semantics
must remain understandable without knowing the compiler internals.

### Product data and modules

`struct`, `enum`, `type` aliases, function types, unions, `func`, `import`,
`export`, `from`, `as`, `pub`, `mod`, `try`, `catch`, `finally`, and `throw`.

These form the minimum product model for data, composition, module boundaries,
and failure handling.

## 3. Advanced language surface

The following are implemented but are not part of the smallest teaching path:

- generics, constraints, monomorphization, and generic type composition;
- `interface` and `impl` conformance;
- enum payload patterns, guards, OR-patterns, and exhaustive matching;
- `operator` overloading;
- `comptime` evaluation and language `macro` declarations/calls;
- pointer/reference type forms;
- `readonly` fields and static implementation details where their current
  owner contract is explicit;
- preprocessor directives.

Advanced does not mean experimental. Each advanced surface needs its own
semantic, VM/native, formatter, editor, and diagnostic evidence. Advanced
features must not silently change the rules of core code.

## 4. Compatibility and contextual spellings

| Spelling | Classification | Rule |
| --- | --- | --- |
| `fn` | compatibility | Alias of `func`, not a second function model. Formatter output is canonical `func`. |
| bare `mut` | compatibility/deferred cleanup | Canonical declaration is `let mut`; existing bare-`mut` handling remains a separately tracked convergence surface. |
| `get`, `set` | contextual | May be names after a declaration or member access; accessor declarations are not active. |
| `new`, `delete` | contextual/reserved | May be contextual names where the grammar permits names; expression forms are reserved and rejected. |
| `super` | contextual/reserved | Used for `pub(super)` visibility; it is not a class-inheritance expression. |

These spellings must not be documented as independent language concepts.

## 5. Reserved and deferred language surface

The following are not current VJ product features:

- `use` declarations;
- `typeof` and `instanceof` expressions;
- expression-level `new` and `delete`;
- accessor declarations using `get`/`set`;
- declaration-level `static` where no active owner exists;
- value-level pointer/address/dereference operations;
- Map/Set type-literal syntax;
- language-level `async`, `await`, `Promise`, `Result`, or `Option` syntax;
- class inheritance and `super` expressions;
- default exports and wildcard imports where the current contract rejects them.

They may remain lexer tokens or parser recovery forms, but they must produce a
clear diagnostic and must not be taught by the reference, formatter, snippets,
or editor parser as working product features.

## 6. Library-owned product capabilities

The following belong in stable libraries/runtime contracts before they become
language syntax:

- file, network, time, process, and terminal I/O;
- JSON and other serialization formats;
- Map/Set implementations and domain collections;
- threads, tasks, synchronization, channels, and cancellation;
- graphics, audio, input, and game/platform APIs;
- database, HTTP, WebSocket, and industrial integrations;
- logging, testing, profiling, and deployment helpers.

If a library contract cannot provide the required safety or clarity, it may
propose a language feature through a new bounded owner task. Domain breadth by
itself is not a reason to add a keyword.

## 7. Duplicate-concept policy

The following policy is now fixed for surface cleanup:

1. Keep `func` as the canonical teaching and formatter spelling; retain `fn`
   only as a compatibility alias until a separately approved removal plan.
2. Keep one mutability model: immutable `let`, mutable `let mut`, and compile-
   time `const`. Do not add another declaration spelling.
3. Keep one module model: canonical `import`/`export`/`from`/`as`/`pub`/`mod`.
   Do not revive `use` or default-export semantics as hidden aliases.
4. Keep one managed-memory model: GC by default; pointer/reference types do
   not imply an unimplemented borrow checker.
5. Keep preprocessor, `macro`, and `comptime` as separate explicitly owned
   layers; no new metaprogramming layer may be added by analogy.

## 8. Consistency gate

The following checks are the minimum evidence for this classification:

```text
python3 scripts/checks/language/check_vj_syntax_inventory.py
python3 scripts/checks/language/check_vj_language_grammar_contract.py
python3 scripts/checks/language/check_vj_editor_grammar_contract.py
```

The editor parser must reject reserved `use` declarations and reserved
expression forms with diagnostics. The editor lexer may retain contextual
keywords for recovery, but it must not add keywords absent from the canonical
C++ lexer.
