# VJ editor language parity plan

This plan closes the current editor defects recorded in the [source and diagnostic audit](evidence/editor-language-surface-scan-2026-12-23/findings.md). The C++ product parser and `vj check` define the currently selected language contract. The bundled TypeScript server is the default VS Code backend; native `vjls` needs its own focused check for each affected surface. The independent Rust engine is not an authority for this editor contract.

The contextual method-name changes are included in the `0.2.160` editor release. The 89 native-accepted/editor-rejected files were observations, not 89 independent tasks: workflow fixtures are duplicated between test directories and several files named `Invalid` intentionally fail semantic checks.

## Execution order

| Phase | Tasks | Dependency | Exit condition |
| --- | --- | --- | --- |
| 1. Syntax contract | EDITOR-08–EDITOR-11 | Existing contextual-name changes | Keyword positions, nested declarations, conditional compilation and EOF recovery agree with native syntax on focused positive and negative cases. |
| 2. Workflow syntax | EDITOR-12–EDITOR-13 | Phase 1 | Native-accepted workflow fixtures parse as workflow nodes in the TypeScript server, with no cascading punctuation errors; invalid controls retain a useful diagnostic. |
| 3. Semantic diagnostics | EDITOR-14–EDITOR-18 | Phase 1; Phase 2 where workflow nodes are involved | Editor diagnostics agree with `vj check` on return paths, callable signatures, bindings, scope and builtin visibility. |
| 4. Editor qualification | EDITOR-19 | Phases 1–3 | Both backends and a clean installed VSIX pass the targeted language cases; the audit is reconciled. |

## Tasks

### EDITOR-08 — Keyword positions and imports (ELS-04, ELS-05)

**Owner:** `vscode-vj/server/src/parser.ts` lexer/parser, with native token rules in `src/lexer/lexer.cpp` and `src/parser/llstar_parser.cpp` as references.

Replace the editor's permissive base-type acceptance with the native identifier-like rule. Reconcile `get` and `set` in local and struct declarations, and `from`/`as` in named imports. Keep contextual callable/member positions already fixed. Use the 477-case `keyword-position-matrix.json` to select the affected 53 probes; add a compact, maintained positive/negative matrix test. **Done when:** every mismatch is either removed or backed by a current native contract change, and legal contextual method calls remain accepted.

### EDITOR-09 — Nested module declarations (ELS-02)

**Owner:** TypeScript module and modifier parsing, plus symbol ownership.

Parse `pub mod` within modules using `tests/integration/nominalOwnership/scopeCallableEntry.vj` and `scopedDeclarationEntry.vj`. Check qualified lookup, definition and outline for nested exported callables. **Done when:** the two files parse without editor errors and named members resolve to their declaration.

### EDITOR-10 — Conditional compilation and composition (ELS-03)

**Owner:** TypeScript preprocessor/token stream and expression parser.

Minimize the failures in `examples/advanced/apiVersioning.vj` and `tests/misc/testFormatterGrammarCompositionAudit.vj`; identify the first divergent token before modifying recovery. Check the same selected branch and expression with `vj-ast`, then verify editor parsing, symbols and formatting on those two files. **Done when:** both native-accepted files have no editor parse errors and inactive branches do not create diagnostics.

### EDITOR-11 — Incomplete source recovery (ELS-06)

**Owner:** TypeScript block, struct and declaration parser.

Report a missing `}` for an unfinished function and struct at EOF, while retaining the already correct enum behavior. Keep one primary diagnostic per missing delimiter and preserve partial AST data for live editing. **Done when:** the three focused EOF cases have useful diagnostics at EOF and a closing brace clears each diagnostic.

### EDITOR-12 — Workflow controls and layout (ELS-01)

**Owner:** TypeScript workflow parser and lexer layout handling.

Implement the currently native-accepted `retry`, `timeout`/`onTimeout`, `once`, `compensate`, `wait`, `cancel`, and `choose` controls, including nested `parallel`/`race`/`join` bodies. Use the maintained `tests/workflow` cases as the source set and avoid counting identical `tests/lsp/corpus` copies twice. Preserve distinct workflow AST nodes and locations so symbols and diagnostics do not treat `wait for` as a conventional `for` loop. **Done when:** each representative control parses without cascaded `:`/`}` errors and its matching invalid fixture produces the intended diagnostic.

### EDITOR-13 — Workflow fanout and reduction (ELS-01)

**Owner:** TypeScript workflow fanout/reduce parsing and workflow diagnostics.

Reconcile `foreach`, `parallelFor`, `map ... as`, and `reduce ... with ... as` header and body rules with the native parser. Cover positive limits, missing limits, nested blocks, imported/generic/recurrent schema fixtures and cancellation/retry around fanout. **Done when:** native-accepted fanout/reduce fixtures parse as the correct nodes, and invalid input/limit fixtures fail at the header rather than producing follow-on punctuation errors.

### EDITOR-14 — Return path analysis (ELS-07)

**Owner:** `vscode-vj/server/src/diagnostics.ts` control-flow and return-type handling.

Separate generic parameters from the actual return type. Treat implicit and explicit `void` correctly. Follow all executable branches and terminating `throw`/`return`; do not count a return inside a nested function as the enclosing function's return. **Done when:** the four focused return probes agree with `vj check`, including a conditional fallthrough warning and no false missing-return warning for throwing or void functions.

### EDITOR-15 — Overloads and call arity (ELS-08, part of ELS-10)

**Owner:** TypeScript symbol table, call diagnostics and signature help.

Index legal overloads without a duplicate-function warning; check argument types and counts against all candidates. Honor default arguments and variadic parameters. Apply the same receiver-aware rules to member calls, including implicit `self`. **Done when:** `testNamedOverloads.vj`, the default-argument probe and missing-argument method probes agree with `vj check`, and signature help lists the viable overloads.

### EDITOR-16 — Binding identity, mutability and `any` (ELS-09)

**Owner:** TypeScript symbol binding and assignment diagnostics.

Resolve assignments to the lexical binding at the use site. Report writes to a local immutable binding, permit writes to a shadowing mutable local, and diagnose bare `any` assigned to a concrete target during reassignment as well as declaration. **Done when:** all three ELS-09 probes match `vj check` and shadowing does not inherit the outer binding's const state.

### EDITOR-17 — Lexical scope and member calls (ELS-10)

**Owner:** TypeScript symbol references, diagnostics and member resolution.

Stop treating a local declared in one function as available in another. Track block and function scopes during undefined-name analysis; retain legitimate imports, parameters and outer captures. Coordinate member-call validation with EDITOR-15. **Done when:** the out-of-scope `local` probe is diagnosed, a valid closure capture is accepted, and member calls use the correct owner signature.

### EDITOR-18 — Builtin visibility (ELS-11)

**Owner:** TypeScript builtin catalog and undefined-name diagnostics.

Use current native `vj check` results for unimported `print`, `println`, `eprint`, `eprintln`, `flush`, `clear`, `readln`, `len` and `str`; remove unconditional exemptions that hide undefined calls. Check `assert` separately against its actual signature. Verify imports from the relevant standard modules restore completion and definition. **Done when:** unimported names have the same availability as the product compiler and imported names resolve normally.

### EDITOR-19 — Targeted parity and installed extension acceptance

**Owner:** `scripts/tests/editor`, VSIX build workflow, and the editor audit record.

After each module, run only its new focused tests plus TypeScript compilation. At the final gate, run the maintained targeted cases through the bundled TypeScript server, native `vjls` where it advertises the same capability, and a clean VS Code profile outside the checkout. Inspect parse diagnostics, relevant semantic codes, symbols, completion, definition, signature help and formatting for cases touched by these tasks. Re-run the 4,927-file inventory and 477 keyword-position probes to reconcile the recorded mismatches, then classify remaining intentionally invalid fixtures by their expected native failure. Build the supported platform VSIXs only after source validation. **Done when:** all confirmed ELS-01–ELS-11 reproductions pass, the scan report records any remaining intentional differences, and package checks pass. This gate does not require a whole-repository test run.

## Delivery rules

Each task should land as a focused functional commit with its regression case and audit update. Keep the previous contextual-name changes intact and commit them with their editor module before broadening the parser. The active release goal authorizes local installation, VSIX packaging and Marketplace upload after the final targeted gate passes; confirm the published version and public listing after upload. Record the actual tests and targets beside each completed task; do not claim parity for a backend or platform that was not exercised.

## Current qualification

The TypeScript server changes for EDITOR-08–EDITOR-18 pass the focused syntax, semantic, contextual-name, and fanout tests on macOS ARM64. The syntax and semantic tests also pass on Linux x64 and ARM64. The 477 keyword-position probes have zero acceptance differences. A parser-only inventory of 4,937 tracked VJ files now has 22 files with errors; these are invalid or prototype inputs, including four native syntax-accepted but semantically rejected reserved-operator fixtures. No native-accepted valid workflow fixture has an editor parse error.

The `0.2.160` macOS ARM64 VSIX was installed locally and passed clean-profile editor smoke with the TypeScript and native `vjls` backends outside the checkout. The Linux x64 and ARM64 VSIXs passed the package contract; their syntax, semantic and formatter checks passed in target containers. All three packages were uploaded to Visual Studio Marketplace. The public version history lists `0.2.160`. Each target-specific public download returned a valid VSIX containing `vj-language` version `0.2.160` and the expected target platform. The publisher dashboard still reports the version as `Verifying` because Linux ARM64 remains under review. This qualification is not a whole-repository test result.
