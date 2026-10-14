# Source Parser Architecture Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Selected parser architecture; source AST/parser implemented for the selected 121-file corpus
Scope: Parsing one source file into immutable syntax data for the replacement frontend

## Decision

Use a hand-written recursive-descent parser over the shared lexer token stream. Parse declarations and statements with explicit grammar functions. Parse expressions with a precedence-climbing loop, using prefix parsing for unary and primary expressions and postfix parsing for calls, indexing, member access, optional access, and construction. Every syntax node carries a source span. AST identifier names are `Name` spans into the immutable module source. The parsed module AST owns an `Arc<str>` that is also passed by shared ownership through graph loading, so syntax spans cannot outlive their backing source. Name strings are materialized only when a consumer needs owned data, such as static import resolution. Decode literal values only when semantic data must outlive the source buffer.

The parser returns a complete module syntax tree or source diagnostics. It does not return a partial module as valid input to declaration collection. The current parser reports the first syntax error per file; multi-error recovery is not implemented. Parser state is invocation-local; no global mutable token, grammar, or memo table is permitted.

The module graph owns parsed modules for the compilation session, and each module AST owns the immutable source allocation referenced by its spans. The graph loader stores the AST and derives static import edges from its import items, replacing the separate keyword scanner. Parsing produces module-local declarations and bodies. A later graph-wide declaration pass assigns symbol identities across modules before semantic checking visits every body. Parser AST nodes do not own or resolve symbols and do not encode backend operations.

## Corpus evidence

The initial source survey covered 121 non-test `.vj` files in VJBlog, `stdlib/express`, and `stdlib/std`. The lexer saw 81,440 identifier tokens with 4,918 distinct spellings, totaling 555,359 token bytes versus 71,853 bytes for the distinct spellings. This measures only the corpus token stream; it is not parser memory, RSS, startup time, or an application performance result. The source survey found approximately 3,004 function declarations, 2,151 exported declarations, 63 structs, 5 enums, and 92 `type` occurrences. Bodies commonly use `let`, `mut`, assignments, `if`/`else`, `while`, `for`, `return`, `break`, `continue`, `try`/`catch`, `throw`, and `defer`. Expressions include calls, member/index access, arrays, object literals, named struct construction, lambdas, `await`, casts with `as`, optional types/access, `??`, `===`, equality/comparison, arithmetic, and boolean operators. These counts are a migration sample, not a language specification; line/token census can include contextual uses and malformed legacy forms.

The census also found declaration spellings that must be represented deliberately, including `export async func`, `async func`, top-level `mut name = ...`, `let mut name = ...`, and parameter/result types. It disproved the assumption that explicit semicolons dominate: VJ standard-library files frequently end statements at newlines. The implemented parser supports explicit semicolons and statement boundaries at line breaks, block ends, and end of file. Its rule is expressed at parser boundaries and does not synthesize token-stream semicolons. Their semantic validity belongs to the language contract and checker, but their syntax must be explicitly recognized or rejected.

## Mature implementation evidence and transfer

- Go's compiler parser has separate grammar routines for declarations/statements and uses `binaryExpr` to parse operators by precedence. Go's compiler documentation describes a syntax tree with source positions before type checking and later IR construction. VJ adopts these separation and parsing techniques, not Go grammar, AST types, or package behavior. Sources: [Go parser](https://go.dev/src/cmd/compile/internal/syntax/parser.go), [Go compiler phases](https://go.dev/src/cmd/compile/README).
- Rust's compiler uses both source spans and interned `Symbol`s: `Span` identifies source text, while `Symbol` is an indexed interned string whose equality and hashing operate on the index. The compressed Rust `Span` is 8 bytes and uses a side interner for uncommon oversized metadata; VJ currently uses two machine-word offsets (16 bytes on the measured 64-bit target) and has no such side table. VJ adopts source spans for syntax names, then leaves semantic symbol interning open until graph-wide declaration lookup is designed. This avoids copying each spelling into parser AST nodes, while preserving the option to intern once at a later phase. Rust's global interner and span compression add synchronization/metadata complexity and are not copied without workload evidence. Sources: [rustc_lexer documentation](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_lexer/index.html), [rustc_span overview](https://doc.rust-lang.org/stable/nightly-rustc/rustc_span/index.html), [Rust `Span` representation](https://doc.rust-lang.org/stable/nightly-rustc/rustc_span/struct.Span.html), and [Rust `Symbol`](https://doc.rust-lang.org/beta/nightly-rustc/rustc_span/symbol/struct.Symbol.html).
- Swift separates a source AST, semantic checking, and SIL lowering. VJ likewise keeps parser syntax independent from checked symbols and backend IR. This avoids binding parsing to an unselected execution engine. Source: [Swift compiler architecture](https://www.swift.org/documentation/swift-compiler/).

## Syntax representation

Each syntax node carries a half-open byte span into its owning source module. Nodes use enums and vectors. Identifier fields use `Name { span }`; the module AST and graph retain a shared `Arc<str>` source owner. Import specifiers and binding spellings are copied at the graph boundary because the resolver needs owned names. Module-level items include imports, functions, variables, structs, enums, type aliases, and top-level statements. Statements include blocks, declarations, expressions, conditionals, loops, returns, loop control, and error/defer forms. Expressions include names, literals, arrays, objects, named construction, unary/binary operations, assignment, calls, member/index access, lambdas, await, casts, explicit grouping, and template literals with recursively parsed interpolation expressions. Template text segments and interpolation expressions retain spans into the original module source, including when templates are nested.

The exact admitted variants must be grounded in the corpus and a semantics decision. Unknown tokens in a syntactic position are errors; an `Other` node or token-skipping fallback is prohibited because it could allow an unchecked function body to cross the full-static-check barrier.

The syntax tree stores no inferred type, resolved module, execution tier, or runtime value. Later passes own those facts. Parentheses are retained as group nodes so source ranges remain faithful; semantic normalization may ignore the wrapper without mutating source syntax. A semantic symbol table may intern names to compact IDs once graph-wide lookup begins; its scope (module, package, or compilation session), concurrency model, and memory lifetime remain open because they affect cross-module equality and synchronization costs.

## Parsing strategy and invariants

1. Consume lexer tokens once in source order. Maintain a cursor and source-backed spans; never search the token array from the beginning for each declaration. The AST stores an `Arc<str>` clone of the same graph-owned source allocation.
2. Parse module items explicitly. An import declaration must occupy a module-item position and is represented once in the AST; the module graph consumes those import nodes instead of running a second textual scanner.
3. Parse declarations and statement forms with recursive descent. Delimited constructs own their closing-delimiter checks, so malformed nesting reports at the first relevant token.
4. Parse expressions using a precedence table plus precedence climbing. Associativity and precedence are table-driven and independently fixture-tested. Assignment and conditional/coalescing operators receive explicit associativity rules.
5. Parse postfix chains iteratively so long call/member/index chains do not recurse once per suffix. Apply an explicit nesting limit or an iterative strategy to deeply nested grouping and unary syntax; resource exhaustion is a diagnostic, not a process stack overflow.
6. Newlines remain metadata and end a statement only where the parser has completed a valid statement; explicit semicolons are also accepted. The parser does not copy Go's exact automatic-insertion token rule.
7. Every parser diagnostic has a stable source byte offset. Multi-file ordering remains the module-graph policy.
8. A parsed module is immutable after publication. The parser cannot perform I/O, resolve imports, execute initializers, or mutate runtime state.

## Rejected designs

- **One grammar-driven adaptive/LL(*) parser for every tool:** this couples the syntax owner to prediction state and tool-specific recovery while the needed VJ grammar can be parsed with explicit productions. No measured ambiguity justifies that complexity.
- **AST-shaped copy of the legacy C++ representation:** this would carry forward unverified node ownership, mutable annotations, and historical syntax assumptions instead of selecting data around the new phase barriers.
- **Import scanner plus independent full parser:** two syntax owners can disagree about which imports belong to the program. Static import declarations will be emitted by the module parser and used directly by graph construction.
- **Token skipping or permissive unknown nodes:** this conflicts with the selected guarantee that syntax and semantic errors in uncalled bodies fail before execution.
- **Pratt parser for the entire language:** a Pratt parser is suitable for expressions, but obscures declarations, statement boundaries, and context-specific productions when used as a whole-file parser. Use recursive descent for those productions and precedence climbing for expressions.

## Failure and ownership model

- Lexer failure prevents parsing that source file.
- Parser failure prevents declaration collection for that file; the module graph may report failures from other independently loaded modules, but it cannot publish a checked program.
- Import resolution consumes only successfully parsed import nodes. Invalid import syntax is a parse error, not a missing-module error.
- Parser allocation failure/resource limits abort the invocation without returning a valid partial tree.
- Source text outlives all spans, token streams, and syntax trees. Module IDs and syntax node IDs are session-local and are not serialized as stable artifact identity.

## Implementation state and migration sequence

1. Implemented: source-spanned AST with shared immutable source ownership, recursive-descent declarations/statements, precedence-climbing expressions, generic/function/union/pointer types, lambdas, control-flow statements, template interpolation expressions (including nested templates), and source diagnostics. Focused tests cover declaration shapes, precedence, lambda/function types, generic enums, union aliases, malformed expressions and interpolation offsets, escaped and nested templates, and import AST extraction.
2. Implemented: graph loading stores the AST and derives imports from AST nodes, eliminating the independent lexical import scanner.
3. Implemented for the current sample: a regression test parses all 121 non-test `.vj` files in VJBlog, Express, and `stdlib/std`. This does not establish complete language coverage or semantic correctness.
4. Remaining: broaden fixtures from an explicit language contract and identify omitted features outside the selected corpus before declaring parser completeness.
5. Build graph-wide declaration collection and the eager checker over parsed modules. Prove called and uncalled body errors prevent an effect sentinel from running.
6. Only after syntax and static-check coverage gates pass, connect an executable backend and benchmark ordinary `vj run` against the fixed equivalent workload.

## Acceptance

- Every file in the current 121-file sample parses completely; the lexer/parser never skips unrecognized tokens. This is a corpus gate, not the full language acceptance gate.
- AST spans are valid UTF-8 byte boundaries and remain within their owning immutable source.
- Operator precedence and associativity are verified by tree-shape fixtures, including `??`, strict equality, logical operators, arithmetic, assignment, and casts where those forms are admitted.
- Parser errors have deterministic byte offsets and do not produce a valid module AST.
- Static imports used by graph construction are exactly the import declarations represented by the AST.
- Parser throughput/memory can be profiled after correctness, but no performance improvement is claimed from parser structure alone.
