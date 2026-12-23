## [0.2.161] - 2026-12-23

- Correct mutable binding diagnostics for `mut` declarations and typed `for in` bindings.
- Preserve `async` on struct and implementation methods so valid `await` expressions are accepted.
- Resolve local callable shadowing, optional parameter types, and function values without false call errors.

## [0.2.160] - 2026-12-23

- Recognize contextual parameter and qualified type names supported by the native parser, and preserve semantic method highlighting for keyword-shaped names.
- Retain inline struct methods in their owner’s symbol list for editor navigation and highlighting.
- Locate interface method names correctly with `fn` and multiline declarations.
- Accept contextual API names such as `use` in function declarations, interface methods, and member access, matching the native parser.
- Match native keyword and import positions, nested modules, and incomplete block diagnostics.
- Select active preprocessor branches and parse workflow controls, choices, fan-out, and reduction without cascading errors.
- Align return, overload, call argument, binding, scope, and builtin diagnostics with the compiler on targeted cases.

## [0.2.159] - 2026-12-22

- Update Marketplace links to the official VJ website, documentation, and public release repository.

## [0.2.158] - 2026-12-22

- Use the VJ website mark for the extension and VJ source file icons.

## [0.2.157] - 2026-12-22

- Preserve the receiver type while completing incomplete member access such as `leaf.` and `leaf?.` in native vjls.
- Provide module and member completion and definition navigation for compiled Rust standard libraries outside the source checkout.
- Align numeric literal diagnostics and operator highlighting with the compiler and add destructuring and record-match snippets.

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

## [0.2.156] - 2026-08-02

### Added
- **Map/Set Variables expand** — generation-tagged `typedMap*` / `typedSet*`
  handles display as `Map(n)` / `Set(n)` and expand in the Variables panel;
  bare small ints no longer collide with live slots. Rebuild `vj` after
  pulling the runtime/debugger fix.

## [0.2.155] - 2026-08-02

### Added
- **gotoTargets / goto + stepInTargets** — jump IP within the current function
  to a breakable line; list CALL sites on the current line and `stepIn` with
  `targetId` (steps over other calls on the way). Rebuild `vj` after pulling
  the debugger fix.

## [0.2.154] - 2026-08-02

### Added
- **Evaluate calls** — Debug Console / evaluate can invoke callables
  (`helper(41)`, nested `helper(helper(1))`) via `vj_vm_call_value` while
  paused; nested stops are suppressed. Rebuild `vj` after pulling the
  debugger fix.

## [0.2.153] - 2026-08-02

### Added
- **Disassemble + readMemory** — DAP `disassemble` / `readMemory` against
  bytecode `m{module}:{offset}` refs from `stackTrace` (uses
  `bc_disassemble_instruction`). Rebuild `vj` after pulling the debugger fix.

## [0.2.152] - 2026-08-02

### Added
- **Cancel + evaluate assignment** — DAP `cancel` cooperatively interrupts a
  running continue/step and terminates the session; Debug Console / evaluate
  accepts path assignments (`p.x = 5`, not `==`). Rebuild `vj` after pulling
  the debugger fix.

## [0.2.151] - 2026-08-02

### Added
- **Exception filter conditions** — DAP `filterOptions.condition` on
  `caught` / `uncaught` / `all` exception filters; falsey conditions skip the
  stop. Rebuild `vj` after pulling the debugger fix.

## [0.2.150] - 2026-08-02

### Added
- **Instruction breakpoints** — DAP `setInstructionBreakpoints` against
  `instructionPointerReference` values from `stackTrace`
  (`m{module}:{offset}`). Rebuild `vj` after pulling the debugger fix.

## [0.2.149] - 2026-08-02

### Added
- **Modules / loaded sources** — DAP `modules` and `loadedSources` list
  VM-loaded BCModules (name + source path). Rebuild `vj` after pulling the
  debugger fix.

## [0.2.148] - 2026-08-02

### Added
- **Array expand / index paths** — non-empty arrays expand in Variables as
  `[0]`…`[n]`; `setVariable`, evaluate, and watch paths accept `items[i]`
  (and mixes like `p.items[0]`). Rebuild `vj` after pulling the debugger fix.

## [0.2.147] - 2026-08-02

### Added
- **Richer debugger evaluate / conditions** — `vj_debugger_eval` now supports
  dotted paths (`p.x`), unary `+/-`, and arithmetic `+ - * / %` alongside the
  existing comparisons and `&&` / `||`. Rebuild `vj` after pulling the debugger
  fix.

## [0.2.146] - 2026-08-02

### Added
- **Nested field data breakpoints** — Variables-panel child fields resolve to
  dotted paths (`p.x`) for value-change watchpoints. Rebuild `vj` after pulling
  the debugger fix.

## [0.2.145] - 2026-08-02

### Added
- **Breakpoint locations** — DAP `supportsBreakpointLocationsRequest`; returns
  unique source lines that have bytecode debug mappings in a line range.
  Rebuild `vj` after pulling the debugger fix.

## [0.2.144] - 2026-08-02

### Added
- **Debug Console completions** — DAP `supportsCompletionsRequest`; suggests
  paused locals/globals by prefix and object fields after `parent.`. Rebuild
  `vj` after pulling the debugger fix.

## [0.2.143] - 2026-08-02

### Added
- **Exception info** — DAP `supportsExceptionInfoRequest`; after an exception
  stop, `exceptionInfo` returns id/description/breakMode plus message and
  stackTrace details (caught vs uncaught). Rebuild `vj` after pulling the
  debugger fix.

## [0.2.142] - 2026-08-02

### Added
- **Logpoints** — DAP `supportsLogPoints`; breakpoint `logMessage` emits a
  console Output event (with `{var}` interpolation) and continues without
  stopping. Also surfaces the `caught` exception filter in the adapter UI.
  Rebuild `vj` after pulling the debugger fix (ignore-count logpoint hack
  removed).

## [0.2.141] - 2026-08-02

### Added
- **Nested object field edit** — expandable struct/object locals expose child
  `variablesReference`s; DAP `setVariable` on a field updates the live object
  (also `name.path` via evaluate/get). Rebuild `vj` after pulling the debugger
  fix.

## [0.2.140] - 2026-08-02

### Added
- **Data breakpoints (watchpoints)** — DAP `supportsDataBreakpoints` is on;
  Variables-panel value-change watches call `dataBreakpointInfo` /
  `setDataBreakpoints` and the VM polls watched locals/globals for writes.
  Stops report `reason: "data breakpoint"`. Rebuild `vj` after pulling the
  debugger fix.

## [0.2.139] - 2026-08-02

### Added
- **Richer debugger conditions / evaluate** — VM `vj_debugger_eval` now accepts
  quoted string compares, identifier-to-identifier compares, parentheses, and
  `&&` / `||` (plus existing `!` / relational forms). Rebuild `vj` after
  pulling the debugger fix.

## [0.2.138] - 2026-08-02

### Added
- **Set variable** — DAP `supportsSetVariable` is on; Variables-panel edits call
  `setVariable` and update in-scope locals (else globals). Values parse as int,
  float, `true`/`false`, `null`/`nil`, or quoted strings. Rebuild `vj` after
  pulling the debugger fix.

## [0.2.137] - 2026-08-02

### Added
- **Exception breakpoints** — DAP `setExceptionBreakpoints` filters `all` /
  `uncaught` (and `caught`) pause at throw sites in the VM. Caught stops resume
  into the catch handler; uncaught stops stay inspectable until continue, then
  terminate. Rebuild `vj` after pulling the debugger fix.

## [0.2.136] - 2026-08-02

### Added
- **Expression-level incremental LSP parsing** — edits that stay inside a
  statement's expression children reuse sibling subexpressions and only reparse
  the dirty expression span (`incrementalGrain: "expression"`). Binding renames
  and other statement-header edits still use statement-grain reparse.

## [0.2.135] - 2026-08-02

### Added
- **Comment semantic tokens** — the LSP lexer keeps `//` / `/* */` / `///`
  comments as `COMMENT` tokens (trivia for parsing) and emits `comment`
  semantic spans, with the `documentation` modifier on doc comments. Multi-line
  block comments are split per source line.

## [0.2.134] - 2026-08-02

### Added
- **Statement-level incremental LSP parsing** — when an edit stays inside a
  single function/macro body, unchanged sibling statements are reused and only
  the dirty statement span is reparsed (`incrementalGrain: "statement"`).
  Signature/brace edits and unbalanced fragments still fall back to top-level
  decl reparse.

## [0.2.133] - 2026-08-02

### Added
- **Function breakpoints** — DAP `supportsFunctionBreakpoints` is on; the VM
  matches `VJ_BP_FUNCTION` at function-relative PC 0 (not module offset 0).
  `setBreakpoints` / `setFunctionBreakpoints` clear only their own type so they
  no longer wipe each other. Rebuild `vj` after pulling the debugger fix.

## [0.2.132] - 2026-08-02

### Added
- **Richer LSP semantic tokens** — lexer keywords/modifiers, operators,
  string/number literals, preprocessor lines, and builtin type names are emitted
  alongside symbol-table spans (TextMate still covers comments/punctuation).

## [0.2.131] - 2026-08-02

### Fixed
- **Export rename/refs from importers** — Rename and Find All References on a
  non-aliased named import of an exported symbol now update the definition file
  and all open/closed importers (not only when started from the definition).
  Non-exported symbols remain same-document by file-privacy design.

## [0.2.130] - 2026-08-02

### Added
- **Top-level incremental LSP parsing** — `validateDocument` caches the last
  parse per URI and reuses unchanged top-level declarations when edits are
  small; dirty decls are reparsed as a fragment (keyword spans included via
  previous-sibling boundaries). Large rewrites still fall back to a full parse.

## [0.2.129] - 2026-08-02

### Fixed
- **Debugger stepping and conditional line breakpoints** — VM interpreter now
  polls the attached debugger, `vj_interpret_step` executes a real instruction,
  DAP `condition` / numeric `hitCondition` reach the VM, and the extension
  advertises step over/in/out plus conditional breakpoints. Function
  breakpoints remain unsupported.

## [0.2.128] - 2026-08-02

### Fixed
- **Format Document no longer warns that comments are stripped** — toolchain
  `vjfmt` preserves comments (including struct field leading/trailing). The
  obsolete modal warning was removed; rebuild `vjfmt`/`vj_core` after pulling
  the formatter fix.

## [0.2.127] - 2026-08-02

### Fixed
- **Imported overloaded signature help** — named and module-alias calls resolve
  all exported free-function overloads from the imported module AST and pick
  `activeSignature` by call arity (same as local overloads).

## [0.2.126] - 2026-08-02

### Fixed
- **Interface method semantic tokens / outline** — `interface` `MethodSignature`s
  are nested `method` symbols (name anchored after `func `), so document outline
  and LSP semantic tokens cover the declaration; call-site `recv.method` tokens
  include interface method names alongside `impl` methods.

## [0.2.125] - 2026-08-02

### Fixed
- **LSP pegging one CPU core / orphan language servers** — workspace symbol
  indexing parses on-disk `.vj` files at startup. Match-pattern loops in
  `parseStructPattern` / `parseArrayPattern` / constructor patterns could spin
  forever when they hit:
  - struct rest `Point { x: 3, y: matchedY, .. }`
  - identifier ranges `{ value: lower..=6 }`
  - rest-not-last arrays `{ items: [head, ...tail, last] }`
  Reproducers in-tree included
  `tests/misc/testStructPatternNativeContract.vj` and the
  `testCrossModuleGenericEnumMixedPattern*Invalid.vj` fixtures. While the
  parser blocked the event loop, `--clientProcessId` could not reap the
  process, so closed Cursor windows left full-core orphans (especially after
  repeated local VSIX installs). Fix: parse struct `..` / identifier `..=`
  ranges, keep pattern loops advancing on unexpected tokens, and reject
  rest-not-last with progress. Regression:
  `Parse struct rest and identifier range match patterns without hanging`.
  Evidence after fix: full workspace index (~1600 `.vj`) ~0.6–1.2s; live LSP
  idle at ~0% CPU.

## [0.2.124] - 2026-08-01

### Fixed
- **Interface method references / rename / highlight** — interface
  `MethodSignature`s are callables with a receiver type, so Find All References,
  rename, and document highlight cover the definition and typed `recv.method`
  call sites (same path as `impl` methods).

## [0.2.123] - 2026-08-01

### Fixed
- **Overloaded signature help** — bare `foo(` collects all same-name free
  `func`/`macro` overloads from the AST (not `impl` methods) and picks
  `activeSignature` by call arity.

## [0.2.122] - 2026-08-01

### Fixed
- **Interface method hover / signature / definition** — `recv.method` on an
  interface-typed receiver resolves the interface `MethodSignature` for hover,
  signature help, and go-to-definition (local or imported).

## [0.2.121] - 2026-08-01

### Fixed
- **Interface method member completion** — `recv.` on an interface-typed
  receiver offers that interface’s method signatures (local or imported).

## [0.2.120] - 2026-08-01

### Fixed
- **Impl method semantic tokens** — `impl` methods are symbol-kind `method` and
  receive `method` semantic tokens at the declaration and same-document
  `recv.method` call sites.

## [0.2.119] - 2026-08-01

### Fixed
- **Impl method reference code lens** — shows reference counts on `impl` method
  names (typed call sites + importers of an exported receiver type).

## [0.2.118] - 2026-08-01

### Fixed
- **Impl method document highlight** — highlights the method definition (Write)
  and typed `recv.method` call sites (Read) in the current document.

## [0.2.117] - 2026-08-01

### Fixed
- **Impl method rename** — rename on an `impl` method definition or `recv.method`
  call rewrites the method name at the definition and typed call sites; call-site
  ranges target the method identifier (not the whole call).

## [0.2.116] - 2026-08-01

### Fixed
- **Impl method Find All References** — on an `impl` method definition or
  `recv.method` call, references include the definition and typed call sites in
  the defining file plus importers of an exported receiver type.

## [0.2.115] - 2026-08-01

### Fixed
- **Impl method member completion** — `recv.` / `arr[i].` offer concrete `impl`
  methods (local or imported type) alongside struct fields, with signatures in
  completion detail.

## [0.2.114] - 2026-08-01

### Fixed
- **Method hover / go-to-definition** — `recv.method` resolves local or imported
  concrete `impl` methods for hover signatures and definition navigation when
  the receiver type is known.

## [0.2.113] - 2026-08-01

### Fixed
- **Method call signature help** — `recv.method(` resolves local or imported
  concrete `impl` methods (after module-alias function lookup misses); leading
  `self` / `Self` is omitted from the call-site parameter list.

## [0.2.112] - 2026-08-01

### Fixed
- **Call hierarchy imported method receivers** — prepare/outgoing for
  `recv.method()` resolve `impl` methods on imported concrete types
  (named import / module-alias type spellings) in the exporting module.

## [0.2.111] - 2026-08-01

### Fixed
- **Unreachable code quick fix** — offers "Remove unreachable code" to delete the
  dead statement line from an `unreachable-code` diagnostic.

## [0.2.110] - 2026-08-01

### Fixed
- **Unreachable after match** — statements after a `match` where every arm body
  exits via `return`/`throw` (or nested exiting control flow) are reported
  unreachable.

## [0.2.109] - 2026-08-01

### Fixed
- **Unreachable after try/catch** — statements after a `try`/`catch` where the
  try body and every catch exit (and there is no non-exiting `finally`) are
  reported unreachable.

## [0.2.108] - 2026-08-01

### Fixed
- **Signature help rest parameters** — extra positional arguments after a
  variadic `name: T...` parameter keep highlighting the rest slot.

## [0.2.107] - 2026-08-01

### Fixed
- **Unreachable after if/else** — statements after an `if`/`else` (or `elif`)
  chain where every branch ends in `return`/`throw` are reported unreachable.

## [0.2.106] - 2026-08-01

### Fixed
- **Workspace symbol fuzzy ranking** — Go to Symbol in Workspace matches camel /
  boundary subsequences (e.g. `cfs` → `createFooSomething`) and ranks prefix /
  substring hits above weaker matches.

## [0.2.105] - 2026-08-01

### Fixed
- **Signature help named parameters** — `name = expr` call arguments highlight the
  matching parameter (not just positional comma index).
- **Unreachable code** — warns on statements after an unconditional `return` or
  `throw` in the same block.

## [0.2.104] - 2026-08-01

### Fixed
- **Go to Implementation / type hierarchy** — `impl Interface for Type` in an
  importer is listed even when `Type` is only imported (not declared locally);
  resolves to the exported type when possible, otherwise the impl site.
- **Parser** — `impl Interface for alias.Type` keeps the qualified concrete
  type name after `for` (was truncating to the module alias).

## [0.2.103] - 2026-08-01

### Fixed
- **Call hierarchy cross-file methods** — Show Call Hierarchy incoming for an
  `impl` method on an exported type includes `recv.method()` callers in open
  and indexed closed importers (named import, `as` alias, `alias.Type`).

## [0.2.102] - 2026-08-01

### Fixed
- **Format Document import sorting** — after `vjfmt`, Format Document applies the
  same organize-imports sort used by the Source Action (path order + named
  specifier order).

## [0.2.101] - 2026-08-01

### Fixed
- **Go to Implementation (cross-file inherent)** — on an exported concrete type,
  lists `impl Type` / `impl alias.Type` blocks in open and indexed closed
  importers.

## [0.2.100] - 2026-08-01

### Fixed
- **Signature help default parameters** — parameter defaults (`name: T = expr`)
  are preserved from the AST and shown in local and imported function
  signatures.

## [0.2.99] - 2026-08-01

### Fixed
- **Call hierarchy chained receivers** — `a.b.method()` resolves through field
  chains to the impl method for incoming, outgoing, and prepare.

## [0.2.98] - 2026-08-01

### Fixed
- **Go to Implementation (inherent impl)** — on a concrete type, jumps to
  same-document `impl Type { … }` blocks (without `for`).

## [0.2.97] - 2026-08-01

### Fixed
- **Call hierarchy prepare on call sites** — Show Call Hierarchy from
  `recv.method()` / `alias.member()` call sites prepares the resolved method
  or imported export.

## [0.2.96] - 2026-08-01

### Fixed
- **Extract function multi-statement** — Extract Function accepts statement
  blocks, captures free locals/params, and refuses extracts that would leave
  selected bindings referenced after the selection.

## [0.2.95] - 2026-08-01

### Fixed
- **Extract function captures** — Extract Function passes enclosing params and
  prior locals used by the selected expression into the new `func`.

## [0.2.94] - 2026-08-01

### Fixed
- **Reference code lenses (exports)** — lenses on exported declarations include
  open and indexed closed importer references in the count and peek list.

## [0.2.93] - 2026-08-01

### Fixed
- **Call hierarchy method calls** — `recv.method()` resolves to same-document
  `impl Type` / `impl Interface for Type` methods for incoming and outgoing
  Call Hierarchy (via binding type of `recv`).

## [0.2.92] - 2026-08-01

### Fixed
- **Call hierarchy module-scope callers** — top-level / module-scope call sites
  appear under a synthetic `<module>` incoming caller (SymbolKind.Module).

## [0.2.91] - 2026-08-01

### Fixed
- **Type hierarchy imported supertypes** — Show Type Hierarchy supertypes for a
  concrete type resolve `impl` interface spellings from named imports, `as`
  aliases, and `alias.Interface` to the exported interface declaration.

## [0.2.90] - 2026-08-01

### Fixed
- **Type hierarchy cross-file subtypes** — Show Type Hierarchy subtypes for an
  exported interface include concrete types from open and indexed closed
  importers (same import spellings as Go to Implementation).

## [0.2.89] - 2026-08-01

### Fixed
- **Go to Implementation (cross-file)** — on an exported interface, lists
  concrete types from `impl` blocks in open and indexed closed importers
  (named import, `as` alias, and `alias.Interface`).

## [0.2.88] - 2026-08-01

### Fixed
- **Call hierarchy cross-file incoming** — Show Call Hierarchy incoming calls
  for exported functions include callers in open and indexed closed importers
  (`named`, `as` alias, and `alias.member()`).

## [0.2.87] - 2026-08-01

### Fixed
- **Call hierarchy module-alias calls** — outgoing calls include
  `alias.member()` and navigate to the exported function in the aliased module.

## [0.2.86] - 2026-08-01

### Fixed
- **Go to Type Definition (imports)** — when the type lives in an imported
  module, jump to the exported `struct` / `enum` / `interface` / `type` there.

## [0.2.85] - 2026-08-01

### Added
- **Go to Type Definition** — from a binding jumps to its resolved type
  declaration (`Point`, `Point?`, `[Point]`, qualified tails).

## [0.2.84] - 2026-08-01

### Added
- **Go to Implementation** — on an interface, jumps to concrete types from
  same-document `impl Interface for Type` blocks.

## [0.2.83] - 2026-08-01

### Fixed
- **Reference code lenses** — wire `connection.onCodeLens` so the advertised
  lenses actually appear (0.2.82 registered the capability without a handler).

## [0.2.82] - 2026-08-01

### Added
- **Reference code lenses** — top-level functions/types show same-document
  reference counts; click opens the references peek.

## [0.2.81] - 2026-08-01

### Added
- **Closed-file find references** — Find All References on an exported symbol
  includes open and on-disk importers (import specifier + local / alias uses).

## [0.2.80] - 2026-08-01

### Added
- **Closed-file rename** — renaming an exported symbol also updates on-disk
  importers from the workspace index (import specifier + local usages), not
  only open editors.

## [0.2.79] - 2026-08-01

### Added
- **Workspace symbol index** — indexes on-disk `.vj` files (skipping
  `node_modules` / `zig-out` / …) so Go to Symbol in Workspace finds
  closed-file top-level declarations; refreshes on watched file changes.

## [0.2.78] - 2026-08-01

### Added
- **Type hierarchy** — Show Type Hierarchy for local structs/interfaces/enums
  using `impl Interface for Type` edges (supertypes / subtypes).

## [0.2.77] - 2026-08-01

### Added
- **Extract function** — refactor code action wraps a selected expression in a
  new `func extractedFn() { return … }` above the enclosing function and
  replaces the selection with `extractedFn()`.

## [0.2.76] - 2026-08-01

### Added
- **Extract variable** — refactor code action turns a selected expression into
  `let extracted = …` on the line above (skips bare identifiers / unbalanced text).

## [0.2.75] - 2026-08-01

### Added
- **Call hierarchy** — same-document Show Call Hierarchy for local functions
  (incoming callers and outgoing callees via `CallExpression` sites).

## [0.2.74] - 2026-08-01

### Added
- **Semantic tokens** — LSP semantic highlighting for functions, structs, enums,
  variables, parameters, and other symbol kinds (declarations + references).

## [0.2.73] - 2026-08-01

### Added
- **Organize Imports** — source action sorts contiguous import blocks by path
  and sorts named `{ … }` specifiers alphabetically (VS Code Organize Imports).

## [0.2.72] - 2026-08-01

### Added
- **Inlay type hints** — untyped `let` / if-let bindings show inferred `: T`
  when the LSP knows a concrete type (skip `unknown` / explicit annotations).

## [0.2.71] - 2026-08-01

### Added
- **Linked editing ranges** — editing a locally defined identifier updates other
  same-document occurrences together (requires a local definition; ≥2 refs).

## [0.2.70] - 2026-08-01

### Added
- **Selection ranges** — Expand Selection / smart select walks nested AST
  spans from the expression under the cursor out to the enclosing declaration.

## [0.2.69] - 2026-08-01

### Added
- **Comment folding** — multi-line `/* … */` and consecutive `//` / `///` runs
  fold alongside AST region folds.

## [0.2.68] - 2026-08-01

### Added
- **Import document links** — quoted import paths resolve to existing modules
  and are clickable (Cmd/Ctrl-click) when the target file exists.

## [0.2.67] - 2026-08-01

### Added
- **Folding ranges** — multi-line functions, structs, blocks, control-flow, and
  match/try regions fold from the AST.

## [0.2.66] - 2026-08-01

### Added
- **Document highlight** — same-document occurrence highlighting for the
  identifier under the cursor (definitions as Write, uses as Read).

## [0.2.65] - 2026-08-01

### Fixed
- **If-let binding inference** — `if (let p = Point { … })` infers `p` from the
  initializer (same expression inference path as untyped `let`).

## [0.2.64] - 2026-08-01

### Fixed
- **For-in element typing** — `for p in points` infers `p` from `[T]` / `string`
  collections (for-range loop vars stay `int`).

## [0.2.63] - 2026-08-01

### Fixed
- **Array index inference / completion** — `let x = arr[i]` infers the element
  type from `[T]`; `points[i].` offers struct fields when `points` is `[Struct]`.

## [0.2.62] - 2026-08-01

### Fixed
- **Expression initializer inference** — untyped `let` bindings infer from casts,
  arithmetic/comparisons, ternaries/`??`, local struct field access, and
  identifier copies (in addition to literals/calls/await).

## [0.2.61] - 2026-08-01

### Fixed
- **Module-alias deep hover / go-to** — `mod.Request.route` resolves the full
  receiver chain for hover (field type) and definition (struct field location).

## [0.2.60] - 2026-08-01

### Fixed
- **Module-alias deep member completion** — `mod.Request.` / `mod.Request.route.`
  resolve exported structs from the aliased module for field suggestions.

## [0.2.59] - 2026-08-01

### Fixed
- **Constrained generic type completion** — inside `<…>`, complete after
  `T:`, `T: A +`, and `T =` (defaults) with the same type-position suggestions.

## [0.2.58] - 2026-08-01

### Fixed
- **Open-document cross-file rename** — renaming an `export` symbol also
  updates matching named imports in other open documents (specifier + unaliased
  local usages; `as` aliases keep their local name).

## [0.2.57] - 2026-08-01

### Fixed
- **Nested generic type-argument completion** — `Box<Option<…` and
  `Map<Box<int>, …` resolve the innermost open `<` (comparisons with a space
  before `<` still ignored).

## [0.2.56] - 2026-08-01

### Fixed
- **Multiline template `${…}` completion** — open interpolations that span
  lines resolve expression prefixes from full document offset (not line-local).
- **`mut` parameters** — `mut self` / `mut name: Type` parse as parameters so
  `impl` methods with mutable receivers no longer break the LSP AST.

## [0.2.55] - 2026-08-01

### Fixed
- **Literal / await binding inference** — `let s = "hi"`, numbers, bools,
  homogeneous arrays, and `await call()` infer concrete binding types for
  hover/completion.
- **Nullable receiver fields** — `Point?` / `pkg.Type?` normalize to the
  underlying struct for `p.` field completion.

## [0.2.54] - 2026-08-01

### Fixed
- **Match pattern bindings** — names bound in `match` arms (e.g. `Opt::Some(n)`)
  are retained for hover/completion after scope pop.
- **`impl` `self` typing** — bare `self` in `impl Type { … }` is typed as the
  receiver, so `self.` field completion / hover work.

## [0.2.53] - 2026-08-01

### Fixed
- **Catch bindings** — `catch(e)` / `catch(e: Type)` are retained for hover /
  completion after scope pop.
- **For-loop binding locations** — `for` / for-range variable locations use
  0-based LSP coordinates (go-to-definition no longer off-by-one).
- **Enum `::` hover / go-to** — `Color::Red` resolves the variant under the
  cursor (not only bare `Red`).

## [0.2.52] - 2026-08-01

### Fixed
- **Local binding hover / completion after scope pop** — function-local `let`
  bindings (including inferred types from struct literals / call returns) remain
  available for hover, go-to-definition, and symbol completion after the
  analyzer pops nested scopes.

## [0.2.51] - 2026-08-01

### Fixed
- **Type-annotation vs enum path** — `= Color:` / `return Color:` no longer
  triggers type-annotation completion (allows `Color::` variant completion).

### Added
- **Imported enum variant completion** — `import { Color } …` then `Color::`
  resolves exported enum members from the module.

## [0.2.50] - 2026-08-01

### Added
- **Template interpolation completion** — inside `` `...${…` ``, complete against
  the expression prefix (symbols, members, builtins); skip import/type-annotation
  contexts. Triggers include `$` and `{`.
- **Enum variant completion** — after `EnumName::`, suggest that enum's members.

## [0.2.49] - 2026-08-01

### Fixed
- **Unused-import ranges** — diagnostics highlight the local binding name, not
  the start of the whole `import` statement.

### Added
- **Remove unused import quick fix** — deletes a single named specifier (or the
  whole statement when it is the sole binding / module alias).

## [0.2.48] - 2026-08-01

### Added
- **Unused-import diagnostics** — warn on unused named imports / module aliases
  (`unused-import`). Type-position uses (`param: Request`, returns, casts,
  struct fields) count as uses; side-effect `import "…"` has no binding.
- **Type-annotation completion** — after `name:`, `) ->`, or `as`, suggest
  builtin types, local type symbols, and imported non-function bindings (skips
  module aliases and function imports).

## [0.2.47] - 2026-08-01

### Added
- **Generic type-argument completion** — after `Foo<` / `identity<` (no space
  before `<`), suggest builtin types and local struct/enum/type/interface names.
  Comparisons like `count < 10` are ignored.

## [0.2.46] - 2026-08-01

### Added
- **Same-document rename** — F2 rename for local symbols (variables/functions)
  using definition + in-file references. Keywords and cross-file imports are
  rejected / out of scope.

## [0.2.45] - 2026-08-01

### Added
- **Module-alias call return inference** — `let b = boxes.makeBox()` binds `b`
  to the export's return type so `b.` field completion works without an
  annotation.

## [0.2.44] - 2026-08-01

### Fixed
- **Template string interpolations** — backtick `` `...${expr}...` `` parses as
  `InterpolatedString` with embedded expressions, so parameters used only inside
  `${…}` are no longer false `unused-parameter` warnings.

## [0.2.43] - 2026-08-01

### Fixed
- **Object spread parsing** — `{ ...expr, key: value }` matches the product
  grammar (used heavily in vjblog). Clears cascading parse/undefined noise from
  LSP on those files.

## [0.2.42] - 2026-08-01

### Added
- **Inferred binding types for field completion** — `let p = Point { … }` and
  `let r = createRequest(…)` (local or named-import return type) enable `p.` /
  `r.` field completion without an explicit annotation.
- **`///` docs on import hover** — hover for named imports / `alias.member`
  includes contiguous `///` comments above the export definition.

## [0.2.41] - 2026-08-01

### Added
- **Hover / go-to for `alias.member`** — e.g. `net.serverReply` shows the export
  signature and jumps to its definition in the resolved module.
- **Hover for named imports / module aliases** — `createRequest` and `net` show
  import/module metadata when not present in the local symbol table.

### Fixed
- **Definition patterns** — recognize `export async func` and `export struct`
  when locating symbols in imported modules.

## [0.2.40] - 2026-08-01

### Added
- **Imported / module-alias signature help** — `createRequest(` and
  `math.abs(` show parameter signatures from the resolved export.
- **Module-alias completion detail** — `math.` items include `fn …` / `struct …`
  signatures when available.

## [0.2.39] - 2026-08-01

### Added
- **Named import brace completion** — inside `import { … } from "module"`,
  suggest exported names from the resolved module (skips names already listed).

## [0.2.38] - 2026-08-01

### Added
- **Imported struct field completion** — `import { Request } from "express/request"`
  then `req.` suggests fields from the exported struct in the resolved module.
- **One-level field chains** — `req.route.` resolves the nested field type
  (`RequestRoute`) and suggests its fields.

## [0.2.37] - 2026-08-01

### Added
- **Struct field completion** — `let p: Point` then `p.` suggests fields from
  the local struct declaration.
- **Import path completion** — inside `from "…"` / `import "…"` strings,
  suggest `std.*` / `express/*` modules and relative `./` paths from the
  workspace stdlib roots.

## [0.2.36] - 2026-08-01

### Added
- **Module-alias member completion** — after `import math from "std.math"`,
  typing `math.` suggests exported names from the resolved stdlib module
  (`stdlib/` or `zig-out/stdlib/` in the workspace).

## [0.2.35] - 2026-08-01

### Changed
- Async/await snippet descriptions no longer imply a language `Promise` type.

## [0.2.34] - 2026-08-01

### Fixed
- **Entry `main` unused noise** — top-level `main` / `async main` are treated
  as runtime entry points (no `unused-function`).
- **Variadic arity** — `items: any...` (and similar) accept extra call args;
  only under-arity fixed params error as `wrong-arg-count`.
- **`await-outside-async`** — `await` outside an `async func` is an LSP error.

### Changed
- Hover wording for `async`/`await` no longer implies a language `Promise` type.
- Demo `nativeRuntimeTest.vj` uses global I/O + `time.now` (no `std.io` / `clock`).

## [0.2.33] - 2026-08-01

### Fixed
- **Removed stale `unsafe-division` warning** — grammar §8.9 already defines
  int/int truncation; the old “store division before return” VM-crash
  workaround diagnostic and snippet are gone.

## [0.2.32] - 2026-08-01

### Fixed
- **for-range / for-in loop variables** — `for i in 0..n` bindings are
  scoped for undefined-variable checks (fixes false positives in
  `std/args.vj`, `std/log.vj`, and similar).

## [0.2.31] - 2026-08-01

### Fixed
- **Language alignment** — stop teaching removed/rejected surfaces:
  reserved `{K:V}` Map snippet, `std.io`, language `Map`/`Set`/`Vec` hover,
  snake_case collection + JS global diagnostic whitelists (`console`/`Math`/`JSON`/`Date`).
- **Import / std UX** — module-alias defaults; completions include `promise`,
  `task`, `path`, `jsonValue`, …; TextMate std module list updated.
- **Completions** — keywords `async`/`await`/`match`/`defer`/`mod`/`pub`;
  types `object`/`unknown`.
- **Docs** — KNOWN_LIMITATIONS import contract matches language-reference;
  README async/`elif`/local-enum examples.

### Added
- Snippets for `std.promise` / `std.task` and `typedMapNew` / object bags.
- Grammar matrix row `async-await-promise`.

## [0.2.30] - 2026-08-01

### Fixed
- **Unused function wording** — unused `func` declarations report
  `Function '…' is declared but never used` (`unused-function`) instead of
  mislabeling them as variables.

## [0.2.29] - 2026-07-31

### Fixed
- **hard-any-member false positives** — untyped `let`/`param` bindings are
  `unknown`, not bare `any`; diagnostics track scoped binding types so later
  same-name locals cannot poison typed parameters (Express `appServer.vj`).
- **unused-variable on exports** — `export func` / exported declarations are
  marked used so public Express helpers are not warned as dead code.
- **undefined-variable on parameters** — identifier resolution uses scoped
  bindings again after locals stopped flattening into the global symbol map
  (Express `app.vj` struct returns / `app.field` uses).

## [0.2.28] - 2026-07-31

### Fixed
- **async/await LSP support** — keywordize and parse `async func` / `await`
  so product fixtures no longer report `'async'/'await' is not defined`.
- **Honesty docs** — README and KNOWN_LIMITATIONS now match the Closed
  Node-aligned async/await contract; Promise remains `std.promise`, not a
  language builtin.

### Added
- Snippets for `async func`, `async main`, and `await`.

## [0.2.20] - 2026-07-04

### Changed
- Synchronized extension package metadata, changelog framing, and README feature claims around the current shipped LSP surface.
- Clarified feature-surface wording for diagnostics, navigation, and formatter behavior.

## [0.2.9] - 2026-02-13

### Added
- **Global I/O Functions** - Full IntelliSense support for new global built-in I/O functions
  - **New functions**: `eprint()`, `eprintln()`, `flush()`, `clear()`, `readln()`
  - **Syntax highlighting**: All global I/O functions now highlighted as built-in functions
  - **Code completion**: Smart suggestions for all I/O functions with documentation
  - **Signature help**: Parameter hints and documentation for all I/O functions
  - **Snippets**: Added code snippets for `eprint`, `eprintln`, `flush`, `clear`, `readln`, and interactive input prompt
  - **Diagnostics**: Functions recognized in undefined variable checker (no false errors)

### Changed
- **Module system**: Removed `std.io` module - all I/O functions are now global built-ins (no import required)
- **Import examples**: Updated to use `std.math` instead of `std.io`

## [0.2.8] - 2026-02-10

### Fixed
- **Preprocessor with Indentation** - Fixed preprocessor directive recognition to support leading whitespace
  - Preprocessor directives like `    #define MACRO` or `    #if CONDITION` now work correctly
  - Previously only directives at column 1 were recognized
  - Added `atLineStart` tracking to properly detect logical line start regardless of indentation
  - Fixes all "Unexpected token: #" and "undefined-variable" errors for indented preprocessor code

## [0.2.7] - 2026-02-10

### Added
- **Preprocessor Directive Support** - Full support for C-style preprocessor directives
  - **Syntax highlighting**: `#define`, `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else`, `#endif`, `#include`, `#pragma`, `#error`, `#warning`
  - **Function-like macros**: Properly highlights macro definitions with parameters, e.g., `#define MAX(a, b) ((a) > (b) ? (a) : (b))`
  - **Object-like macros**: Highlights simple macro definitions, e.g., `#define VERSION 1`
  - **No more errors**: Preprocessor lines no longer trigger "Unexpected token: #" or "undefined-variable" errors
  - **Language server**: Parser now recognizes and skips preprocessor directives during AST construction
  - **Conditional compilation**: Full support for `#if`, `#elif`, `#else`, `#endif` with `defined()` operator

### Changed
- **Tokenizer**: Added `PREPROCESSOR` token type for preprocessor directives
- **Parser**: Preprocessor tokens are now properly skipped during program parsing
- **Grammar**: Added comprehensive TextMate grammar rules for preprocessor syntax

## [Unreleased]

### Added
- **Markdown Syntax Highlighting** - VJ code blocks in Markdown files now have full syntax highlighting
  - Use ` ```vj ` in Markdown files to get VJ syntax highlighting
  - Works in README files, documentation, and any Markdown file
  - Supports all VJ language features (structs, enums, pattern matching, etc.)
- **Code Formatting Integration** - Added `vjfmt` code formatter integration
  - **Format command**: Press `Cmd+Shift+F` (Mac) / `Ctrl+Shift+F` (Linux) / `Alt+Shift+F` (Windows) to format current file
  - **Command palette**: Use `VJ: Format Document` command
  - **Format-on-save**: Works with VS Code's standard `editor.formatOnSave` setting
  - **Comment warning**: Extension warns users that comments will be stripped (only shown for explicit format command)
  - **Configuration**: `vj.format.vjfmtPath` (default: `"vjfmt"`)
  - ⚠️ **Known Limitation**: `vjfmt` strips all comments from code due to lexer/parser architecture

### Fixed
- **Unicode Identifier Support** - Parser now correctly handles Unicode characters in identifiers
  - Identifiers may contain characters from Unicode scripts, including Chinese, Japanese, and Arabic.
  - The parser no longer reports `Expected IDENTIFIER` for non-ASCII variable names.
  - No more "Expected IDENTIFIER" errors for non-ASCII variable names

### Changed
- **Formatter registration**: VJ files now have a registered formatter for VS Code's standard format commands
- **Safety**: Warning dialog appears when explicitly formatting (not on format-on-save)

### Documentation
- Added formatting section to README with usage examples and warnings
- Updated KNOWN_LIMITATIONS.md with detailed explanation of comment stripping issue
- Added configuration examples for format settings
- Documented interaction with VS Code's `editor.formatOnSave` setting

## [0.2.4] - 2026-02-07

### Fixed
- **Pattern Matching Formatter Bugs** - Fixed formatter corruption of match patterns
  - **Range patterns**: `1..10 =>` and `1..=10 =>` no longer corrupted
  - **Or patterns**: `1 | 2 | 3 =>` now formats correctly with proper spacing
  - **Guard patterns**: `x if x < 0 =>` no longer breaks into invalid syntax
  - **Array patterns**: `[a, b, c] =>` now formats correctly without corruption ✅ **NEW**
  - **Struct patterns**: `Point{x, y} =>` now formats correctly without corruption ✅ **NEW**
  - Parser now recognizes `..`, `..=`, and `|` operators in match patterns
  - Parser now handles `if` keyword in guard patterns
  - Created AST nodes: `RangePattern`, `OrPattern`, `GuardPattern`
  - Added dedicated `formatPattern()` method to handle all pattern types ✅ **NEW**

**Technical Details:**
- Root cause #1: `parseMatchPattern()` didn't handle range/or/guard syntax, fell back to expression parsing
- Root cause #2: `formatMatchExpression()` used `formatExpression()` for patterns, corrupting array/struct patterns
- Root cause #3: `parseMatchExpression()` used `parseExpression()` for match arm bodies, treating `{` blocks as object literals
- Solution #1: Split pattern parsing into `parseMatchPattern()` and `parseMatchPatternPrimary()`
- Solution #2: Added `formatPattern()` method with pattern-specific formatting logic ✅
- Solution #3: Added block detection in `parseMatchExpression()` to parse `{` as block statement, not object literal ✅
- Added pattern-specific AST node types and formatter cases

**Files Modified:**
- `server/src/parser.ts` - Added `parseMatchPattern()` and `parseMatchPatternPrimary()`
- `server/src/parser.ts` - Fixed `parseMatchExpression()` to detect and parse blocks (lines 498-538) ✅
- `server/src/formatter.ts` - Added `RangePattern`, `OrPattern`, `GuardPattern` formatting cases
- `server/src/formatter.ts` - Added `formatPattern()` method (lines 1863-1964) ✅
- `docs/MATCH_PATTERN_FIX.md` - Documentation of array/struct pattern fix ✅

**Before/After Examples:**
```vj
// BEFORE (range patterns corrupted):
match x {
    1 => 10,           // Was: 1..10
    => => "range",
}

// AFTER (correct):
match x {
    1..10 => "range",
}

// BEFORE (array patterns corrupted): ✅ NEW
match arr {
    [a, b, c] => {
        println: "Matched!",     // Completely broken
        ): println(a),
        ;: ;(b)
    }
}

// AFTER (correct): ✅ NEW
match arr {
    [a, b, c] => {
        println("Matched!");
        println(a);
        println(b);
    }
}
```

## [0.2.3] - 2026-02-05

### Fixed
  - Parser now correctly recognizes standalone `{ }` blocks as block statements instead of object literals
  - Formatter no longer converts `defer print("text")` into invalid `defer: "text"` syntax
  - All block-scoped statements now format correctly
  - See `docs/BLOCK_DEFER_FIX.md` for detailed analysis

**Technical Details:**
- Root cause: Parser treated `{` as object literal start when not following control flow keywords
- Solution: Added standalone block parsing in `parseStatement()` before expression parsing
- Added newline after standalone blocks in formatter

**Files Modified:**
- `server/src/parser.ts` - Added standalone block statement parsing (lines 378-396)
- `server/src/formatter.ts` - Fixed block formatting with proper newlines (lines 332-338)

## [0.2.0] - 2026-02-04

### Added
- **New Keywords**: Support for `pub`, `mod`, `use`, `defer`, `fn`, `impl`, `match`, `operator`, `comptime`, `macro`, `get`, `set`, `static`, `readonly`
- **Match Expressions**: Syntax highlighting and snippets for pattern matching
- **Defer Statements**: Support for defer keyword (cleanup on scope exit)
- **Impl Blocks**: Support for implementing methods on types
- **Enum Variants**: Support for tuple and struct variants in enums
- **Module System**: Enhanced support for pub/mod/use visibility and module declarations
- **fn Keyword**: Alternative function declaration syntax (fn = func)
- **Division Safety Warning**: New diagnostic warning for unsafe division patterns (VM bug workaround)
- **Code Snippets**:
  - `match` - Pattern matching expression
  - `matchg` - Match with guard conditions
  - `matche` - Match enum variants
  - `defer` - Defer statement
  - `deferb` - Defer block
  - `impl` - Impl block
  - `impls` - Impl block with constructor
  - `enumt` - Enum with tuple variants
  - `enums` - Enum with struct variants
  - `pubfn` - Public function
  - `pubfnn` - Public fn function
  - `pubs` - Public struct
  - `impstd` - Import standard library
  - `impstds` - Import selective from std
  - `use` - Use statement
  - `mod` - Module declaration
  - `divs` - Safe division pattern

### Changed
- Updated TextMate grammar to recognize all new keywords
- Updated language server parser with complete keyword set from grammar.md v1.2
- Enhanced diagnostics with division safety checks
- Improved builtin function detection (added str, gcd, lcm, sqrt, PI, E, etc.)

### Fixed
- Missing keyword highlighting for module system features
- Incomplete standard library function recognition

## [0.1.0] - 2026-01-18

### Added
- Initial release
- Syntax highlighting for VJ language
- Code completion
- Go to definition
- Find references
- Hover information
- Diagnostics and error detection
- Code formatting
