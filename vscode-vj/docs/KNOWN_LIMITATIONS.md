# VJ Language Server - Known Limitations

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Grammar contract synchronization

The extension follows the canonical VJ grammar surface. Supported import forms
are **named**, **module-alias** (`import math from "std.math"`), and
**side-effect** (`import "side.vj"`). Namespace imports (`import * as`) remain
parser-compatible legacy syntax and produce migration guidance; new source
should use module-alias imports. Reserved `use` remains rejected. Default-import
sugar that the compiler rejects must not be taught. The core VJ grammar and its
contract fixtures remain authoritative, so the extension must not add syntax
that the compiler rejects.

The editor parser currently synchronizes the accepted WF-LANG-004 slices for
Activity declarations, contextual `input`, `output`, `publish`, `artifact`,
Activity `with` data flow, array/object spread, and destructuring declarations.
WF-LANG-005 reliability and suspension controls (`retry`, `timeout`,
`compensate`, `once`, and suspension-oriented `try` forms) remain explicitly
out of scope until their native contract slices are accepted; they are not
advertised by snippets or treated as supported editor syntax.

This document describes the known limitations and edge cases of the VJ Language Server implementation.

## Language-product honesty (TSGO-003 / TSGO-006)

The extension must track the **current** compiler contracts, not aspirational drafts:

| Claim | Status |
| --- | --- |
| `async` / `await` | **Supported** product keywords (Closed 2026-07-31). LSP + TextMate must not treat them as identifiers. |
| `Promise` / `Promise.all` as language builtins | **Not** language builtins — use `std.promise` (`create` / `then` / `all` / …) |
| Language `Result<T,E>` / `Ok` / `Err` / `Option` | **Not** language builtins — use `throw`/`catch` or a module-local enum |
| `{K:V}` / language `Map` / `Set` annotations | **Not** product type syntax — use `object` bags |
| Soft `object.field` → concrete `T` | Forbidden; narrow with `as T` (including `as func(...)`) |
| JSON wire | Prefer `std/jsonValue` (`JsonValue` / `JsonValueOrNull`) |
| Expression `as T`, `??`, `?.`, `?:` | **Supported** by the TypeScript compatibility backend and TextMate highlighting; native parity is tracked separately |
| Standalone `object` / `unknown` types | **Supported** in the TypeScript compatibility backend + highlighted as builtin types; native parity is tracked separately |
| Soft `any → T` / bare `any` member | **Rejected** by LSP diagnostics when the source is an annotated `any` binding (GRAMMAR-045); full inference remains compiler-owned |

Completion/hover must not advertise deferred surfaces as shipped builtins.
`async`/`await` completion may suggest keywords; do not invent a global
`Promise` constructor — guide users to `std.promise`.

## Performance Characteristics

Based on testing with the LSP server components, here are the performance benchmarks:

### Large File Handling (10,000+ lines)

| Operation | Time | Notes |
|-----------|------|-------|
| Parse 10k lines | ~120ms | Scales linearly with file size |
| Build symbol table | ~20ms | Fast after parsing |
| Run diagnostics | ~10ms | Limited to 100 problems by default |
| Format file | ~90ms | Tokenizer-based, not AST-based |
| 1000 symbol lookups | <5ms | Hash map based, O(1) per lookup |

### Multi-Document Handling

- **50+ open documents**: Fully supported with separate symbol tables
- **Document updates**: Isolated, updating one document doesn't affect others
- **Memory**: Each document maintains its own symbol table (~1KB per 100 symbols)

### Rapid Editing

| Scenario | Performance |
|----------|-------------|
| 100 rapid edits | <2ms total |
| 200 incremental additions | ~200ms total |
| 50 diagnostic runs | <5ms total |
| 1000 parse cycles | ~35ms total |

## Parser Limitations

### Error Recovery

The parser has limited error recovery capabilities:

1. **Unclosed Braces**: The parser may not report unclosed braces as errors in all cases. It will continue parsing and may consume subsequent code as part of the block.

2. **Missing Semicolons**: Handled gracefully - the parser will continue with the next statement.

3. **Malformed Expressions**: May cause cascading errors that are harder to diagnose.

### Known Parse Issues

- **Unclosed string literals**: Reported as error, but may affect subsequent lines
- **Deeply nested expressions**: Supported up to ~50 levels of nesting
- **Very long identifiers**: Supported (tested with 1000+ character identifiers)
- **Unicode identifiers**: Parsed but may not be validated correctly

### Resolved: match-pattern infinite loops (0.2.125)

Before 0.2.125, certain match / destructuring patterns could hang the LSP
parser (100% of one core) during startup workspace indexing:

| Pattern shape | Example |
| --- | --- |
| Struct rest | `Point { x: 3, y: matchedY, .. }` |
| Identifier range | `{ value: lower..=6 }` |
| Rest not last | `[head, ...tail, last]` |

Root cause: pattern `while` loops did not consume `..` / `..=` / unexpected
tokens, so the token cursor never advanced. A blocked event loop also prevented
`--clientProcessId` reaping, which left orphan language-server processes after
window close or repeated local installs. The shipped editor path now has an
explicit backend choice: the TypeScript compatibility server is the default
and native `vjls` is opt-in until parity is proven.
- **Binary/null bytes**: Handled gracefully without crashing
- **Object/array spread**: `{ ...expr, key: value }` and `[...values]` are parsed (aligned with the compiler). Spread still depends on the surrounding value/type contract during native semantic analysis.

## Symbol Table Limitations

### Scope Handling

1. **Block scopes**: Properly tracked for functions and control flow
2. **Module scopes**: Supported for supported import/module paths (cross-file references included)
3. **Nested functions**: Outer scope variables accessible in inner scope

### Symbol Resolution

- **Cross-file references**: Supported for supported import/module paths and resolved workspace modules
- **Dynamic names**: Not supported (computed property names, etc.)
- **Type inference**: Basic - relies on explicit type annotations

## Diagnostics Limitations

### Problem Limit

- Default limit: 100 problems per document
- Configurable via `maxNumberOfProblems` setting
- Unused variable warnings count toward the limit

### Semantic Analysis

1. **Const without initializer**: Detected ✅
2. **Undefined variables**: Detected ✅
3. **Unused variables**: Detected ✅ (prefix with `_` to suppress)
4. **Type mismatches**: Partial — soft `any → T` and bare `any` member access are rejected only when the source binding is explicitly annotated `any`. Untyped locals are treated as `unknown` (not bare `any`); broader inference remains compiler-owned.
5. **Unreachable code**: Detected after unconditional `return` / `throw`,
   `if`/`else` / `match` where every branch/arm exits, and `try`/`catch` where
   try and every catch exit without a non-exiting `finally` (not full CFG / loops)
6. **Null safety**: Not currently enforced
7. **`await` outside `async`**: LSP reports `await-outside-async` when `await` appears outside an `async func` body; the compiler remains authoritative for full lowering
8. **Stale `vjfmt` binary**: After adding token enum members (e.g. `async`/`await`), rebuild aux tools (`zig build -Dinstall_aux_tools=true`). An outdated `vjfmt` shifts assignment operators (`=`→`-=`) and breaks the grammar-contract gate.

### Error Location Accuracy

- Parse errors may have inaccurate column numbers
- Multi-line construct errors point to start only
- Some errors may cascade (single issue causes multiple diagnostics)

## Formatter Limitations

### Formatting Rules

1. **Indentation**: Configurable (spaces or tabs)
2. **Operator spacing**: Applied automatically
3. **Brace placement**: Always on same line as statement
4. **Trailing commas**: Not added automatically

### Not Supported

- **Line length limits**: No automatic line wrapping
- **Import sorting**: Format Document and the Organize Imports source action
  sort contiguous top-level import blocks by path and named `{ … }`
  specifiers alphabetically
- **Alignment**: No vertical alignment of assignments
- **Custom rules**: Not configurable beyond basic options

### Preservation

- **Comments**: Preserved by current `vjfmt` (leading/trailing on decls,
  statements, and struct fields; rebuild `vjfmt` after pulling formatter fixes)
- **Strings**: Preserved exactly ✅
- **Blank lines**: Collapsed to single blank line

## Code Completion Limitations

### Trigger Characters

- `.` - Member access
- `:` - Type annotations / enum `::`
- `<` - Generic type arguments
- `"`, `'` - String literals (for paths)
- `/` - Import paths
- `$`, `{` - Template interpolations `` `${…` ``

### Known Issues

1. **Generic types**: `Name<` / nested `Box<Option<` / `Map<Box<int>, …`
   (no space before `<`) suggests builtin types and local type symbols
2. **Type annotations**: `name:`, `) ->`, `as`, and constrained generics
   (`T: Trait`, `T: A + B`, `T = Default` inside `<…>`) suggest builtins, local
   type symbols, and imported type-like bindings (not module aliases / function imports)
3. **Module-alias members**: `import math from "std.math"` then `math.` offers exported names from the resolved stdlib/package module (workspace `stdlib/` or `zig-out/stdlib/`). Deeper struct chains (`mod.Request.` / `mod.Request.route.`) offer fields from exported structs in that module.
4. **Struct fields**: Annotated bindings (`let p: Point`, `let p: Point?`, `req: Request`) and inferred bindings from literals/struct/call/await (`let p = Point { … }`, `let r = createRequest(…)`, `let b = boxes.makeBox()`) offer fields from the local/imported struct. Nested field chains like `req.route.` / `b.point.` walk resolved field types. Indexed element fields `points[i].` work when `points` is `[Struct]` / `[Struct]?`. Other untyped locals remain limited.
4b. **Impl methods**: After fields, `recv.` / `arr[i].` also offer `impl Type`
   methods for the resolved local or imported concrete type (signature in
   `detail`; insert text is the method name).
4c. **Interface methods**: When `recv` is typed as an interface, `recv.` also
   offers that interface’s `func` method signatures (local or imported).
5. **Named imports**: Inside `import { … } from "…"`, suggest exported names from the resolved module (skips names already listed). Requires a `from "…"` path on the same import statement.
6. **Import paths**: Filesystem completion inside `from "…"` / `import "…"` for `std.*` / `std/…`, `express/…`, and relative `./` `../` paths (workspace stdlib roots).
7. **Template strings**: Backtick interpolations `` `${expr}` `` are parsed for
   diagnostics/usage; open `` `${…` `` (including multiline) uses document-offset
   expression-prefix completion. Nested `${` depth is tracked; exotic escapes may
   still mis-detect.
8. **Enum variants**: `EnumName::` suggests local or imported exported enum
   members; `= Name:` is not treated as a type annotation (avoids stealing `::`).
9. **Unused imports**: Named / module-alias imports warn when unused; type-string
   uses count. Quick fix removes one specifier or the whole sole-import statement
   (prefix `_` still available). Ranges highlight the local binding name.

## Code Lens Limitations

- **Reference counts**: Shown for top-level `func` / `struct` / `enum` /
  `interface` / `type` / `macro` declarations, plus `impl` and interface methods.
- **Local + export importers**: Counts include same-document defs/uses; for
  exported declarations, also open and workspace-indexed importer references
  (click peeks the combined location list).
- **Impl / interface methods**: Counts use typed `recv.method()` sites (same
  document + importers of an exported receiver type), matching Find All
  References.

## Call Hierarchy Limitations

- **Outgoing local + module-alias**: Outgoing calls resolve local `func` /
  `macro` callees and `alias.member()` when `alias` is a module-alias import
  and `member` is an exported function in that module.
- **Incoming local + importers**: Incoming calls include same-document callers
  and, for exported functions, callers in open and workspace-indexed importers
  (named import, `as` alias, and `alias.member()`).
- **Method calls**: Same-document `recv.method()` and field chains
  (`a.b.method()`) resolve when the receiver type matches an `impl Type`
  method, including prepare from the call site. For methods on an exported
  type, incoming also includes importer `recv.method()` sites (named import,
  `as` alias, `alias.Type`). Prepare/outgoing also jump to `impl` methods on
  imported concrete types. Fully unresolved receivers remain unattributed.
- **Top-level call sites**: Module-scope calls are grouped under a synthetic
  `<module>` incoming caller (not a navigable function definition).

## Type Hierarchy Limitations

- **Subtypes**: Local `impl Interface for Type` plus, for exported interfaces,
  concrete types in open/indexed importers (named import, `as` alias,
  `alias.Interface`).
- **Supertypes**: Local interface decls, plus imported interface spellings
  resolved to the exporting module (`Paint`, `draw.Drawable`).
- **Inherent impls**: `impl Type { … }` without `for` does not create hierarchy
  edges.

## Go to Implementation Limitations

- **Interfaces**: Resolves `impl Interface for Type` concrete types
  (same-document, plus open/indexed importers for exported interfaces via
  named import, `as` alias, or `alias.Interface`).
- **Inherent impls**: Same-document `impl Type { … }` blocks, plus open/indexed
  importer `impl` blocks for exported concrete types (named import, `as`
  alias, or `alias.Type`).
- **Concrete type locality**: Cross-file `impl Interface for Type` hits work
  when `Type` is imported (named / `as` / `alias.Type`). Navigation prefers the
  exported type declaration when resolvable; otherwise the importer impl site.

## Go to Type Definition Limitations

- Resolves from a binding’s inferred/annotated type to a type declaration.
- Same-document types resolve first; otherwise searches modules imported by the
  current file for an exported `struct` / `enum` / `interface` / `type`.
- Builtins (`int`, `string`, …) and types from modules that are not imported
  have no target.

## Semantic Highlighting Limitations

- **LSP semantic tokens**: Cover document symbols and their same-document
  references (functions, structs, enums, variables, parameters, modules, …),
  plus lexer-backed keywords/modifiers, operators, string/number literals,
  preprocessor lines, and builtin type names (`int`, `string`, …).
  `impl` and interface methods use the `method` token type at the declaration
  and at `recv.method` call sites in the same document (interface methods are
  nested under the interface outline entry).
- **Comments / punctuation**: Comments emit `comment` semantic tokens (with
  `documentation` on `///` / `/**`); most punctuation remains TextMate-driven.
- **Closed-file / workspace-wide tokens**: Not computed for unopened documents.

## Hover Information Limitations

- **Type information**: Displayed when available
- **Named imports / module aliases**: Hover shows export signature or module path
- **`alias.member`**: Hover resolves the export from the imported module
- **`alias.Struct.field`**: Hover shows the field type from the exported struct
- **`recv.method`**: Hover shows the `impl` or interface method signature
  (local or imported; leading `self` omitted) when the receiver type resolves
- **`Enum::variant`**: Hover shows the qualified variant for local enums
- **Documentation**: Local symbols if present; imported exports harvest contiguous `///` lines above the definition
- **Parameters**: Shown for functions
- **Inferred types**: Shown for locals retained after scope pop (`let p = Point { … }`,
  imported/call-return inference, casts, binary/ternary/`??`, local member fields,
  identifier copies, array index/`for-in` element types, if-let/`LetBinding`
  initializers, `catch(e: T)`, match-arm bindings, `impl` `self`).
  Full compiler-grade inference remains out of scope

## Go-to-Definition Limitations

- **Cross-file navigation**: Available for supported import/module paths; unsupported import styles remain unresolved
- **`alias.member`**: Jumps to the export definition in the resolved module when the receiver is a module alias
- **`alias.Struct.field`**: Jumps to the field in the exported struct when present
- **`recv.method`**: Jumps to the `impl` method on a local or imported concrete
  type, or to an interface `MethodSignature`, when the receiver type resolves
- **`Enum::variant`**: Jumps to the local enum member definition when present
- **Built-in symbols**: Links to documentation (not source)
- **Generated code**: May not have source locations

## Debugging Limitations

- **Line breakpoints**: Supported, including DAP `condition`, numeric
  `hitCondition`, and logpoints (`logMessage` → Debug Console Output, no stop;
  `{name}` interpolates paused locals/globals). `breakpointLocations` lists
  lines with bytecode debug mappings after the program is loaded; empty before
  launch.
- **Modules / loaded sources**: Supported via DAP `modules` and `loadedSources`
  from VM-loaded BCModules (`name` + `source_file` path). Empty before launch.
  Requires a rebuilt `vj`.
- **Function breakpoints**: Supported — stop at named function entry (`relative PC
  == 0`). Optional DAP `condition` is applied like line breakpoints. Line and
  function breakpoint lists replace independently (setting one does not clear
  the other).
- **Instruction breakpoints**: Supported via DAP `setInstructionBreakpoints`
  using `stackTrace` `instructionPointerReference` values of the form
  `m{1-based-module-index}:{bytecode-offset}` plus optional relative `offset`.
  Requires a rebuilt `vj`.
- **Disassemble / readMemory**: Supported against the same
  `m{module}:{offset}` bytecode references (`bc_disassemble_instruction` +
  base64 bytecode slices). Process/native heap memory is not claimed. Requires
  a rebuilt `vj`.
- **Stepping controls**: Step over / step in / step out are wired through the VJ
  debug server into the VM (`next` / `stepIn` / `stepOut`). `stepInTargets`
  lists CALL sites on the current line; `stepIn` with `targetId` steps over
  other calls then into the selected site. Requires a rebuilt `vj`.
- **Goto**: Supported within the current function via `gotoTargets` /
  `goto` (IP jumps to the first instruction of a breakable line). Cross-frame
  / cross-function goto is not claimed. Requires a rebuilt `vj`.
- **Exception breakpoints**: Supported via DAP filters `all`, `uncaught`, and
  `caught`, including optional `filterOptions.condition` (same evaluate subset
  as breakpoint conditions). Stops pause at the throw site; continue after a
  caught stop runs the catch handler, and continue after an uncaught stop
  terminates. DAP `exceptionInfo` reports caught/uncaught id, description,
  breakMode, and a best-effort stackTrace. Requires a rebuilt `vj` with the
  matching debugger runtime.
- **Cancel**: Supported — DAP `cancel` cooperatively halts a running
  continue/step and terminates the debug session. Idle cancel also terminates.
  Requires a rebuilt `vj`.
- **Set variable**: Supported for in-scope locals (preferred) and globals, plus
  expandable struct/object fields and array elements (`[i]`) from the Variables
  panel (paths like `name.field` / `items[0]`). Accepted value text: integers,
  floats, `true`/`false`, `null`/`nil`, and quoted strings. Generation-tagged
  `typedMap*` / `typedSet*` handles expand as `Map(n)` / `Set(n)` (entries
  capped at 256); string-handle `map*`/`set*`/`vec*` containers are not
  claimed. Array expansion is capped at 256 elements. Requires a rebuilt `vj`.
- **Data breakpoints**: Supported as value-change watchpoints on named
  locals/globals, object fields, and array elements (`accessTypes: write`;
  paths like `p.x` / `items[0]`). Read/hardware watchpoints are not claimed.
  Requires a rebuilt `vj`.
- **Condition / evaluate expressions**: Supported subset for breakpoints and
  evaluate: dotted paths (`p.x`), index paths (`items[0]`), unary `!` / `+` /
  `-`, arithmetic (`+ - * / %`), parentheses, relational ops
  (`== != < <= > >=`), `&&` / `||`, numeric / bool / null literals, quoted
  strings, path assignments (`p.x = 5`; `==` remains comparison), and
  callable invocation (`helper(41)`, nested calls, up to 16 args) via the VM
  call path while paused. Async/`await` evaluate calls and method sugar beyond
  resolved callable values are not claimed.
- **Debug Console completions**: Supported for paused local/global names and
  one-level object fields after `name.`. Method/keyword completions and deeper
  member chains are not claimed. Requires a rebuilt `vj`.

## Signature Help Limitations

- **Local functions**: Supported from the document symbol table
- **Named imports / module-alias calls**: `createRequest(` and `math.abs(`
  resolve the export from the imported module when the path resolves
- **Method calls**: `recv.method(` resolves local or imported concrete `impl`
  methods and interface method signatures; leading `self` / `Self` is omitted
  from the call-site parameter list
- **Overloaded functions**: Local and imported free-function overloads are listed
  in signature help with arity-based `activeSignature` (exported overloads from
  the resolved module AST for named / module-alias calls)
- **Default parameters**: Shown as `name: Type = expr` in signature help for
  local and imported functions when the default is present in source
- **Rest parameters**: Variadic `name: T...` parameters stay active in
  signature help when extra positional arguments are typed
- **Named parameters**: `name = expr` arguments select the matching parameter
  in signature help; mixed/out-of-order edge cases may still fall back to
  positional indexing

## Code Actions Limitations

### Quick Fixes Available

1. **Undefined variable**: "Declare variable" action
2. **Missing import**: "Import symbol" action  
3. **Unused variable / function / parameter**: "Remove" or "Prefix with _" actions
4. **Unused import**: "Remove unused import" (specifier or sole statement) or "Prefix with _"
5. **Unreachable code**: "Remove unreachable code" (deletes the dead statement line)

### Source Actions

1. **Organize Imports**: Sorts contiguous import blocks by module path and
   sorts named `{ … }` specifiers alphabetically. Uncommon import spellings
   are preserved as-is within the sorted block.

### Refactors Available

1. **Extract variable**: With a non-empty selection that looks like an
   expression, inserts `let extracted = <expr>` above the line and replaces the
   selection with the new name (auto-suffixes `extracted2`… when needed).
2. **Extract function**: Expression or multi-statement selection inserts
   `func extractedFn(...) { … }` above the enclosing function. Captures
   enclosing params/prior locals; refuses statement extracts when a selected
   `let`/`const` is referenced after the selection. Trailing `return` becomes
   `return extractedFn(...)` at the call site.

### Not Available

- Convert to different syntax

### Rename scope (by design)

- **Exported** symbols: Rename / Find All References from the definition **or** a
  non-aliased named import updates the definition file plus open and closed
  importers. Aliased imports (`import { foo as bar }`) rename only the local
  alias in that file.
- **Non-exported** top-level symbols: file-private; rename stays same-document
  (workspace index still lists them for Go to Symbol).

## Multi-File Project Limitations

### Import Resolution

- **Relative paths**: Supported
- **Absolute paths**: Supported
- **Package imports**: Requires package manager integration
- **Circular imports**: May cause issues

### Workspace Symbols

- **Indexed**: On init (and on watched `.vj` changes), top-level declarations in
  on-disk `.vj` files are indexed for Go to Symbol in Workspace (closed files
  included). Skips `node_modules`, `zig-out`, `.git`, and similar trees; caps
  file count/size. Indexing is synchronous parse-per-file; a parser hang in any
  indexed file pegs the language server (fixed for match-pattern cases in
  0.2.125 — see above).
- Open documents still contribute live symbol tables (including locals).
- Search uses case-insensitive fuzzy ranking (exact / prefix / substring /
  camel-boundary subsequence), not full IDE-grade scorers.
- **Export rename / references**: Renaming or Find All References on an exported
  symbol from the definition file **or** a non-aliased importer covers the
  definition plus open and closed on-disk importers (named-import specifier +
  local usages). Non-exported symbols remain same-document only (file-private).
- **Impl / interface method references**: Find All References on an `impl` or
  interface method (definition or `recv.method` call) includes the definition and
  typed `recv.method()` call sites in the defining file plus importers of an
  exported receiver type.
- **Impl / interface method rename**: Rename on an `impl` or interface method
  (definition or call site) rewrites the method identifier at the definition and
  matching typed call sites (same files as method references).
- **Impl / interface method document highlight**: Highlights the method
  definition (Write) and typed `recv.method` call sites (Read) in the current
  document.

## Code Formatting Limitations

### Comment preservation (current)

`vjfmt` attaches source comments to the AST (`ast_attach_comments`) and emits
leading/trailing trivia when formatting. Covered surfaces include struct
fields, enum variants, interface methods/fields, match arms, and comments
before a closing `}`. Rebuild the toolchain `vjfmt` binary after pulling
formatter/parser changes (`zig build -Dinstall_aux_tools=true`).

Residual gaps may still exist for uncommon nested shapes; report reproductions
rather than assuming total comment loss.

### Other formatter notes

- Format Document in the extension shells out to `vjfmt`, then applies organize-imports
- Numeric literals may still be normalized (hex/binary/underscores → decimal)
- Format-on-save is reasonable once the workspace `vjfmt` is rebuilt with comment support

## Memory Considerations

### Tested Scenarios

- 10 iterations of 1000-symbol documents: No memory issues
- 1000 parse cycles of same document: Stable
- 20 format cycles of 500-line document: Stable

### Recommendations

- Close unused documents in large projects
- Use problem limit for documents with many errors
- Consider file size when using format-on-save

## Platform-Specific Issues

### Windows

- Path separators should use `/` in imports
- Line endings normalized to `\n`

### macOS/Linux

- No known platform-specific issues

## Future Improvements

Native parity remains open for the capabilities listed in the GA plan. The
TypeScript compatibility backend remains the default until those gaps are
closed and verified in the installed editor.

Already landed (kept here so older checklists do not reopen them): workspace
symbol indexing, export rename/refs from definition or non-aliased importer
(including closed importers), fuzzy workspace symbol ranking, LSP semantic
tokens for symbols plus lexer keywords/operators/literals/builtins/comments
(including `documentation` on `///` / `/**`), comment-preserving `vjfmt`
(struct fields, enum variants, interface members, match arms), debugger
stepping / conditional line breakpoints / function-entry breakpoints /
exception breakpoints (`all` / `uncaught` / `caught`), Variables-panel
`setVariable` for locals/globals, data breakpoints / value-change watchpoints,
richer condition/evaluate expressions (`&&` / `||` / strings / parentheses),
and incremental LSP parsing (top-level decls, statement reuse, and
expression-tree reuse inside a dirty statement). Non-exported rename stays
same-document by language file-privacy. TextMate remains a fallback for
punctuation and any uncovered surface.

## Reporting Issues

If you encounter issues not listed here, please report them with:

1. VJ Language version
2. VS Code version
3. Minimal reproduction case
4. Expected vs actual behavior

File issues at: https://github.com/vj-language/vscode-vj/issues
