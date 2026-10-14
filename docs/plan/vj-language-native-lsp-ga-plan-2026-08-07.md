# VJ Native Language Server and VS Code GA Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Dual backend migration in progress; TypeScript compatibility backend is restored and native `vjls` remains opt-in until parity is proven
**Priority:** P1 for editor/tooling convergence after the current language-foundation gate
**Date:** 2026-08-07
**Owner:** VJ language foundation
**Platforms:** Linux and macOS are standard acceptance platforms; Windows is non-standard and is not a GA gate

**Current acceptance scope:** The release platform matrix defines four target
artifacts (`linux-x86_64`, `linux-aarch64`, `macos-x86_64`, and
`macos-aarch64`). This plan currently has direct runtime/editor evidence only
for macOS arm64 and Linux arm64 protocol/editor-startup paths. Other target
artifacts remain build/package evidence until matching native runtime and
editor evidence is attached.

## 1. Decision

VJ will ship two selectable language-server backends. The maintained
TypeScript language server remains the default compatibility backend until the
native path proves complete capability parity. `vjls`, implemented in C++20
and linked directly to the maintained VJ compiler frontend, is an opt-in native
backend. The VS Code extension remains a thin LSP client and selects one
backend; it does not parse VJ source itself.

The final architecture is:

```text
VS Code extension (TypeScript, client only)
        |
        +--> TypeScript compatibility server (Node IPC)
        |
        +--> vjls (C++20, optional, JSON-RPC/stdio)
              |
  transport -> workspace/document store -> snapshot manager
        -> LL(*) lexer/parser -> AST/spans/comments
        -> semantic/type/effect analysis -> symbol/index store
        -> diagnostics, navigation, completion, formatting, refactoring
        -> optional Workflow IR/introspection queries
```

The VJ C++ frontend remains the native syntax authority. The TypeScript server
is retained as an explicit compatibility implementation because native parity
is not yet complete. It must remain buildable, testable, packageable, and
selectable; it is not a silent fallback hidden behind a failed native startup.

This follows the proven language-tooling shape used by clangd, gopls,
rust-analyzer, and Pyright: an editor-facing protocol process owns open-file
state and analysis, while the editor extension remains a protocol client.

## 2. Why the current state is not GA

The historical VS Code server has been restored as the compatibility backend.
The native server is not allowed to replace it by assertion: parity must be
demonstrated capability by capability in both real editor paths. The remaining
GA work is dual-backend contract alignment, native feature parity, resilience,
performance, and real-editor verification.

The following are explicitly not acceptable as the final solution:

- silently switching between backends after a failed request;
- making the extension shell out to `vj`, `vjc`, or `vjfmt` for every editor request;
- making Node-API the primary parser integration;
- translating a TypeScript AST into the native AST;
- recognizing workflow controls from helper-call names in the editor;
- claiming parser parity from unit tests without testing the installed extension;
- shipping a server binary whose parser version differs from the compiler version.

Node-API may be considered later for a separately justified embedding product,
but it is not the GA language-server boundary. A process boundary gives the
editor a restartable, cancellable, independently testable server and keeps the
C++ frontend as the single implementation.

## 3. Product boundaries

### 3.1 In scope

- native LSP transport over stdin/stdout;
- document overlays for unsaved editor content;
- LL(*) parsing and source-accurate diagnostics;
- VJ semantic analysis and workspace symbol indexing;
- completion, hover, definition, references, rename, symbols, folding,
  semantic tokens, signature help, code actions, formatting, and selection ranges;
- VJ workflow syntax diagnostics and navigation through the same language path;
- deterministic server lifecycle, cancellation, memory limits, and crash recovery;
- Linux/macOS binaries and VSIX packaging;
- a packageable TypeScript compatibility server;
- clean-environment installation and real VS Code smoke tests.

### 3.2 Out of scope for this plan

- a second parser as an explicit compatibility backend;
- Windows as a standard acceptance platform;
- a browser-hosted or remote web language server;
- debugger protocol implementation (the existing debug adapter is a separate product surface);
- compiler execution as a replacement for language-server analysis;
- workflow connectors, Canvas, Siemens/WFC, ERP, or industrial protocol features.

## 4. Component contracts

### 4.1 `vjls` process contract

`vjls` accepts:

```text
vjls --stdio
vjls --version
vjls --self-check
```

`--stdio` is the only GA editor transport. stdout is reserved for framed
JSON-RPC messages; logs and crash diagnostics go to stderr or the LSP window
log. The server must support clean `shutdown` followed by `exit`, reject
malformed frames without corrupting the stream, and return an initialization
failure when its compiler/schema versions are incompatible.

The server reports a machine-readable build identity containing at least:

- VJ language version;
- parser/grammar contract version;
- AST/schema version;
- semantic/index version;
- Workflow IR version when workflow features are enabled;
- target platform and build revision.

### 4.2 Document and snapshot contract

The server owns a workspace-scoped document store. Each document has:

- canonical URI and normalized path identity;
- immutable text snapshot and monotonically increasing document version;
- open/closed state and overlay origin;
- line/UTF-16/byte offset mapping;
- parse result, diagnostics, and analysis generation;
- dependency/import edges and invalidation generation.

An open document overlay always wins over disk content. A disk watcher may
invalidate a closed document, but it may not overwrite a newer open overlay.
Every LSP response is tagged internally with the snapshot generation used to
produce it; stale asynchronous results are discarded before publication.

The first implementation may reparse the complete document after each edit.
Incremental parsing is a later optimization only after full-parse correctness
is established. Any incremental reuse must be implemented inside the native
parser/snapshot contract, never by retaining the TypeScript incremental parser.

### 4.3 Parser and AST contract

`vjls` uses the maintained LL(*) parser directly. The parser contract must
expose source spans, comments/trivia ownership, token boundaries, recovery
diagnostics, declarations, expressions, workflow controls, and stable node
identity within a snapshot.

The server may build editor indexes from the native AST, but it must not
reinterpret source text with regular expressions or a second grammar. Workflow
controls such as `parallel:`, `join all:`, and future accepted forms are
ordinary native AST constructs with semantic ownership in the VJ language.

### 4.4 Semantic and index contract

Analysis is layered and cancellable:

1. syntax parse;
2. declaration and import collection;
3. name/type/effect resolution;
4. workflow-control validation and data-flow checks;
5. symbol/reference/index publication;
6. feature-specific query execution.

Each layer may publish only results derived from the same snapshot. A syntax
failure still produces safe local symbols where possible, but it must not
invent semantic results from stale AST nodes. Cross-file analysis uses a
snapshot graph and explicit dependency invalidation.

The index stores declarations and references by canonical symbol identity, not
by display name. It must distinguish overloads, modules, generic parameters,
workflow activity bindings, local variables, and fields.

### 4.5 LSP capability contract

GA capability levels are:

| Level | Capabilities | GA requirement |
| --- | --- | --- |
| L0 | initialize, shutdown, text sync, diagnostics, document symbols | mandatory |
| L1 | completion, hover, definition, references, workspace symbols, formatting, folding, semantic tokens | mandatory |
| L2 | rename, signature help, type definition, implementation, call hierarchy, selection ranges, code actions | mandatory where the native semantic owner supports the operation |
| L3 | workflow-IR view, introspection view, generated documentation links, inlay hints | GA only with versioned native metadata contracts |

Unsupported operations return a principled empty result or a documented LSP
error. They must never invoke a different parser.

### 4.6 Formatting contract

The language server delegates formatting to the native formatter library or a
shared in-process formatter implementation. It must return edits, not rewrite
files directly. Formatting must preserve comments, source semantics, workflow
indentation, and the canonical VJ naming rules.

## 5. VS Code extension contract

The extension keeps only client responsibilities:

- register the VJ language, syntax highlighting, snippets, and configuration;
- select the configured TypeScript compatibility server or native `vjls` backend;
- start the selected backend through `vscode-languageclient` (Node IPC for
  TypeScript, stdio for native);
- pass workspace root, trace settings, and feature flags through LSP initialization;
- surface server output, restart, and version diagnostics;
- package the TypeScript server runtime without embedding parser logic in the
  extension client; native tools are built and configured outside the VSIX.

The extension client must not import `VJParser`, call `parse`, or index ASTs.
Language features may be served by the explicitly selected TypeScript server
or native `vjls`; a backend failure must be visible and must not silently switch
implementations.

The extension's `vj.compiler.path` setting remains for explicit compiler and
build commands only. It is not used as the language-server parser.

## 6. Reliability and security requirements

`vjls` is an untrusted-input parser service. The GA server must:

- bound open-document memory, workspace-index memory, and request work;
- honor LSP cancellation and stop obsolete analysis;
- avoid arbitrary code execution during parse, completion, indexing, or hover;
- avoid following imports outside the configured workspace unless explicitly allowed;
- normalize paths and reject traversal through URI conversion;
- avoid leaking source text or secrets into logs and diagnostics;
- recover from a worker failure by restarting the server and re-synchronizing documents;
- serialize access to mutable workspace state while allowing independent read-only queries;
- return deterministic diagnostics and symbol ordering for the same snapshot.

No workflow execution, external connector call, build command, or network
request is allowed as a side effect of an editor query.

## 7. Versioning and compatibility

The native compiler frontend, `vjls`, and VS Code extension are released as a
compatibility set. The extension checks the server's reported identity during
initialization. A major grammar, AST, semantic, or metadata incompatibility
must produce an actionable message and stop, not silently downgrade to the
TypeScript parser.

The LSP protocol remains standard. VJ-specific requests use a namespaced
method such as `vj/syntaxTree` only when the request is backed by a versioned
native response schema. Every custom response includes a schema version and
source snapshot version.

## 8. Implementation plan

### Phase A — Native server foundation

- add a C++20 `vjls` executable and a small JSON-RPC/LSP transport;
- link the same maintained frontend libraries used by the compiler;
- implement initialize, shutdown, exit, text synchronization, and diagnostics;
- implement document overlays and generation-based stale-result rejection;
- add `vjls --version` and `vjls --self-check`;
- add Linux/macOS build targets and a direct stdio protocol smoke test.

**Exit gate:** an unsaved VJ document is parsed by LL(*) in `vjls`, diagnostics
match the native compiler contract, and no TypeScript parser is loaded.

**Implementation evidence (2026-08-07):** `src/lsp/vjls_main.cpp` provides the
native C++20 server; `zig build vjls` succeeds; `zig build test-vjls-transport`
passes version, self-check, initialize, full-text overlays, didChange,
LL(*) diagnostics, native semantic diagnostics, didClose, shutdown, and exit.
The server uses the parser bridge's structured error location/lexeme contract,
reuses the parsed AST for semantic analysis, and suppresses parser log output
for protocol operation.

### Phase B — Native semantic tooling

- migrate symbol collection and workspace snapshots;
- migrate completion, hover, definition, references, symbols, folding,
  semantic tokens, signature help, and formatting;
- migrate rename and code actions only after symbol identity and edit conflict
  rules are implemented;
- expose native workflow-control AST and semantic diagnostics;
- add cancellation and bounded analysis scheduling.

**Exit gate:** the LSP feature matrix passes on a multi-file workspace with
open overlays, imports, generics, overloads, and workflow controls.

**Implementation progress (2026-08-07):** the native server now handles
`documentSymbol`, `completion`, `hover`, `workspace/symbol`,
`textDocument/definition`, `textDocument/typeDefinition`,
`textDocument/references`, `textDocument/signatureHelp`, and
`textDocument/formatting`, `textDocument/foldingRange`, and
`textDocument/semanticTokens/full` for the open-document snapshot, plus native
semantic diagnostics from the same AST. `didOpen` and `didChange` rebuild a native AST
index containing declarations, identifier occurrences, relative import
bindings, and scope-qualified symbol identities; navigation and rename requests
consume that index instead of reparsing per request. Semantic analysis preloads
open overlays into the native module loader
so an open dependency is not read from stale disk content. The stdio contract
test covers single-file and cross-file overlay navigation, nested shadowing,
cross-file rename, every implemented request, and both syntax and semantic
diagnostics. It also verifies malformed JSON-RPC recovery and rejection of a
relative import that escapes the URI path root. The contract covers
cross-file definition/references/rename and nested block shadowing. Relative
imports whose target is not open are now loaded from disk into the same native
workspace index; an open overlay still wins, and closing it restores the disk
snapshot. The analysis contract test covers definition and workspace symbols
with a disk-only dependency. Function signatures are collected from native
AST parameter/type nodes and signature help is tested at a real call site.
Hover now resolves through the same scoped identity index, including imported
bindings and nested shadowed locals, with focused protocol assertions.
Open overlays now reject non-monotonic `didChange` versions, with a regression
case proving a stale invalid edit cannot replace the current snapshot.
The stdio transport now has a reader thread and one ordered native analysis
worker; `$/cancelRequest` can cancel queued/in-flight query requests without
concurrent mutation of the document store, and canceled requests return the
standard `-32800` error. Query loops include cooperative cancellation points.
Each stored document now also carries a monotonic native snapshot generation.
Requests capture either the addressed document generation or a workspace
fingerprint, and the common response path rejects a result with LSP
`ContentModified` (`-32802`) if the captured snapshot is no longer current.
This is an internal invariant in addition to the user-facing document version;
it prevents future asynchronous query work from publishing an older index
result. The transport contract additionally drives a 10,000-binding workspace
query, sends `$/cancelRequest` after the query starts, and verifies that only
the `-32800` response is published before clean shutdown. A 50,000-binding
probe was killed by the constrained Linux container's OOM limit, so the
performance/memory gate remains open rather than being claimed by this
cancellation test.
Resource limits now apply across open overlays and disk-backed imports: a
16 MiB document limit, 256 MiB workspace text limit, and 4096-document index
limit reject oversized input with `vjls/resource` diagnostics before semantic
loading. Side-effect imports are included in the same guarded import graph,
so the semantic loader cannot bypass the limit.
`workspace/didChangeWatchedFiles` now reloads closed disk snapshots and
reindexes dependents while preserving open overlays; a protocol test changes a
disk-only dependency and observes the refreshed workspace symbol index.
Array/tuple destructuring identifier patterns now enter the native identity
index and have focused definition/reference coverage. Match-arm bindings now
use a bounded match scope and have focused definition/reference coverage.
Enum/type scope members such as `Type::Variant` now receive native
type-qualified identities and have definition/reference coverage. Ordinary
type-definition queries now resolve to native type declarations. Explicit
struct types on parameters and variables now resolve `object.member` fields
through native type-qualified identities, with definition/reference/rename
coverage. Inferred object-member types, code actions, and the complete
multi-file semantic index remain open work for this phase.
Native `impl Type` declarations are indexed separately and exposed through
`textDocument/implementation`; the contract test verifies a type annotation
resolves to the actual implementation block.

Native function identities now also record call edges while walking the LL(*)
AST. The server exposes `textDocument/prepareCallHierarchy`,
`callHierarchy/incomingCalls`, and `callHierarchy/outgoingCalls`, with stable
symbol IDs and call-site ranges. The stdio contract covers a caller/callee
pair and verifies both directions. This closes the basic same-workspace call
hierarchy path; overloaded, interface-dispatched, and richer inferred
member-call resolution remain subject to the broader semantic-index work below.

### Phase C — VS Code dual-backend integration

- add explicit TypeScript/native backend selection;
- package and test the maintained TypeScript server runtime;
- add bundled native binary discovery, configured-server override, and version check;
- keep backend selection visible in logs and configuration;
- retain only client-side commands and debug-adapter responsibilities;
- rebuild the VSIX and test the installed artifact, not only TypeScript sources.

**Exit gate:** a clean VS Code profile with the produced VSIX demonstrates
diagnostics, completion, navigation, rename, formatting, restart, and unsaved
overlay behavior through both selectable backends.

**Dual-backend implementation evidence (2026-08-08):** the deleted
TypeScript server was restored from the last maintained implementation commit,
including its parser, diagnostics, workspace index, refactors, inlay hints,
code actions, call/type hierarchy, semantic tokens, and server tests. The
extension now defaults to `vj.languageServer.backend = "typescript"` and
supports explicit `"native"` selection. The default package builds the bundled
TypeScript server runtime only; native `vjls` is built separately as a
standalone executable and selected through `vj.vjlsPath`.
On macOS arm64, fresh-profile
VSIX smoke passes for both backends across diagnostics, completion, definition,
references, rename, formatting, restart, and unsaved overlays. This proves
backend selection and the compatibility path, not complete parity between the
two implementations.

**Implementation progress (2026-08-07):** the extension now starts `vjls
--stdio`, contains no TypeScript parser call in its activation path, validates
the native server contract through grammar/schema initialization options and
the returned machine-readable identity, and packages
`bin/vjls` plus the platform-matched `libvj_core` through
`scripts/build/tooling/prepare_vscode_vjls_bundle.sh`. The packaged VSIX was extracted and
its bundled server passed `--self-check` and the stdio diagnostics smoke test.
The TypeScript server source and build path are retained as the default
compatibility backend, while the grammar contract is verified independently
for native `vjls` and the TypeScript server.
The full macOS arm64 clean-profile feature gate is now closed for the current
native and TypeScript backends. The Linux standard-platform clean-editor lane
and the explicitly listed parser-rejected historical fixtures remain open.

**Current packaging policy (2026-08-08):** `npm run package` and
`npm run cursor:local` produce a TypeScript-only VSIX and never include
`vjls`, `vjfmt`, or `libvj_core`. A native executable is built separately with
`npm run build:vjls:standalone` and selected through the absolute
`vj.vjlsPath` setting. The standalone build links the native core statically;
the VSIX has no native runtime dependency.

**Current native-free packaging revalidation (2026-08-15):** The package
boundary is now enforced in both the preparation script and `.vscodeignore`:
`bin/**` and `lib/**` are excluded without re-inclusion exceptions. The
focused `scripts/checks/general/check_vscode_package_contract.py` checks the optional empty
`vj.vjlsPath`/`vj.format.vjfmtPath` defaults, rejects source-tree native
payloads, and rejects native paths in the final archive. On macOS arm64,
`npm --prefix vscode-vj run package` produced `vj-language-0.2.156.vsix`
with 27 files and 366.93 KB; the archive contract, editor-artifact check, and
explicit native-path scan all passed. Native `vjls` and `vjfmt` remain separate
user-selected executables; this package result does not close the Linux
clean-editor or combined platform GA gates.

**Historical installed-artifact verification (superseded 2026-08-08):**
`npm --prefix vscode-vj run
package` produced `vscode-vj/vj-language-0.2.156.vsix` with 26 files,
`bin/vjls`, and the platform-matched `lib/libvj_core.dylib`. The VSIX was
extracted into a temporary directory; its bundled server passed
`scripts/tests/editor/test_vjls_stdio.py`, and the extracted package contained no legacy
`server/` tree. This verifies the packaged native server contract;
real clean-profile VS Code UI behavior remains open.

**Linux verification (2026-08-07):** the Ubuntu 22.04 Docker release image on
`linux/arm64` ran `zig build test-vjls-transport -Dllvm=false` and
`zig build test-vjls-analysis -Dllvm=false`; both completed with
`vjls stdio contract: PASS`. This verifies the native server and bundled core
linkage on the standard Linux lane, but does not close the full Linux release,
clean-profile editor, or remaining semantic feature gates.

**Current-commit re-verification (2026-08-07):** after scoped symbol identity
and rename landed in commit `5860cb868`, the same Linux Docker commands and the
extracted macOS VSIX smoke were rerun successfully. The evidence therefore
covers the current native navigation implementation, not only the earlier
Phase-A server.

**Native semantic and release re-verification (2026-08-07):** commits
`cd39ed06c`, `6590708c1`, `960b1be24`, `a2c101679`, `6e106f416`,
`9a52f4fa0`, and `1c7e8fb18` were rebuilt on macOS with `zig build` and the
native analysis contract. The contract now covers compatibility identity,
disk-only imports, signature help, imported/nested hover, destructuring
bindings, qualified type members, and type definitions. The Ubuntu 22.04
Linux container reran both `test-vjls-transport` and `test-vjls-analysis` with
`-Dllvm=false`; both passed. A new macOS VSIX was packaged, extracted, and its
bundled `vjls` passed the same contract; the extracted package contained no
legacy `extension/server/` tree. This is installed-artifact server
evidence, not yet a real clean-profile VS Code UI gate.

**Identity and clean-install re-verification (2026-08-07):** commit
`89c65dd9e` rebuilt the native server and VSIX. The package was installed with
`code --user-data-dir <fresh> --extensions-dir <fresh> --install-extension`,
listed as `vj-lang.vj-language@0.2.156`, and the installed bundled `bin/vjls`
passed `scripts/tests/editor/test_vjls_stdio.py`. The installed extension contained the
native client bundle and no legacy `server/` tree. This proves clean-profile
installation and server startup contract only; the real editor UI interaction
gate remains open.

**Post-implementation platform re-verification (2026-08-07):** after
`df1442225` added native implementation queries and the surrounding semantic
updates, `zig build`, `npm --prefix vscode-vj run compile`, both Linux Docker
stdio/analysis gates, and a newly packaged/extracted VSIX native smoke all
passed. The extracted artifact still contains no legacy TypeScript server.

**Call-hierarchy platform re-verification (2026-08-07):** commit `7ccfafe83`
added native call-edge indexing and the three LSP call-hierarchy requests.
The macOS contract, Linux/arm64 Docker transport and analysis gates, client
compile, VSIX packaging, and extracted VSIX contract were rerun successfully.
The extracted package still contains no `extension/server/` tree.
This verifies the implemented same-workspace call hierarchy path; it does not
close the remaining L2, resilience, performance, or real-editor GA gates.

**Current native-LSP re-verification (2026-08-07):** after snapshot
generation, diagnostic-parity, workflow-corpus, and in-flight-cancellation
changes, macOS `npm test`, extension compilation, VSIX packaging, extracted
native stdio smoke, and clean-profile installation all passed. Linux Docker
also passed `test-vjls-transport`, `test-vjls-analysis`,
`test-vjls-lsp-corpus`, `test-vjls-diagnostic-parity`, and
`test-vjls-performance` with LLVM disabled.
The new `test-vjls-restart` gate also passes: it waits for a real open-document
diagnostic, kills the native process, starts a replacement, resends the
snapshot, and verifies diagnostics plus document symbols after rehydration.
The former `vscode-vj/server` TypeScript parser/server tree, its build entry,
and its package dependencies were deleted. The package contains the native
client plus bundled `vjls` and no legacy `server/` tree. A constrained Linux
probe with 50,000 bindings was killed by OOM, so the performance/memory gate
uses the declared 10,000-binding corpus and a 512 MiB resident-set budget;
the 50,000-binding extension probe remains explicitly outside that gate and
was killed by OOM. Real editor UI evidence also remains open.

**macOS real-editor smoke (2026-08-07):** a fresh profile installed the
produced VSIX, opened `tests/lsp/corpus/workflowInvalid.vj` in a real VS Code
window, activated `vj-lang.vj-language`, and started the bundled native
`vjls --stdio` process. `code --status` showed the real window, extension host,
and exact installed `vjls` path; the extension output recorded successful
native identity validation and `Language client started successfully`. This
closes the macOS editor-startup portion only. Linux real-editor UI evidence
and interactive command/result assertions remain required before the combined
clean-editor gate can close.

**macOS arm64 re-verification (2026-08-08):** packaging exposed and fixed a
stale-payload defect in `scripts/build/tooling/prepare_vscode_vjls_bundle.sh`: a macOS VSIX
could retain an old `libvj_core.so` beside the current Darwin library. The
bundler now removes stale opposite-platform server and core artifacts before
copying the selected target payload. The rebuilt `0.2.156` VSIX contains only
`bin/vjls` and `lib/libvj_core.dylib`; `vjls --self-check` and version closure
pass. A fresh VS Code 1.132.0 arm64 profile installed that VSIX, opened
`workflowInvalid.vj`, and launched the exact installed native
`vjls --stdio`; the extension log recorded native identity validation and
`Language client started successfully`. This strengthens the macOS
installation/startup evidence. A temporary VS Code API harness then exercised
the installed extension through the real editor process and passed diagnostics
(1), post-restart diagnostics (1), unsaved-overlay diagnostics (1), document
symbols (1), completion (138), definition (1), references (2), rename, and
formatting (1 edit). This closes the macOS arm64 clean-editor row for the
declared feature set; the combined Linux/macOS clean-editor gate remains open
because Linux editor installation and interactive assertions are still absent.

**Linux real-editor smoke (2026-08-07):** the Ubuntu 22.04 `linux/arm64`
container built an ELF `vjls` and `libvj_core.so`, assembled a Linux VSIX
payload from the produced client artifact, and launched VS Code 1.132.0 under
Xvfb with the native extension loaded. `code --status` showed a real window,
extension host, and `/bin/vjls --stdio`; the extension output recorded
`targetPlatform: "linux"`, native identity validation, and
`Language client started successfully`. This closes Linux native editor
startup/loading evidence. It is not yet the clean-install assertion because
the root/container VS Code installer process did not complete a registered
VSIX installation; the Linux clean-profile install and interactive result
assertions remain explicitly open.

Native `textDocument/selectionRange` is now available as well. It derives
identifier spans and balanced source-delimiter/line parents from the current
VJ snapshot, and the stdio contract verifies the nested range chain. The
native document-editor capability set now also includes document highlights,
document links, linked editing, inlay hints, type hierarchy, code lenses,
completion resolve, quick fixes, and extract refactors.

The complete stdio capability contract now exercises the advertised L0/L1
operations and the complete editor capability matrix. The matrix gate checks
the initialize advertisement, while the stdio contract sends representative
requests and validates returned ranges, targets, commands, completion details,
hierarchy items, and workspace edits.

Native code actions now own `source.organizeImports`, `quickfix`, and
`refactor.extract`. A request without `context.only` returns all applicable
native actions, and a request selecting multiple action families merges their
results instead of dropping one family. Organize Imports now sorts contiguous
imports by module path and import kind, and sorts named specifiers by exported
name while preserving aliases. The native quick-fix path now handles
`undefined-variable`, `missing-import`, unused variable/function/parameter/
import, and unreachable-code diagnostics, including remove and underscore
prefix edits. Semantic diagnostics carry stable codes for the native quick-fix
path; extract variable/function edits are generated from
the native document snapshot. Extracted functions now emit valid typed
capture parameters (`name: any`) when the lightweight editor index cannot
prove a narrower local type, and native extraction rejects unbalanced or
statement-keyword-prefixed expression selections with the same boundary as
the TypeScript provider. Completion Resolve is now identity-preserving,
matching the TypeScript server and retaining arbitrary client CompletionItem
fields, including nested fields and items without a `label` rather than
imposing an extra native validation boundary. Code Lens now targets top-level
callable/type declarations, retains
zero-reference lenses, and uses the standard `editor.action.showReferences`
command. Code Lens now also covers inherent and interface `impl` methods, with
reference locations including the method declaration. Type hierarchy now
resolves named import aliases and namespace
qualified type spellings against their target documents, and returns both
cross-file `impl Interface for Type` edges and interface-inheritance edges
with target-document URIs. The stdio contract covers local, aliased
cross-file, and inherited-interface hierarchy results. Document Highlight now
matches the TypeScript nullability boundary for blocked language/type names and
unknown symbols while retaining method declaration/call ranges. Document Links
now use
the import-path span and only return targets
that resolve to an open indexed document or an existing file, matching the
TypeScript server's missing-target behavior. Linked Editing now rejects
blocked language/type names and imported-only bindings, and only links names
owned by a local definition with at least two same-document references.
Inlay Hints now render the complete semantic type spelling through the shared
`type_to_string` owner, including applied arrays and other composite types,
instead of the previous primitive/struct-only subset.
Extract Variable now uses TypeScript-compatible word-boundary unique names and
canonical no-semicolon binding text.
Extract Function now supports
both expression and multi-statement selections: it captures enclosing
parameters and preceding locals in source order, filters names declared inside
a selected block, preserves the selected statements, and uses a return call
when the block ends in `return`. Single-line statement selections follow the
same statement path, and extraction is withheld when a selected declaration is
used later in the enclosing function. The generated signature and replacement
call are covered by the stdio contract. The implementation does not call the
TypeScript parser.

Inferred member identity is now populated from the production semantic
analyzer during snapshot indexing. A local inferred from a constructor or
function return can therefore resolve `value.field` to the native type-member
identity. The resource-limit regression remains covered: inferred analysis is
not started when a relative dependency exceeds the server's bounded source
limit, so the semantic loader cannot bypass `vjls/resource` protection.
The expensive production inference pass is now gated by the native AST: plain
documents with no member access are indexed without loading the full workspace
semantic module graph, while inferred-member fixtures still use the production
owner.

Native callable identities now preserve same-scope overload sets instead of
collapsing them to one name binding. Each overload receives a stable identity;
call sites select by arity and the compiler-owned argument type inferred on the
AST, including `int` versus `string` overloads. Definition and references for
the two calls are covered by `scripts/tests/editor/test_vjls_stdio.py`, and the existing
call-hierarchy identity format remains stable for the first overload. This
closes the basic same-file overload navigation path. Generic substitution and
dynamic dispatch remain open until the native semantic index exposes those
owners directly.

Generic callable navigation now records generic parameter identities and binds
them from explicit type arguments or argument expressions. Candidate scoring
rejects inconsistent substitutions and prefers concrete overload matches. The
analysis contract resolves imported `identity<int>` and `identity<string>`
calls to the same generic declaration. This does not claim constrained-generic
diagnostics or complete nested applied-type substitution.

Native member-call navigation now also resolves a statically inferred receiver
through the type-method index. A call such as `point.length()` selects the
matching method identity from `impl Point`, and the stdio contract verifies its
definition location alongside field navigation. This is bounded static member
resolution; receiver-owner generic substitution is covered for `Box<int>`
overload selection, while method-level constraints and nested applied-type
substitution remain explicitly open.

**Nested applied-generic member parity (2026-08-08):** the native index now
retains struct/interface field type expressions and owner generic parameters,
and completion resolves a receiver chain by substituting applied arguments
(`Outer<Inner<int>>.inner.value` reaches the `int`-typed field). The TypeScript
compatibility server now performs the same balanced type-application parsing
and field substitution rather than returning the declaration's bare `T`.
`tests/lsp/corpus/nestedAppliedGenericMembers.vj` is a maintained fixture, and
`scripts/checks/editor/check_vjls_ts_native_core_parity.py` covers the completion response as
request 21. The core parity gate passes 27 requests. More complex generic
method constraints and applied interface-base substitution remain open.

**Multiple applied-generic receiver parity (2026-08-08):** the parity corpus
now includes `Outer<Middle<Leaf<int>>>` receiver chains. The TypeScript parser
splits a lexer-produced `>>>` shift token into nested generic closing brackets,
and its receiver resolver retains `Leaf<int>` through all three field hops.
The native identity index performs the same recursive receiver-type walk and
binds a generic `Leaf.convert<string>` call to its method declaration. The
maintained fixture is `tests/lsp/corpus/multiAppliedGenericReceiver.vj`, and
the core TS/native gate now passes 27 requests, including three-level
completion and definition. This closes the bounded multi-owner receiver slice;
dynamic dispatch, richer inferred receivers, and other unenumerated generic
compositions remain separate open work.

**Function-return applied-generic receiver closure (2026-08-08):** native
identity indexing previously reduced an inferred local initialized by
`makeOuter()` to the bare owner `Outer`, losing the declared return spelling
`Outer<Middle<Leaf<int>>>`. The index now retains function and method return
type expressions and resolves call-expression types before walking member
fields. The core parity matrix adds request 26 for
`makeOuter() -> Outer<Middle<Leaf<int>>>` followed by
`value.middle.leaf`, and native/TypeScript both return `convert` and `value`.
The local inferred receiver case is covered by request 26; the core parity gate
now passes 27 requests. Rich parity remains at 19 requests and the
full capability-closure gate passes.

**Direct function-call receiver closure (2026-08-08):** completion now
recognizes a call expression as the root of a receiver chain, not only a named
local binding. Both servers resolve `makeOuter().middle.leaf.` from the
declared return type `Outer<Middle<Leaf<int>>>` and return the same `convert`
and `value` members. Native function signatures retain return types for this
completion path; the TypeScript receiver resolver accepts the corresponding
zero-argument call root. The same path accepts `makeOuter(1).middle.leaf.`;
native selects the matching return signature by argument count and both
servers preserve the applied generic type. Core parity adds requests 27 and 28
and now passes 27 requests.

**Direct call method-reference closure (2026-08-08):** the TypeScript call-site
collector now recognizes both `CallExpression` receiver roots and
`GenericReference` callees such as `convert<string>`. References for
`makeOuter(seed).middle.leaf.convert<string>(...)` now return the method
declaration and the exact method-name call range, matching native identity
indexing. Core parity adds request 29 and now passes 27 requests.

Interface dispatch is now represented in the native index. Interface methods
receive `#type=Interface:method` identities, an interface-typed receiver call
resolves to that contract method, and `textDocument/implementation` follows
the matching `impl Interface for Concrete` method. The analysis contract
verifies `Speaker.speak` and `impl Speaker for Dog` both in one snapshot and
across an imported interface/consumer pair. A parser grammar-action defect
that dropped interface method and field locations was fixed at the LL(*) AST
owner, so exported interface methods now retain native source spans. Multiple
interface inheritance and ambiguity diagnostics remain open; basic applied
generic interface receiver substitution is covered separately below.

Single-parent interface inheritance is now indexed for navigation: a child
interface inherits the parent method bindings, including the defining parent
symbol identity, so a `Child`-typed receiver call navigates to the inherited
`Parent` method. `textDocument/implementation` also follows a same-file
`impl Child for Concrete` back to the inherited parent contract. The analysis
contract covers both paths. The workspace index now also records interface
base edges and follows an imported `Child -> Parent` edge to the parent method
definition; the independent contract covers parent, child, and consumer as
separate open documents. Cross-file implementation matching, multiple-parent
ambiguity handling, and substitution of applied generic base interfaces remain
explicitly open.

**Multiple-parent ambiguity re-verification (2026-08-08):** native interface
indexing no longer silently keeps the first inherited method when distinct
parents contribute different method identities with the same name. The
ambiguous owner is withheld from member references and workspace method
resolution, while a direct child declaration still overrides inherited methods
and a diamond path to the same ancestor remains stable. The focused analysis
contract covers `Left`/`Right` methods with conflicting `ping` signatures and
asserts both the compiler semantic diagnostic and a null native definition
result. This closes the false-navigation slice; explicit language-level
ambiguity diagnostics and applied generic base-interface substitution remain
open.

**Applied generic base-interface closure (2026-08-08):** the native identity
index now substitutes a parent interface's generic parameters through the
child's applied base expression before copying inherited method signatures.
The compiler type checker independently walks inherited interface bases and
uses the already-substituted base method types, so `Child<T> : Base<[T]>` with
`Child<int>` exposes `base(value: [int])` consistently to diagnostics and
navigation. The analysis contract verifies an empty diagnostic set and the
definition target for this case; the interface implementation contract also
continues to pass its nested substitution checks. Distinct inherited method
signatures remain an explicit ambiguity error rather than a first-parent
fallback.

**Constrained generic receiver closure (2026-08-08):** native identity scopes
now retain function type-parameter constraints while walking the function body.
For `func callSpeaker<T: Speaker>(value: T)`, member definition and reference
requests for `value.speak()` resolve to `Speaker.speak` rather than returning
no target. The focused analysis contract checks the exact definition range and
both declaration/reference locations. The TypeScript compatibility server now
retains the same constraint owners for generic parameter bindings, and the
TS/native core-parity gate covers both `Speaker.speak` and `Named.name` under
the `Speaker + Named` constraint. Cross-constraint overload scoring is covered
by the later dedicated regression; receiver-applied generic method substitution
remains open.

Named function re-exports now participate in the same native overload index.
The analysis contract opens a barrel module with named aliases for both the
overloaded `choose` and generic `identity` functions, imports them from a
consumer, and verifies that `int`, `string`, and explicit generic calls
navigate to the original declarations. Cyclic re-export traversal is bounded
by visited export keys. Applied-type substitution and `export *` namespace
semantics remain open and are not claimed by this evidence.

Ordinary named imports through `export * from` now participate in the native
function index: the star re-export is recorded as a recursive export edge, and
the analysis contract verifies navigation through that edge to the original
overload declaration. Namespace re-export behavior and export-all collision
diagnostics are closed by later dedicated slices; generic/type-member parity
remains separate open work where still listed.

**Export re-export collision diagnostics closure (2026-08-08):** both backends
now emit the same module-loader conflict messages for duplicate public export
names — `Conflicting named re-export` and `Conflicting export-all symbol` —
via `detect_reexport_collision` in native `vjls` and
`collectReexportCollisionDiagnostics` in the TypeScript server. Evidence:
`python3 scripts/checks/editor/check_vjls_ts_native_reexport_collision_parity.py $VJ_ARTIFACT_ROOT/bin/vjls`.

**Guarded type-pattern subject narrowing closure (2026-08-08):** match arms of
the form `DisjointLeft(narrowed) if cond => value.left` now keep in-place
subject narrowing on both backends. Native already visited `PATTERN_GUARD` into
the inner type-pattern; the TypeScript symbol owner unwraps `GuardPattern`
before applying the same subject shadow used for unguarded arms. Requests
78–80 cover exclusive-field completion on `value.`, `result: int` hover, and
field definition. `GUARD_COMPARISON` if-tag discriminant narrowing remains a
separate language-level open item.

Explicit generic method calls are covered separately: `Box.convert<string>`
resolves through an `impl Box` method identity. Generic method substitution
for receiver-applied type parameters remains open; cross-constraint overload
scoring is covered by the dedicated regression below.

**Cross-constraint overload scoring closure (2026-08-08):** both backends now
score all interface owners in a constrained receiver set instead of selecting
the first owner that merely matches arity. The maintained regression reverses
the constraint order and gives `Textual.select` and `Numeric.select` the same
arity but different parameter types; a call with integer arguments must resolve
to `Numeric.select`. Native selection now compares the same argument-type score
across every constraint owner, and the TypeScript resolver applies the same
type-compatible method selection. The core TS/native parity request and native
analysis contract both pass this case. Ambiguous equal-score candidates remain
an explicit open semantic boundary rather than being silently ordered.

Applied receiver ownership is now normalized at the native identity boundary:
an annotated receiver such as `Box<int>` resolves to the indexed `Box` method
owner instead of being treated as a distinct literal owner. The independent
analysis contract covers `impl<T> Box<T>` member navigation through a
`Box<int>` parameter. The same owner-substitution path covers a `Mapper<int>`
interface receiver. Nested receiver substitution through multiple applied
owners remain separate open work; cross-constraint overload scoring is covered
by the dedicated regression above.

**Nested applied-argument re-verification (2026-08-08):** native call indexing
now preserves declared identifier types from the identity scope before falling
back to compiler-inferred display types. Its generic matcher recursively
compares applied owners and arguments, so an overload such as `select(value:
List<T>)` is selected for a `List<int>` argument instead of being reduced to the
unqualified `List` owner. The focused analysis contract covers this path with
`Box<int>`, `List<int>`, competing `T`/`List<T>` overloads, an empty diagnostic
set, and an exact definition target. This closes the nested applied-argument
matching slice; nested receiver substitution through multiple applied owners,
dynamic dispatch, and ambiguous multiple-interface bases remain open.

**Constraint-aware overload closure (2026-08-08):** native constrained receiver
call indexing now evaluates every constraint owner with the actual argument
count and inferred argument types instead of stopping at the first owner that
has the member name. The TypeScript compatibility server applies the same
arity-aware interface selection and avoids treating an interface contract as
an inherent implementation. The focused analysis contract and the 27-request
TS/native core-parity gate resolve a two-argument call to the second interface
overload under `T: Numeric + Textual`.

The required `test-vjls-lsp-corpus` build target is now registered. It runs a
versioned corpus through a fresh native `vjls --stdio` process per case,
covering valid modules, nested scopes, struct members, imported modules,
workflow controls, malformed syntax, and an invalid one-child workflow block.
Each case checks initialization, diagnostics, document symbols, completion,
formatting, shutdown, and clean stderr; malformed and invalid workflow cases
must publish diagnostics while valid cases must remain clean. The macOS run
passed all twelve cases, including native `parallel`, `join all`,
`race firstSuccess`, and `choose` positive cases plus semantic negatives for
the one-child and non-boolean decision rules.

The native diagnostic parity gate is also registered as
`zig build test-vjls-diagnostic-parity`. It feeds the same syntax-error and
semantic-error fixtures to `vj run` and `vjls`, then compares the diagnostic
source category, line, and message text. The gate now passes eleven cases:
syntax parsing, invalid `parallel`, non-boolean `choose`, reserved syntax,
undefined names, invalid default values, unknown types, generic constraints,
generic arity, and composed generic argument errors. This proves the current
parser and Workflow/type semantic diagnostics are not merely independently
failing in the same tests.

The formatter fixture now
contains leading, trailing, and inline comments; native `vjls` edits still
match `vjfmt` exactly, so the comment-preservation assertion is part of the
formatter gate rather than a documentation-only promise.

The formatter acceptance gates now compare the parser's AST JSON before and
after formatting in addition to checking reparsability, `unsupported` output,
and idempotence. The canonical gate covers 68 maintained fixtures and the
source-corpus gate covers the full maintained `tests`, `examples`, and
all tracked `.vj` files (currently 1,627 positive fixtures plus 28
intentionally rejected fixtures, 1,655 total). The AST pass matrix
independently requires explicit
formatter ownership for all 93 classified AST/type kinds. These gates prove
structural preservation for the maintained corpus; they do not claim that
every theoretical composition of the grammar has been enumerated.

**Grammar-to-formatter coverage gate (2026-08-08):**
`scripts/checks/language/check_vjfmt_grammar_coverage.py` now classifies every current
`RULE_*` entry (83 rules, excluding the sentinel) as a program, declaration,
statement, expression, pattern, type, or formatter-payload owner. It verifies
that each owner remains present in `src/format/formatter.cpp` and runs a
representative AST-preserving, idempotent fixture for each owner family. The
gate is registered as `zig build test-vjfmt-grammar-coverage` and is included
in the aggregate language and editor parity gates. This closes the former
un-audited grammar-rule classification gap. It also checks every member of the
separate `ASTWorkflowControlKind` enum, including `parallel`, `join`, `retry`,
`timeout`, `choose`, `race`, `forEach`, `map`, and `reduce`, against an explicit
formatter owner. The full source-corpus gate still remains the behavioral proof
for maintained source combinations.

**Cross-family formatter combination gate (2026-08-08):**
`scripts/checks/language/check_vjfmt_grammar_combinations.py` adds a separate finite matrix
for combinations that are not proven by formatting files independently. It
merges maintained declaration/type/pattern, workflow/async/exception,
generic-enum pattern, module/import/expression, and interface/impl/function
fixtures into five single translation units. Each merged AST must parse,
format without an `unsupported` marker, preserve the lexical comment sequence
and AST JSON, remain idempotent, and pass `vjfmt --check`. The gate passes with
five merged AST cases and 20 fixture uses, and is registered as
`zig build test-vjfmt-grammar-combinations` in both the language and editor
aggregate gates. This materially strengthens composition evidence, but remains
a finite regression matrix; it is not a claim that the infinite product of
all grammar constructs has been exhaustively generated.

**Formatter full-corpus re-verification (2026-08-08):** the direct source
corpus gate completed with `1627 passed, 28 expected rejected, 1655 total`.
The AST dispatch audit also found an explicit formatter case for every current
expression, statement, and declaration enum value; no supported AST kind falls
through to an `unsupported` marker. The shell wrapper used for this manual run
then attempted to assign to zsh's read-only `status` variable after the Python
gate had already passed, so the authoritative result is the Python gate's
success line, not that wrapper's final exit status. The reproducible build
owner remains `zig build test-vjfmt-source-corpus -Dllvm=false`.

**Formatter trivia gate and root-cause repair (2026-08-08):** the source-corpus
gate now compares the complete lexical comment sequence before and after
formatting, in addition to AST JSON and idempotence. That gate exposed 13 real
comment-loss cases that the earlier AST-only gate could not see. The root cause
was twofold: LL(*) block nodes did not retain their closing-line metadata, and
comment attachment only traversed top-level declarations, omitting top-level
statements and file-tail comments. The parser now attaches comments across the
complete `ASTProgram` in source order, retains unattached file-tail comments as
program trivia, and the formatter emits that trivia. Focused formatter tests
pass 31/31, the canonical 68-fixture gate passes, and the full corpus now passes
with `1627 passed, 28 expected rejected, 1655 total`, including exact comment
sequence preservation. This closes comment preservation for the maintained
corpus; it does not claim that every theoretical grammar composition is
enumerated.

**Formatter if-let binding closure (2026-08-08):** aggregate editor parity
exposed a semantic formatter defect that AST-only comparison could not see:
`if (let point = value)` was emitted as `if value`, dropping the binding and
making the formatted program semantically invalid. `src/format/formatter.cpp`
now owns the if-let branch explicitly and preserves the binding name and
initializer. The source-corpus gate additionally compares the ordered if-let
binding names before and after formatting. The corrected nullable if-let
fixture is `tests/lsp/corpus/inlayHintScopes.vj`; the full corpus remains green
at `1627 passed, 28 expected rejected, 1655 total`.

**Preprocessor-aware formatter closure (2026-08-08):** the formatter previously
parsed only the currently active preprocessor branch, so formatting a file
could silently delete `#elif`/`#else` branches. `vjfmt` now neutralizes
preprocessor directives as marked trivia, formats all source branches through
the same AST owner, and restores the original directives afterward. The
positive corpus now verifies directive retention and branch-preserving
idempotence; `examples/advanced/apiVersioning.vj` retains all 43 directives
and all six if-let bindings after formatting.

**Formatter literal-spelling closure (2026-08-08):** the corpus AST gate did
not detect that the parser intentionally collapses `undefined` into the
runtime-null AST node and character literals into the string AST node. Before
this repair, `vjfmt` rewrote `undefined` to `null`, `'a'` to `"a"`, and decoded
string escapes into different source spellings. `src/format/formatter.cpp`
now preserves the original literal token when source text is available and
uses the canonical spelling only for source-less AST formatting. The
canonical formatter gate now includes `tests/bugs/testLiteralContract.vj`; the
formatted fixture parses, passes `vjfmt --check`, and executes successfully.
This closes the identified literal-preservation defect, but the formatter
acceptance boundary remains the tracked corpus plus finite grammar
combinations; it is not an exhaustive proof of every theoretical grammar
product.

The coupled editor gate is `zig build test-vj-editor-parity`. It runs the
maintained TypeScript server suite together with the native `vjls` transport,
analysis, LSP corpus, diagnostic parity, restart, formatter parity, and
capability-advertisement gates, plus the formatter AST/corpus and AST pass
matrix gates. A green capability advertisement alone is not sufficient for
this gate.

`test-vjls-analysis` is now an independent gate rather than an alias for the
transport contract. It opens a two-file workspace, resolves `int` and `string`
overloads across an import boundary, resolves an inferred receiver to an
`impl` method, follows a named re-export alias to the original overloaded
declarations, resolves explicit generic calls through that re-export, and
checks cross-file references. It also covers an interface method and its
concrete implementation across two files, plus an explicit generic `impl`
method call. The macOS and Linux/arm64 Docker runs both pass this focused
semantic-index contract.

The extension now sends and requires the exact native language, parser,
grammar, AST, semantic-index, server-schema, and Workflow IR contract values;
it no longer accepts an arbitrary language/parser version string. The new
`scripts/checks/editor/check_vjls_version_closure.py` gate compares those values with the
maintained headers and `vjls --version`. `npm --prefix vscode-vj test` passes
the closure check, and the packaged VSIX's bundled `vjls` reports the same
identity while containing no legacy `server/` tree. The extension package
version remains independently semver-managed (`0.2.156`) and is reported
alongside, not confused with, the language compatibility version.

After the overload identity change, the full macOS gate set passed again:
transport, analysis, the twelve-case language corpus, diagnostic parity, restart,
performance, and formatter parity. The Linux/arm64 Docker lane reran the same
seven targets with LLVM disabled and all passed, including the overload
navigation and named re-export assertions in the shared semantic contracts.
The latest macOS performance run measured 38.54 ms document-symbol p95 and
434.31 MiB maximum resident set; the measured results remained within the
declared 5,000 ms p95 and 512 MiB RSS budgets.

`zig build test-vjls-formatter-parity` now applies the native `vjfmt` to a
versioned VJ fixture and compares the resulting full-document text with the
edit returned by `textDocument/formatting`; the gate passes on macOS. The
native grammar contract runs this formatter parity check alongside diagnostic
parity.

`zig build test-vjls-performance` now measures the declared eleven-file corpus
plus a deterministic 10,000-binding generated case, three iterations each.
The latest macOS run measured 38.54 ms document-symbol p95 and 434.31 MiB
maximum resident set; the previously recorded Linux Docker run measured 39.58
ms and 435.83 MiB. Both pass the
manifest budgets of 5,000 ms and 512 MiB. The 50,000-binding probe remains an
explicit out-of-corpus stress finding, not a GA performance claim.

After the LL(*) interface-span fix and cross-file interface-index changes,
macOS reran all seven native LSP targets, the VS Code npm/grammar contract,
and VSIX packaging. Linux/arm64 Docker reran the transport and independent
analysis contracts with LLVM disabled; both passed, including cross-file
generic re-export and interface-dispatch assertions. The current packaging
contract keeps the VSIX TypeScript-only; native `vjls` and `vjfmt` are selected
from separately built user paths.

The macOS arm64 clean-profile editor smoke was rerun against the produced
VSIX for both `native` and `typescript` backends. Both paths passed installed
extension activation, diagnostics, restart, unsaved overlays, symbols,
completion, definition, references, rename, and formatting. The native run
used standalone `$VJ_ARTIFACT_ROOT/bin/vjls` and `$VJ_ARTIFACT_ROOT/bin/vjfmt`; the TypeScript run
used only the separately configured formatter. The package contract now also
checks that both executable settings default to empty and that native files do
not enter a VSIX.

The smoke harness now canonicalizes relative VSIX, workspace, source, `vjls`,
and `vjfmt` paths before launching the clean-profile editor. This closes a
verification-harness defect where the editor process resolved a relative
source path as `/tests/...`. A rerun using the documented relative command
passed for both backends: native (`diagnosticsBefore=1`, `symbols=6`,
`completions=146`, `references=3`, `formattingEdits=5`) and TypeScript
(`diagnosticsBefore=2`, `symbols=6`, `completions=114`, `references=3`,
`formattingEdits=5`).

**Rich backend parity audit (2026-08-08):** `scripts/checks/editor/check_vjls_ts_native_rich_parity.py`
now drives the native and TypeScript servers against the same multi-file
workspace and compares document highlights, links, linked editing, inlay
hints, type hierarchy, code lenses, completion resolve, quick fixes, extract
refactors, and organize-import actions. The nineteen-request matrix passes after
fixing exported-value type propagation, native imported-variable inference,
type-hierarchy name spans, interface-method code lenses, cross-file reference
identity, and quick-fix diagnostic propagation. Code Lens comparison uses the
existing GA use-site reference contract and explicitly excludes the optional
declaration self-location from both responses. This is stronger than an
advertisement check, but it is not yet complete parity for every advertised
feature, every semantic edge case, or every platform.

The rich gate now also asserts that each exercised feature returns a non-empty
semantic result (with the expected object/list shape), so equal empty
responses cannot make both backends appear implemented. The completion-resolve
request must return a resolved completion item, and the type-hierarchy request
must return a concrete subtype.

**User capability closure gate (2026-08-08):**
`scripts/checks/editor/check_vjls_capability_closure.py` is now the single executable owner
for the published TS/native capability table. It requires the native transport
contract, the initialize capability matrix, 69-request core parity, 23-request
rich parity, and `vjls` to `vjfmt` formatting parity to pass together. Its
explicit matrix lists every core capability, every rich provider (including
completion resolve, quick fixes, both extract refactors, and
`source.organizeImports`), and formatting. It is available as
`zig build test-vjls-capability-closure` and `make check-vjls-capability-closure`.
The gate passed on macOS arm64; a green capability advertisement alone is not
accepted as closure evidence.

**Equal-score constrained receiver closure (2026-08-08):**
The semantic index previously kept the first method when two constrained
interface owners had the same arity and argument-type score. That made native
definition navigation silently select one of two equally valid contracts.
Native call identity now treats distinct equal-score targets as ambiguous and
clears the call-site symbol; the TypeScript resolver returns the same null
definition. The 37-request core parity matrix includes `T: Left + Right` with
identical `ping(int)` methods and requires both backends to return `null`.
This closes the silent-ordering defect while preserving the explicit ambiguity
boundary for language diagnostics and runtime dispatch.

**Equal-score constrained method diagnostic closure (2026-08-08):** the language
type checker now scores every constraint-interface owner for
`value.method(args)` instead of locking onto the first arity match. Distinct
owners at the same score emit `Ambiguous constrained method '<name>'`; a unique
higher score (for example `Textual + Numeric` with integer arguments) selects
that owner. Native `vjls` surfaces the semantic error through
`publishDiagnostics`, and the TypeScript diagnostics owner mirrors the same
message via `resolveInterfaceMethodNode`. Evidence:
`python3 scripts/checks/editor/check_vjls_ts_native_equal_score_ambiguity_parity.py $VJ_ARTIFACT_ROOT/bin/vjls`.
Core request 25 continues to require null definition navigation for the same
fixture.

**Identifier null-check if-narrowing closure (2026-08-08):** both LSP identity
owners now shadow `value: int?` as `int` inside `if value != null { … }`, so
`let result = value` hovers as `result: int`. Native pending-if narrowing applies
when the then-block scope opens; TypeScript visits `IfStatement` with the same
positive null-check shadow and resolves initializer types through live scope
when the cursor is not yet indexed. Request 81 covers the hover. `GUARD_COMPARISON`
tag-field discriminant narrowing remains a separate language-level open item.

**Member-path null-check if-narrowing closure (2026-08-08):** the same positive
null-check shadow now covers dotted paths such as `holder.value`. Native identity
stores path keys in the then-block scope and consults them from
`identity_receiver_type` before field lookup; TypeScript keeps parallel
`pathTypeScopes` and short-circuits `inferExpressionType` for narrowed members.
Request 82 asserts `let result = holder.value` hovers as `result: int`. Language
path null-check extraction was already present; LSP identity was the lagging
owner.

**Union common-field language access closure (2026-08-08):** `type_check_member`
now resolves fields that exist on every `TYPE_UNION` variant instead of rejecting
the receiver as non-struct. Agreeing field types collapse; disagreeing types
form a field union (`int | string`), matching the existing LSP common-field
boundary. Evidence: `tests/misc/testUnionCommonFieldAccessContract.vj` via
`vjc --check`, `test_type_checker` `check_union_common_field_access`, and core
requests 83–84 (`tag` completion only; `result: string` hover). This unblocks
`value.tag` typechecking for a later `GUARD_COMPARISON` extract/apply slice.

**GUARD_COMPARISON int-tag if-narrowing closure (2026-08-08):**
`type_guard_extract` now recognizes `subject.field == <non-negative int>` as
`GUARD_COMPARISON`. `type_check_if` resolves the subject union, requires a
common int discriminant field on every variant, and narrows the subject to
variant index N inside the then-branch (else excludes that variant). Native
`vjls` and the TypeScript symbol owner mirror the same pending then-scope
shadow. Evidence: `tests/misc/testUnionTagComparisonNarrowingContract.vj` via
`vjc --check`, and core requests 85–87 (`left` completion only, `result: int`
hover, field definition). Unbounded dynamic/generic composition remains open.

**Local applied-generic binding retention closure (2026-08-08):** native identity
indexing for `DECL_VARIABLE` now prefers `type_expr` over the flat `type_name`,
so `let box: BoxT<int>` retains applied arguments the same way parameters
already did. Method hover/return inference then substitute through the existing
receiver-applied owners (`get() -> int`, `wrap() -> BoxT<int>`). TypeScript
already kept `dataType`. Requests 88–90 cover binding hover, get-result hover,
and wrap hover. Broader open-object/`any`/`unknown` dynamic composition remains
open.

**Open-object literal binding type closure (2026-08-08):** TypeScript
`inferExpressionType` now maps `ObjectLiteral` / `ObjectExpression` to
`object`, matching native `TYPE_OBJECT` inference for `let value = { field: 1 }`.
Field reads still project `unknown` (requests 56–57). Request 91 asserts
`value: object` and rejects `value: unknown`. Nested open-object composition
inside applied generics remains a separate residual.

**Nested struct-literal / open-object applied-arg retention closure (2026-08-08):**
native `type_to_string` now prints `TYPE_STRUCT` / `TYPE_INTERFACE`
`applied_args` (`BoxT<object>`, `BoxT<Leaf<int>>`), and TypeScript
`StructInstantiation` inference synthesizes the same applied form from field
values (including nested literals and open-object bags). Member projection then
retains `openPayload: object` and `result: int`. Evidence: corpus
`tests/lsp/corpus/nestedStructLiteralAppliedArgs.vj` and core requests 92–95.
Broader unbounded dynamic+generic composition remains open.

**Object cast-target / optional dynamic field hover closure (2026-08-08):**
native identity indexing retains `EXPR_CAST` target types and projects
`unknown?` for nullable/`?.` reads on `object`/`any`/`unknown`. TypeScript
mirrors dynamic optional projection and resolves same-name local hovers through
cursor position (`lookupCompletedAtPosition`) so a later `let result` cannot
collapse an earlier binding. Evidence: corpus
`tests/lsp/corpus/objectAsCastNarrowing.vj` and core requests 96–98.

**Object→struct cast materialization closure (2026-08-08):**
`type_check_cast` accepts `TYPE_OBJECT` as an explicit `as T` source (same hard
narrowing path as `any`/`unknown`). IR lowering for struct casts keeps the
cheap `TYPE_IS` passthrough for already-tagged instances and otherwise
materializes a typed `STRUCT_NEW` by copying JSON/dyn-object fields by name.
Nested struct fields and applied-generic struct fields (`Outer.inner`,
`BoxT<Inner>.value`) recurse through the same materializer. Nullable targets
(`Leaf?`, `Inner?`) materialize through the non-null struct IR shape and accept
null. TypeScript registers inline struct methods in the same method-return map
as `impl` blocks so `counter.bump()` infers `int`. Evidence:
`tests/misc/testObjectAsCastNarrowContract.vj` via `vjc --check` / `vj run`,
corpus `tests/lsp/corpus/inlineMethodReturn.vj`, and core request 99.

**Partial-AST indexing on syntax errors (2026-08-08):** incomplete `receiver.` /
`receiver?.` member access now recovers an empty-member AST node instead of
aborting the enclosing function, and native `vjls` indexes recovered
declarations even when syntax errors remain. Evidence: core requests 100–101
(incomplete member-after-cast completion/hover). Broader unbounded
dynamic+generic composition remains open.

**Member completion detail + inline method surface (2026-08-08):** native member
completion now emits `insertText` and `detail` for fields (`recv.field: T`) and
methods (`fn name(...) -> R`, stripping the `self` receiver), matching the
TypeScript product shape. Core request 100 now requires an inline
`CastLeaf.bump(self: CastLeaf)` method alongside fields. Note: native LL(*)
rejects untyped parameters (`Expected ':' after parameter name`); use
`self: Owner` in dual-backend fixtures. Broader bare-`self` sugar convergence
remains open.

**Optional incomplete member completion (`leaf?.`) (2026-08-08):** native member
completion peels trailing `?` from scraped receivers and nullable owners so
`T?` / `receiver?.` resolve the same field/method surface as `receiver.`.
TypeScript member matching now accepts `?.` chains (not keyword fallback).
Evidence: core request 102.

**Bare `self` parameter rejection (2026-08-08):** TypeScript function / method /
interface parameters now require `name: Type`, matching native LL(*) and the
grammar contract (`self: OwnerType`). Bare `self` emits
`Expected ':' after parameter name` while still recovering an AST for editor
features. Evidence: `npm --prefix vscode-vj run test:typescript-server`
(`Bare self parameter requires a type annotation`) and core parity on typed
receivers.

**Illegal bare-`self` recovered indexing (2026-08-08):** native struct/impl
bodies now skip a broken method and keep the enclosing declaration (fields and
later members) instead of dropping the whole type. TypeScript excludes methods
with untyped parameters from the callable/method index. Evidence: core requests
103–104 (`BareSelfLeaf` symbols + field completion without `bump`).

**SignatureHelp documentation + call-site method filter (2026-08-08):** native
`signature_json` no longer invents placeholder markdown documentation
(`VJ function <name>`). When a call site resolves a receiver method, signature
help now filters to that method's symbol id even if the call binding lacks a
callee id, so open-document same-name methods no longer duplicate. Evidence:
core request 105 (`counter.bump()` → single `fn bump() -> int`, no
`documentation`).

**Dynamic bare-callee call identity (2026-08-08):** unresolved `callback(...)`
calls where the callee binding is `any` / `object` / `unknown` now infer
`unknown`, matching member-call dynamic projection and the TypeScript
compatibility server. Dual-backend fixtures must not use the `fn` keyword as a
parameter name (native LL(*) rejects it). Evidence: core request 106
(`let result = callback(1)` → `result: unknown`).

**Applied-generic completion field detail (2026-08-07/08):** member completion
keeps the applied receiver (`BoxT<int>`) while intersecting member names on the
erased owner, then substitutes field details (`y.value: int` rather than
`y.value: T`). Evidence: core request 107 (`let y = box.map(2); y.`).

**Keyword parameter-name rejection (2026-08-08):** TypeScript now matches native
LL(*) for reserved parameter names such as `fn`: emit
`Expected parameter name` and do not keep a callable declaration surface.
Evidence: core request 108 (`func read(fn: any)` → empty document symbols) and
`npm --prefix vscode-vj run test:typescript-server`
(`Keyword fn is rejected as a parameter name`).

**Nested control-flow folding (2026-08-08):** native `textDocument/foldingRange`
now walks the recovered LL(*) AST for multi-line `if` / `while` / `for` /
`try` / `match` / block spans in addition to declaration symbols, matching the
TypeScript AST folder. Evidence: core request 109 (outer function + inner `if`
regions).

**Comment folding (2026-08-09):** native folding also collects consecutive
`//` / `///` runs and multi-line `/* … */` blocks with `kind: "comment"`,
matching the TypeScript comment folder. Evidence: core request 110.

**Semantic-token finite slice (2026-08-09):** native initialization now uses
the TypeScript 21-token/10-modifier legend and matching indices. Core request 9
no longer discards the semantic-token `data` payload: it decodes and compares
the absolute function-declaration token tuple (position, length, type index,
and declaration/definition modifiers) on a dedicated finite fixture. Lexical
keyword/comment/operator coverage remains a separate open scope.

**Match folding closing-brace span (2026-08-09):** `ASTMatchExpr` now retains
the exclusive end location of the closing `}` from the LL(*) match parser, and
native folding uses that span so `match` regions include the terminator line
(matching TypeScript `MatchExpression.location.end`). Evidence: core request
111 (`(1, 4, region)` for the match body).

**CodeLens use counts + references includeDeclaration (2026-08-09):** native
top-level code lenses now count use locations without counting the declaration
itself, matching the stdio contract; the parity projection normalizes the TS
server's declaration-inclusive location set to the same use count. TypeScript
`textDocument/references` now honors
`context.includeDeclaration: false` by omitting definition sites while keeping
uses. Evidence: core requests 112–113.

**TypeScript server owns document formatting (2026-08-09):** the TypeScript
language server now advertises `documentFormattingProvider` and handles
`textDocument/formatting` by delegating to native `vjfmt` (resolved from
`initializationOptions.vjfmtPath`, `vj.format.vjfmtPath`, env, or
`$VJ_ARTIFACT_ROOT/bin/vjfmt`). The extension client no longer registers a separate
formatting provider that shells out around the server. Evidence: core request
114.

**Native prepareRename (2026-08-09):** native `vjls` now advertises
`renameProvider.prepareProvider` and handles `textDocument/prepareRename`,
returning the identifier range plus placeholder when the caret resolves to a
tracked symbol (blocked keywords stay null). Evidence: core request 115.

**Interface go-to-implementation (2026-08-09):** native `textDocument/implementation`
on an interface name now resolves to concrete `impl Interface for Type`
implementor type declarations (matching TypeScript `concreteImplementorsFor`),
instead of only matching inherent `impl Type` rows by `type_name`. Evidence:
core request 116.

**Document-highlight method dispatch closure (2026-08-08):** the rich parity
matrix now includes a two-implementation interface fixture where distinct
receiver types implement the same method name. Native member-location
selection previously associated both call-site occurrences with the last
matching dot on the line, causing `textDocument/documentHighlight` and
`textDocument/definition` to lose the selected method identity. The owning
source-span resolver now chooses the nearest matching member occurrence to
the AST location. `tests/lsp/corpus/documentHighlightMethodDispatch.vj` is
maintained in the formatter corpus, and the TS/native rich gate now passes 19
requests, including this dispatch case for both highlight and definition.

**Document-link comment closure (2026-08-08):** the rich parity matrix now
also covers an import path followed by a quoted line comment. TypeScript
selects the module path inside the import statement; native scanning
previously selected the final quote on the line and could treat the comment
as the target. Native now selects the first quoted import path and its matching
closing quote, while preserving unresolved-target filtering. The maintained
fixture is `tests/lsp/corpus/documentLinksComments.vj`, and rich parity passes
19 requests.

**Linked-editing lexical-scope closure (2026-08-08):** the parity matrix now
covers nested shadowing and a local binding that shadows an imported value.
The TypeScript symbol table previously returned every same-name reference;
native filtered by lexical symbol identity, so the two backends linked
different ranges. TypeScript now assigns stable binding identities during
scope construction and resolves linked-editing ranges from the binding under
the cursor. `tests/lsp/corpus/linkedEditingScopes.vj` is the maintained
fixture; rich parity passes 19 requests and both backends keep inner, outer,
and imported bindings separate.

**Inlay-hint lexical-inference closure (2026-08-08):** the parity matrix now
covers shadowed local bindings and an `if (let ...)` binding. The TypeScript
server previously collapsed same-name shadowed bindings to one inferred type,
while native omitted the conditional binding; the owning symbol and inlay
hint paths now resolve the binding under the cursor and preserve the exact
`let` binding position. The maintained fixture is
`tests/lsp/corpus/inlayHintScopes.vj`; rich parity passes 19 requests, and
the full formatter corpus passes with the fixture included.

**Type-hierarchy traversal closure (2026-08-08):** the rich parity gate now
verifies the complete native/TypeScript type-hierarchy request path, not only
`prepareTypeHierarchy`: it also compares `typeHierarchy/supertypes` and
`typeHierarchy/subtypes` for an interface with an implementing struct. Both
backends return the same empty-supertype and concrete-subtype results.

**Extract-function parity closure (2026-08-08):** the rich parity matrix now
contains a separate multi-statement `refactor.extract` request, in addition
to the expression extraction request. Both backends must return an explicit
`Extract function 'extractedFn'` action for the selected statement block; a
generic non-empty code-action assertion is insufficient. The matrix now passes
19 requests at this historical point, and the native/TypeScript extraction edit contract is exercised
through the same workspace and source range.

**Match type-pattern inlay closure (2026-08-08):** VJ named type patterns such
as `int(number)` and `string(text)` introduce bindings whose types are known
from the pattern itself. The native identity visitor now retains those types
for inlay hints, while the TypeScript parser marks unqualified constructor
patterns as type patterns and the symbol/inlay owners propagate the same type
to the binding. `tests/lsp/corpus/matchPatternInlay.vj` is covered by the
formatter contract and the rich TS/native matrix. Both backends return the
same non-empty `: int` and `: string` hints; rich parity now passes 20
requests.

**TypeScript workflow-parser closure (2026-08-08):** the TypeScript
compatibility parser previously treated contextual workflow controls such as
`parallel:` as an expression followed by an unexpected colon. It now builds a
workflow AST node for the native indented control form, including `parallel`,
`join`, `race`, `retry`, `timeout`, and `choose` arms. Diagnostics validate the
native minimum-child contract for parallel/join/race instead of reporting the
control name as an undefined variable. The parser and diagnostic tests cover
valid and invalid workflow fixtures. This closes the parser-level workflow
misdiagnosis; semantic parity for every workflow control and clean-editor
request coverage remains part of the open final parity gate.

**Clean-editor reference-scope closure (2026-08-08):** the packaged
TypeScript backend previously expanded an imported symbol's references through
the closed-file workspace index, while native `vjls` returned the bindings in
the active LSP document set. The TypeScript references owner now limits a
references request to open documents; rename and code-lens paths retain their
separate closed-file behavior. After rebuilding the VSIX, the macOS arm64
clean-profile smoke returned `references=3` for both TypeScript and native,
while diagnostics, restart, overlay, completion, definition, rename, and
formatting assertions remained green. The native reference owner also excludes
re-export forwarding nodes from the user-reference result while retaining the
actual exported definition and consumer use sites.

**Core backend parity audit (2026-08-09):** `scripts/checks/editor/check_vjls_ts_native_core_parity.py`
now drives both servers through the same workspace and compares 114 core
responses: document symbols, completion, hover, definition, type definition,
references, rename, workspace symbols, folding, semantic tokens, selection
anchors, signature help, and incoming/outgoing call hierarchy. The gate passes
after correcting native name spans, member completion, workspace-symbol
projection, implementation folding bounds, implicit method receivers, inferred
type-definition resolution, and cross-file import-specifier rename ranges.
The TypeScript backend's import binding range was corrected at its symbol owner
as well, so the comparison now exercises the actual local-name span rather than
the `import` keyword. Protocol-local values such as semantic-token result IDs
and server-specific parent-chain/range presentation are normalized; symbol
identity, kinds, completion entries, the documented finite semantic-token
payload slice, navigation targets,
rename edits, type-definition targets, call identities, and signature arity
remain compared. Formatting is owned by the native `vjfmt` process and is
exercised through the TypeScript server's configured-vjfmt delegation as well
as the native server. This closes the current core-response audit slice,
but does not by itself close the final native-promotion gate or prove every
grammar combination and clean-editor platform run.

**Aggregate editor gate rerun (2026-08-08):** the native capability closure
now includes the full tracked formatter corpus. The combined run passes the
TypeScript server suite, VSIX contract, AST matrix, formatter contract (`68`
fixtures), all `1655` tracked `.vj` files (`1627` parseable files pass and `28`
explicit parser-rejected historical/negative fixtures), grammar coverage, native
capability/stdio/analysis/diagnostic/LSP/restart gates, formatter parity, the
the `62`-request core and `20`-request rich TS/native parity matrices. This is
protocol and source-corpus evidence, including nested receiver, explicit
generic-method, and constrained-method signature-help cases. The macOS arm64
clean-editor gate is
also closed for both backends, while the Linux clean-editor lane remains a
separate release requirement.

**Capability-closure wiring audit (2026-08-08):** the user-facing
`check_vjls_capability_closure.py` gate now invokes the grammar-to-formatter
ownership gate and the cross-family formatter-combination gate directly, in
addition to the tracked source corpus and `vjls` parity gates. The aggregate
run therefore cannot report vjfmt/vjls closure while silently omitting either
formatter syntax audit.

**TS/native capability advertisement gate (2026-08-08):**
`check_vjls_ts_native_capability_parity.py` now compares the initialize
capability contract of the TypeScript compatibility server and native `vjls`.
It requires the 22 shared providers, the three supported code-action kinds,
and completion resolve on both backends. Formatting is intentionally modeled
as an ownership split: the native server advertises and serves
`textDocument/formatting`, while the TypeScript path delegates to the
extension's separately configured `vjfmt` process; the gate checks that
delegation in `vscode-vj/src/extension.ts`. The check is registered as
`zig build test-vjls-ts-native-capability-parity` and runs inside the aggregate
capability closure.

**Match type-pattern identity closure (2026-08-08):** the native identity
index now records a direct type-pattern binding such as `int(number)` as a
typed binding and does not add a duplicate untyped child identity. The
TypeScript symbol owner records the inner identifier span rather than the
outer constructor-pattern span. Hover, definition, and references therefore
agree for both backends (`number: int`, the `number` binding range, and the
same two reference locations). The rich TS/native parity matrix now contains
23 requests, including these three checks, in addition to the existing
type-pattern inlay-hint request.

**Installed-editor rich-provider gate (2026-08-08):** the macOS clean-profile
smoke now exercises the provider commands exposed by the installed VS Code
host in addition to the core path: Document Highlight, Document Links, Code
Lens, Inlay Hints, Quick Fix/Code Actions, and Type Hierarchy supertypes.
Native and TypeScript both passed with `documentHighlights=3`,
`documentLinks=1`, `codeLenses=6`, `inlayHints=3`, `codeActions=3`,
`typeHierarchy=1`, and `typeHierarchySupertypes=1`; core
diagnostics/restart/overlay/navigation/rename/formatting assertions remained
green. Linked Editing still remains covered by the 20-request protocol rich
gate because this host has no stable public execute-provider command for it;
Completion Resolve is likewise covered by its explicit LSP request in the
rich matrix.

**Current macOS arm64 editor evidence rerun (2026-08-08):** a freshly packaged
`vj-language-0.2.156.vsix` was installed into two independent clean Code
profiles. The native profile passed with `diagnosticsBefore=1`,
`diagnosticsAfterRestart=1`, `overlayDiagnostics=1`, `symbols=6`,
`completions=146`, `definitions=1`, `references=3`, `documentHighlights=3`,
`documentLinks=1`, `codeLenses=6`, `inlayHints=3`, `codeActions=3`,
`typeHierarchy=1`, `typeHierarchySupertypes=1`, `renameEdit=true`, and
`formattingEdits=5`. The TypeScript profile passed the same provider
assertions with `diagnosticsBefore=2`, `diagnosticsAfterRestart=2`,
`overlayDiagnostics=4`, `symbols=6`, `completions=114`,
`definitions=1`, `references=3`, `documentHighlights=3`,
`documentLinks=1`, `codeLenses=6`, `inlayHints=3`, `codeActions=3`,
`typeHierarchy=1`, `typeHierarchySupertypes=1`, `renameEdit=true`, and
`formattingEdits=5`. The differing completion cardinality and diagnostic
counts are not treated as protocol identity claims by the editor smoke; the
semantic response equality remains owned by the focused parity gates above.
Linux clean-editor evidence remains unverified because no Linux desktop host
is available; Docker is not substituted for that requirement.

The same installed-editor smoke now requires action identity, not merely a
non-empty action list: both backends returned Quick Fix, Extract Variable,
Extract Function, and Organize Imports actions. The observed fields were
`extractVariableAction=true`, `extractFunctionAction=true`, and
`organizeImportsAction=true` for native and TypeScript alike.

**Applied-interface return parity (2026-08-08):** the core matrix now includes
an interface return type with applied arguments (`makeBox() -> Box<Dog>`) and
the direct member call `makeBox().get`. Native and TypeScript both expose the
same completion identity for the applied interface receiver; core parity now
passes 30 requests. This closes that bounded combination without adding a
fallback path, while broader inferred/dynamic member composition remains an
open semantic scope.

**Applied-receiver generic method signature parity (2026-08-08):** the native
and TypeScript hover/signature-help owners now substitute applied receiver
arguments (`AppliedBox<int>.get() -> int`) while preserving method generic
parameters. The core matrix covers zero-argument `get` and parameterized
`map<U>(value: U) -> int` calls as requests 33 through 36, and passes 34
requests; the existing rich parity remains green. This closes the bounded
single-owner receiver substitution slice; nested receiver substitution,
multiple applied owners, and constrained method substitution remain separate
semantic work.

**Generic method parameter/return rendering parity (2026-08-08):** the TS
compatibility server now decodes the parser's `<U> T` method metadata into the
canonical `fn map<U>(value: U) -> T` signature instead of treating the generic
prefix as part of the return type. Native method bindings now retain parameter
names and generic parameters for the same hover/signature surface. Core parity
adds requests 35 and 36 and passes 37 requests; TypeScript server unit tests,
rich parity, and the native stdio contract remain green.

**Nested receiver signature-help closure (2026-08-08):** TypeScript call-callee
parsing now preserves the complete receiver path for calls such as
`value.middle.leaf.get(` instead of reducing it to the final field name.
Native signature help now filters same-name methods by the resolved call symbol
before rendering the signature, so unrelated `get` implementations in other
open documents cannot leak into the result. The core parity matrix adds request
37 for `Outer<Middle<Leaf<int>>>` and passes 37 requests; TypeScript unit tests
and the native/TypeScript parity gate both pass.

**Nested receiver reference closure (2026-08-08):** TypeScript method-call
reference matching now compares the resolved applied receiver (`NestedLeaf<int>`)
with its declaration owner (`NestedLeaf`) instead of requiring exact spelling.
The core parity matrix adds request 38 for the same three-level receiver chain;
both backends return the declaration and the nested call-site method range.

**Explicit generic method signature-help closure (2026-08-08):** both call
context parsers now skip balanced explicit type arguments before extracting the
callee name, so `box.map<string>("x")` reaches the same method signature owner
as `box.map("x")`. Request 39 covers this syntax and requires a non-empty,
matching signature from both backends; the core parity gate passes 37 requests.

**Constrained method signature metadata closure (2026-08-08):** a method-level
generic such as `convert<U: Comparable = int>(value: U)` previously lost its
constraint and default type in native hover/signature metadata because native
stored only the matching name (`U`). Native now keeps separate matching names
and display labels, preserving the full `U: Comparable = int` contract without
changing generic substitution. Request 40 covers the real method syntax and
requires a non-empty identical signature from both backends; the core parity
gate passes 38 requests.

**Nested applied-return inference closure (2026-08-08):** native call-result
inference previously returned an unresolved method type variable (`T`) after
resolving a nested call such as `value.middle.leaf.get()`. The TypeScript symbol
table also lacked the corresponding method-return and nested-field substitution
path. Both backends now substitute applied owner arguments before exposing the
result to hover and subsequent inference; the maintained fixture infers
`result: int` from `Outer<Middle<Leaf<int>>>`. Request 41 compares that concrete
hover result, and the core parity gate passes 39 requests.

**Ambiguous inherited-member closure (2026-08-08):** the parity matrix now
includes `ChildBase : LeftBase, RightBase` where both bases declare the same
`ping(int)` member. Both backends refuse to select a definition and return an
empty completion result instead of silently choosing the first base. The LSP
shape difference (`{items: []}` versus `[]`) is normalized only at the protocol
comparison boundary; the user-visible semantic result is the same. Requests
42 and 43 cover definition and completion, and the core parity gate passes 41
requests. Broader cross-document and inferred dynamic composition remains open.

**Cross-document generic receiver closure (2026-08-08):** the parity matrix now
opens `crossDocumentGenericModule.vj` and
`crossDocumentGenericConsumer.vj` as a real imported workspace pair. The
consumer imports `RemoteBox<T>` and `makeRemoteBox() -> RemoteBox<int>`, then
uses `box.get()` from the exporting module. Native now propagates imported
function return metadata into local binding inference and merges the imported
type's field/method metadata into the identity context. The TypeScript server
now substitutes applied arguments when resolving imported impl-method returns
and resolves generic imported method owners after stripping the application
only for module lookup. Requests 44 through 47 cover completion, definition,
references, and `result: int` hover; the core parity gate now passes 45
requests. This closes the bounded imported concrete-generic receiver slice;
broader re-export, dynamic, and multi-hop generic composition remains open.

**Multi-hop generic re-export closure (2026-08-08):** the parity matrix now
adds an origin module, a named-export barrel, a wildcard-export barrel, and a consumer that
imports the generic struct from the second barrel. Native and TypeScript both
resolve `box.get()` completion, navigate the method definition to the origin,
return the origin declaration and consumer use from references, and preserve
`result: int` in hover. The TypeScript server now follows named and wildcard
struct re-exports with cycle-bounded origin tracking; imported method metadata,
receiver field lookup, and method-reference collection use that same origin.
Requests 48 through 51 extend the core gate, which now passes 49 requests.
This closes the finite two-hop re-export slice; broader inferred/dynamic
composition remains an open semantic scope.

**Inferred generic re-export closure (2026-08-08):** the same two-hop workspace
now re-exports `makeReexportedBox() -> ReexportBox<int>` and imports that
function in a consumer without a receiver type annotation. Native recursive
export-signature traversal and the TypeScript recursive exported-function
metadata resolver both infer `inferredBox` as `ReexportBox<int>`. Completion,
definition, references, and hover for `inferredBox.get()` now match and retain
`inferredResult: int`. Requests 52 through 55 extend the core gate, which now
passes 53 requests. This closes the finite inferred-through-re-export slice;
broader dynamic/unknown receivers and unbounded generic composition remain
open.

**Dynamic object boundary closure (2026-08-08):** the core matrix now covers
an inferred open object literal (`let value = { field: 1 }`) and its member
read. Both backends return no invented completion members and expose
`result: unknown`, matching the VJ value/type contract that open-object fields
project to `unknown`. Native `vjls` now applies this boundary before consulting
compiler-retained object-literal field initializer types, so editor results do
not leak internal concrete types. Requests 56 and 57 extend the core gate;
the full closure remains green. Unbounded dynamic/unknown composition and
unbounded generic composition remain open.

**Indexed applied-generic receiver closure (2026-08-08):** the core matrix now
also covers an array whose element type is an applied generic struct:
`values: [IndexedLeaf<int>]` followed by `values[0].value`. Native completion
now strips the index expression before resolving the element owner, and native
identity typing propagates the array element's applied type so hover reports
`result: int`, matching TypeScript. Requests 58 and 59 extend the core gate;
the full closure remains green. This closes the finite indexed-applied-generic
slice only; nullable, dynamic, and unbounded generic compositions remain open.

**Nullable applied-generic receiver closure (2026-08-08):** the core matrix
now covers `NullableLeaf<int>?`, direct member completion, and optional-member
inference through `value?.value`. Native receiver normalization removes the
nullable wrapper only for owner lookup and restores it on the resulting field
type; the TypeScript symbol index applies the same rule to
`OptionalMemberExpression`. Requests 60 and 61 extend the core gate to 55
requests and pass on both backends. This closes the finite nullable applied
receiver slice; nested optional chains, unions, and unbounded dynamic/generic
composition remain open.

**Nested nullable applied-generic receiver closure (2026-08-08):** the core
matrix now also verifies `NestedNullableOuter<int>?` with a nullable generic
`inner` field. Both backends resolve completion through `value.inner.` and
preserve `int?` through `value?.inner?.value`. Requests 62 and 63 extend the
core gate to 57 requests and pass without a backend-specific fallback. This
closes the finite nested optional-chain slice; unions and unbounded
dynamic/generic composition remain open.

**Union applied-generic receiver closure (2026-08-08):** the core matrix now
covers the valid VJ union form `UnionLeaf<int> | UnionOther`, where both
branches expose `value`. TypeScript now merges common union fields while
retaining each branch's applied generic substitution; native resolves every
union branch and merges the resulting field types instead of selecting only
the first owner. Requests 64 and 65 extend the core gate to 59 requests and
pass on both backends. Invalid `| null` type syntax remains rejected by the
language grammar; nullable values use the `?` type form. Broader union
discriminant narrowing and unbounded composition remain open.

**Heterogeneous union applied-generic closure (2026-08-08):** the core matrix
now verifies `HeteroLeaf<int> | HeteroLeaf<string>`. Both backends offer the
shared `value` member and expose the merged inferred type `int | string` for
the local result. TypeScript now resolves each union branch before applying
generic substitutions, matching native's branch-wise identity resolution.
Requests 66 and 67 extend the core gate to 61 requests. Discriminant-based
narrowing and unbounded union composition remain open.

**Disjoint union completion closure (2026-08-08):** the core matrix now
verifies `DisjointLeft<int> | DisjointRight<string>`, whose branches expose
different fields. Both backends correctly return no member completion at the
union receiver rather than leaking a branch-specific field. Native completion
now computes the intersection of field and method names across all union
owners; TypeScript uses the same common-field boundary. Request 68 extends the
core gate to 62 requests.

**Discriminant type-pattern narrowing closure (2026-08-08):** the core matrix
now covers `match value { DisjointLeft(narrowed) => narrowed.left … }` for
`DisjointLeft<int> | DisjointRight<string>`. Native identity indexing records
the match subject type and binds type-pattern variables to the matching
applied union branch (`DisjointLeft<int>`), mirroring
`narrow_match_pattern_bindings` in the type checker. The TypeScript symbol
owner performs the same subject-driven branch selection, and definition for
`narrowed.left` resolves to the local struct field. Requests 69–71 cover
exclusive-field completion (`left`, not `right`), `result: int` hover, and
field definition. The core parity gate now passes 69 requests. In-place subject
narrowing inside the arm, tag-field guards, and unbounded union composition
remain open.

**In-place match subject narrowing closure (2026-08-08):** the core matrix now
also covers `DisjointLeft(narrowed) => value.left` where the match subject
itself is narrowed inside the arm. Native identity indexing shadows the
identifier subject with the matching applied union branch for the active
type-pattern arm, and completion resolves the receiver through the occurrence
symbol id so later arms cannot leak. The TypeScript symbol owner adds the same
subject shadow per match arm and resolves member completion through
`getBindingTypeAtPosition`. Requests 72–74 cover exclusive-field completion on
`value.`, `result: int` hover, and field definition. The core parity gate now
passes 72 requests. Tag-field guards and unbounded union composition remain
open.

### Phase D — Performance and resilience

- add native parser snapshots or incremental parsing only where profiling
  proves the full parse is insufficient;
- add workspace-index cache invalidation and bounded parallel analysis;
- add crash/restart rehydration and malformed-message fuzzing;
- measure latency and memory against a versioned corpus rather than an
  unbounded performance promise.

**Exit gate:** the p95 request and memory budgets in the release manifest pass
on the standard Linux/macOS runners for the declared corpus.

**Audit disposition:** malformed-message regression coverage and restart
rehydration are implemented. Full protocol fuzzing and bounded-parallel
analysis are not currently required to close the two remaining §9 checkboxes;
either add those proof lanes or explicitly classify them as post-GA hardening
before changing this phase's exit-gate wording.

### Phase E — GA release gate

- build reproducible `vjls` binaries for Linux and macOS targets;
- package and inspect the VSIX in a clean environment;
- verify compiler/server/extension version closure;
- run the full language, parser, semantic, LSP, and installed-editor suites;
- publish release notes that name supported platforms and known limitations;
- keep the maintained TypeScript backend source, tests, and bundled runtime
  present and reproducible;
- create one independent release commit containing code, docs, manifests, and evidence.

## 9. GA acceptance criteria

GA is blocked unless every item below is evidenced:

The capability status must be read together with the following closure matrix;
an operation is not considered editor-complete merely because its native stdio
test passes:

| Capability group | Native protocol evidence | Clean VS Code evidence | Current status |
|---|---|---|---|
| L0/L1 diagnostics and navigation | yes | macOS arm64 complete; Linux arm64 complete | protocol-complete |
| L2 rename, signature help, type/implementation, call hierarchy, selection ranges | yes where a native owner exists | macOS arm64 complete; Linux arm64 complete | native-owner-complete |
| `source.organizeImports` | yes | macOS arm64 complete; Linux arm64 complete | native-owner-complete |
| document highlight, document links, linked editing, inlay hints | yes | macOS arm64 complete; Linux arm64 complete | native-owner-complete |
| type hierarchy, code lens, completion resolve | yes | macOS arm64 complete; Linux arm64 complete | native-owner-complete |
| quick fixes and extract variable/function refactors | yes | macOS arm64 complete; Linux arm64 complete | native-owner-complete |
| match type-pattern discriminant narrowing (applied union branch) | yes (requests 69–71) | protocol matrix | closed finite slice |
| in-place match subject narrowing | yes (requests 72–74) | protocol matrix | closed finite slice |
| namespace re-export (`export * as name`) import completion/definition/hover | yes (requests 75–77) | protocol matrix | closed finite slice |
| export-all / named re-export collision diagnostics | yes (`check_vjls_ts_native_reexport_collision_parity.py`) | protocol matrix | closed finite slice |
| guarded type-pattern subject narrowing (`pattern if cond`) | yes (requests 78–80) | protocol matrix | closed finite slice |
| equal-score constrained method ambiguity diagnostics | yes (`check_vjls_ts_native_equal_score_ambiguity_parity.py`) | protocol matrix | closed finite slice |
| identifier null-check if-narrowing (`if value != null`) | yes (request 81) | protocol matrix | closed finite slice |
| member-path null-check if-narrowing (`if holder.value != null`) | yes (request 82) | protocol matrix | closed finite slice |
| union common-field language/LSP access (`value.tag` on tagged union) | yes (requests 83–84; `vjc --check` / type-checker contract) | protocol matrix | closed finite slice |
| if-tag comparison guards (`GUARD_COMPARISON`, `if value.tag == 0`) | yes (requests 85–87; `vjc --check`) | protocol matrix | closed finite slice |
| local applied-generic binding retention (`let box: BoxT<int>`) | yes (requests 88–90) | protocol matrix | closed finite slice |
| open-object literal binding type (`let value = {…}` → `object`) | yes (request 91) | protocol matrix | closed finite slice |
| nested open-object / nested struct-literal applied-arg retention | yes (requests 92–95) | protocol matrix | closed finite slice |
| object cast-target retention + optional `object?.field` → `unknown?` | yes (requests 96–98) | protocol matrix | closed finite slice |
| object→struct cast materialization (`object as Leaf`) | yes (`vjc --check` + VM) | language contract | closed finite slice |
| nested object→struct cast materialization (`Outer` / `BoxT<Inner>`) | yes (`vjc --check` + VM) | language contract | closed finite slice |
| nullable object→struct cast materialization (`Leaf?` / `Inner?`) | yes (`vjc --check` + VM) | language contract | closed finite slice |
| inline struct method return after cast (`counter.bump()` → `int`) | yes (request 99) | protocol matrix | closed finite slice |
| incomplete member completion/hover after cast (`leaf.`) | yes (requests 100–101) | protocol matrix | closed finite slice |
| member completion detail/insertText + inline method after cast | yes (request 100 detail/`bump`) | protocol matrix | closed finite slice |
| incomplete optional-member completion (`leaf?.`) | yes (request 102) | protocol matrix | closed finite slice |
| bare `self` parameter rejection (`self: Owner` required) | yes (TS diagnostics + typed fixtures) | language/parser | closed finite slice |
| illegal bare-`self` recovered-AST indexing shape | yes (requests 103–104) | protocol matrix | closed finite slice |
| signatureHelp without placeholder documentation | yes (request 105) | protocol matrix | closed finite slice |
| dynamic bare-callee call → `unknown` | yes (request 106) | protocol matrix | closed finite slice |
| applied-generic member completion field detail | yes (request 107) | protocol matrix | closed finite slice |
| keyword `fn` rejected as parameter name | yes (request 108 + TS test) | protocol matrix | closed finite slice |
| nested control-flow folding ranges | yes (request 109) | protocol matrix | closed finite slice |
| comment folding (`//` runs + `/* */`) | yes (request 110) | protocol matrix | closed finite slice |
| match folding includes closing `}` | yes (request 111) | protocol matrix | closed finite slice |
| codeLens defs+uses counts | yes (request 112) | protocol matrix | closed finite slice |
| references honor includeDeclaration=false | yes (request 113) | protocol matrix | closed finite slice |
| TypeScript `textDocument/formatting` via vjfmt | yes (request 114) | protocol matrix | closed finite slice |
| native `textDocument/prepareRename` | yes (request 115) | protocol matrix | closed finite slice |
| interface → concrete implementation | yes (request 116) | protocol matrix | closed finite slice |
| unbounded dynamic+generic | partial/open | N/A | open semantic scope |
| L3 workflow/introspection/inlay/documentation extensions | versioned contracts exist where used | not required by current GA gate | deferred unless promoted |

The clean-editor requirement is independently closed per platform only when a
produced VSIX is installed into a fresh profile and real editor operations
assert diagnostics, completion, navigation, rename, formatting, restart, and
unsaved overlays. Docker/Xvfb startup evidence is not sufficient for that row.

- [x] `vjls --stdio` is a native C++20 executable on the current macOS target;
      the Linux build remains a required standard-platform verification lane.
- [x] `vjls` links the maintained LL(*) frontend; no RD, Hybrid, or TypeScript
      parser is reachable from a shipped editor path.
- [x] The VS Code extension is a thin LSP client and contains no VJ parsing or
      AST indexing implementation.
- [x] The maintained TypeScript compatibility server is restored, tested,
      packageable, and selectable as the default backend; native `vjls` remains
      an explicit opt-in backend.
- [ ] The TypeScript and native backends have complete capability parity across
      every advertised VS Code feature and the supported platform matrix;
      protocol and macOS arm64 editor evidence are complete, while the Linux
      clean-editor lane remains pending.
- [x] Native compiler, formatter, CLI diagnostics, and `vjls` agree on grammar,
      source spans, comments, workflow controls, and diagnostic categories.
- [x] Open overlays, disk changes, imports, and stale asynchronous results obey
      the snapshot contract.
- [x] L0 and L1 capabilities pass; L2 capabilities pass wherever their native
      semantic owner is implemented; the capability matrix gate rejects a
      missing advertised native feature.
- [x] Workflow syntax is parsed and diagnosed through the VJ language path;
      no member-call spelling is interpreted as a hidden workflow control.
- [x] Cancellation, malformed JSON-RPC, path traversal, memory limits, and
      crash/restart behavior have automated evidence.
- [ ] A clean VS Code installation using the produced VSIX passes real-editor
      smoke tests on Linux and macOS. macOS arm64 is complete; Linux remains
      pending and is not represented by Docker evidence.
- [x] Release artifacts contain matching VJ language, grammar, AST, semantic,
      and server versions; incompatible combinations fail loudly.
- [x] Performance budgets, corpus size, hardware, and measurement commands are
      recorded; no unbounded “instant” claim is made.
- [ ] Final native parity and clean-editor evidence permits native promotion;
      protocol parity and macOS arm64 clean-editor evidence are complete, but
      Linux clean-editor evidence is still pending. Until that lane closes,
      the TypeScript compatibility backend remains the default and both paths
      must remain selectable and tested.

## 10. Required verification commands

The native server target and its focused GA gates are now registered. The
minimum command set is:

```text
python3 scripts/checks/language/check_vj_llstar_only_migration.py
zig build
zig build test_llstar_parser
zig build test-vj-language-contract
zig build test-vjls-transport
zig build test-vjls-analysis
zig build test-vjls-lsp-corpus
zig build test-vjls-diagnostic-parity
zig build test-vjls-restart
zig build test-vjls-performance
zig build test-vjls-formatter-parity
python3 scripts/checks/language/check_vjfmt_source_corpus.py \
  $VJ_ARTIFACT_ROOT/bin/vj $VJ_ARTIFACT_ROOT/bin/vjfmt --all-tracked
zig build test-vjfmt-grammar-coverage
zig build test-vjfmt-grammar-combinations
zig build test-vjls-capability-matrix
zig build test-vjls-core-parity
zig build test-vjls-capability-closure
python3 scripts/checks/editor/check_vjls_ts_native_rich_parity.py $VJ_ARTIFACT_ROOT/bin/vjls
npm --prefix vscode-vj test
npm --prefix vscode-vj run package
python3 scripts/checks/general/check_vscode_package_contract.py \
  vscode-vj/vj-language-0.2.156.vsix
$VJ_ARTIFACT_ROOT/bin/vjls --self-check
python3 scripts/checks/editor/check_vjls_version_closure.py $VJ_ARTIFACT_ROOT/bin/vjls
# macOS arm64 installed-editor gate (requires a packaged VSIX and Code)
node scripts/tests/editor/test_vscode_native_editor_smoke.js /usr/local/bin/code \
  vscode-vj/vj-language-0.2.156.vsix tests/lsp/corpus \
  tests/lsp/corpus/editorFeatures.vj native \
  $VJ_ARTIFACT_ROOT/bin/vjls $VJ_ARTIFACT_ROOT/bin/vjfmt
node scripts/tests/editor/test_vscode_native_editor_smoke.js /usr/local/bin/code \
  vscode-vj/vj-language-0.2.156.vsix tests/lsp/corpus \
  tests/lsp/corpus/editorFeatures.vj typescript "" $VJ_ARTIFACT_ROOT/bin/vjfmt
```

The final editor gate must launch the packaged VSIX in a clean VS Code profile
and exercise the server over stdio. Source-level TypeScript tests alone are
not release evidence.

## 11. Migration rule

This plan is an implementation and release plan, not a claim that GA already
exists. Until native parity is proven, the repository must describe `vjls` as
an opt-in backend and the TypeScript server as the compatibility default. The
two implementations must not silently diverge: each promoted capability needs
backend-specific tests and real-editor evidence.

The first implementation task was Phase A: establish the native `vjls` transport
and diagnostic contract, prove it against
the real LL(*) parser, then migrate features in bounded slices.

## 12. Native source-corpus closure evidence (2026-08-09)

The native `vjls` source corpus now passes all 46 maintained cases. This slice
closed two language-layer defects found by running the real native server:
implicit `self`/`this` binding in `impl` methods, including reuse of the
`impl<T>` generic receiver variable, and semantic/type-checker recognition of
the built-in `unknown` type. The corpus also records the two intentional
re-export collision diagnostics and uses valid generic struct construction in
the cross-document fixtures.

Focused evidence:

```text
zig build vjls
python3 scripts/tests/editor/test_vjls_lsp_corpus.py $VJ_ARTIFACT_ROOT/bin/vjls
  vjls LSP corpus: 46 cases passed
python3 scripts/checks/editor/check_vjls_ts_native_core_parity.py $VJ_ARTIFACT_ROOT/bin/vjls
  vjls TS/native core parity: PASS (114 requests)
python3 scripts/checks/editor/check_vjls_ts_native_reexport_collision_parity.py $VJ_ARTIFACT_ROOT/bin/vjls
  vjls TS/native re-export collision parity: PASS (2 cases)
```

This evidence closes the maintained source-corpus slice only. It does not
close the remaining native/TypeScript capability-parity, Linux clean-editor,
or final native-promotion gates listed above.

## 13. Target-matched native build evidence (2026-08-14)

The modular Zig build now selects vendor archives by target instead of
silently reusing the legacy macOS fat archive. Release Abseil/RE2 archives
are built with C++20, Linux arm64 archive preparation normalizes the Zig
target CPU flag, and a target-matched Abseil archive is used as the single
Abseil implementation when RE2 is enabled. This closes the previously
observed cross-target archive and duplicate-symbol failures at the build
layer; it does not close the Linux clean-editor gate.

Focused evidence:

```text
# macOS arm64, independent Zig and global caches
zig build --cache-dir <fresh-cache> --global-cache-dir <fresh-global-cache> \
  vjls -Dllvm=false --summary all
  Build Summary: 8/8 steps succeeded

# Linux arm64 Docker, independent Zig and global caches
zig build --cache-dir <fresh-cache> --global-cache-dir <fresh-global-cache> \
  -Dllvm=false --summary all
  Build Summary: 34/34 steps succeeded
zig build --cache-dir <fresh-cache> --global-cache-dir <fresh-global-cache> \
  test-vjls-transport -Dllvm=false --summary all
  vjls stdio contract: PASS; Build Summary: 9/9 steps succeeded
zig build --cache-dir <fresh-cache> --global-cache-dir <fresh-global-cache> \
  test-vjls-analysis -Dllvm=false --summary all
  vjls native analysis contract: PASS; Build Summary: 9/9 steps succeeded
```

The Linux result is native arm64 protocol/analysis evidence obtained inside
Docker. It is not a substitute for the required clean Linux editor host
installation and interactive smoke test.

**Current Linux arm64 independent-cache audit (2026-08-14):** The Ubuntu
22.04 arm64 release image reran `test-vjls-transport` and `test-vjls-analysis`
against fresh container-local Zig and global caches. The transport gate passed
`11/11` and the analysis gate passed `9/9`; both builds produced Linux-native
artifacts from the current source. An earlier attempt using the mounted
workspace cache was rejected because it reused macOS CAF archive members, so
that result was not counted. Linux clean-profile VS Code installation and
interactive editor assertions remain open and are not replaced by these
protocol/analysis results.

**Current modular-build re-verification (2026-08-14):** The first Linux run
exposed a real build-graph defect: `test_vjls_stdio.py` derives the sibling
`vj` executable for edited-source AST validation, but the `test-vjls-transport`
step did not depend on the `vj` install artifact. The owning dependency was
added in `build/tests/lsp_contract.zig`. After target-matched Linux arm64
vendor archives were prepared, the current commit passed both Linux Docker
gates: `test-vjls-transport` `11/11` and `test-vjls-analysis` `9/9`. The same
two gates pass on macOS arm64. This closes the current modular-build protocol
and analysis evidence gap only; Linux clean-profile VSIX installation and
interactive editor assertions remain open.

**Current Linux arm64 clean-profile editor gate (2026-08-14):** A new
Ubuntu 22.04 arm64 editor image was built with VS Code 1.133.0, Xvfb, Zig
0.16.0, LLVM/Clang 18, libc++, CMake, and the native desktop link headers.
The current `vjls` and `vjfmt` were then built inside that image with fresh
container-local Zig/global caches and an isolated `VJ_CAF_BUILD_DIR`; the
build passed `11/11`. The produced VSIX
`vscode-vj/vj-language-0.2.156.vsix` installed successfully into a fresh
VS Code profile. The real editor harness passed for both `native` and
`typescript` backends under Xvfb. Native observed diagnostics before/after
restart `1/1`, overlay diagnostics `1`, symbols `6`, completions `146`,
definitions `1`, references `3`, highlights `3`, links `1`, code lenses `6`,
inlay hints `3`, code actions `3`, type hierarchy `1` with `1` supertype,
rename, and `5` formatting edits. TypeScript observed diagnostics before/
after restart `2/2`, overlay diagnostics `4`, symbols `6`, completions `114`,
definitions `1`, references `3`, highlights `3`, links `1`, code lenses `6`,
inlay hints `3`, code actions `3`, type hierarchy `1` with `1` supertype,
rename, and `5` formatting edits. This closes the Linux clean-profile
editor evidence gap for the current LSP/editor gate; it does not by itself
close the remaining workflow-language GA scenario units.

**Current macOS clean-profile re-verification (2026-08-14):** Rebuilding the
current TypeScript-only VSIX passed the package contract. The version-closure
gate initially found `NATIVE_WORKFLOW_IR_VERSION=33` in
`vscode-vj/src/extension.ts` while the compiler contract was `38`; the
extension constant was corrected to the owning workflow ABI contract and the
package was rebuilt. `vjls --self-check`, version closure, and the real VS Code
clean-profile harness then passed for both native and TypeScript backends,
including diagnostics before/after restart, unsaved-overlay diagnostics,
symbols, completion, definition, references, document highlights, links,
code lenses, inlay hints, code actions, refactors, type hierarchy, rename, and
formatting. This closes the current macOS arm64 package/editor evidence; the
combined Linux/macOS clean-editor gate remains open because Linux still lacks
registered clean-profile installation and interactive assertions.

**Current macOS capability-closure re-verification (2026-08-14):** After the
formatter corpus classification and workflow-control ownership inventories
were corrected, `zig build test-vjls-capability-closure -Dllvm=false
--summary all` passed all `13/13` steps on macOS arm64. The closure observed
`3663` formatted files and `30` expected rejected files out of `3693`, `83`
classified grammar rules, `14` workflow controls, `5` merged AST grammar
cases, and passing vjls/vjfmt formatting parity. This closes the local
capability-closure gate; it does not close Linux clean-profile editor evidence
or promote the native backend to GA.

**Linux arm64 clean-editor dependency revalidation (2026-08-15):** The
existing `vj-linux-editor-gate:latest` image still contains Debian's Node
12.22.9, below the Node 18/20 engine requirements of the current VSIX
extension and server dependency locks. The owning image definition
`docker/linux-editor/Dockerfile` now installs pinned Node `20.19.3` for both
`amd64` and `arm64` instead of the Ubuntu Node package. The image rebuild could
not be completed in this run because Docker Desktop timed out while resolving
the `ubuntu:22.04` registry metadata. To separate the product gate from that
registry condition, the same existing Linux arm64 image was run with the
exact pinned Node `20.19.3` archive injected into the isolated container.
With fresh Zig/global/CAF caches and anonymous dependency volumes, the run
passed `vjls`/`vjfmt` build `11/11`, extension and server `npm ci`, VSIX
packaging, `check_vscode_package_contract.py`, and the real editor harness.
The native backend observed diagnostics `1/1`, overlay diagnostics `1`,
symbols `6`, completions `146`, definitions `1`, references `3`, highlights
`3`, links `1`, code lenses `6`, inlay hints `3`, code actions `3`, type
hierarchy `1/1`, rename, and `5` formatting edits. The TypeScript backend
observed diagnostics `2/2`, overlay diagnostics `4`, symbols `6`, completions
`114`, definitions `1`, references `3`, highlights `3`, links `1`, code lenses
`6`, inlay hints `3`, code actions `3`, type hierarchy `1/1`, rename, and `5`
formatting edits. This is direct current Linux arm64 editor evidence; the
updated-image reproducibility sub-gate was still pending at the time of this
intermediate revalidation.

**Linux arm64 updated-image reproducibility closure (2026-08-15):** The
updated `docker/linux-editor/Dockerfile` image was subsequently rebuilt
successfully on the current arm64 Docker host from `ubuntu:22.04`, with VS
Code `1.133.0`, Node `20.19.3`, LLVM/Clang 18, and Zig `0.16.0`. Inside that
new image, fresh Zig/global caches and isolated dependency volumes were used
to run `zig build vjls vjfmt -Dllvm=false`, both extension and server
`npm ci` lanes, TypeScript server compilation, VSIX packaging,
`check_vscode_package_contract.py`, and `vjls --self-check`. The native
clean-profile editor harness passed with diagnostics `1/1`, overlay
diagnostics `1`, symbols `6`, completions `146`, definitions `1`, references
`3`, highlights `3`, links `1`, code lenses `6`, inlay hints `3`, code actions
`3`, type hierarchy `1/1`, rename, and `5` formatting edits. The TypeScript
clean-profile harness passed with diagnostics `2/2`, overlay diagnostics `4`,
symbols `6`, completions `114`, definitions `1`, references `3`, highlights
`3`, links `1`, code lenses `6`, inlay hints `3`, code actions `3`, type
hierarchy `1/1`, rename, and `5` formatting edits. This closes the
updated-image reproducibility sub-gate and the current Linux arm64
clean-profile editor gate. The first corrected invocation also established
that the independent `vscode-vj/server` lockfile must receive its own
`npm ci`; the successful run used that declared dependency path and required
no source workaround.

**Gate status reconciliation (2026-08-15):** The later updated-image closure
supersedes the earlier intermediate notes that describe Linux clean-profile
installation as pending. The current shared LSP gate is therefore closed for
Linux arm64 protocol, packaging, and clean-profile editor evidence; individual
workflow rows still require their own G1–G7 language evidence before promotion.

The native-free VSIX package boundary is also currently verified by
`scripts/checks/general/check_vscode_package_contract.py vscode-vj/vj-language-0.2.156.vsix`:
the package contains no native executable or library payload, and
`vj.vjlsPath` / `vj.format.vjfmtPath` remain optional empty defaults. This
package evidence is current for macOS arm64; it does not by itself promote
workflow rows or close the final release-governance gate.

**Workflow ABI version-closure repair (2026-08-15):** The native compiler
contract advanced to `VJ_WORKFLOW_IR_ABI_VERSION=39`, while the extension had
retained `NATIVE_WORKFLOW_IR_VERSION=38`. The extension owner was corrected to
39 in commit `7346c48da`; `check_vjls_version_closure.py`, TypeScript server
compilation, native `vjls --self-check`, VSIX packaging, and the native-free
package contract now pass. This closes the version-closure defect only; it does
not promote the two partial workflow durable-snapshot rows or claim final GA.
