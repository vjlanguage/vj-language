# C++ Legacy Execution Retirement

Date: 2026-10-05
Status: Selected native-baseline macOS build and targeted source/artifact qualification passed.

## Scope and authority

The user explicitly requested physical removal of the old execution implementation before restoring interactive and debugger capabilities. This changes the earlier cutover ordering. The shared compiler frontend remains responsible for full static checking of the entry point's transitive import graph, including uncalled bodies, before effects. Rust sources were not changed.

## Ownership changes

- The root product graph builds a compiler-only static archive and the selected checked C++ engine. It no longer constructs the legacy application runtime, bytecode execution image, standalone server, native-network bridge, Workflow scheduler, or debugger/profiler plugins.
- `vj` and `vj-compiler` install the same selected CLI image. The legacy strategy is no longer selectable. The five C++ strategy implementations remain selected at build time.
- `src/vm/`, `src/debug/`, `src/repl/`, the legacy launcher, and the legacy server entry were physically removed. Retired implementation archives are historical evidence, outside the product build.
- SQLite, JSON, Unicode, Markdown, bcrypt, crypto, process arguments, and transport primitives have explicit selected-engine dependencies. Legacy VM adapters and symbol-retention directives were removed.
- Generic IR and pure Workflow IR are compiled only where the retained frontend regression executable explicitly needs them. Ordinary source execution lowers the admitted semantic graph to checked CFG.

## Public surface and compatibility

The current CLI supports `run`, checked-program `build`, `check`, `lex`, version/help, and build identity. Legacy REPL, DAP/debug, profiler/startup-image tooling, and old bytecode execution are retired. These removed surfaces are not claimed as replacement feature parity. Interactive submission and checked-engine debugging remain separate design and implementation work.

Historical tests, documentation, unused auxiliary source, and non-selected compiler helper rosters may still describe legacy contracts. This record does not claim that every historical file in the repository has been deleted, nor that all auxiliary tools have migrated.

## Evidence

The evidence owner is `docs/plan/evidence/cpp-legacy-retirement-20261005T075504Z/`.

- `retired-vm-debug-source-manifest.json` authenticates 142 physically removed VM/debug/server files against the retained source archive.
- The guarded selected-product build and `test-cpp-frontend` pass are recorded in `physical-retirement-v3-result.json` and its complete logs.
- `retirement-functional-results.json` records VJBlog full static checking and checked-program construction, plus ordinary SQLite checked-artifact construction and execution.
- `final-retirement-result.json` records a successful guarded build and checked frontend regression run after diagnostic fixes. `final-cli-qualification.json` records ten successful targeted checks against the final binary hash.
- Negative CLI checks reject syntax errors, embedded NULs, and semantic errors in uncalled bodies before the forbidden effect.
- Ordinary source and artifact VJBlog runs returned HTTP 200 with parseable JSON for `/health`, `/api/posts`, and `/api/metadata`, using isolated database copies. This is a functional smoke check, not an equivalent-workload benchmark or complete route/response contract qualification.
- Final binary symbol and dependency inspection found no old VM, GC, or native-network bridge providers.

These checks qualify the recorded native-baseline macOS build only. No fresh five-strategy, cross-platform, formal release, or equivalent Node.js performance qualification is claimed. Earlier measurements belong to earlier binary identities.

## Product review

Backend and automation benefit: ordinary execution has one checked engine and explicit native-library owners. Agent verification and repair: smaller command ownership, visible rejection diagnostics, and reproducible retirement receipts. Placement: execution belongs to the engine; checking and command dispatch belong to the frontend/product layer. Complexity cost: legacy interactive/debug capabilities are removed pending independent checked-engine designs; no permanent runtime adapter is retained.
